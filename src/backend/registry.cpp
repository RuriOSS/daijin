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
#include "backend/registry.hpp"

#include "core/paths.hpp"
#include "dfmt.hpp"
#include "download.hpp"
#include "system/filesystem.hpp"
#include "system/process.hpp"
#include "system/strings.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace Daijin {
namespace {

using Json = nlohmann::json;

const Json *GetField(const Json &Value, const char *Key) {
  if (!Value.is_object()) {
    return nullptr;
  }
  auto It = Value.find(Key);
  return It == Value.end() ? nullptr : &*It;
}

bool GetStringField(const Json &Value, const char *Key, std::string &Out) {
  const Json *Field = GetField(Value, Key);
  if (Field == nullptr || !Field->is_string()) {
    return false;
  }
  Out = Field->get<std::string>();
  return true;
}

std::string UrlEncode(const std::string &Value) {
  static const char *KHex = "0123456789ABCDEF";
  std::string Out;
  for (unsigned char Ch : Value) {
    if (std::isalnum(Ch) || Ch == '-' || Ch == '_' || Ch == '.' || Ch == '~') {
      Out.push_back(static_cast<char>(Ch));
    } else {
      Out.push_back('%');
      Out.push_back(KHex[Ch >> 4]);
      Out.push_back(KHex[Ch & 0x0F]);
    }
  }
  return Out;
}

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

std::string JoinUrl(const std::string &Base, std::string Path) {
  if (Path.empty()) {
    return Base;
  }
  if (Path.front() == '/') {
    return Base + Path;
  }
  return Base + "/" + Path;
}

std::map<std::string, std::string> LoadRegistryConfig() {
  std::map<std::string, std::string> Values;
  const std::string PathsToRead[] = {
      Paths::Config,
      Paths::Home + "/.config/daijin/config.json",
  };
  for (const auto &ConfigPath : PathsToRead) {
    std::ifstream Input(ConfigPath);
    if (!Input) {
      continue;
    }
    Json Root = Json::parse(Input, nullptr, false);
    if (Root.is_discarded() || !Root.is_object()) {
      continue;
    }
    for (const char *Key : {"docker_mirror", "lxc_mirror"}) {
      auto It = Root.find(Key);
      if (It == Root.end() || !It->is_string()) {
        continue;
      }
      std::string Value = Trim(It->get<std::string>());
      if (!Value.empty()) {
        Values[Key] = Value;
      }
    }
  }
  return Values;
}

bool IsChinaTimeZoneName(const std::string &Zone) {
  static const char *KChinaZones[] = {
      "Asia/Shanghai", "Asia/Chongqing", "Asia/Harbin", "Asia/Urumqi",
      "Asia/Kashgar",  "Asia/Hong_Kong", "Asia/Macau",   "PRC",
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
  const char *TzEnv = std::getenv("TZ");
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
  struct tm Local {};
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
  const char *Env = std::getenv("DAIJIN_DOCKER_MIRROR");
  if (Env != nullptr && *Env != '\0') {
    return BaseUrl(Env);
  }
  auto Config = LoadRegistryConfig();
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
  const char *Env = std::getenv("DAIJIN_LXC_MIRROR");
  if (Env != nullptr && *Env != '\0') {
    return BaseUrl(Env);
  }
  auto Config = LoadRegistryConfig();
  auto Configured = Config.find("lxc_mirror");
  if (Configured != Config.end()) {
    return BaseUrl(Configured->second);
  }
  if (IsMainlandChinaRegion()) {
    return BaseUrl("mirrors.tuna.tsinghua.edu.cn/lxc-images");
  }
  return "https://images.linuxcontainers.org";
}

std::string DockerArchitecture() {
#if defined(__aarch64__)
  return "arm64";
#elif defined(__x86_64__)
  return "amd64";
#elif defined(__arm__)
  return "arm";
#elif defined(__i386__)
  return "386";
#elif defined(__riscv) && __riscv_xlen == 64
  return "riscv64";
#elif defined(__loongarch64)
  return "loong64";
#elif defined(__powerpc64__) && defined(__LITTLE_ENDIAN__)
  return "ppc64le";
#elif defined(__s390x__)
  return "s390x";
#else
  return "amd64";
#endif
}

std::string LxcArchitecture() {
#if defined(__aarch64__)
  return "arm64";
#elif defined(__x86_64__)
  return "amd64";
#elif defined(__arm__)
  return "armhf";
#elif defined(__i386__)
  return "i386";
#elif defined(__riscv) && __riscv_xlen == 64
  return "riscv64";
#elif defined(__loongarch64)
  return "loongarch64";
#elif defined(__powerpc64__) && defined(__LITTLE_ENDIAN__)
  return "ppc64le";
#elif defined(__s390x__)
  return "s390x";
#else
  return "amd64";
#endif
}

std::string AddLibraryPrefix(std::string Image) {
  if (Image.find('/') == std::string::npos) {
    return "library/" + Image;
  }
  return Image;
}

void FetchText(const std::string &Url,
               const std::vector<std::string> &Headers, std::string &Output) {
  std::vector<std::string> Args = {"curl", "-fsSL"};
  for (const auto &Header : Headers) {
    Args.push_back("-H");
    Args.push_back(Header);
  }
  Args.push_back(Url);
  RunResult Result = Capture(Args);
  if (Result.Status != 0) {
    throw std::runtime_error("curl failed for " + Url + " (exit code " +
                             std::to_string(Result.Status) + ")");
  }
  Output = Result.Output;
}

std::string HeaderValue(const std::string &Headers, const std::string &Name) {
  std::string Result;
  std::istringstream Input(Headers);
  std::string Line;
  std::string LowerName = ToLower(Name);
  while (std::getline(Input, Line)) {
    if (!Line.empty() && Line.back() == '\r') {
      Line.pop_back();
    }
    size_t Colon = Line.find(':');
    if (Colon == std::string::npos) {
      continue;
    }
    if (ToLower(Trim(Line.substr(0, Colon))) == LowerName) {
      Result = Trim(Line.substr(Colon + 1));
    }
  }
  return Result;
}

std::string AuthParam(const std::string &Header, const std::string &Name) {
  std::string LowerHeader = ToLower(Header);
  std::string LowerName = ToLower(Name);
  size_t From = 0;
  while (true) {
    size_t Pos = LowerHeader.find(LowerName, From);
    if (Pos == std::string::npos) {
      return {};
    }
    bool LeftOk = Pos == 0 ||
                  !std::isalnum(static_cast<unsigned char>(LowerHeader[Pos - 1]));
    size_t After = Pos + LowerName.size();
    while (After < Header.size() &&
           std::isspace(static_cast<unsigned char>(Header[After]))) {
      ++After;
    }
    if (LeftOk && After < Header.size() && Header[After] == '=') {
      ++After;
      while (After < Header.size() &&
             std::isspace(static_cast<unsigned char>(Header[After]))) {
        ++After;
      }
      if (After < Header.size() &&
          (Header[After] == '"' || Header[After] == '\'')) {
        char Quote = Header[After++];
        size_t End = Header.find(Quote, After);
        if (End == std::string::npos) {
          return {};
        }
        return Header.substr(After, End - After);
      }
      size_t End = After;
      while (End < Header.size() && Header[End] != ',' &&
             !std::isspace(static_cast<unsigned char>(Header[End]))) {
        ++End;
      }
      return Header.substr(After, End - After);
    }
    From = Pos + LowerName.size();
  }
}

std::string GetDockerToken(const std::string &Mirror,
                           const std::string &Image) {
  std::string V2Url = Mirror + "/v2/";
  RunResult Probe =
      Capture({"curl", "-sS", "-L", "-I", "--max-time", "5", V2Url});
  std::string AuthHeader;
  if (Probe.Status == 0) {
    AuthHeader =
        HeaderValue(Probe.Output, "www-authenticate");
  }

  std::string Realm = AuthParam(AuthHeader, "realm");
  std::string Service = AuthParam(AuthHeader, "service");
  std::string TokenUrl;
  if (Realm.empty()) {
    TokenUrl = Mirror + "/token?service=" + UrlEncode(Mirror);
    TokenUrl += "&scope=repository%3A" + UrlEncode(Image) + "%3Apull";
  } else {
    TokenUrl = Realm;
    TokenUrl += TokenUrl.find('?') == std::string::npos ? "?" : "&";
    if (!Service.empty()) {
      TokenUrl += "service=" + UrlEncode(Service) + "&";
    }
    TokenUrl += "scope=repository%3A" + UrlEncode(Image) + "%3Apull";
  }

  std::string Response;
  try {
    FetchText(TokenUrl, {}, Response);
  } catch (const std::runtime_error &) {
    return {};
  }
  Json Root;
  try {
    Root = Json::parse(Response);
  } catch (const Json::exception &) {
    return {};
  }
  std::string TokenValue;
  if (GetStringField(Root, "token", TokenValue)) {
    return TokenValue;
  }
  if (GetStringField(Root, "access_token", TokenValue)) {
    return TokenValue;
  }
  return {};
}

void FetchManifest(const std::string &Mirror, const std::string &Image,
                   const std::string &Reference, const std::string &Token,
                   const std::string &Accept, Json &Manifest) {
  std::vector<std::string> Headers = {"Accept: " + Accept};
  if (!Token.empty()) {
    Headers.push_back("Authorization: Bearer " + Token);
  }
  std::string Url =
      Mirror + "/v2/" + Image + "/manifests/" + Reference;
  std::string Text;
  FetchText(Url, Headers, Text);
  try {
    Manifest = Json::parse(Text);
  } catch (const Json::exception &) {
    throw std::runtime_error("invalid manifest JSON from " + Url);
  }
  if (!Manifest.is_object()) {
    throw std::runtime_error("invalid manifest JSON from " + Url);
  }
}

long long FetchContentLength(const std::string &Url) {
  RunResult Result = Capture({"curl", "-sSIL", Url});
  if (Result.Status != 0) {
    return -1;
  }
  long long Size = -1;
  std::istringstream Input(Result.Output);
  std::string Line;
  while (std::getline(Input, Line)) {
    if (!Line.empty() && Line.back() == '\r') {
      Line.pop_back();
    }
    size_t Colon = Line.find(':');
    if (Colon == std::string::npos) {
      continue;
    }
    if (ToLower(Trim(Line.substr(0, Colon))) != "content-length") {
      continue;
    }
    std::string Value = Trim(Line.substr(Colon + 1));
    char *End = nullptr;
    errno = 0;
    long long Parsed = std::strtoll(Value.c_str(), &End, 10);
    if (End != Value.c_str() && *End == '\0' && errno != ERANGE &&
        Parsed > 0) {
      Size = Parsed;
    }
  }
  return Size;
}

const Json *SelectManifestForArch(const Json &Index,
                                  const std::string &Arch) {
  const Json *Manifests = GetField(Index, "manifests");
  if (Manifests == nullptr || !Manifests->is_array()) {
    return nullptr;
  }
  auto It = std::find_if(
      Manifests->begin(), Manifests->end(),
      [&Arch](const Json &Entry) {
        const Json *Platform = GetField(Entry, "platform");
        if (Platform == nullptr || !Platform->is_object()) {
          return false;
        }
        std::string Os;
        std::string Architecture;
        return GetStringField(*Platform, "os", Os) && Os == "linux" &&
               GetStringField(*Platform, "architecture", Architecture) &&
               Architecture == Arch;
      });
  return It == Manifests->end() ? nullptr : &*It;
}

} // namespace

void PullDockerImage(const std::string &Image, const std::string &Tag,
                     const std::string &ContainerDir) {
  if (!CommandExists("curl")) {
    throw std::runtime_error("curl is required to pull Docker images");
  }
  const std::string NormalizedImage = AddLibraryPrefix(Image);
  const std::string Arch = DockerArchitecture();
  const std::string Mirror = DockerMirror();
  const std::string AcceptIndex =
      "application/vnd.docker.distribution.manifest.list.v2+json, "
      "application/vnd.oci.image.index.v1+json, "
      "application/vnd.docker.distribution.manifest.v2+json, "
      "application/vnd.oci.image.manifest.v1+json";
  const std::string AcceptManifest =
      "application/vnd.docker.distribution.manifest.v2+json, "
      "application/vnd.oci.image.manifest.v1+json";

  std::string Token = GetDockerToken(Mirror, NormalizedImage);
  Json Manifest;
  FetchManifest(Mirror, NormalizedImage, Tag, Token, AcceptIndex, Manifest);

  if (GetField(Manifest, "layers") == nullptr) {
    const Json *Selected = SelectManifestForArch(Manifest, Arch);
    if (Selected == nullptr) {
      throw std::runtime_error("no manifest found for architecture " + Arch);
    }
    std::string Digest;
    if (!GetStringField(*Selected, "digest", Digest) || Digest.empty()) {
      throw std::runtime_error("manifest entry has no digest");
    }
    FetchManifest(Mirror, NormalizedImage, Digest, Token,
                  AcceptManifest, Manifest);
  }

  const Json *Layers = GetField(Manifest, "layers");
  if (Layers == nullptr || !Layers->is_array()) {
    throw std::runtime_error("image manifest contains no layers");
  }

  MakeDirs(ContainerDir);
  size_t Index = 0;
  for (const Json &Layer : *Layers) {
    std::string Digest;
    if (!GetStringField(Layer, "digest", Digest) || Digest.empty()) {
      throw std::runtime_error("layer has no digest");
    }
    long long ExpectedSize = -1;
    if (const Json *Size = GetField(Layer, "size");
        Size != nullptr && Size->is_number() &&
        Size->get<double>() > 0) {
      ExpectedSize = static_cast<long long>(Size->get<double>());
    }
    std::string ShortDigest = Digest;
    if (ShortDigest.rfind("sha256:", 0) == 0) {
      ShortDigest = ShortDigest.substr(7, 16);
    } else if (ShortDigest.size() > 16) {
      ShortDigest = ShortDigest.substr(0, 16);
    }
    if (isatty(STDOUT_FILENO)) {
      dfmt::Info() << "Pulling " << ShortDigest << " as layer-" << Index;
    }
    std::string Url = Mirror + "/v2/" + NormalizedImage + "/blobs/" + Digest;
    DownloadAndExtract(Url, Token, ContainerDir, ExpectedSize, Digest, true);
    ++Index;
  }
}

void PullLxcImage(const std::string &Distro, const std::string &Version,
                  const std::string &ContainerDir) {
  if (!CommandExists("curl")) {
    throw std::runtime_error("curl is required to pull LXC images");
  }
  const std::string Mirror = LxcMirror();
  const std::string Arch = LxcArchitecture();
  const std::string OfficialMirror = "https://images.linuxcontainers.org";
  auto FetchIndex = [](const std::string &Base) {
    std::string Text;
    FetchText(Base + "/meta/1.0/index-system", {}, Text);
    return Text;
  };
  std::string ImageDir;
  std::set<std::string> AvailableVersions;
  std::set<std::string> AvailableArches;
  const std::string WantedDistro = ToLower(Distro);
  const std::string WantedVersion = ToLower(Version);
  auto ParseIndex = [&](const std::string &IndexText) {
    ImageDir.clear();
    AvailableVersions.clear();
    AvailableArches.clear();
    std::istringstream Input(IndexText);
    std::string Line;
    while (std::getline(Input, Line)) {
      if (!Line.empty() && Line.back() == '\r') {
        Line.pop_back();
      }
      std::vector<std::string> Fields;
      std::istringstream FieldStream(Line);
      std::string Field;
      while (std::getline(FieldStream, Field, ';')) {
        Fields.push_back(Field);
      }
      if (Fields.size() < 6) {
        continue;
      }
      if (ToLower(Fields[0]) != WantedDistro) {
        continue;
      }
      AvailableArches.insert(Fields[2]);
      if (Fields[2] == Arch) {
        AvailableVersions.insert(Fields[1]);
      }
      if (ImageDir.empty() && Fields[2] == Arch &&
          ToLower(Fields[1]) == WantedVersion && Fields[3] == "default") {
        ImageDir = Trim(Fields[5]);
      }
    }
  };
  bool Fetched = false;
  std::string FetchError;
  std::string EffectiveMirror = Mirror;
  try {
    ParseIndex(FetchIndex(Mirror));
    Fetched = true;
  } catch (const std::exception &Error) {
    FetchError = Error.what();
  }
  if ((!Fetched || ImageDir.empty()) && Mirror != OfficialMirror) {
    try {
      ParseIndex(FetchIndex(OfficialMirror));
      Fetched = true;
      EffectiveMirror = OfficialMirror;
    } catch (const std::exception &Error) {
      if (FetchError.empty()) {
        FetchError = Error.what();
      }
    }
  }
  if (!Fetched) {
    throw std::runtime_error(FetchError.empty() ? "failed to fetch LXC index"
                                                : FetchError);
  }
  if (ImageDir.empty()) {
    auto Join = [](const std::set<std::string> &Values) {
      std::string Out;
      for (const auto &Value : Values) {
        if (!Out.empty()) {
          Out += ", ";
        }
        Out += Value;
      }
      return Out;
    };
    std::string Message =
        "LXC image not found: " + Distro + " " + Version + " (" + Arch + ")";
    if (!AvailableVersions.empty()) {
      Message += "\nAvailable versions for " + Arch + ": " +
                 Join(AvailableVersions);
    } else if (!AvailableArches.empty()) {
      Message += "\nAvailable architectures: " + Join(AvailableArches);
    }
    Message += "\nHint: use `daijin install docker " + Distro + " " +
               Version + "` for Docker images";
    throw std::runtime_error(Message);
  }

  std::string Url = JoinUrl(EffectiveMirror, ImageDir);
  if (!Url.empty() && Url.back() != '/') {
    Url.push_back('/');
  }
  Url += "rootfs.tar.xz";

  if (isatty(STDOUT_FILENO)) {
    dfmt::Info() << "Pulling rootfs.tar.xz";
  }
  long long ExpectedSize = FetchContentLength(Url);
  DownloadAndExtract(Url, "", ContainerDir, ExpectedSize, "");
}

} // namespace Daijin
