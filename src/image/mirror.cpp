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
#include "image/mirror.hpp"

#include <unistd.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <string>

#include "config/config.hpp"
#include "system/strings.hpp"

namespace Daijin {
namespace {

std::string BaseUrl(std::string Mirror) {
  Mirror = Trim(Mirror);
  size_t End = Mirror.find_last_not_of('/');
  if (End == std::string::npos) {
    return {};
  }
  Mirror.erase(End + 1);
  if (Mirror.find("://") != std::string::npos) {
    return Mirror;
  }
  return "https://" + Mirror;
}

bool IsChinaTimeZoneName(const std::string& Zone) {
  static const char* KChinaZones[] = {
      "Asia/Shanghai", "Asia/Chongqing", "Asia/Harbin", "Asia/Urumqi",
      "Asia/Kashgar",  "Asia/Hong_Kong", "Asia/Macau",  "PRC",
      "CST-8",
  };
  return std::find(std::begin(KChinaZones), std::end(KChinaZones), Zone) !=
         std::end(KChinaZones);
}

std::string NormalizeTimeZone(std::string Zone) {
  Zone = Trim(Zone);
  if (!Zone.empty() && Zone.front() == ':') {
    Zone.erase(Zone.begin());
  }
  return Zone;
}

bool IsMainlandChinaRegion() {
  const char* TzEnv = std::getenv("TZ");
  if (TzEnv != nullptr && *TzEnv != '\0') {
    if (IsChinaTimeZoneName(NormalizeTimeZone(TzEnv))) {
      return true;
    }
  } else {
    std::ifstream ZoneFile("/etc/timezone");
    std::string Zone;
    if (ZoneFile && std::getline(ZoneFile, Zone)) {
      if (IsChinaTimeZoneName(NormalizeTimeZone(Zone))) {
        return true;
      }
    }
    char Target[4096];
    ssize_t Length = ::readlink("/etc/localtime", Target, sizeof(Target) - 1);
    if (Length > 0) {
      Target[Length] = '\0';
      std::string ZonePath(Target);
      if (IsChinaTimeZoneName(NormalizeTimeZone(ZonePath)) ||
          ZonePath.find("/Asia/Shanghai") != std::string::npos ||
          ZonePath.find("/Asia/Chongqing") != std::string::npos ||
          ZonePath.find("/Asia/Harbin") != std::string::npos ||
          ZonePath.find("/Asia/Urumqi") != std::string::npos ||
          ZonePath.find("/Asia/Kashgar") != std::string::npos ||
          ZonePath.find("/PRC") != std::string::npos) {
        return true;
      }
    }
  }

  std::time_t Now = std::time(nullptr);
  struct tm Local{};
  if (::localtime_r(&Now, &Local) != nullptr) {
    char Offset[16];
    if (std::strftime(Offset, sizeof(Offset), "%z", &Local) > 0 &&
        std::strcmp(Offset, "+0800") == 0) {
      return true;
    }
  }
  return false;
}

std::string DockerMirror() {
  const char* Env = std::getenv("DAIJIN_DOCKER_MIRROR");
  if (Env != nullptr && *Env != '\0') {
    return BaseUrl(Env);
  }
  auto Config = LoadMirrorConfig();
  auto Configured = Config.find("docker_mirror");
  if (Configured != Config.end()) {
    return BaseUrl(Configured->second);
  }
  if (IsMainlandChinaRegion()) {
    return BaseUrl("docker.mirrors.tuna.tsinghua.edu.cn");
  }
  return "https://registry-1.docker.io";
}

std::string LxcMirror() {
  const char* Env = std::getenv("DAIJIN_LXC_MIRROR");
  if (Env != nullptr && *Env != '\0') {
    return BaseUrl(Env);
  }
  auto Config = LoadMirrorConfig();
  auto Configured = Config.find("lxc_mirror");
  if (Configured != Config.end()) {
    return BaseUrl(Configured->second);
  }
  if (IsMainlandChinaRegion()) {
    return BaseUrl("mirrors.tuna.tsinghua.edu.cn/lxc-images");
  }
  return "https://images.linuxcontainers.org";
}

}  // namespace

std::string ResolveDockerMirror() { return DockerMirror(); }
std::string ResolveLxcMirror() { return LxcMirror(); }

}  // namespace Daijin
