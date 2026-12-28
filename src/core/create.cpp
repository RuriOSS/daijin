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
#include "core/create.hpp"

#include "system/filesystem.hpp"
#include "core/fixup.hpp"
#include "core/paths.hpp"
#include "backend/proot.hpp"
#include "core/pull.hpp"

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
  (void)LaunchProot(Options, false);

  WriteTextFile(Paths::Containers + "/" + Pulled.Name + ".conf",
                "backend=\"proot\"\ncontainer_dir=\"" + Pulled.ContainerDir +
                    "\"\n");
}

} // namespace

void CreateContainer(const CreateRequest &Request) {
  if (!ValidBackend(Request.Backend)) {
    throw std::runtime_error("Invalid backend: " + Request.Backend);
  }

  MakeDirs(Paths::Containers);

  PullRequest PullRequest = Request.Rootfs;
  PulledRootfs Pulled = PullRootfs(PullRequest);

  SetupProotContainer(Pulled);
}

} // namespace Daijin
