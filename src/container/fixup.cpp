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
#include "container/fixup.hpp"

#include "config/paths.hpp"
#include "system/filesystem.hpp"
#include "system/incbin.hpp"

#ifndef DAIJIN_FIXUP_SCRIPT
#error "DAIJIN_FIXUP_SCRIPT must be defined"
#endif

INCBIN(FixupScript, DAIJIN_FIXUP_SCRIPT);

namespace Daijin {

const char* FixupScript() {
  static const std::string Script(
      reinterpret_cast<const char*>(FixupScriptData), FixupScriptSize());
  return Script.c_str();
}

void InstallFixupInContainer(const std::string& ContainerDir) {
  std::string Directory = ContainerDir + "/tmp";
  MakeDirs(Directory);
  std::string Path = Directory + "/fixup.sh";
  WriteTextFile(Path, FixupScript());
  ChmodPath(Path, 0777);
}

void InstallFixupInHostTmp() {
  MakeDirs(Paths::Tmp);
  std::string Path = Paths::Tmp + "/fixup.sh";
  WriteTextFile(Path, FixupScript());
  ChmodPath(Path, 0777);
}

}  // namespace Daijin
