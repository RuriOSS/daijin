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
#pragma once

#include <string>

namespace Daijin {

enum class RootfsSource {
  Docker,
  Lxc,
};

struct PullRequest {
  RootfsSource Source = RootfsSource::Docker;
  // Docker source.
  std::string Image;
  std::string Tag;
  // LXC source.
  std::string Distro;
  std::string Version;
  // Optional container name. A distro-version-time name is generated when
  // empty.
  std::string Name;
};

struct PulledRootfs {
  std::string Distro;
  std::string Version;
  std::string Name;
  std::string ContainerDir;
};

// Fetches a rootfs without any interactive prompts.
PulledRootfs PullRootfs(const PullRequest& Request);

}  // namespace Daijin
