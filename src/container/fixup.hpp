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

// The Android/network fixup payload is embedded at build time from
// share/fixup.sh. It must execute inside the container, so it stays a
// shell script even though all of daijin's orchestration is C++.
const char* FixupScript();

// Writes the fixup payload to <container>/tmp/fixup.sh.
void InstallFixupInContainer(const std::string& ContainerDir);

// Writes the fixup payload to the host tmp dir, which proot mounts at /tmp.
void InstallFixupInHostTmp();

}  // namespace Daijin
