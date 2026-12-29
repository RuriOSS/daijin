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
#include <vector>

#include "system/environment.hpp"

namespace Daijin {

struct RunOptions {
  // Capture stdout instead of inheriting it.
  bool Capture = false;
  // Bind stdin to the given data, like `printf ... | command`.
  const std::string* StdinData = nullptr;
  // Replace the child's entire environment when non-null.
  const std::vector<EnvironmentVariable>* Environment = nullptr;
};

struct RunResult {
  int Status = 0;
  std::string Output;
};

// Runs an external command, returning its exit status and, when requested,
// its stdout.
RunResult Run(const std::vector<std::string>& Args, RunOptions Opts = {});

// Runs an external command and captures its stdout.
RunResult Capture(const std::vector<std::string>& Args);

std::string ResolveExecutable(const std::string& Name);
bool CommandExists(const std::string& Name);
std::string CurrentExePath();

}  // namespace Daijin
