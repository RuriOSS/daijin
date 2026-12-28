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
#include <string_view>
#include <unordered_map>
#include <vector>

namespace Daijin {

struct OptionSpec {
  std::string_view Name;
  std::string_view Alias;
};

struct HelpRequested {};

struct ParsedArguments {
  std::vector<std::string> Positionals;
  std::unordered_map<std::string, std::string> Values;

  bool Has(std::string_view Name) const;
  std::string Get(std::string_view Name,
                  const std::string &Default = "") const;
};

ParsedArguments ParseOptions(const std::vector<std::string> &Args,
                             const std::vector<OptionSpec> &Specs,
                             bool StopAtFirstPositional = false);

} // namespace Daijin
