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
#include "config/config.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>

#include "config/paths.hpp"
#include "system/strings.hpp"

namespace Daijin {
namespace {

using Json = nlohmann::json;

Json ReadConfigObject(const std::string& Path, const char* Action) {
  std::ifstream In(Path);
  if (!In) {
    throw std::runtime_error(std::string("Failed to ") + Action +
                             " config: " + Path);
  }
  Json Root;
  try {
    Root = Json::parse(In);
  } catch (const Json::exception&) {
    throw std::runtime_error(std::string("Failed to ") + Action +
                             " config: " + Path);
  }
  if (!Root.is_object()) {
    throw std::runtime_error(std::string("Failed to ") + Action +
                             " config: " + Path);
  }
  return Root;
}

std::string ReadStringField(const Json& Root, const char* Key) {
  auto It = Root.find(Key);
  if (It == Root.end() || !It->is_string()) {
    return {};
  }
  return It->get<std::string>();
}

}  // namespace

std::string SerializeContainerConfig(const ContainerConfig& Config) {
  Json Root;
  Root["backend"] = Config.Backend;
  Root["container_dir"] = Config.ContainerDir;
  Root["extra_args"] = Config.ExtraArgs;
  return Root.dump(2) + "\n";
}

std::map<std::string, std::string> LoadMirrorConfig() {
  std::map<std::string, std::string> Values;
  const std::string PathsToRead[] = {Paths::Config, Paths::UserConfig};
  for (const auto& ConfigPath : PathsToRead) {
    std::ifstream In(ConfigPath);
    if (!In) {
      continue;
    }
    Json Root = Json::parse(In, nullptr, false);
    if (Root.is_discarded() || !Root.is_object()) {
      continue;
    }
    for (const char* Key : {"docker_mirror", "lxc_mirror"}) {
      auto It = Root.find(Key);
      if (It == Root.end() || !It->is_string()) {
        continue;
      }
      std::string Value = Trim(It->get<std::string>());
      if (!Value.empty()) {
        Values[Key] = Value;
      }
    }
  }
  return Values;
}

void UpdateMirrorConfig(const std::string& Path,
                        const std::optional<std::string>& DockerMirror,
                        const std::optional<std::string>& LxcMirror,
                        bool UnsetDocker, bool UnsetLxc) {
  Json Root = Json::object();
  std::ifstream In(Path);
  if (In) {
    Root = Json::parse(In, nullptr, false);
    if (Root.is_discarded() || !Root.is_object()) {
      throw std::runtime_error("Failed to read config: " + Path);
    }
  }
  if (DockerMirror.has_value()) {
    Root["docker_mirror"] = *DockerMirror;
  }
  if (LxcMirror.has_value()) {
    Root["lxc_mirror"] = *LxcMirror;
  }
  if (UnsetDocker) {
    Root.erase("docker_mirror");
  }
  if (UnsetLxc) {
    Root.erase("lxc_mirror");
  }
  std::filesystem::path Parent = std::filesystem::path(Path).parent_path();
  if (!Parent.empty()) {
    std::error_code Ec;
    std::filesystem::create_directories(Parent, Ec);
    if (Ec) {
      throw std::runtime_error("Failed to create config directory: " +
                               Ec.message());
    }
  }
  std::ofstream File(Path, std::ios::binary | std::ios::trunc);
  if (!File) {
    throw std::runtime_error("Failed to update config: " + Path);
  }
  File << Root.dump(2) << "\n";
  if (!File) {
    throw std::runtime_error("Failed to update config: " + Path);
  }
}

void LoadContainerConfig(const std::string& Path, ContainerConfig& Config) {
  Json Root = ReadConfigObject(Path, "read");
  Config.Backend = ReadStringField(Root, "backend");
  Config.ContainerDir = ReadStringField(Root, "container_dir");
  Config.ExtraArgs = ReadStringField(Root, "extra_args");
}

void UpdateContainerConfig(const std::string& Path,
                           const ContainerConfigUpdate& Update) {
  Json Root = ReadConfigObject(Path, "update");
  if (Update.Backend.has_value()) {
    Root["backend"] = *Update.Backend;
  }
  if (Update.ContainerDir.has_value()) {
    Root["container_dir"] = *Update.ContainerDir;
  }
  if (Update.ExtraArgs.has_value()) {
    Root["extra_args"] = *Update.ExtraArgs;
  }

  std::ofstream File(Path, std::ios::binary | std::ios::trunc);
  if (!File) {
    throw std::runtime_error("Failed to update config: " + Path);
  }
  File << Root.dump(2) << "\n";
  if (!File) {
    throw std::runtime_error("Failed to update config: " + Path);
  }
}

std::vector<std::string> ListContainerFiles() {
  std::vector<std::string> Files;
  std::error_code Ec;
  std::filesystem::directory_iterator It(Paths::Containers, Ec);
  if (Ec) {
    return Files;
  }
  const std::string Suffix = ".json";
  for (const auto& Entry : It) {
    std::error_code EntryEc;
    if (Entry.is_directory(EntryEc)) {
      continue;
    }
    std::string Name = Entry.path().filename().string();
    if (Name.size() <= Suffix.size() ||
        Name.compare(Name.size() - Suffix.size(), Suffix.size(), Suffix) != 0) {
      continue;
    }
    Files.push_back(std::move(Name));
  }
  std::sort(Files.begin(), Files.end());
  return Files;
}

std::string ContainerDisplayName(const std::string& FileName) {
  const std::string Suffix = ".json";
  if (FileName.size() > Suffix.size() &&
      FileName.compare(FileName.size() - Suffix.size(), Suffix.size(),
                       Suffix) == 0) {
    return FileName.substr(0, FileName.size() - Suffix.size());
  }
  return FileName;
}

}  // namespace Daijin
