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

// Downloads and extracts a Docker image into ContainerDir.
// Throws std::runtime_error on failure.
void PullDockerImage(const std::string &Image, const std::string &Tag,
                     const std::string &ContainerDir);

// Downloads and extracts an LXC rootfs image into ContainerDir.
// Throws std::runtime_error on failure.
void PullLxcImage(const std::string &Distro, const std::string &Version,
                  const std::string &ContainerDir);

// Resolves the effective mirror URL from env, config files, or defaults.
std::string ResolveDockerMirror();
std::string ResolveLxcMirror();

} // namespace Daijin
