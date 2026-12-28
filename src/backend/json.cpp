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
#include "json.hpp"

#include <cctype>
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <sstream>

namespace Daijin {
namespace {

class JsonParser {
public:
  explicit JsonParser(const std::string &Text) : Text(Text) {}

  bool Parse(JsonValue &Out) {
    SkipSpace();
    if (!ParseValue(Out)) {
      return false;
    }
    SkipSpace();
    return Pos == Text.size();
  }

private:
  const std::string &Text;
  size_t Pos = 0;

  void SkipSpace() {
    while (Pos < Text.size() &&
           std::isspace(static_cast<unsigned char>(Text[Pos]))) {
      ++Pos;
    }
  }

  bool Consume(char Expected) {
    if (Pos >= Text.size() || Text[Pos] != Expected) {
      return false;
    }
    ++Pos;
    return true;
  }

  bool ParseValue(JsonValue &Out) {
    SkipSpace();
    if (Pos >= Text.size()) {
      return false;
    }
    char Ch = Text[Pos];
    if (Ch == '{') {
      return ParseObject(Out);
    }
    if (Ch == '[') {
      return ParseArray(Out);
    }
    if (Ch == '"') {
      Out.Type = JsonValue::Type::String;
      return ParseString(Out.String);
    }
    if (Ch == 't' && Text.compare(Pos, 4, "true") == 0) {
      Pos += 4;
      Out.Type = JsonValue::Type::Bool;
      Out.Boolean = true;
      return true;
    }
    if (Ch == 'f' && Text.compare(Pos, 5, "false") == 0) {
      Pos += 5;
      Out.Type = JsonValue::Type::Bool;
      Out.Boolean = false;
      return true;
    }
    if (Ch == 'n' && Text.compare(Pos, 4, "null") == 0) {
      Pos += 4;
      Out.Type = JsonValue::Type::Null;
      return true;
    }
    if (Ch == '-' || (Ch >= '0' && Ch <= '9')) {
      return ParseNumber(Out);
    }
    return false;
  }

  bool ParseString(std::string &Out) {
    if (!Consume('"')) {
      return false;
    }
    Out.clear();
    while (Pos < Text.size()) {
      char Ch = Text[Pos++];
      if (Ch == '"') {
        return true;
      }
      if (Ch != '\\') {
        Out.push_back(Ch);
        continue;
      }
      if (Pos >= Text.size()) {
        return false;
      }
      char Esc = Text[Pos++];
      switch (Esc) {
      case '"':
        Out.push_back('"');
        break;
      case '\\':
        Out.push_back('\\');
        break;
      case '/':
        Out.push_back('/');
        break;
      case 'b':
        Out.push_back('\b');
        break;
      case 'f':
        Out.push_back('\f');
        break;
      case 'n':
        Out.push_back('\n');
        break;
      case 'r':
        Out.push_back('\r');
        break;
      case 't':
        Out.push_back('\t');
        break;
      case 'u': {
        if (Pos + 4 > Text.size()) {
          return false;
        }
        uint32_t Code = 0;
        for (int I = 0; I < 4; ++I) {
          char Hex = Text[Pos++];
          Code <<= 4;
          if (Hex >= '0' && Hex <= '9') {
            Code |= static_cast<uint32_t>(Hex - '0');
          } else if (Hex >= 'a' && Hex <= 'f') {
            Code |= static_cast<uint32_t>(Hex - 'a' + 10);
          } else if (Hex >= 'A' && Hex <= 'F') {
            Code |= static_cast<uint32_t>(Hex - 'A' + 10);
          } else {
            return false;
          }
        }
        if (Code >= 0xD800 && Code <= 0xDBFF && Pos + 6 <= Text.size() &&
            Text[Pos] == '\\' && Text[Pos + 1] == 'u') {
          Pos += 2;
          uint32_t Low = 0;
          for (int I = 0; I < 4; ++I) {
            char Hex = Text[Pos++];
            Low <<= 4;
            if (Hex >= '0' && Hex <= '9') {
              Low |= static_cast<uint32_t>(Hex - '0');
            } else if (Hex >= 'a' && Hex <= 'f') {
              Low |= static_cast<uint32_t>(Hex - 'a' + 10);
            } else if (Hex >= 'A' && Hex <= 'F') {
              Low |= static_cast<uint32_t>(Hex - 'A' + 10);
            } else {
              return false;
            }
          }
          if (Low >= 0xDC00 && Low <= 0xDFFF) {
            Code = 0x10000 + ((Code - 0xD800) << 10) + (Low - 0xDC00);
          }
        }
        AppendUtf8(Out, Code);
        break;
      }
      default:
        return false;
      }
    }
    return false;
  }

