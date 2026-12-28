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
#include "system/filesystem.hpp"

#include "system/process.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace Daijin {

void MakeDirs(const std::string &Path) {
  if (Path.empty()) {
    return;
  }
  std::error_code Ec;
  std::filesystem::create_directories(Path, Ec);
}

void WriteTextFile(const std::string &Path, const std::string &Content) {
  std::filesystem::path FsPath(Path);
  if (FsPath.has_parent_path()) {
    MakeDirs(FsPath.parent_path().string());
  }
  std::ofstream Out(Path, std::ios::binary | std::ios::trunc);
  if (!Out) {
    throw std::runtime_error("Failed to write file: " + Path);
  }
  Out << Content;
  if (!Out) {
    throw std::runtime_error("Failed to write file: " + Path);
  }
}

void ChmodPath(const std::string &Path, mode_t Mode) {
  char Buffer[16];
  std::snprintf(Buffer, sizeof(Buffer), "%o", static_cast<unsigned int>(Mode));
  (void)Run({"chmod", Buffer, Path});
}

bool PathExists(const std::string &Path) {
  std::error_code Ec;
  return std::filesystem::exists(Path, Ec);
}

} // namespace Daijin
