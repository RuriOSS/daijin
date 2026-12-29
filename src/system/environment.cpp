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
#include "system/environment.hpp"

#include <cstdlib>

namespace Daijin {

std::vector<EnvironmentVariable> ContainerEnvironment(
    const std::string& ContainerType) {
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

void ApplyEnvironment(const std::vector<EnvironmentVariable>& Environment) {
  clearenv();
  for (const auto& Variable : Environment) {
    setenv(Variable.Name.c_str(), Variable.Value.c_str(), 1);
  }
}

}  // namespace Daijin
