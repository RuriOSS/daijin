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
#include "backend/guest.hpp"

#include <fstream>
#include <sstream>
#include <vector>

#include "system/filesystem.hpp"

namespace Daijin {

std::string GuestRootShell(const std::string& ContainerDir) {
  std::ifstream Passwd(ContainerDir + "/etc/passwd");
  std::string Line;
  while (std::getline(Passwd, Line)) {
    if (Line.empty() || Line[0] == '#') {
      continue;
    }
    std::vector<std::string> Fields;
    std::istringstream FieldStream(Line);
    std::string Field;
    while (std::getline(FieldStream, Field, ':')) {
      Fields.push_back(Field);
    }
    if (Fields.size() >= 7 && Fields[2] == "0") {
      const std::string& Shell = Fields[6];
      if (!Shell.empty() && Shell[0] == '/' &&
          PathExists(ContainerDir + Shell)) {
        return Shell;
      }
      break;
    }
  }
  return "/bin/sh";
}

}  // namespace Daijin
