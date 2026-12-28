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

#include <map>
#include <string>
#include <vector>

namespace Daijin {

struct JsonValue {
  enum class Type { Null, Bool, Number, String, Array, Object };

  Type Type = Type::Null;
  bool Boolean = false;
  double Number = 0.0;
  std::string String;
  std::vector<JsonValue> Array;
  std::map<std::string, JsonValue> Object;

  const JsonValue *Get(const std::string &Key) const {
    if (Type != Type::Object) {
      return nullptr;
    }
    auto It = Object.find(Key);
    return It == Object.end() ? nullptr : &It->second;
  }
};

bool ParseJson(const std::string &Text, JsonValue &Out);

} // namespace Daijin
