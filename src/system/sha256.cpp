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
#include "system/sha256.hpp"

#include <algorithm>
#include <cstring>

namespace Daijin {
namespace {

constexpr uint32_t K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1,
    0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3,
    0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786,
    0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
    0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13,
    0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b,
    0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a,
    0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
    0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};

constexpr uint32_t RotateRight(uint32_t Value, unsigned int Bits) {
  return (Value >> Bits) | (Value << (32 - Bits));
}

uint32_t LoadBigEndian(const uint8_t *Data) {
  return (static_cast<uint32_t>(Data[0]) << 24) |
         (static_cast<uint32_t>(Data[1]) << 16) |
         (static_cast<uint32_t>(Data[2]) << 8) |
         static_cast<uint32_t>(Data[3]);
}

void StoreBigEndian(uint8_t *Out, uint32_t Value) {
  Out[0] = static_cast<uint8_t>(Value >> 24);
  Out[1] = static_cast<uint8_t>(Value >> 16);
  Out[2] = static_cast<uint8_t>(Value >> 8);
  Out[3] = static_cast<uint8_t>(Value);
}

} // namespace

Sha256::Sha256() {
  State = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
           0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
}

void Sha256::Transform(const uint8_t Block[64]) {
  uint32_t W[64];
  for (size_t I = 0; I < 16; ++I) {
    W[I] = LoadBigEndian(Block + I * 4);
  }
  for (size_t I = 16; I < 64; ++I) {
    const uint32_t S0 =
        RotateRight(W[I - 15], 7) ^ RotateRight(W[I - 15], 18) ^
        (W[I - 15] >> 3);
    const uint32_t S1 =
        RotateRight(W[I - 2], 17) ^ RotateRight(W[I - 2], 19) ^
        (W[I - 2] >> 10);
    W[I] = W[I - 16] + S0 + W[I - 7] + S1;
  }

  uint32_t A = State[0];
  uint32_t B = State[1];
  uint32_t C = State[2];
  uint32_t D = State[3];
  uint32_t E = State[4];
  uint32_t F = State[5];
  uint32_t G = State[6];
  uint32_t H = State[7];

  for (size_t I = 0; I < 64; ++I) {
    const uint32_t S1 = RotateRight(E, 6) ^ RotateRight(E, 11) ^
                        RotateRight(E, 25);
    const uint32_t Ch = (E & F) ^ (~E & G);
    const uint32_t Temp1 = H + S1 + Ch + K[I] + W[I];
    const uint32_t S0 = RotateRight(A, 2) ^ RotateRight(A, 13) ^
                        RotateRight(A, 22);
    const uint32_t Maj = (A & B) ^ (A & C) ^ (B & C);
    const uint32_t Temp2 = S0 + Maj;

    H = G;
    G = F;
    F = E;
    E = D + Temp1;
    D = C;
    C = B;
    B = A;
    A = Temp1 + Temp2;
  }

  State[0] += A;
  State[1] += B;
  State[2] += C;
  State[3] += D;
  State[4] += E;
  State[5] += F;
  State[6] += G;
  State[7] += H;
}

void Sha256::Update(const void *Data, size_t Size) {
  const auto *Bytes = static_cast<const uint8_t *>(Data);
  TotalBytes += Size;

  if (BufferSize > 0) {
    const size_t Fill = std::min(Size, Buffer.size() - BufferSize);
    std::memcpy(Buffer.data() + BufferSize, Bytes, Fill);
    BufferSize += Fill;
    Bytes += Fill;
    Size -= Fill;
    if (BufferSize == Buffer.size()) {
      Transform(Buffer.data());
      BufferSize = 0;
    }
  }

  while (Size >= Buffer.size()) {
    Transform(Bytes);
    Bytes += Buffer.size();
    Size -= Buffer.size();
  }

  if (Size > 0) {
    std::memcpy(Buffer.data(), Bytes, Size);
    BufferSize = Size;
  }
}

std::string Sha256::FinalHex() {
  const uint64_t BitLength = TotalBytes * 8;
  Buffer[BufferSize++] = 0x80;
  if (BufferSize > 56) {
    std::memset(Buffer.data() + BufferSize, 0, Buffer.size() - BufferSize);
    Transform(Buffer.data());
    BufferSize = 0;
  }
  std::memset(Buffer.data() + BufferSize, 0, 56 - BufferSize);
  StoreBigEndian(Buffer.data() + 56, static_cast<uint32_t>(BitLength >> 32));
  StoreBigEndian(Buffer.data() + 60, static_cast<uint32_t>(BitLength));
  Transform(Buffer.data());

  static constexpr char Hex[] = "0123456789abcdef";
  std::string Out;
  Out.reserve(64);
  for (uint32_t Word : State) {
    for (int Shift = 28; Shift >= 0; Shift -= 4) {
      Out.push_back(Hex[(Word >> Shift) & 0x0f]);
    }
  }
  return Out;
}

} // namespace Daijin
