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

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace Daijin {

class Sha256 {
 public:
  Sha256();

  void Update(const void* Data, size_t Size);
  std::string FinalHex();

 private:
  void Transform(const uint8_t Block[64]);

  std::array<uint32_t, 8> State{};
  std::array<uint8_t, 64> Buffer{};
  size_t BufferSize = 0;
  uint64_t TotalBytes = 0;
};

}  // namespace Daijin
