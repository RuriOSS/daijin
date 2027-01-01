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
#include "cli/arguments.hpp"

#include <stdexcept>

namespace Daijin {

bool ParsedArguments::Has(std::string_view Name) const {
  return Values.find(std::string(Name)) != Values.end();
}

std::string ParsedArguments::Get(std::string_view Name,
                                 const std::string& Default) const {
  auto It = Values.find(std::string(Name));
  return It == Values.end() ? Default : It->second;
}

ParsedArguments ParseOptions(const std::vector<std::string>& Args,
                             const std::vector<OptionSpec>& Specs,
                             bool StopAtFirstPositional) {
  ParsedArguments Parsed;
  for (size_t I = 0; I < Args.size();) {
    const std::string& Token = Args[I];
    if (Token == "--") {
      Parsed.Positionals.insert(
          Parsed.Positionals.end(),
          Args.begin() + static_cast<std::ptrdiff_t>(I) + 1, Args.end());
      break;
    }
    if (Token == "-h" || Token == "--help") {
      throw HelpRequested{};
    }
    if (Token.size() > 1 && Token.front() == '-' && Token != "-") {
      std::string Name = Token;
      std::string Value;
      bool HasInlineValue = false;
      size_t Equals = Token.find('=');
      if (Equals != std::string::npos) {
        Name = Token.substr(0, Equals);
        Value = Token.substr(Equals + 1);
        HasInlineValue = true;
      }
      const OptionSpec* Matched = nullptr;
      for (const auto& Spec : Specs) {
        if (Name == Spec.Name || (!Spec.Alias.empty() && Name == Spec.Alias)) {
          Matched = &Spec;
          break;
        }
      }
      if (Matched == nullptr) {
        throw std::runtime_error("Unknown option: " + Name);
      }
      if (!HasInlineValue) {
        if (I + 1 >= Args.size()) {
          throw std::runtime_error("Missing value for option: " + Name);
        }
        Value = Args[++I];
      }
      Parsed.Values[std::string(Matched->Name)] = Value;
      ++I;
      continue;
    }
    if (StopAtFirstPositional) {
      Parsed.Positionals.insert(Parsed.Positionals.end(),
                                Args.begin() + static_cast<std::ptrdiff_t>(I),
                                Args.end());
      break;
    }
    Parsed.Positionals.push_back(Token);
    ++I;
  }
  return Parsed;
}

}  // namespace Daijin
