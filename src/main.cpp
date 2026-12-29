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
#include "cli/arguments.hpp"
#include "cli/command_line.hpp"
#include "dfmt.hpp"
#include "cli/help.hpp"

#include <exception>

int main(int Argc, char **Argv) {
  try {
    return Daijin::RunCli(Argc, Argv);
  } catch (const Daijin::HelpRequested &) {
    Daijin::PrintHelp();
    return 0;
  } catch (const std::exception &E) {
    dfmt::Error() << E.what();
    dfmt_print_ruri_error_art(stderr);
    return 1;
  }
}
