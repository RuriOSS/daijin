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
#include "cli.hpp"
#include "commands.hpp"
#include "config.hpp"
#include "create.hpp"
#include "dfmt.hpp"
#include "help.hpp"
#include "paths.hpp"
#include "proot.hpp"
#include "pull.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unistd.h>
#include <vector>

namespace {

using Daijin::PullRequest;
using Daijin::RootfsSource;

struct OptionSpec {
  std::string_view Name;
  std::string_view Alias;
};

struct HelpRequested {};

struct ParsedArguments {
  std::vector<std::string> Positionals;
  std::map<std::string, std::string> Values;

  bool Has(std::string_view Name) const {
    return Values.find(std::string(Name)) != Values.end();
  }

  std::string Get(std::string_view Name,
                  const std::string &Default = "") const {
    auto It = Values.find(std::string(Name));
    return It == Values.end() ? Default : It->second;
  }
};

ParsedArguments ParseOptions(const std::vector<std::string> &Args,
                             const std::vector<OptionSpec> &Specs,
                             bool StopAtFirstPositional = false) {
  ParsedArguments Parsed;
  for (size_t I = 0; I < Args.size();) {
    const std::string &Token = Args[I];
    if (Token == "--") {
      Parsed.Positionals.insert(Parsed.Positionals.end(),
                                Args.begin() + static_cast<long>(I) + 1,
                                Args.end());
      break;
    }
    if (Token == "-h" || Token == "--help") {
      throw HelpRequested{};
    }
    if (Token.size() > 1 && Token.front() == '-' && Token != "-") {
      std::string Name = Token;
      std::string Value;
      bool HasInlineValue = false;
      size_t Equals = Token.find('=');
      if (Equals != std::string::npos) {
        Name = Token.substr(0, Equals);
        Value = Token.substr(Equals + 1);
        HasInlineValue = true;
      }
      const OptionSpec *Matched = nullptr;
      for (const auto &Spec : Specs) {
        if (Name == Spec.Name ||
            (!Spec.Alias.empty() && Name == Spec.Alias)) {
          Matched = &Spec;
          break;
        }
      }
      if (Matched == nullptr) {
        throw std::runtime_error("Unknown option: " + Name);
      }
      if (!HasInlineValue) {
        if (I + 1 >= Args.size()) {
          throw std::runtime_error("Missing value for option: " + Name);
        }
        Value = Args[++I];
      }
      Parsed.Values[std::string(Matched->Name)] = Value;
      ++I;
      continue;
    }
    if (StopAtFirstPositional) {
      Parsed.Positionals.insert(Parsed.Positionals.end(),
                                Args.begin() + static_cast<long>(I),
                                Args.end());
      break;
    }
    Parsed.Positionals.push_back(Token);
    ++I;
  }
  return Parsed;
}

bool IsKnownCommand(const std::string &Command) {
  static const std::array<const char *, 9> Commands = {
      "install", "run",      "remove", "register", "list",
      "config",  "clean-rootfs", "clean", "proot"};
  return std::any_of(Commands.begin(), Commands.end(),
                     [&Command](const char *Item) { return Command == Item; });
}

int RunCli(int Argc, char **Argv) {
  if (::geteuid() == 0) {
    throw std::runtime_error("Do not run daijin as root");
  }

  std::vector<std::string> Args;
  for (int I = 1; I < Argc; ++I) {
    Args.emplace_back(Argv[I]);
  }
  if (Args.empty()) {
    dfmt::Error() << "Error: too few arguments QwQ" << std::endl;
    Daijin::PrintHelp();
    return 1;
  }

  const std::string &Command = Args[0];
  if (Command == "help" || Command == "-h" || Command == "--help") {
    Daijin::PrintHelp();
    return 0;
  }
  if (Command == "version" || Command == "-v" || Command == "--version") {
    dfmt::Info() << "Daijin v" DAIJIN_VERSION;
    return 0;
  }
  if (!IsKnownCommand(Command)) {
    throw std::runtime_error("Unknown command: " + Command);
  }

  std::vector<std::string> Rest(Args.begin() + 1, Args.end());

  Daijin::MakeDirs(Daijin::Paths::Etc);
  Daijin::MakeDirs(Daijin::Paths::Var);

  if (Command == "install") {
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
      Request.Image = Daijin::Trim(Parsed.Positionals[1]);
      Request.Tag = Daijin::Trim(Parsed.Positionals[2]);
    } else if (Source == "lxc") {
      if (Parsed.Positionals.size() != 3) {
        throw std::runtime_error("install lxc requires <distro> and <version>");
      }
      Request.Source = RootfsSource::Lxc;
      Request.Distro = Daijin::Trim(Parsed.Positionals[1]);
      Request.Version = Daijin::Trim(Parsed.Positionals[2]);
    } else {
      throw std::runtime_error("install requires a source: docker or lxc");
    }
    Request.Name = Daijin::Trim(Parsed.Get("--name"));
    Daijin::CreateRequest CreateRequest;
    CreateRequest.Rootfs = Request;
    CreateRequest.Backend =
        Daijin::Trim(Parsed.Get("--backend", "proot"));
    Daijin::CreateContainer(CreateRequest);
    return 0;
  }

