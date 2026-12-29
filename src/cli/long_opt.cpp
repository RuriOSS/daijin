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
#include "cli/command_line.hpp"

#include "cli/help.hpp"
#include "dfmt.hpp"

#include <stdexcept>
#include <string>
#include <string_view>

namespace Daijin {

int long_opt(int Argc, char **Argv) {
  if (Argc < 2) {
    return -1;
  }
  const std::string_view Option = Argv[1];
  if (!Option.starts_with("--")) {
    return -1;
  }
  if (Option == "--help") {
    PrintHelp();
    return 0;
  }
  if (Option == "--version") {
    dfmt::Info() << "Daijin v" DAIJIN_VERSION;
    return 0;
  }
  throw std::runtime_error("Unknown option: " + std::string(Option));
}

} // namespace Daijin
