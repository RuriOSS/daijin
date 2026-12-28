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

#include "system/filesystem.hpp"
#include "system/strings.hpp"
#include "core/commands.hpp"
#include "core/config.hpp"
#include "core/create.hpp"
#include "dfmt.hpp"
#include "cli/help.hpp"
#include "core/paths.hpp"
#include "backend/proot.hpp"
#include "core/pull.hpp"

#include <algorithm>
#include <array>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unistd.h>
#include <vector>

namespace Daijin {
namespace {

using Handler = int (*)(const std::vector<std::string> &);

std::string Trimmed(const ParsedArguments &Parsed, std::string_view Name,
                    const std::string &Default = "") {
  return Trim(Parsed.Get(Name, Default));
}

int HandleInstall(const std::vector<std::string> &Rest) {
  static const std::vector<OptionSpec> Specs = {
      {"--backend", ""}, {"--name", ""}};
  ParsedArguments Parsed = ParseOptions(Rest, Specs);
  if (Parsed.Positionals.empty()) {
    throw std::runtime_error("install requires a source: docker or lxc");
  }
  const std::string &Source = Parsed.Positionals[0];
  PullRequest Request;
  if (Source == "docker") {
    if (Parsed.Positionals.size() != 3) {
      throw std::runtime_error("install docker requires <image> and <tag>");
    }
    Request.Source = RootfsSource::Docker;
    Request.Image = Trim(Parsed.Positionals[1]);
    Request.Tag = Trim(Parsed.Positionals[2]);
  } else if (Source == "lxc") {
    if (Parsed.Positionals.size() != 3) {
      throw std::runtime_error("install lxc requires <distro> and <version>");
    }
    Request.Source = RootfsSource::Lxc;
    Request.Distro = Trim(Parsed.Positionals[1]);
    Request.Version = Trim(Parsed.Positionals[2]);
  } else {
    throw std::runtime_error("install requires a source: docker or lxc");
  }
  Request.Name = Trimmed(Parsed, "--name");
  if (Parsed.Has("--name") && Request.Name.empty()) {
    throw std::runtime_error("Invalid container name: " + Request.Name);
  }
  CreateRequest CreateRequest;
  CreateRequest.Rootfs = Request;
  CreateRequest.Backend = Trimmed(Parsed, "--backend", "proot");
  CreateContainer(CreateRequest);
  return 0;
}

int HandleRun(const std::vector<std::string> &Rest) {
  ParsedArguments Parsed = ParseOptions(Rest, {});
  if (Parsed.Positionals.size() != 1) {
    throw std::runtime_error("run requires <name>");
  }
  return RunContainer(Trim(Parsed.Positionals[0]));
}

int HandleRemove(const std::vector<std::string> &Rest) {
  ParsedArguments Parsed = ParseOptions(Rest, {});
  if (Parsed.Positionals.size() != 1) {
    throw std::runtime_error("remove requires <name>");
  }
  RemoveContainer(Trim(Parsed.Positionals[0]));
  return 0;
}

int HandleRegister(const std::vector<std::string> &Rest) {
  static const std::vector<OptionSpec> Specs = {{"--backend", ""}};
  ParsedArguments Parsed = ParseOptions(Rest, Specs);
  if (Parsed.Positionals.size() != 2) {
    throw std::runtime_error("register requires <name> <path>");
  }
  RegisterContainer(Trim(Parsed.Positionals[0]),
                    Trim(Parsed.Positionals[1]),
                    Trimmed(Parsed, "--backend", "proot"));
  return 0;
}

int HandleList(const std::vector<std::string> &Rest) {
  ParsedArguments Parsed = ParseOptions(Rest, {});
  if (!Parsed.Positionals.empty()) {
    throw std::runtime_error("list takes no arguments");
  }
  ListContainers();
  return 0;
}

int HandleConfig(const std::vector<std::string> &Rest) {
  static const std::vector<OptionSpec> Specs = {
      {"--backend", ""},
      {"--extra-args", "-e"},
      {"--container-dir", ""}};
  ParsedArguments Parsed = ParseOptions(Rest, Specs);
  if (Parsed.Positionals.size() != 1) {
    throw std::runtime_error("config requires <name>");
  }
  ContainerConfigUpdate Update;
  if (Parsed.Has("--backend")) {
    Update.Backend = Trimmed(Parsed, "--backend");
  }
  if (Parsed.Has("--container-dir")) {
    Update.ContainerDir = Trimmed(Parsed, "--container-dir");
  }
  if (Parsed.Has("--extra-args")) {
    Update.ExtraArgs = Parsed.Get("--extra-args");
  }
  ConfigureContainer(Trim(Parsed.Positionals[0]), Update);
  return 0;
}

int HandleCleanRootfs(const std::vector<std::string> &Rest) {
  ParsedArguments Parsed = ParseOptions(Rest, {});
  if (!Parsed.Positionals.empty()) {
    throw std::runtime_error("clean-rootfs takes no arguments");
  }
  ClearRootfs();
  return 0;
}

int HandleProot(const std::vector<std::string> &Rest) {
  static const std::vector<OptionSpec> Specs = {
      {"--root-dir", "-r"}, {"--extra-args", "-e"}};
  ParsedArguments Parsed = ParseOptions(Rest, Specs, true);
  if (!Parsed.Has("--root-dir")) {
    throw std::runtime_error("proot requires --root-dir <dir>");
  }
  ProotOptions Options;
  Options.ContainerDir = Parsed.Get("--root-dir");
  Options.ExtraArgs = Parsed.Get("--extra-args");
  Options.Command = Parsed.Positionals;
  return LaunchProot(Options, true);
}

struct CommandSpec {
  std::string_view Name;
  Handler CommandHandler;
};

constexpr std::array<CommandSpec, 9> CommandTable = { {
    {"install", HandleInstall},
    {"run", HandleRun},
    {"remove", HandleRemove},
    {"register", HandleRegister},
    {"list", HandleList},
    {"config", HandleConfig},
    {"clean-rootfs", HandleCleanRootfs},
    {"clean", HandleCleanRootfs},
    {"proot", HandleProot},
} };

const CommandSpec *FindCommand(std::string_view Name) {
  auto It = std::find_if(
      CommandTable.begin(), CommandTable.end(),
      [Name](const CommandSpec &Spec) { return Spec.Name == Name; });
  return It == CommandTable.end() ? nullptr : &*It;
}

} // namespace

int RunCli(int Argc, char **Argv) {
  if (::geteuid() == 0) {
    throw std::runtime_error("Do not run daijin as root");
  }

  std::vector<std::string> Args;
  Args.reserve(static_cast<size_t>(Argc > 0 ? Argc - 1 : 0));
  for (int I = 1; I < Argc; ++I) {
    Args.emplace_back(Argv[I]);
  }
  if (Args.empty()) {
    dfmt::Error() << "Error: too few arguments QwQ";
    PrintHelp();
    return 1;
  }

  const std::string &Command = Args[0];
  if (Command == "help" || Command == "-h" || Command == "--help") {
    PrintHelp();
    return 0;
  }
  if (Command == "version" || Command == "-v" || Command == "--version") {
    dfmt::Info() << "Daijin v" DAIJIN_VERSION;
    return 0;
  }

  const CommandSpec *Spec = FindCommand(Command);
  if (Spec == nullptr) {
    throw std::runtime_error("Unknown command: " + Command);
  }

  MakeDirs(Paths::Etc);
  MakeDirs(Paths::Var);
  std::vector<std::string> Rest(Args.begin() + 1, Args.end());
  return Spec->CommandHandler(Rest);
}

} // namespace Daijin
