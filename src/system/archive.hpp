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

#include <sys/types.h>

#include <cstddef>
#include <functional>
#include <string>

namespace Daijin {

using ArchiveReadCallback = std::function<ssize_t(char*, size_t)>;

// Extracts a tar archive (optionally compressed) into Destination.
// The callback returns bytes read, 0 on EOF, or -1 on error.
// When handleWhiteouts is true, OCI/Docker whiteout entries (.wh.*) are
// applied instead of being extracted as regular files.
void ExtractArchive(const ArchiveReadCallback& Read,
                    const std::string& Destination,
                    bool HandleWhiteouts = false);

// Extracts a tar archive (optionally compressed) held in memory.
void ExtractArchiveFromMemory(const void* Data, size_t Size,
                              const std::string& Destination,
                              bool HandleWhiteouts = false);

}  // namespace Daijin
