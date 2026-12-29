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
#include "cli/help.hpp"

#include "dfmt.hpp"

namespace Daijin {
namespace {

std::string HelpEntry(const std::string &Option,
                      const std::string &Description) {
  constexpr size_t Width = 46;
  std::string Line = "  " + Option;
  size_t Dots = Line.size() < Width ? Width - Line.size() : 1;
  return Line + " " + std::string(Dots, '.') + ": " + Description + "\n";
}

} // namespace

std::string HelpText() {
  std::string Help;
  Help += "Daijin v" DAIJIN_VERSION "\n\n";
  Help += "Daijin container manager\n\n";
  Help += "Usage:\n";
  Help += "  daijin [--help] [--version] <COMMAND> [ARGS]...\n\n";
  Help += "COMMANDS:\n";
  Help += HelpEntry("install docker <image> <tag>", "Install a Docker image");
  Help += HelpEntry("install lxc <distro> <version>",
                    "Install an LXC rootfs image");
  Help += HelpEntry("run <name>", "Run a container");
  Help += HelpEntry("remove <name>", "Remove a container");
  Help += HelpEntry("register <name> <path>",
                    "Register an existing rootfs directory");
  Help += HelpEntry("list", "List containers");
  Help += HelpEntry("config container <name>",
                    "View or modify container configuration");
  Help += HelpEntry("config mirror [show]",
                    "Show effective mirror sources");
  Help += HelpEntry("config mirror set <docker|lxc> <url>",
                    "Set a mirror source in user config");
  Help += HelpEntry("config mirror <docker|lxc> <url>",
                    "Shortcut for config mirror set");
  Help += HelpEntry("config mirror unset <docker|lxc>",
                    "Remove a mirror override");
  Help += HelpEntry("config mirror reset", "Remove all mirror overrides");
  Help += HelpEntry("clean-rootfs", "Clean cached rootfs files");
  Help += HelpEntry("proot", "Run a proot container");
  Help += HelpEntry("help", "Show this help message");
  Help += HelpEntry("version", "Show version information");
  Help += "\nOPTIONS:\n";
  Help += HelpEntry("--backend <proot>", "Container backend (default: proot)");
  Help += HelpEntry("--name <name>",
                    "Container name (default: <distro>-<version>-<time>)");
  Help += HelpEntry("-e, --extra-args <args>",
                    "Extra arguments passed to the backend");
  Help += HelpEntry("--container-dir <path>", "Container rootfs directory");
  Help += HelpEntry("-g, --global",
                    "Use global mirror config instead of user config");
  Help += HelpEntry("-r, --root-dir <path>", "Container rootfs directory");
  Help += HelpEntry("-h, --help", "Show this help message");
  Help += HelpEntry("-v, --version", "Show version information");
  return Help;
}

void PrintHelp() { dfmt::Info() << HelpText(); }

} // namespace Daijin
