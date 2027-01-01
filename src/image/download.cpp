// Copyright 2024 RuriOSS
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
#include "image/download.hpp"

#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

#include "system/archive.hpp"
#include "system/filesystem.hpp"
#include "system/sha256.hpp"
#include "system/strings.hpp"
#include "system/ui.hpp"

namespace Daijin {
namespace {

bool MakePipe(int Fds[2]) {
  if (::pipe(Fds) != 0) {
    return false;
  }
  ::fcntl(Fds[0], F_SETFD, FD_CLOEXEC);
  ::fcntl(Fds[1], F_SETFD, FD_CLOEXEC);
  return true;
}

int WaitExitCode(pid_t Pid) {
  int Status = 0;
  while (::waitpid(Pid, &Status, 0) < 0 && errno == EINTR) {
  }
  if (WIFEXITED(Status)) {
    return WEXITSTATUS(Status);
  }
  if (WIFSIGNALED(Status)) {
    return 128 + WTERMSIG(Status);
  }
  return 1;
}

void SpawnProcess(const std::vector<std::string>& Args, int StdinFd,
                  int StdoutFd, pid_t* Pid) {
  std::vector<char*> Raw;
  Raw.reserve(Args.size() + 1);
  for (const auto& Arg : Args) {
    Raw.push_back(const_cast<char*>(Arg.c_str()));
  }
  Raw.push_back(nullptr);
  pid_t Child = ::fork();
  if (Child < 0) {
    throw std::runtime_error("failed to fork");
  }
  if (Child == 0) {
    if (StdinFd >= 0) {
      ::dup2(StdinFd, STDIN_FILENO);
    }
    if (StdoutFd >= 0) {
      ::dup2(StdoutFd, STDOUT_FILENO);
    }
    ::execvp(Raw[0], Raw.data());
    _exit(127);
  }
  *Pid = Child;
}

void SpawnCurl(const std::string& Url, const std::string& Token, pid_t* Pid,
               int* ReadFd) {
  int OutputPipe[2];
  if (!MakePipe(OutputPipe)) {
    throw std::runtime_error("failed to create download pipe");
  }
  std::vector<std::string> Args = {"curl", "-fsSL"};
  if (!Token.empty()) {
    Args.push_back("-H");
    Args.push_back("Authorization: Bearer " + Token);
  }
  Args.push_back(Url);
  try {
    SpawnProcess(Args, -1, OutputPipe[1], Pid);
  } catch (...) {
    ::close(OutputPipe[0]);
    ::close(OutputPipe[1]);
    throw;
  }
  ::close(OutputPipe[1]);
  *ReadFd = OutputPipe[0];
}

}  // namespace

void DownloadAndExtract(const std::string& Url, const std::string& Token,
                        const std::string& Dir, long long ExpectedSize,
                        const std::string& ExpectedDigest,
                        bool HandleWhiteouts) {
  MakeDirs(Dir);

  pid_t CurlPid = -1;
  int CurlReadFd = -1;
  SpawnCurl(Url, Token, &CurlPid, &CurlReadFd);

  const bool WantHash = ExpectedDigest.rfind("sha256:", 0) == 0;
  Sha256 Hasher;

  Ui::ResetProgress();

  bool GotData = false;
  bool Failed = false;
  long long Written = 0;
  std::array<char, 64 * 1024> Buffer{};
  std::string FailureMessage;
  std::string StreamError;

  auto ConsumeChunk = [&](const char* Data, size_t Size) -> bool {
    GotData = true;
    if (WantHash) {
      Hasher.Update(Data, Size);
    }
    Written += static_cast<long long>(Size);
    if (ExpectedSize > 0) {
      Ui::ShowProgress(static_cast<double>(Written) /
                       static_cast<double>(ExpectedSize));
    }
    return true;
  };

  try {
    ExtractArchive(
        [&](char* BufferPtr, size_t Capacity) -> ssize_t {
          ssize_t Count = 0;
          do {
            Count = ::read(CurlReadFd, BufferPtr, Capacity);
          } while (Count < 0 && errno == EINTR);
          if (Count < 0) {
            StreamError = "failed to read download stream";
            return -1;
          }
          if (Count > 0 &&
              !ConsumeChunk(BufferPtr, static_cast<size_t>(Count))) {
            return -1;
          }
          return Count;
        },
        Dir, HandleWhiteouts);
  } catch (const std::exception& Error) {
    Failed = true;
    FailureMessage = StreamError.empty() ? Error.what() : StreamError;
  }

  if (!Failed) {
    while (true) {
      ssize_t Count = 0;
      do {
        Count = ::read(CurlReadFd, Buffer.data(), Buffer.size());
      } while (Count < 0 && errno == EINTR);
      if (Count < 0) {
        Failed = true;
        FailureMessage = "failed to read download stream";
        break;
      }
      if (Count == 0) {
        break;
      }
      if (!ConsumeChunk(Buffer.data(), static_cast<size_t>(Count))) {
        Failed = true;
        FailureMessage = StreamError;
        break;
      }
    }
  }

  ::close(CurlReadFd);

  int CurlStatus = WaitExitCode(CurlPid);

  if (!GotData || Failed || CurlStatus != 0) {
    Ui::AbortProgress();
    if (!GotData && CurlStatus != 0) {
      throw std::runtime_error("failed to download " + Url +
                               " (curl exit code " +
                               std::to_string(CurlStatus) + ")");
    }
    if (Failed && !FailureMessage.empty()) {
      throw std::runtime_error(FailureMessage);
    }
    if (CurlStatus != 0) {
      throw std::runtime_error("failed to download " + Url +
                               " (curl exit code " +
                               std::to_string(CurlStatus) + ")");
    }
    throw std::runtime_error("failed to pull or extract " + Url);
  }
  if (WantHash) {
    const std::string Actual = Hasher.FinalHex();
    if (ToLower(Actual) != ToLower(ExpectedDigest.substr(7))) {
      Ui::AbortProgress();
      throw std::runtime_error("sha256 mismatch for layer " + ExpectedDigest);
    }
  }
  Ui::FinishProgress();
}

}  // namespace Daijin
