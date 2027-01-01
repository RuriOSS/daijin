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

#include <string>

#ifndef DAIJIN_PREFIX
#define DAIJIN_PREFIX "/data/data/com.termux/files/usr"
#endif

#ifndef DAIJIN_HOME
#define DAIJIN_HOME "/data/data/com.termux/files/home"
#endif

#ifndef DAIJIN_VERSION
#define DAIJIN_VERSION "1.6"
#endif

namespace Daijin::Paths {

inline const std::string Prefix = DAIJIN_PREFIX;
inline const std::string Home = DAIJIN_HOME;
inline const std::string Share = Prefix + "/share/daijin";
inline const std::string Var = Home + "/.local/share/daijin";
inline const std::string Containers = Var + "/containers";
inline const std::string Rootfs = Var;
inline const std::string Tmp = Prefix + "/tmp";
inline const std::string Etc = Prefix + "/etc/daijin";
inline const std::string Config = Etc + "/config.json";
inline const std::string UserConfig = Home + "/.config/daijin/config.json";

}  // namespace Daijin::Paths
