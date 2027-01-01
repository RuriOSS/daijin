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

#include <sys/system_properties.h>

#include <cstdlib>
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
  for (const char* z : KChinaZones) {
    if (Zone == z) {
      return true;
    }
  }
  return false;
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
  }

  char value[PROP_VALUE_MAX] = {0};
  int len = __system_property_get("persist.sys.timezone", value);
  if (len > 0) {
    return IsChinaTimeZoneName(NormalizeTimeZone(value));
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
