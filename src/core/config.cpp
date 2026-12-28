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
#include "core/config.hpp"

#include "system/strings.hpp"
#include "core/paths.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace Daijin {
namespace {

std::string Unquote(std::string Value) {
  Value = Trim(Value);
  if (Value.size() >= 2) {
    char First = Value.front();
    char Last = Value.back();
    if ((First == '"' && Last == '"') || (First == '\'' && Last == '\'')) {
      Value = Value.substr(1, Value.size() - 2);
    }
  }
  std::string Out;
  Out.reserve(Value.size());
  for (size_t I = 0; I < Value.size(); ++I) {
    if (Value[I] == '\\' && I + 1 < Value.size()) {
      Out.push_back(Value[++I]);
    } else {
      Out.push_back(Value[I]);
    }
  }
  return Out;
}

std::string QuoteConfigValue(const std::string &Value) {
  std::string Out = "\"";
  for (char Ch : Value) {
    if (Ch == '\\' || Ch == '"') {
      Out.push_back('\\');
    }
    Out.push_back(Ch);
  }
  Out.push_back('"');
  return Out;
}

std::string ConfigLine(const std::string &Key, const std::string &Value) {
  return Key + "=" + QuoteConfigValue(Value);
}

} // namespace

void LoadContainerConfig(const std::string &Path, ContainerConfig &Config) {
  std::ifstream In(Path);
  if (!In) {
    throw std::runtime_error("Failed to read config: " + Path);
  }
  std::string Line;
  while (std::getline(In, Line)) {
    Line = Trim(Line);
    if (Line.empty() || Line[0] == '#') {
      continue;
    }
    size_t Eq = Line.find('=');
    if (Eq == std::string::npos) {
      continue;
    }
    std::string Key = Trim(Line.substr(0, Eq));
    std::string Value = Unquote(Line.substr(Eq + 1));
    if (Key == "backend") {
      Config.Backend = Value;
    } else if (Key == "container_dir") {
      Config.ContainerDir = Value;
    } else if (Key == "extra_args") {
      Config.ExtraArgs = Value;
    }
  }
}

void UpdateContainerConfig(const std::string &Path,
                           const ContainerConfigUpdate &Update) {
  std::ifstream In(Path);
  if (!In) {
    throw std::runtime_error("Failed to update config: " + Path);
  }

  std::vector<std::string> Lines;
  std::string Line;
  while (std::getline(In, Line)) {
    Lines.push_back(Line);
  }

  bool UpdatedBackend = !Update.Backend.has_value();
  bool UpdatedContainerDir = !Update.ContainerDir.has_value();
  bool UpdatedExtraArgs = !Update.ExtraArgs.has_value();

  std::vector<std::string> Out;
  for (const auto &RawLine : Lines) {
    std::string Trimmed = Trim(RawLine);
    if (Trimmed.empty() || Trimmed[0] == '#') {
      Out.push_back(RawLine);
      continue;
    }
    size_t Eq = Trimmed.find('=');
    if (Eq == std::string::npos) {
      Out.push_back(RawLine);
      continue;
    }
    std::string Key = Trim(Trimmed.substr(0, Eq));
    if (Key == "backend" && Update.Backend.has_value()) {
      if (!UpdatedBackend) {
        Out.push_back(ConfigLine("backend", *Update.Backend));
      }
      UpdatedBackend = true;
    } else if (Key == "container_dir" && Update.ContainerDir.has_value()) {
      if (!UpdatedContainerDir) {
        Out.push_back(ConfigLine("container_dir", *Update.ContainerDir));
      }
      UpdatedContainerDir = true;
    } else if (Key == "extra_args" && Update.ExtraArgs.has_value()) {
      if (!UpdatedExtraArgs) {
        Out.push_back(ConfigLine("extra_args", *Update.ExtraArgs));
      }
      UpdatedExtraArgs = true;
    } else {
      Out.push_back(RawLine);
    }
  }

  if (!UpdatedBackend) {
    Out.push_back(ConfigLine("backend", *Update.Backend));
  }
  if (!UpdatedContainerDir) {
    Out.push_back(ConfigLine("container_dir", *Update.ContainerDir));
  }
  if (!UpdatedExtraArgs) {
    Out.push_back(ConfigLine("extra_args", *Update.ExtraArgs));
  }

  std::ofstream File(Path, std::ios::binary | std::ios::trunc);
  if (!File) {
    throw std::runtime_error("Failed to update config: " + Path);
  }
  for (const auto &OutLine : Out) {
    File << OutLine << "\n";
  }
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
  for (const auto &Entry : It) {
    std::error_code EntryEc;
    if (Entry.is_directory(EntryEc)) {
      continue;
    }
    Files.push_back(Entry.path().filename().string());
  }
  std::sort(Files.begin(), Files.end());
  return Files;
}

std::string ContainerDisplayName(const std::string &FileName) {
  const std::string Suffix = ".conf";
  if (FileName.size() > Suffix.size() &&
      FileName.compare(FileName.size() - Suffix.size(), Suffix.size(), Suffix) ==
          0) {
    return FileName.substr(0, FileName.size() - Suffix.size());
  }
  return FileName;
}

} // namespace Daijin
