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
#include "image/pull.hpp"

#include <algorithm>
#include <ctime>
#include <filesystem>
#include <stdexcept>

#include "config/paths.hpp"
#include "image/registry.hpp"
#include "system/filesystem.hpp"

namespace Daijin {
namespace {

std::string ReplaceSlashes(std::string Value) {
  std::replace(Value.begin(), Value.end(), '/', '_');
  return Value;
}

bool ValidContainerName(const std::string& Name) {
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

}  // namespace

PulledRootfs PullRootfs(const PullRequest& Request) {
  PulledRootfs Pulled;
  Pulled.Name = Request.Name;

  switch (Request.Source) {
    case RootfsSource::Docker:
      if (Request.Image.empty() || Request.Tag.empty()) {
        throw std::runtime_error("docker source requires <image> and <tag>");
      }
      Pulled.Distro = ReplaceSlashes(Request.Image);
      Pulled.Version = Request.Tag;
      break;
    case RootfsSource::Lxc:
      if (Request.Distro.empty() || Request.Version.empty()) {
        throw std::runtime_error("lxc source requires <distro> and <version>");
      }
      Pulled.Distro = Request.Distro;
      Pulled.Version = Request.Version;
      break;
  }

  if (!Pulled.Name.empty() && !ValidContainerName(Pulled.Name)) {
    throw std::runtime_error("Invalid container name: " + Pulled.Name);
  }
  if (Pulled.Name.empty()) {
    const std::string Base = Pulled.Distro + "-" + Pulled.Version + "-";
    std::time_t Stamp = std::time(nullptr);
    do {
      Pulled.Name = Base + std::to_string(Stamp++);
    } while (PathExists(Paths::Rootfs + "/" + Pulled.Name) ||
             PathExists(Paths::Containers + "/" + Pulled.Name + ".json"));
  }
  Pulled.ContainerDir = Paths::Rootfs + "/" + Pulled.Name;
  if (PathExists(Pulled.ContainerDir) ||
      PathExists(Paths::Containers + "/" + Pulled.Name + ".json")) {
    throw std::runtime_error("The name has already been taken: " + Pulled.Name);
  }
  MakeDirs(Paths::Rootfs);

  try {
    if (Request.Source == RootfsSource::Docker) {
      PullDockerImage(Request.Image, Request.Tag, Pulled.ContainerDir);
    } else {
      PullLxcImage(Request.Distro, Request.Version, Pulled.ContainerDir);
    }
  } catch (...) {
    std::error_code Ec;
    std::filesystem::remove_all(Pulled.ContainerDir, Ec);
    throw;
  }

  return Pulled;
}

}  // namespace Daijin
