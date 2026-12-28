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
#include "core/commands.hpp"

#include "system/filesystem.hpp"
#include "system/process.hpp"
#include "core/config.hpp"
#include "dfmt.hpp"
#include "core/paths.hpp"
#include "backend/proot.hpp"

#include <filesystem>
#include <iostream>
#include <stdexcept>

namespace Daijin {
namespace {

bool ValidContainerName(const std::string &Name) {
  if (Name.empty() || Name.find('/') != std::string::npos || Name == "." ||
      Name == "..") {
    return false;
  }
  for (unsigned char Ch : Name) {
    if (Ch < 0x20 || Ch == 0x7f) {
      return false;
    }
  }
  return true;
}

bool ValidBackend(const std::string &Backend) {
  return Backend == "proot";
}

std::string ConfigPathFor(const std::string &Name) {
  return Paths::Containers + "/" + Name + ".conf";
}

void RemoveProotContainer(const std::string &ConfigPath,
                          const ContainerConfig &Config) {
  std::filesystem::path Directory =
      std::filesystem::path(Config.ContainerDir).lexically_normal();
  if (Directory.empty() || !Directory.is_absolute() || Directory == "/") {
    throw std::runtime_error("Incorrect config");
  }
  (void)Run({"killall", "-9", "proot"});
  std::error_code Ec;
  std::filesystem::remove_all(Directory, Ec);
  if (Ec) {
    throw std::runtime_error("Failed to remove container directory: " +
                             Ec.message());
  }
  Ec.clear();
  std::filesystem::remove(ConfigPath, Ec);
  if (Ec) {
    throw std::runtime_error("Failed to remove container config: " +
                             Ec.message());
  }
}

} // namespace

void ListContainers() {
  for (const auto &File : ListContainerFiles()) {
    std::cout << ContainerDisplayName(File) << "\n";
  }
}

int RunContainer(const std::string &Name) {
  if (!ValidContainerName(Name)) {
    throw std::runtime_error("Invalid container name: " + Name);
  }
  std::string ConfigPath = ConfigPathFor(Name);
  if (!PathExists(ConfigPath)) {
    throw std::runtime_error("Container not found: " + Name);
  }
  ChmodPath(ConfigPath, 0777);

  ContainerConfig Config;
  LoadContainerConfig(ConfigPath, Config);

  if (Config.Backend == "proot") {
    ProotOptions Options;
    Options.ContainerDir = Config.ContainerDir;
    Options.ExtraArgs = Config.ExtraArgs;
    return LaunchProot(Options, true);
  }
  throw std::runtime_error("Incorrect config");
}

void RemoveContainer(const std::string &Name) {
  if (!ValidContainerName(Name)) {
    throw std::runtime_error("Invalid container name: " + Name);
  }
  std::string ConfigPath = ConfigPathFor(Name);
  if (!PathExists(ConfigPath)) {
    throw std::runtime_error("Container not found: " + Name);
  }
  ChmodPath(ConfigPath, 0777);

  ContainerConfig Config;
  LoadContainerConfig(ConfigPath, Config);
  if (Config.Backend == "proot") {
    RemoveProotContainer(ConfigPath, Config);
    return;
  }
  throw std::runtime_error("Incorrect config");
}

void RegisterContainer(const std::string &Name, const std::string &Path,
                       const std::string &Backend) {
  if (!ValidContainerName(Name)) {
    throw std::runtime_error("Invalid container name: " + Name);
  }
  if (!ValidBackend(Backend)) {
    throw std::runtime_error("Invalid backend: " + Backend);
  }

  std::error_code Ec;
  std::filesystem::path Canonical = std::filesystem::canonical(Path, Ec);
  if (Ec || !std::filesystem::exists(Canonical)) {
    throw std::runtime_error("Cannot find the path: " + Path);
  }
  if (!std::filesystem::is_directory(Canonical)) {
    throw std::runtime_error("Not a directory: " + Path);
  }
  std::string ContainerDir = Canonical.string();

  MakeDirs(Paths::Containers);
  std::string ConfigPath = ConfigPathFor(Name);
  if (PathExists(ConfigPath)) {
    throw std::runtime_error("The name has already been taken: " + Name);
  }

  WriteTextFile(ConfigPath, "backend=" + QuoteConfigValue(Backend) +
                                "\ncontainer_dir=" +
                                QuoteConfigValue(ContainerDir) + "\n");
  ChmodPath(ConfigPath, 0777);
  dfmt::Info() << "Registered container " << Name;
}

void ConfigureContainer(const std::string &Name,
                        const ContainerConfigUpdate &Update) {
  if (!ValidContainerName(Name)) {
    throw std::runtime_error("Invalid container name: " + Name);
  }
  std::string ConfigPath = ConfigPathFor(Name);
  if (!PathExists(ConfigPath)) {
    throw std::runtime_error("Container not found: " + Name);
  }
  if (Update.Backend.has_value() && !ValidBackend(*Update.Backend)) {
    throw std::runtime_error("Invalid backend: " + *Update.Backend);
  }
  if (Update.ContainerDir.has_value() && Update.ContainerDir->empty()) {
    throw std::runtime_error("container_dir cannot be empty");
  }

  const bool HasUpdate = Update.Backend.has_value() ||
                         Update.ContainerDir.has_value() ||
                         Update.ExtraArgs.has_value();
  if (!HasUpdate) {
    ContainerConfig Config;
    LoadContainerConfig(ConfigPath, Config);
    std::cout << "backend=" << QuoteConfigValue(Config.Backend) << "\n";
    std::cout << "container_dir=" << QuoteConfigValue(Config.ContainerDir)
              << "\n";
    std::cout << "extra_args=" << QuoteConfigValue(Config.ExtraArgs) << "\n";
    return;
  }

  UpdateContainerConfig(ConfigPath, Update);
  ChmodPath(ConfigPath, 0777);
  dfmt::Info() << "Configured container " << Name;
}

void ClearRootfs() {
  std::error_code Ec;
  std::filesystem::directory_iterator It(Paths::Rootfs, Ec);
  if (Ec) {
    return;
  }
  std::vector<std::filesystem::path> Entries;
  for (const auto &Entry : It) {
    std::error_code EntryEc;
    if (Entry.is_directory(EntryEc)) {
      // Container rootfs directories live alongside cached archives.
      continue;
    }
    Entries.push_back(Entry.path());
  }
  for (const auto &Entry : Entries) {
    (void)Run({"rm", "-rf", Entry.string()});
  }
  for (const auto &Entry : Entries) {
    std::error_code RemoveEc;
    std::filesystem::remove_all(Entry, RemoveEc);
  }
}

} // namespace Daijin