  if (Command == "run") {
    ParsedArguments Parsed = ParseOptions(Rest, {});
    if (Parsed.Positionals.size() != 1) {
      throw std::runtime_error("run requires <name>");
    }
    return Daijin::RunContainer(Daijin::Trim(Parsed.Positionals[0]));
  }

  if (Command == "remove") {
    ParsedArguments Parsed = ParseOptions(Rest, {});
    if (Parsed.Positionals.size() != 1) {
      throw std::runtime_error("remove requires <name>");
    }
    Daijin::RemoveContainer(Daijin::Trim(Parsed.Positionals[0]));
    return 0;
  }

  if (Command == "register") {
    static const std::vector<OptionSpec> Specs = {{"--backend", ""}};
    ParsedArguments Parsed = ParseOptions(Rest, Specs);
    if (Parsed.Positionals.size() != 2) {
      throw std::runtime_error("register requires <name> <path>");
    }
    Daijin::RegisterContainer(
        Daijin::Trim(Parsed.Positionals[0]),
        Daijin::Trim(Parsed.Positionals[1]),
        Daijin::Trim(Parsed.Get("--backend", "proot")));
    return 0;
  }

  if (Command == "list") {
    ParsedArguments Parsed = ParseOptions(Rest, {});
    if (!Parsed.Positionals.empty()) {
      throw std::runtime_error("list takes no arguments");
    }
    Daijin::ListContainers();
    return 0;
  }

  if (Command == "config") {
    static const std::vector<OptionSpec> Specs = {
        {"--backend", ""},
        {"--extra-args", "-e"},
        {"--container-dir", ""}};
    ParsedArguments Parsed = ParseOptions(Rest, Specs);
    if (Parsed.Positionals.size() != 1) {
      throw std::runtime_error("config requires <name>");
    }
    Daijin::ContainerConfigUpdate Update;
    if (Parsed.Has("--backend")) {
      Update.Backend = Daijin::Trim(Parsed.Get("--backend"));
    }
    if (Parsed.Has("--container-dir")) {
      Update.ContainerDir = Daijin::Trim(Parsed.Get("--container-dir"));
    }
    if (Parsed.Has("--extra-args")) {
      Update.ExtraArgs = Parsed.Get("--extra-args");
    }
    Daijin::ConfigureContainer(Daijin::Trim(Parsed.Positionals[0]), Update);
    return 0;
  }

  if (Command == "clean-rootfs" || Command == "clean") {
    ParsedArguments Parsed = ParseOptions(Rest, {});
    if (!Parsed.Positionals.empty()) {
      throw std::runtime_error("clean-rootfs takes no arguments");
    }
    Daijin::ClearRootfs();
    return 0;
  }

  if (Command == "proot") {
    static const std::vector<OptionSpec> Specs = {
        {"--root-dir", "-r"}, {"--extra-args", "-e"}};
    ParsedArguments Parsed = ParseOptions(Rest, Specs, true);
    if (!Parsed.Has("--root-dir")) {
      throw std::runtime_error("proot requires --root-dir <dir>");
    }
    Daijin::ProotOptions Options;
    Options.ContainerDir = Parsed.Get("--root-dir");
    Options.ExtraArgs = Parsed.Get("--extra-args");
    Options.Command = Parsed.Positionals;
    return Daijin::LaunchProot(Options, true);
  }

  Daijin::PrintHelp();
  return 1;
}

} // namespace

int main(int Argc, char **Argv) {
  try {
    return RunCli(Argc, Argv);
  } catch (const HelpRequested &) {
    Daijin::PrintHelp();
    return 0;
  } catch (const std::exception &E) {
    dfmt::Error() << E.what();
    dfmt_print_ruri_error_art(stderr);
    return 1;
  }
}
