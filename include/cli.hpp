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
#pragma once

#include <string>
#include <sys/stat.h>
#include <vector>

namespace Daijin {

struct EnvironmentVariable {
  std::string Name;
  std::string Value;
};

struct RunOptions {
  // Capture stdout instead of inheriting it.
  bool Capture = false;
  // Bind stdin to the given data, like `printf ... | command`.
  const std::string *StdinData = nullptr;
  // Run in this directory.
  const std::string *Cwd = nullptr;
  // Drop LD_PRELOAD for the child (Termux compatibility).
  bool UnsetLdPreload = false;
  // Replace the child's entire environment when non-null.
  const std::vector<EnvironmentVariable> *Environment = nullptr;
};

struct RunResult {
  int Status = 0;
  std::string Output;
};

// Runs an external command, returning its exit status and, when requested,
// its stdout.
RunResult Run(const std::vector<std::string> &Args, RunOptions Opts = {});

// Runs an external command and captures its stdout.
RunResult Capture(const std::vector<std::string> &Args);

std::string Trim(std::string S);
std::vector<std::string> SplitWords(const std::string &S);
std::vector<std::string> SplitShellWords(const std::string &S);
bool CommandExists(const std::string &Name);
std::string ResolveExecutable(const std::string &Name);
std::string CurrentExePath();

// Returns the clean environment used for processes inside a container.
std::vector<EnvironmentVariable>
ContainerEnvironment(const std::string &ContainerType);
// Replaces the current process environment.
void ApplyEnvironment(const std::vector<EnvironmentVariable> &Environment);

void WriteTextFile(const std::string &Path, const std::string &Content);
void AppendTextFile(const std::string &Path, const std::string &Content);
void ChmodPath(const std::string &Path, mode_t Mode);
void MakeDirs(const std::string &Path);
bool PathExists(const std::string &Path);
// Returns the configured login shell for root from the container's
// /etc/passwd, falling back to /bin/sh.
std::string GuestRootShell(const std::string &ContainerDir);

} // namespace Daijin
