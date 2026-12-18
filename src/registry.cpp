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
#include "registry.hpp"

#include "cli.hpp"
#include "dfmt.hpp"
#include "paths.hpp"
#include "ui.hpp"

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
#include <sstream>
#include <stdexcept>
#include <string>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace Daijin {
namespace {

// Minimal JSON parser for registry API responses.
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

bool ParseJson(const std::string &Text, JsonValue &Out) {
  JsonParser Parser(Text);
  return Parser.Parse(Out);
}

std::string ToLower(std::string Value) {
  std::transform(Value.begin(), Value.end(), Value.begin(),
                 [](unsigned char Ch) { return std::tolower(Ch); });
  return Value;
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

std::string UnquoteConfigValue(std::string Value) {
  Value = Trim(Value);
  if (Value.size() >= 2) {
    char First = Value.front();
    char Last = Value.back();
    if ((First == '"' && Last == '"') || (First == '\'' && Last == '\'')) {
      Value = Value.substr(1, Value.size() - 2);
    }
  }
  return Value;
}

std::map<std::string, std::string> LoadRegistryConfig() {
  std::map<std::string, std::string> Values;
  const std::string PathsToRead[] = {
      Paths::Config,
      Paths::Home + "/.config/daijin/config.conf",
  };
  for (const auto &ConfigPath : PathsToRead) {
    std::ifstream Input(ConfigPath);
    if (!Input) {
      continue;
    }
    std::string Line;
    while (std::getline(Input, Line)) {
      Line = Trim(Line);
      if (Line.empty() || Line[0] == '#') {
        continue;
      }
      size_t Equals = Line.find('=');
      if (Equals == std::string::npos) {
        continue;
      }
      std::string Key = Trim(Line.substr(0, Equals));
      std::string Value = UnquoteConfigValue(Line.substr(Equals + 1));
      if ((Key == "docker_mirror" || Key == "lxc_mirror") && !Value.empty()) {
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
  JsonValue Root;
  if (!ParseJson(Response, Root)) {
    return {};
  }
  if (const JsonValue *Token = Root.Get("token");
      Token != nullptr && Token->Type == JsonValue::Type::String) {
    return Token->String;
  }
  if (const JsonValue *Token = Root.Get("access_token");
      Token != nullptr && Token->Type == JsonValue::Type::String) {
    return Token->String;
  }
  return {};
}

void FetchManifest(const std::string &Mirror, const std::string &Image,
                   const std::string &Reference, const std::string &Token,
                   const std::string &Accept, JsonValue &Manifest) {
  std::vector<std::string> Headers = {"Accept: " + Accept};
  if (!Token.empty()) {
    Headers.push_back("Authorization: Bearer " + Token);
  }
  std::string Url =
      Mirror + "/v2/" + Image + "/manifests/" + Reference;
  std::string Text;
  FetchText(Url, Headers, Text);
  if (!ParseJson(Text, Manifest)) {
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

enum class Compression { Tar, Gzip, Xz, Zstd };

Compression DetectCompression(const unsigned char *Data, size_t Length) {
  if (Length >= 2 && Data[0] == 0x1F && Data[1] == 0x8B) {
    return Compression::Gzip;
  }
  if (Length >= 6 && Data[0] == 0xFD && Data[1] == 0x37 && Data[2] == 0x7A &&
      Data[3] == 0x58 && Data[4] == 0x5A && Data[5] == 0x00) {
    return Compression::Xz;
  }
  if (Length >= 4 && Data[0] == 0x28 && Data[1] == 0xB5 && Data[2] == 0x2F &&
      Data[3] == 0xFD) {
    return Compression::Zstd;
  }
  return Compression::Tar;
}

bool MakePipe(int Fds[2]) {
  if (::pipe(Fds) != 0) {
    return false;
  }
  ::fcntl(Fds[0], F_SETFD, FD_CLOEXEC);
  ::fcntl(Fds[1], F_SETFD, FD_CLOEXEC);
  return true;
}

bool WriteAll(int Fd, const char *Data, size_t Size) {
  while (Size > 0) {
    ssize_t Written = ::write(Fd, Data, Size);
    if (Written < 0) {
      if (errno == EINTR) {
        continue;
      }
      return false;
    }
    if (Written == 0) {
      return false;
    }
    Data += Written;
    Size -= static_cast<size_t>(Written);
  }
  return true;
}

int WaitExitCode(pid_t Pid) {
  int Status = 0;
  while (::waitpid(Pid, &Status, 0) < 0 && errno == EINTR) {
  }
  if (WIFEXITED(Status)) {
    return WEXITSTATUS(Status);
  }
  if (WIFSIGNALED(Status)) {
    return 128 + WTERMSIG(Status);
  }
  return 1;
}

void SpawnProcess(const std::vector<std::string> &Args, int StdinFd,
                  int StdoutFd, pid_t *Pid) {
  std::vector<char *> Raw;
  Raw.reserve(Args.size() + 1);
  for (const auto &Arg : Args) {
    Raw.push_back(const_cast<char *>(Arg.c_str()));
  }
  Raw.push_back(nullptr);
  pid_t Child = ::fork();
  if (Child < 0) {
    throw std::runtime_error("failed to fork");
  }
  if (Child == 0) {
    if (StdinFd >= 0) {
      ::dup2(StdinFd, STDIN_FILENO);
    }
    if (StdoutFd >= 0) {
      ::dup2(StdoutFd, STDOUT_FILENO);
    }
    ::execvp(Raw[0], Raw.data());
    _exit(127);
  }
  *Pid = Child;
}

void SpawnCurl(const std::string &Url, const std::string &Token, pid_t *Pid,
               int *ReadFd) {
  int OutputPipe[2];
  if (!MakePipe(OutputPipe)) {
    throw std::runtime_error("failed to create download pipe");
  }
  std::vector<std::string> Args = {"curl", "-fsSL"};
  if (!Token.empty()) {
    Args.push_back("-H");
    Args.push_back("Authorization: Bearer " + Token);
  }
  Args.push_back(Url);
  try {
    SpawnProcess(Args, -1, OutputPipe[1], Pid);
  } catch (...) {
    ::close(OutputPipe[0]);
    ::close(OutputPipe[1]);
    throw;
  }
  ::close(OutputPipe[1]);
  *ReadFd = OutputPipe[0];
}

void SpawnTar(const std::string &Dir, Compression Compression, pid_t *Pid,
              int *WriteFd) {
  int InputPipe[2];
  if (!MakePipe(InputPipe)) {
    throw std::runtime_error("failed to create extraction pipe");
  }
  std::vector<std::string> Args;
  bool UseProot = CommandExists("proot");
  if (UseProot) {
    Args = {"proot", "-0", "--link2symlink", "tar"};
  } else {
    Args = {"tar"};
  }
  switch (Compression) {
  case Compression::Gzip:
    Args.push_back("-xpzf");
    break;
  case Compression::Xz:
    Args.push_back("-xpJf");
    break;
  case Compression::Zstd:
    Args.push_back("--zstd");
    Args.push_back("-xpf");
    break;
  case Compression::Tar:
    Args.push_back("-xpf");
    break;
  }
  Args.push_back("-");
  Args.push_back("-C");
  Args.push_back(Dir);
  try {
    SpawnProcess(Args, InputPipe[0], -1, Pid);
  } catch (...) {
    ::close(InputPipe[0]);
    ::close(InputPipe[1]);
    throw;
  }
  ::close(InputPipe[0]);
  *WriteFd = InputPipe[1];
}

void SpawnSha256(pid_t *Pid, int *WriteFd, int *ReadFd) {
  int InputPipe[2] = {-1, -1};
  int OutputPipe[2] = {-1, -1};
  if (!MakePipe(InputPipe) || !MakePipe(OutputPipe)) {
    if (InputPipe[0] >= 0) {
      ::close(InputPipe[0]);
      ::close(InputPipe[1]);
    }
    if (OutputPipe[0] >= 0) {
      ::close(OutputPipe[0]);
      ::close(OutputPipe[1]);
    }
    throw std::runtime_error("failed to create checksum pipe");
  }
  std::vector<std::string> Args = {"sha256sum"};
  try {
    SpawnProcess(Args, InputPipe[0], OutputPipe[1], Pid);
  } catch (...) {
    ::close(InputPipe[0]);
    ::close(InputPipe[1]);
    ::close(OutputPipe[0]);
    ::close(OutputPipe[1]);
    throw;
  }
  ::close(InputPipe[0]);
  ::close(OutputPipe[1]);
  *WriteFd = InputPipe[1];
  *ReadFd = OutputPipe[0];
}

void DownloadAndExtract(const std::string &Url, const std::string &Token,
                        const std::string &Dir, long long ExpectedSize,
                        const std::string &ExpectedDigest) {
  MakeDirs(Dir);

  pid_t CurlPid = -1;
  int CurlReadFd = -1;
  SpawnCurl(Url, Token, &CurlPid, &CurlReadFd);

  bool WantHash = ExpectedDigest.rfind("sha256:", 0) == 0 &&
                  CommandExists("sha256sum");
  pid_t HashPid = -1;
  int HashWriteFd = -1;
  int HashReadFd = -1;
  if (WantHash) {
    try {
      SpawnSha256(&HashPid, &HashWriteFd, &HashReadFd);
    } catch (...) {
      ::close(CurlReadFd);
      (void)WaitExitCode(CurlPid);
      throw;
    }
  }

  auto PreviousPipeHandler = std::signal(SIGPIPE, SIG_IGN);
  Ui::ResetProgress();

  pid_t TarPid = -1;
  int TarWriteFd = -1;
  bool TarStarted = false;
  bool Failed = false;
  bool GotData = false;
  long long Written = 0;
  char Buffer[65536];
  std::string FailureMessage;

  while (true) {
    ssize_t Count = ::read(CurlReadFd, Buffer, sizeof(Buffer));
    if (Count < 0) {
      if (errno == EINTR) {
        continue;
      }
      Failed = true;
      break;
    }
    if (Count == 0) {
      break;
    }
    GotData = true;
    if (!TarStarted) {
      Compression Compression = DetectCompression(
          reinterpret_cast<const unsigned char *>(Buffer),
          static_cast<size_t>(Count));
      try {
        SpawnTar(Dir, Compression, &TarPid, &TarWriteFd);
      } catch (const std::exception &E) {
        FailureMessage = E.what();
        Failed = true;
        break;
      }
      TarStarted = true;
    }
    if (!WriteAll(TarWriteFd, Buffer, static_cast<size_t>(Count))) {
      Failed = true;
      break;
    }
    if (WantHash &&
        !WriteAll(HashWriteFd, Buffer, static_cast<size_t>(Count))) {
      Failed = true;
      break;
    }
    Written += Count;
    if (ExpectedSize > 0) {
      Ui::ShowProgress(static_cast<double>(Written) /
                       static_cast<double>(ExpectedSize));
    }
  }

  ::close(CurlReadFd);
  if (TarStarted) {
    ::close(TarWriteFd);
  }
  if (WantHash) {
    ::close(HashWriteFd);
  }
  std::signal(SIGPIPE, PreviousPipeHandler);

  int CurlStatus = WaitExitCode(CurlPid);
  int TarStatus = TarStarted ? WaitExitCode(TarPid) : 1;
  std::string HashOutput;
  if (WantHash) {
    char HashBuffer[256];
    ssize_t Count = 0;
    while ((Count = ::read(HashReadFd, HashBuffer, sizeof(HashBuffer))) > 0) {
      HashOutput.append(HashBuffer, static_cast<size_t>(Count));
    }
    ::close(HashReadFd);
    (void)WaitExitCode(HashPid);
  }

  if (!GotData || Failed || CurlStatus != 0 || TarStatus != 0) {
    Ui::AbortProgress();
    if (!FailureMessage.empty()) {
      throw std::runtime_error(FailureMessage);
    }
    throw std::runtime_error("failed to pull or extract " + Url);
  }
  if (WantHash) {
    std::string Actual = Trim(HashOutput);
    size_t Space = Actual.find_first_of(" \t");
    if (Space != std::string::npos) {
      Actual = Actual.substr(0, Space);
    }
    if (ToLower(Actual) != ToLower(ExpectedDigest.substr(7))) {
      Ui::AbortProgress();
      throw std::runtime_error("sha256 mismatch for layer " + ExpectedDigest);
    }
  }
  Ui::FinishProgress();
}

const JsonValue *SelectManifestForArch(const JsonValue &Index,
                                       const std::string &Arch) {
  const JsonValue *Manifests = Index.Get("manifests");
  if (Manifests == nullptr || Manifests->Type != JsonValue::Type::Array) {
    return nullptr;
  }
  auto It = std::find_if(
      Manifests->Array.begin(), Manifests->Array.end(),
      [&Arch](const JsonValue &Entry) {
        const JsonValue *Platform = Entry.Get("platform");
        if (Platform == nullptr) {
          return false;
        }
        const JsonValue *Os = Platform->Get("os");
        const JsonValue *Architecture = Platform->Get("architecture");
        return Os != nullptr && Os->Type == JsonValue::Type::String &&
               Os->String == "linux" && Architecture != nullptr &&
               Architecture->Type == JsonValue::Type::String &&
               Architecture->String == Arch;
      });
  return It == Manifests->Array.end() ? nullptr : &*It;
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
  JsonValue Manifest;
  FetchManifest(Mirror, NormalizedImage, Tag, Token, AcceptIndex, Manifest);

  if (Manifest.Get("layers") == nullptr) {
    const JsonValue *Selected = SelectManifestForArch(Manifest, Arch);
    if (Selected == nullptr) {
      throw std::runtime_error("no manifest found for architecture " + Arch);
    }
    const JsonValue *Digest = Selected->Get("digest");
    if (Digest == nullptr || Digest->Type != JsonValue::Type::String ||
        Digest->String.empty()) {
      throw std::runtime_error("manifest entry has no digest");
    }
    FetchManifest(Mirror, NormalizedImage, Digest->String, Token,
                  AcceptManifest, Manifest);
  }

  const JsonValue *Layers = Manifest.Get("layers");
  if (Layers == nullptr || Layers->Type != JsonValue::Type::Array) {
    throw std::runtime_error("image manifest contains no layers");
  }

  MakeDirs(ContainerDir);
  for (size_t I = 0; I < Layers->Array.size(); ++I) {
    const JsonValue &Layer = Layers->Array[I];
    const JsonValue *Digest = Layer.Get("digest");
    if (Digest == nullptr || Digest->Type != JsonValue::Type::String ||
        Digest->String.empty()) {
      throw std::runtime_error("layer has no digest");
    }
    long long ExpectedSize = -1;
    if (const JsonValue *Size = Layer.Get("size");
        Size != nullptr && Size->Type == JsonValue::Type::Number &&
        Size->Number > 0) {
      ExpectedSize = static_cast<long long>(Size->Number);
    }
    std::string ShortDigest = Digest->String;
    if (ShortDigest.rfind("sha256:", 0) == 0) {
      ShortDigest = ShortDigest.substr(7, 16);
    } else if (ShortDigest.size() > 16) {
      ShortDigest = ShortDigest.substr(0, 16);
    }
    if (isatty(STDOUT_FILENO)) {
      dfmt::Info() << "Pulling " << ShortDigest << " as layer-" << I;
    }
    std::string Url = Mirror + "/v2/" + NormalizedImage + "/blobs/" +
                      Digest->String;
    DownloadAndExtract(Url, Token, ContainerDir, ExpectedSize,
                       Digest->String);
  }
}

void PullLxcImage(const std::string &Distro, const std::string &Version,
                  const std::string &ContainerDir) {
  if (!CommandExists("curl")) {
    throw std::runtime_error("curl is required to pull LXC images");
  }
  const std::string Mirror = LxcMirror();
  const std::string Arch = LxcArchitecture();
  std::string IndexText;
  FetchText(Mirror + "/meta/1.0/index-system", {}, IndexText);

  std::string ImageDir;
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
    if (Fields[0] == Distro && Fields[1] == Version && Fields[2] == Arch &&
        Fields[3] == "default") {
      ImageDir = Trim(Fields[5]);
      break;
    }
  }
  if (ImageDir.empty()) {
    throw std::runtime_error("LXC image not found: " + Distro + " " + Version +
                             " (" + Arch + ")");
  }

  std::string Url = JoinUrl(Mirror, ImageDir);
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
