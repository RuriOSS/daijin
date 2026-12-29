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
#include "backend/procfs.hpp"

#include <filesystem>
#include <stdexcept>
#include <string>

#include "config/paths.hpp"
#include "system/archive.hpp"
#include "system/filesystem.hpp"
#include "system/incbin.hpp"

#ifndef DAIJIN_PROC_ARCHIVE
#error "DAIJIN_PROC_ARCHIVE must be defined"
#endif

INCBIN(ProcArchive, DAIJIN_PROC_ARCHIVE);

namespace Daijin {

std::string EnsureProcFiles() {
  const std::string ProcDir = Paths::Var + "/proc";
  std::error_code Ec;
  if (std::filesystem::is_directory(ProcDir, Ec) &&
      !std::filesystem::is_empty(ProcDir, Ec)) {
    return ProcDir;
  }

  const std::string TempDir = ProcDir + ".tmp";
  std::filesystem::remove_all(TempDir, Ec);
  MakeDirs(TempDir);

  try {
    ExtractArchiveFromMemory(ProcArchiveData, ProcArchiveSize(), TempDir);
  } catch (const std::exception& Error) {
    std::filesystem::remove_all(TempDir, Ec);
    throw std::runtime_error(std::string("Failed to extract embedded proc "
                                         "archive: ") +
                             Error.what());
  }

  std::filesystem::remove_all(ProcDir, Ec);
  Ec.clear();
  std::filesystem::rename(TempDir, ProcDir, Ec);
  if (Ec) {
    std::error_code CleanupEc;
    std::filesystem::remove_all(TempDir, CleanupEc);
    throw std::runtime_error("Failed to install proc files: " + Ec.message());
  }
  return ProcDir;
}

}  // namespace Daijin
