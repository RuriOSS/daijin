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
#include "system/process.hpp"

#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <cstdlib>
#include <filesystem>

namespace Daijin {

RunResult Run(const std::vector<std::string>& Args, RunOptions Opts) {
  RunResult Result;
  if (Args.empty()) {
    Result.Status = 1;
    return Result;
  }

  std::vector<std::string> Argv = Args;

  int OutPipe[2] = {-1, -1};
  int InPipe[2] = {-1, -1};
  if (Opts.Capture && pipe(OutPipe) != 0) {
    Result.Status = 127;
    return Result;
  }
  if (Opts.StdinData != nullptr && pipe(InPipe) != 0) {
    if (Opts.Capture) {
      close(OutPipe[0]);
      close(OutPipe[1]);
    }
    Result.Status = 127;
    return Result;
  }

  pid_t Pid = fork();
  if (Pid < 0) {
    if (Opts.Capture) {
      close(OutPipe[0]);
      close(OutPipe[1]);
    }
    if (Opts.StdinData != nullptr) {
      close(InPipe[0]);
      close(InPipe[1]);
    }
    Result.Status = 127;
    return Result;
  }

  if (Pid == 0) {
    if (Opts.Capture) {
      dup2(OutPipe[1], STDOUT_FILENO);
      close(OutPipe[0]);
      close(OutPipe[1]);
    }
    if (Opts.StdinData != nullptr) {
      dup2(InPipe[0], STDIN_FILENO);
      close(InPipe[0]);
      close(InPipe[1]);
    }
    if (Opts.Environment != nullptr) {
      ApplyEnvironment(*Opts.Environment);
    }
    std::vector<char*> Raw;
    Raw.reserve(Argv.size() + 1);
    for (auto& Arg : Argv) {
      Raw.push_back(const_cast<char*>(Arg.c_str()));
    }
    Raw.push_back(nullptr);
    execvp(Raw[0], Raw.data());
    _exit(127);
  }

  if (Opts.Capture) {
    close(OutPipe[1]);
  }
  if (Opts.StdinData != nullptr) {
    close(InPipe[0]);
    const char* Data = Opts.StdinData->data();
    size_t Remaining = Opts.StdinData->size();
    while (Remaining > 0) {
      ssize_t Written = write(InPipe[1], Data, Remaining);
      if (Written <= 0) {
        break;
      }
      Data += Written;
      Remaining -= static_cast<size_t>(Written);
    }
    close(InPipe[1]);
  }

  if (Opts.Capture) {
    char Buffer[4096];
    ssize_t Got = 0;
    while ((Got = read(OutPipe[0], Buffer, sizeof(Buffer))) > 0) {
      Result.Output.append(Buffer, static_cast<size_t>(Got));
    }
    close(OutPipe[0]);
  }

  int Status = 0;
  while (waitpid(Pid, &Status, 0) < 0 && errno == EINTR) {
  }
  if (WIFEXITED(Status)) {
    Result.Status = WEXITSTATUS(Status);
  } else if (WIFSIGNALED(Status)) {
    Result.Status = 128 + WTERMSIG(Status);
  } else {
    Result.Status = 1;
  }
  return Result;
}

RunResult Capture(const std::vector<std::string>& Args) {
  RunOptions Opts;
  Opts.Capture = true;
  return Run(Args, Opts);
}

std::string ResolveExecutable(const std::string& Name) {
  if (Name.find('/') != std::string::npos) {
    return Name;
  }
  const char* PathEnv = std::getenv("PATH");
  if (PathEnv == nullptr) {
    return {};
  }
  std::string Path = PathEnv;
  size_t Start = 0;
  while (Start <= Path.size()) {
    size_t End = Path.find(':', Start);
    if (End == std::string::npos) {
      End = Path.size();
    }
    std::string Dir = Path.substr(Start, End - Start);
    if (Dir.empty()) {
      Dir = ".";
    }
    std::string Candidate = Dir + "/" + Name;
    if (access(Candidate.c_str(), X_OK) == 0) {
      return Candidate;
    }
    if (End == Path.size()) {
      break;
    }
    Start = End + 1;
  }
  return {};
}

bool CommandExists(const std::string& Name) {
  if (Name.find('/') != std::string::npos) {
    return access(Name.c_str(), X_OK) == 0;
  }
  const char* PathEnv = std::getenv("PATH");
  if (PathEnv == nullptr) {
    return false;
  }
  std::string Path = PathEnv;
  size_t Start = 0;
  while (Start <= Path.size()) {
    size_t End = Path.find(':', Start);
    if (End == std::string::npos) {
      End = Path.size();
    }
    std::string Dir = Path.substr(Start, End - Start);
    if (Dir.empty()) {
      Dir = ".";
    }
    std::string Candidate = Dir + "/" + Name;
    if (access(Candidate.c_str(), X_OK) == 0) {
      return true;
    }
    if (End == Path.size()) {
      break;
    }
    Start = End + 1;
  }
  return false;
}

std::string CurrentExePath() {
  std::error_code Ec;
  std::filesystem::path Path =
      std::filesystem::read_symlink("/proc/self/exe", Ec);
  if (Ec) {
    return {};
  }
  return Path.string();
}

}  // namespace Daijin