  static void AppendUtf8(std::string &Out, uint32_t Code) {
    if (Code <= 0x7F) {
      Out.push_back(static_cast<char>(Code));
    } else if (Code <= 0x7FF) {
      Out.push_back(static_cast<char>(0xC0 | (Code >> 6)));
      Out.push_back(static_cast<char>(0x80 | (Code & 0x3F)));
    } else if (Code <= 0xFFFF) {
      Out.push_back(static_cast<char>(0xE0 | (Code >> 12)));
      Out.push_back(static_cast<char>(0x80 | ((Code >> 6) & 0x3F)));
      Out.push_back(static_cast<char>(0x80 | (Code & 0x3F)));
    } else {
      Out.push_back(static_cast<char>(0xF0 | (Code >> 18)));
      Out.push_back(static_cast<char>(0x80 | ((Code >> 12) & 0x3F)));
      Out.push_back(static_cast<char>(0x80 | ((Code >> 6) & 0x3F)));
      Out.push_back(static_cast<char>(0x80 | (Code & 0x3F)));
    }
  }

  bool ParseNumber(JsonValue &Out) {
    size_t Start = Pos;
    if (Pos < Text.size() && Text[Pos] == '-') {
      ++Pos;
    }
    while (Pos < Text.size() &&
           std::isdigit(static_cast<unsigned char>(Text[Pos]))) {
      ++Pos;
    }
    if (Pos < Text.size() && Text[Pos] == '.') {
      ++Pos;
      while (Pos < Text.size() &&
             std::isdigit(static_cast<unsigned char>(Text[Pos]))) {
        ++Pos;
      }
    }
    if (Pos < Text.size() && (Text[Pos] == 'e' || Text[Pos] == 'E')) {
      ++Pos;
      if (Pos < Text.size() &&
          (Text[Pos] == '+' || Text[Pos] == '-')) {
        ++Pos;
      }
      while (Pos < Text.size() &&
             std::isdigit(static_cast<unsigned char>(Text[Pos]))) {
        ++Pos;
      }
    }
    std::string Value = Text.substr(Start, Pos - Start);
    char *End = nullptr;
    errno = 0;
    Out.Number = std::strtod(Value.c_str(), &End);
    if (End == Value.c_str() || *End != '\0' || errno == ERANGE) {
      return false;
    }
    Out.Type = JsonValue::Type::Number;
    return true;
  }

  bool ParseArray(JsonValue &Out) {
    if (!Consume('[')) {
      return false;
    }
    Out.Type = JsonValue::Type::Array;
    Out.Array.clear();
    SkipSpace();
    if (Consume(']')) {
      return true;
    }
    while (true) {
      JsonValue Item;
      if (!ParseValue(Item)) {
        return false;
      }
      Out.Array.push_back(std::move(Item));
      SkipSpace();
      if (Consume(']')) {
        return true;
      }
      if (!Consume(',')) {
        return false;
      }
    }
  }

  bool ParseObject(JsonValue &Out) {
    if (!Consume('{')) {
      return false;
    }
    Out.Type = JsonValue::Type::Object;
    Out.Object.clear();
    SkipSpace();
    if (Consume('}')) {
      return true;
    }
    while (true) {
      SkipSpace();
      std::string Key;
      if (!ParseString(Key)) {
        return false;
      }
      SkipSpace();
      if (!Consume(':')) {
        return false;
      }
      JsonValue Value;
      if (!ParseValue(Value)) {
        return false;
      }
      Out.Object[Key] = std::move(Value);
      SkipSpace();
      if (Consume('}')) {
        return true;
      }
      if (!Consume(',')) {
        return false;
      }
    }
  }
};

} // namespace

bool ParseJson(const std::string &Text, JsonValue &Out) {
  JsonParser Parser(Text);
  return Parser.Parse(Out);
}

} // namespace Daijin
