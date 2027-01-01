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
#include "system/strings.hpp"

#include <algorithm>
#include <cctype>

namespace Daijin {

std::string Trim(std::string S) {
  auto NotSpace = [](char Ch) {
    return !std::isspace(static_cast<unsigned char>(Ch));
  };
  auto Begin = std::find_if(S.begin(), S.end(), NotSpace);
  auto End = std::find_if(S.rbegin(), S.rend(), NotSpace).base();
  if (Begin >= End) {
    return {};
  }
  return std::string(Begin, End);
}

std::vector<std::string> SplitShellWords(const std::string& S) {
  std::vector<std::string> Words;
  std::string Current;
  bool TokenStarted = false;
  bool InSingle = false;
  bool InDouble = false;
  for (size_t I = 0; I < S.size(); ++I) {
    char Ch = S[I];
    if (InSingle) {
      if (Ch == '\'') {
        InSingle = false;
      } else {
        Current.push_back(Ch);
      }
      continue;
    }
    if (InDouble) {
      if (Ch == '"') {
        InDouble = false;
      } else if (Ch == '\\' && I + 1 < S.size()) {
        Current.push_back(S[++I]);
      } else {
        Current.push_back(Ch);
      }
      continue;
    }
    if (Ch == '\'') {
      InSingle = true;
      TokenStarted = true;
    } else if (Ch == '"') {
      InDouble = true;
      TokenStarted = true;
    } else if (Ch == '\\' && I + 1 < S.size()) {
      Current.push_back(S[++I]);
      TokenStarted = true;
    } else if (std::isspace(static_cast<unsigned char>(Ch))) {
      if (TokenStarted) {
        Words.push_back(Current);
        Current.clear();
        TokenStarted = false;
      }
    } else {
      Current.push_back(Ch);
      TokenStarted = true;
    }
  }
  if (TokenStarted) {
    Words.push_back(Current);
  }
  return Words;
}

std::string ToLower(std::string Value) {
  std::transform(Value.begin(), Value.end(), Value.begin(),
                 [](unsigned char Ch) { return std::tolower(Ch); });
  return Value;
}

}  // namespace Daijin
