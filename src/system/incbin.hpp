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

#include <cstddef>

// Embeds the contents of a file into the binary with the assembler's
// ".incbin" directive. FILE must expand to a single string literal. The macro
// must be used at namespace scope and defines:
//   <Name>Data  - pointer to the first byte of the file
//   <Name>End   - pointer one past the last byte of the file
//   <Name>Size  - function returning the file size in bytes
#define DAIJIN_INCBIN_STRINGIFY_IMPL(Value) #Value
#define DAIJIN_INCBIN_STRINGIFY(Value) DAIJIN_INCBIN_STRINGIFY_IMPL(Value)

#define INCBIN(Name, File)                                                     \
  __asm__(".pushsection .rodata\n"                                             \
          ".globl " #Name "Data\n"                                             \
          #Name "Data:\n"                                                      \
          ".incbin " DAIJIN_INCBIN_STRINGIFY(File) "\n"                        \
          ".globl " #Name "End\n"                                              \
          #Name "End:\n"                                                       \
          ".popsection\n");                                                    \
  extern "C" {                                                                 \
  extern const unsigned char Name##Data[];                                     \
  extern const unsigned char Name##End[];                                      \
  }                                                                            \
  inline std::size_t Name##Size() {                                            \
    return static_cast<std::size_t>(Name##End - Name##Data);                   \
  }
