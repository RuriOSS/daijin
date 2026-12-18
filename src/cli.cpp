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
#include "cli.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <sys/wait.h>
#include <unistd.h>

namespace Daijin {

RunResult Run(const std::vector<std::string> &Args, RunOptions Opts) {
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
    if (Opts.Cwd != nullptr) {
      (void)chdir(Opts.Cwd->c_str());
    }
    if (Opts.Environment != nullptr) {
      ApplyEnvironment(*Opts.Environment);
    }
    if (Opts.UnsetLdPreload) {
      unsetenv("LD_PRELOAD");
    }
    std::vector<char *> Raw;
    Raw.reserve(Argv.size() + 1);
    for (auto &Arg : Argv) {
      Raw.push_back(const_cast<char *>(Arg.c_str()));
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
    const char *Data = Opts.StdinData->data();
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

RunResult Capture(const std::vector<std::string> &Args) {
  RunOptions Opts;
  Opts.Capture = true;
  return Run(Args, Opts);
}

std::string Trim(std::string S) {
  auto NotSpace = [](char Ch) {
    return !std::isspace(static_cast<unsigned char>(Ch));
  };
  auto Begin = std::find_if(S.begin(), S.end(), NotSpace);
  auto End = std::find_if(S.rbegin(), S.rend(), NotSpace).base();
  if (Begin >= End) {
    return {};
  }
  return std::string(Begin, End);
}

std::vector<std::string> SplitWords(const std::string &S) {
  std::istringstream Input(S);
  return std::vector<std::string>(
      std::istream_iterator<std::string>(Input),
      std::istream_iterator<std::string>());
}

std::vector<std::string> SplitShellWords(const std::string &S) {
  std::vector<std::string> Words;
  std::string Current;
  bool TokenStarted = false;
  bool InSingle = false;
  bool InDouble = false;
  for (size_t I = 0; I < S.size(); ++I) {
    char Ch = S[I];
    if (InSingle) {
      if (Ch == '\'') {
        InSingle = false;
      } else {
        Current.push_back(Ch);
      }
      continue;
    }
    if (InDouble) {
      if (Ch == '"') {
        InDouble = false;
      } else if (Ch == '\\' && I + 1 < S.size()) {
        Current.push_back(S[++I]);
      } else {
        Current.push_back(Ch);
      }
      continue;
    }
    if (Ch == '\'') {
      InSingle = true;
      TokenStarted = true;
    } else if (Ch == '"') {
      InDouble = true;
      TokenStarted = true;
    } else if (Ch == '\\' && I + 1 < S.size()) {
      Current.push_back(S[++I]);
      TokenStarted = true;
    } else if (std::isspace(static_cast<unsigned char>(Ch))) {
      if (TokenStarted) {
        Words.push_back(Current);
        Current.clear();
        TokenStarted = false;
      }
    } else {
      Current.push_back(Ch);
      TokenStarted = true;
    }
  }
  if (TokenStarted) {
    Words.push_back(Current);
  }
  return Words;
}

std::vector<EnvironmentVariable>
ContainerEnvironment(const std::string &ContainerType) {
  return {
      {"PATH", "/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin"},
      {"HOME", "/root"},
      {"USER", "root"},
      {"LOGNAME", "root"},
      {"SHELL", "/bin/sh"},
      {"TMPDIR", "/tmp"},
      {"TERM", "xterm-256color"},
      {"LANG", "en_US.UTF-8"},
      {"container", ContainerType},
  };
}

void ApplyEnvironment(const std::vector<EnvironmentVariable> &Environment) {
  clearenv();
  for (const auto &Variable : Environment) {
    setenv(Variable.Name.c_str(), Variable.Value.c_str(), 1);
  }
}

std::string ResolveExecutable(const std::string &Name) {
  if (Name.find('/') != std::string::npos) {
    return Name;
  }
  const char *PathEnv = std::getenv("PATH");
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

bool CommandExists(const std::string &Name) {
  if (Name.find('/') != std::string::npos) {
    return access(Name.c_str(), X_OK) == 0;
  }
  const char *PathEnv = std::getenv("PATH");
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

void MakeDirs(const std::string &Path) {
  if (Path.empty()) {
    return;
  }
  std::error_code Ec;
  std::filesystem::create_directories(Path, Ec);
}

void WriteTextFile(const std::string &Path, const std::string &Content) {
  std::filesystem::path FsPath(Path);
  if (FsPath.has_parent_path()) {
    MakeDirs(FsPath.parent_path().string());
  }
  std::ofstream Out(Path, std::ios::binary | std::ios::trunc);
  if (!Out) {
    throw std::runtime_error("Failed to write file: " + Path);
  }
  Out << Content;
  if (!Out) {
    throw std::runtime_error("Failed to write file: " + Path);
  }
}

void AppendTextFile(const std::string &Path, const std::string &Content) {
  std::ofstream Out(Path, std::ios::binary | std::ios::app);
  if (!Out) {
    throw std::runtime_error("Failed to append file: " + Path);
  }
  Out << Content;
  if (!Out) {
    throw std::runtime_error("Failed to append file: " + Path);
  }
}

void ChmodPath(const std::string &Path, mode_t Mode) {
  char Buffer[16];
  std::snprintf(Buffer, sizeof(Buffer), "%o", static_cast<unsigned int>(Mode));
  (void)Run({"chmod", Buffer, Path});
}

bool PathExists(const std::string &Path) {
  std::error_code Ec;
  return std::filesystem::exists(Path, Ec);
}

std::string GuestRootShell(const std::string &ContainerDir) {
  std::ifstream Passwd(ContainerDir + "/etc/passwd");
  std::string Line;
  while (std::getline(Passwd, Line)) {
    if (Line.empty() || Line[0] == '#') {
      continue;
    }
    std::vector<std::string> Fields;
    std::istringstream FieldStream(Line);
    std::string Field;
    while (std::getline(FieldStream, Field, ':')) {
      Fields.push_back(Field);
    }
    if (Fields.size() >= 7 && Fields[2] == "0") {
      const std::string &Shell = Fields[6];
      if (!Shell.empty() && Shell[0] == '/' &&
          PathExists(ContainerDir + Shell)) {
        return Shell;
      }
      break;
    }
  }
  return "/bin/sh";
}

} // namespace Daijin
