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
#include "container/create.hpp"

#include "system/filesystem.hpp"
#include "config/config.hpp"
#include "container/fixup.hpp"
#include "config/paths.hpp"
#include "backend/proot.hpp"
#include "image/pull.hpp"

#include <filesystem>
#include <stdexcept>

namespace Daijin {
namespace {

bool ValidBackend(const std::string &Backend) {
  return Backend == "proot";
}

void SetupProotContainer(const PulledRootfs &Pulled) {
  InstallFixupInContainer(Pulled.ContainerDir);
  InstallFixupInHostTmp();

  ProotOptions Options;
  Options.ContainerDir = Pulled.ContainerDir;
  Options.Command = {"/tmp/fixup.sh"};
  int Status = LaunchProot(Options, false);
  if (Status != 0) {
    throw std::runtime_error("Container fixup failed with exit code " +
                             std::to_string(Status));
  }

  ContainerConfig Config;
  Config.Backend = "proot";
  Config.ContainerDir = Pulled.ContainerDir;
  WriteTextFile(Paths::Containers + "/" + Pulled.Name + ".json",
                SerializeContainerConfig(Config));
}

} // namespace

void CreateContainer(const CreateRequest &Request) {
  if (!ValidBackend(Request.Backend)) {
    throw std::runtime_error("Invalid backend: " + Request.Backend);
  }

  MakeDirs(Paths::Containers);

  PullRequest PullRequest = Request.Rootfs;
  PulledRootfs Pulled = PullRootfs(PullRequest);
  try {
    SetupProotContainer(Pulled);
  } catch (...) {
    std::error_code Ec;
    std::filesystem::remove_all(Pulled.ContainerDir, Ec);
    Ec.clear();
    std::filesystem::remove(Paths::Containers + "/" + Pulled.Name + ".json",
                            Ec);
    throw;
  }
}

} // namespace Daijin
