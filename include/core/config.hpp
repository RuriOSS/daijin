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

#include <optional>
#include <string>
#include <vector>

namespace Daijin {

struct ContainerConfig {
  std::string Backend;
  std::string ContainerDir;
  std::string ExtraArgs;
};

// Fields that may be changed by `daijin config`.
struct ContainerConfigUpdate {
  std::optional<std::string> Backend;
  std::optional<std::string> ContainerDir;
  std::optional<std::string> ExtraArgs;
};

// Parses the shell-like key=value config files written by daijin. Unknown keys
// are ignored. Throws std::runtime_error when the file cannot be read.
void LoadContainerConfig(const std::string &Path, ContainerConfig &Config);

// Updates only the specified keys in a config file, preserving all other
// lines. Throws std::runtime_error when the file cannot be read or written.
void UpdateContainerConfig(const std::string &Path,
                           const ContainerConfigUpdate &Update);

// Returns the file names in the containers directory, sorted like `ls`.
std::vector<std::string> ListContainerFiles();

std::string ContainerDisplayName(const std::string &FileName);

// Quotes and escapes a value for the shell-like key=value config format.
std::string QuoteConfigValue(const std::string &Value);

} // namespace Daijin
