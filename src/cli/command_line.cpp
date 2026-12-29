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

#include <unistd.h>

#include <algorithm>
#include <array>
#include <iostream>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "backend/proot.hpp"
#include "cli/arguments.hpp"
#include "cli/help.hpp"
#include "config/config.hpp"
#include "config/paths.hpp"
#include "container/commands.hpp"
#include "container/create.hpp"
#include "dfmt.hpp"
#include "image/mirror.hpp"
#include "image/pull.hpp"
#include "system/filesystem.hpp"
#include "system/strings.hpp"

namespace Daijin {
namespace {

using Handler = int (*)(const std::vector<std::string>&);

std::string Trimmed(const ParsedArguments& Parsed, std::string_view Name,
                    const std::string& Default = "") {
  return Trim(Parsed.Get(Name, Default));
}

void PrintVersion() { dfmt::Info() << "Daijin v" DAIJIN_VERSION; }

int HandleTopLevelOption(std::string_view Arg) {
  if (Arg == "help" || Arg == "-h" || Arg == "--help") {
    PrintHelp();
    return 0;
  }
  if (Arg == "version" || Arg == "-v" || Arg == "--version") {
    PrintVersion();
    return 0;
  }
  if (Arg.starts_with("--")) {
    throw std::runtime_error("Unknown option: " + std::string(Arg));
  }
  if (Arg.size() > 1 && Arg.front() == '-') {
    for (size_t I = 1; I < Arg.size(); ++I) {
      if (Arg[I] == 'h') {
        PrintHelp();
        return 0;
      }
      if (Arg[I] == 'v') {
        PrintVersion();
        return 0;
      }
      throw std::runtime_error("Unknown option: -" + std::string(1, Arg[I]));
    }
  }
  return -1;
}

int HandleInstall(const std::vector<std::string>& Rest) {
  static const std::vector<OptionSpec> Specs = {{"--backend", ""},
                                                {"--name", ""}};
  ParsedArguments Parsed = ParseOptions(Rest, Specs);
  if (Parsed.Positionals.empty()) {
    throw std::runtime_error("install requires a source: docker or lxc");
  }
  const std::string& Source = Parsed.Positionals[0];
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

int HandleRun(const std::vector<std::string>& Rest) {
  ParsedArguments Parsed = ParseOptions(Rest, {});
  if (Parsed.Positionals.size() != 1) {
    throw std::runtime_error("run requires <name>");
  }
  return RunContainer(Trim(Parsed.Positionals[0]));
}

int HandleRemove(const std::vector<std::string>& Rest) {
  ParsedArguments Parsed = ParseOptions(Rest, {});
  if (Parsed.Positionals.size() != 1) {
    throw std::runtime_error("remove requires <name>");
  }
  RemoveContainer(Trim(Parsed.Positionals[0]));
  return 0;
}

int HandleRegister(const std::vector<std::string>& Rest) {
  static const std::vector<OptionSpec> Specs = {{"--backend", ""}};
  ParsedArguments Parsed = ParseOptions(Rest, Specs);
  if (Parsed.Positionals.size() != 2) {
    throw std::runtime_error("register requires <name> <path>");
  }
  RegisterContainer(Trim(Parsed.Positionals[0]), Trim(Parsed.Positionals[1]),
                    Trimmed(Parsed, "--backend", "proot"));
  return 0;
}

int HandleList(const std::vector<std::string>& Rest) {
  ParsedArguments Parsed = ParseOptions(Rest, {});
  if (!Parsed.Positionals.empty()) {
    throw std::runtime_error("list takes no arguments");
  }
  ListContainers();
  return 0;
}

int HandleContainerConfig(const std::vector<std::string>& Rest) {
  static const std::vector<OptionSpec> Specs = {
      {"--backend", ""}, {"--extra-args", "-e"}, {"--container-dir", ""}};
  ParsedArguments Parsed = ParseOptions(Rest, Specs);
  if (Parsed.Positionals.size() != 1) {
    throw std::runtime_error("config container requires <name>");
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

int HandleMirrorConfig(const std::vector<std::string>& Rest) {
  bool Global = false;
  std::vector<std::string> Args;
  for (const auto& Token : Rest) {
    if (Token == "--global" || Token == "-g") {
      Global = true;
    } else {
      Args.push_back(Token);
    }
  }
  const std::string ConfigPath = Global ? Paths::Config : Paths::UserConfig;

  auto Show = []() {
    nlohmann::json Out;
    Out["docker_mirror"] = ResolveDockerMirror();
    Out["lxc_mirror"] = ResolveLxcMirror();
    std::cout << Out.dump(2) << "\n";
  };

  auto ValidMirrorName = [](const std::string& Name) {
    return Name == "docker" || Name == "lxc";
  };

  std::string Action = Args.empty() ? "show" : Args[0];
  if (Action == "show" || Action == "list") {
    if ((Action == "show" && Args.size() > 1) ||
        (Action == "list" && Args.size() != 1)) {
      throw std::runtime_error("config mirror show takes no arguments");
    }
    Show();
    return 0;
  }
  if (Action == "reset") {
    if (Args.size() != 1) {
      throw std::runtime_error("config mirror reset takes no arguments");
    }
    UpdateMirrorConfig(ConfigPath, std::nullopt, std::nullopt, true, true);
    dfmt::Info() << "Reset mirror configuration in " << ConfigPath;
    return 0;
  }
  if (Action == "unset") {
    if (Args.size() != 2 || !ValidMirrorName(Args[1])) {
      throw std::runtime_error(
          "usage: daijin config mirror unset <docker|lxc> [--global]");
    }
    const bool Docker = Args[1] == "docker";
    UpdateMirrorConfig(ConfigPath, std::nullopt, std::nullopt, Docker, !Docker);
    dfmt::Info() << "Unset " << Args[1] << " mirror in " << ConfigPath;
    return 0;
  }

  std::string Service;
  std::string Url;
  if (Action == "set") {
    if (Args.size() != 3 || !ValidMirrorName(Args[1])) {
      throw std::runtime_error(
          "usage: daijin config mirror set <docker|lxc> <url> [--global]");
    }
    Service = Args[1];
    Url = Trim(Args[2]);
  } else if (ValidMirrorName(Action)) {
    if (Args.size() != 2) {
      throw std::runtime_error(
          "usage: daijin config mirror <docker|lxc> <url> [--global]");
    }
    Service = Action;
    Url = Trim(Args[1]);
  } else {
    throw std::runtime_error("Unknown config target: " + Action);
  }
  if (Url.empty()) {
    throw std::runtime_error("Mirror URL cannot be empty");
  }
  if (Service == "docker") {
    UpdateMirrorConfig(ConfigPath, Url, std::nullopt);
  } else {
    UpdateMirrorConfig(ConfigPath, std::nullopt, Url);
  }
  dfmt::Info() << "Set " << Service << " mirror to " << Url << " in "
               << ConfigPath;
  return 0;
}

int HandleConfig(const std::vector<std::string>& Rest) {
  if (Rest.empty()) {
    throw std::runtime_error("config requires <name> or a subcommand");
  }
  if (Rest[0] == "mirror") {
    std::vector<std::string> Sub(Rest.begin() + 1, Rest.end());
    return HandleMirrorConfig(Sub);
  }
  if (Rest[0] == "container") {
    std::vector<std::string> Sub(Rest.begin() + 1, Rest.end());
    if (Sub.empty()) {
      throw std::runtime_error("config container requires <name>");
    }
    return HandleContainerConfig(Sub);
  }
  // Backward-compatible form: daijin config <name> ...
  return HandleContainerConfig(Rest);
}

int HandleCleanRootfs(const std::vector<std::string>& Rest) {
  ParsedArguments Parsed = ParseOptions(Rest, {});
  if (!Parsed.Positionals.empty()) {
    throw std::runtime_error("clean-rootfs takes no arguments");
  }
  ClearRootfs();
  return 0;
}

int HandleProot(const std::vector<std::string>& Rest) {
  static const std::vector<OptionSpec> Specs = {{"--root-dir", "-r"},
                                                {"--extra-args", "-e"}};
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

constexpr std::array<CommandSpec, 9> CommandTable = {{
    {"install", HandleInstall},
    {"run", HandleRun},
    {"remove", HandleRemove},
    {"register", HandleRegister},
    {"list", HandleList},
    {"config", HandleConfig},
    {"clean-rootfs", HandleCleanRootfs},
    {"clean", HandleCleanRootfs},
    {"proot", HandleProot},
}};

const CommandSpec* FindCommand(std::string_view Name) {
  auto It = std::find_if(
      CommandTable.begin(), CommandTable.end(),
      [Name](const CommandSpec& Spec) { return Spec.Name == Name; });
  return It == CommandTable.end() ? nullptr : &*It;
}

}  // namespace

int RunCli(int Argc, char** Argv) {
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

  const std::string& Command = Args[0];
  const int OptionResult = HandleTopLevelOption(Command);
  if (OptionResult >= 0) {
    return OptionResult;
  }

  const CommandSpec* Spec = FindCommand(Command);
  if (Spec == nullptr) {
    throw std::runtime_error("Unknown command: " + Command);
  }

  MakeDirs(Paths::Etc);
  MakeDirs(Paths::Var);
  std::vector<std::string> Rest(Args.begin() + 1, Args.end());
  return Spec->CommandHandler(Rest);
}

}  // namespace Daijin
