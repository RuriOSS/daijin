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
#include "system/archive.hpp"

#include <archive.h>
#include <archive_entry.h>
#include <limits.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace Daijin {
namespace {

std::string ArchiveError(struct archive* Archive, const std::string& Prefix) {
  const char* Error = archive_error_string(Archive);
  if (Error == nullptr || *Error == '\0') {
    return Prefix;
  }
  return Prefix + ": " + Error;
}

struct ArchiveReadContext {
  const ArchiveReadCallback* Read = nullptr;
  std::array<char, 64 * 1024> Buffer{};
  std::string Error;
};

int ArchiveReadOpen(struct archive*, void*) { return ARCHIVE_OK; }

la_ssize_t ArchiveReadData(struct archive* Archive, void* Client,
                           const void** Buffer) {
  auto* Context = static_cast<ArchiveReadContext*>(Client);
  try {
    ssize_t Count =
        (*Context->Read)(Context->Buffer.data(), Context->Buffer.size());
    if (Count < 0) {
      archive_set_error(Archive, EIO, "archive read failed");
      return -1;
    }
    *Buffer = Context->Buffer.data();
    return static_cast<la_ssize_t>(Count);
  } catch (const std::exception& Error) {
    Context->Error = Error.what();
    archive_set_error(Archive, EIO, "%s", Context->Error.c_str());
    return -1;
  } catch (...) {
    Context->Error = "archive read failed";
    archive_set_error(Archive, EIO, "%s", Context->Error.c_str());
    return -1;
  }
}

int ArchiveReadClose(struct archive*, void*) { return ARCHIVE_OK; }

class WorkingDirectory {
 public:
  explicit WorkingDirectory(const std::string& Directory) {
    std::error_code Error;
    std::filesystem::create_directories(Directory, Error);
    if (Error) {
      throw std::runtime_error("failed to create " + Directory + ": " +
                               Error.message());
    }
    if (::getcwd(Previous_, sizeof(Previous_)) == nullptr) {
      throw std::runtime_error("failed to get current directory");
    }
    if (::chdir(Directory.c_str()) != 0) {
      throw std::runtime_error("failed to enter " + Directory + ": " +
                               std::strerror(errno));
    }
    Active_ = true;
  }

  ~WorkingDirectory() {
    if (Active_) {
      (void)::chdir(Previous_);
    }
  }

  WorkingDirectory(const WorkingDirectory&) = delete;
  WorkingDirectory& operator=(const WorkingDirectory&) = delete;

 private:
  char Previous_[PATH_MAX] = {};
  bool Active_ = false;
};

std::string StripLeadingSlashes(std::string Path) {
  while (!Path.empty() && Path.front() == '/') {
    Path.erase(Path.begin());
  }
  return Path;
}

bool IsSafeRelativePath(const std::string& Path) {
  if (Path.empty()) {
    return false;
  }
  size_t Start = 0;
  while (Start <= Path.size()) {
    size_t End = Path.find('/', Start);
    if (End == std::string::npos) {
      End = Path.size();
    }
    if (Path.compare(Start, End - Start, "..") == 0) {
      return false;
    }
    if (End == Path.size()) {
      break;
    }
    Start = End + 1;
  }
  return true;
}

std::string NormalizeRelativePath(const std::string& Path) {
  std::vector<std::string> Parts;
  size_t Start = 0;
  while (Start <= Path.size()) {
    size_t End = Path.find('/', Start);
    if (End == std::string::npos) {
      End = Path.size();
    }
    if (End > Start) {
      std::string Part = Path.substr(Start, End - Start);
      if (Part != "." && !Part.empty()) {
        Parts.push_back(Part);
      }
    }
    if (End == Path.size()) {
      break;
    }
    Start = End + 1;
  }
  std::string Out;
  for (const auto& Part : Parts) {
    if (!Out.empty()) {
      Out.push_back('/');
    }
    Out += Part;
  }
  return Out;
}

struct Whiteout {
  bool Opaque = false;
  std::string Parent;
  std::string Name;
};

bool IsWithinOrEqual(const std::filesystem::path& Root,
                     const std::filesystem::path& Path) {
  auto RootIt = Root.begin();
  auto PathIt = Path.begin();
  for (; RootIt != Root.end(); ++RootIt, ++PathIt) {
    if (PathIt == Path.end() || *RootIt != *PathIt) {
      return false;
    }
  }
  return true;
}

bool HasExtractedDescendant(const std::set<std::string>& Extracted,
                            const std::string& Path) {
  const std::string Prefix = Path + "/";
  auto It = Extracted.lower_bound(Prefix);
  return It != Extracted.end() && It->compare(0, Prefix.size(), Prefix) == 0;
}

// Removes lower-layer entries inside DirFs except the entries (and their
// parent directories) that were extracted from the current layer. This is
// required for opaque and directory whiteouts: recreating a directory in the
// current layer must not keep stale files from lower layers inside it.
void PruneLowerEntries(const std::filesystem::path& DirFs,
                       const std::string& DirRel,
                       const std::set<std::string>& Extracted) {
  std::error_code Ec;
  std::filesystem::directory_iterator It(DirFs, Ec);
  const std::filesystem::directory_iterator End;
  while (!Ec && It != End) {
    const std::filesystem::directory_entry Entry = *It;
    const std::string Name = Entry.path().filename().string();
    const std::string ChildRel = DirRel.empty() ? Name : DirRel + "/" + Name;
    const bool Exact = Extracted.find(ChildRel) != Extracted.end();
    const bool Descendant = HasExtractedDescendant(Extracted, ChildRel);
    if (!Exact && !Descendant) {
      std::error_code RemoveEc;
      std::filesystem::remove_all(Entry.path(), RemoveEc);
    } else {
      std::error_code StatusEc;
      const std::filesystem::file_status Status =
          Entry.symlink_status(StatusEc);
      if (!StatusEc && std::filesystem::is_directory(Status)) {
        PruneLowerEntries(Entry.path(), ChildRel, Extracted);
      }
    }
    It.increment(Ec);
  }
}

void ApplyWhiteouts(const std::vector<Whiteout>& Whiteouts,
                    const std::set<std::string>& Extracted) {
  std::error_code Ec;
  const std::filesystem::path Root =
      std::filesystem::weakly_canonical(std::filesystem::current_path(Ec), Ec);
  if (Ec) {
    return;
  }
  for (const auto& Wh : Whiteouts) {
    Ec.clear();
    std::filesystem::path ParentFs = Wh.Parent.empty()
                                         ? std::filesystem::path(".")
                                         : std::filesystem::path(Wh.Parent);
    std::filesystem::path ResolvedParent =
        std::filesystem::weakly_canonical(ParentFs, Ec);
    if (Ec || !IsWithinOrEqual(Root, ResolvedParent)) {
      continue;
    }
    if (Wh.Opaque) {
      PruneLowerEntries(ParentFs, Wh.Parent, Extracted);
    } else {
      const std::string Target =
          Wh.Parent.empty() ? Wh.Name : Wh.Parent + "/" + Wh.Name;
      const bool Exact = Extracted.find(Target) != Extracted.end();
      const bool Descendant = HasExtractedDescendant(Extracted, Target);
      if (!Exact && !Descendant) {
        std::error_code RemoveEc;
        std::filesystem::remove_all(ParentFs / Wh.Name, RemoveEc);
      } else {
        const std::filesystem::path TargetFs = ParentFs / Wh.Name;
        std::error_code StatusEc;
        const std::filesystem::file_status Status =
            std::filesystem::symlink_status(TargetFs, StatusEc);
        if (!StatusEc && std::filesystem::is_directory(Status)) {
          std::error_code TargetEc;
          const std::filesystem::path ResolvedTarget =
              std::filesystem::weakly_canonical(TargetFs, TargetEc);
          if (!TargetEc && IsWithinOrEqual(Root, ResolvedTarget)) {
            PruneLowerEntries(TargetFs, Target, Extracted);
          }
        }
      }
    }
  }
}

void CopyHardlink(const std::string& Target, const std::string& Name,
                  mode_t Mode) {
  std::error_code Error;
  std::filesystem::path Parent = std::filesystem::path(Name).parent_path();
  if (!Parent.empty()) {
    std::filesystem::create_directories(Parent, Error);
    if (Error) {
      throw std::runtime_error("failed to create directory for " + Name + ": " +
                               Error.message());
    }
  }
  if (::link(Target.c_str(), Name.c_str()) != 0) {
    Error.clear();
    std::filesystem::copy_file(
        Target, Name, std::filesystem::copy_options::overwrite_existing, Error);
    if (Error) {
      throw std::runtime_error("failed to copy hardlink " + Name + ": " +
                               Error.message());
    }
    if (::chmod(Name.c_str(), Mode & 07777) != 0) {
      // Permissions are best-effort on filesystems without chmod support.
    }
  }
}

void ExtractReader(struct archive* Reader, const std::string& Destination,
                   bool HandleWhiteouts) {
  WorkingDirectory Cwd(Destination);
  struct archive* Writer = archive_write_disk_new();
  if (Writer == nullptr) {
    throw std::runtime_error("failed to create archive writer");
  }

  const int Flags = ARCHIVE_EXTRACT_TIME | ARCHIVE_EXTRACT_PERM |
                    ARCHIVE_EXTRACT_SECURE_NODOTDOT |
                    ARCHIVE_EXTRACT_SECURE_NOABSOLUTEPATHS |
                    ARCHIVE_EXTRACT_SECURE_SYMLINKS | ARCHIVE_EXTRACT_UNLINK;
  archive_write_disk_set_options(Writer, Flags);

  std::vector<std::pair<std::string, std::string>> PendingHardlinks;
  std::vector<mode_t> PendingModes;
  std::vector<Whiteout> Whiteouts;
  std::set<std::string> Extracted;

  try {
    while (true) {
      struct archive_entry* Entry = nullptr;
      int Result = archive_read_next_header(Reader, &Entry);
      if (Result == ARCHIVE_EOF) {
        break;
      }
      if (Result < ARCHIVE_WARN) {
        throw std::runtime_error(
            ArchiveError(Reader, "failed to read archive"));
      }

      const char* Path = archive_entry_pathname(Entry);
      if (Path == nullptr) {
        archive_read_data_skip(Reader);
        continue;
      }
      std::string Name = StripLeadingSlashes(Path);
      if (Name.empty() || Name == ".") {
        archive_read_data_skip(Reader);
        continue;
      }
      if (!IsSafeRelativePath(Name)) {
        archive_read_data_skip(Reader);
        continue;
      }
      if (HandleWhiteouts) {
        const std::string Normalized = NormalizeRelativePath(Name);
        const size_t Slash = Normalized.rfind('/');
        const std::string Leaf = Slash == std::string::npos
                                     ? Normalized
                                     : Normalized.substr(Slash + 1);
        if (Leaf.rfind(".wh.", 0) == 0) {
          const std::string Parent =
              Slash == std::string::npos ? "" : Normalized.substr(0, Slash);
          if (Leaf == ".wh..wh..opq") {
            Whiteouts.push_back({true, Parent, ""});
          } else if (Leaf.size() > 4) {
            const std::string Target = Leaf.substr(4);
            if (Target != "." && Target != "..") {
              Whiteouts.push_back({false, Parent, Target});
            }
          }
          archive_read_data_skip(Reader);
          continue;
        }
        if (!Normalized.empty()) {
          Extracted.insert(Normalized);
        }
      }
      archive_entry_set_pathname(Entry, Name.c_str());

      if (const char* Hardlink = archive_entry_hardlink(Entry);
          Hardlink != nullptr) {
        std::string HardlinkName = StripLeadingSlashes(Hardlink);
        if (HardlinkName.empty() || HardlinkName == "." ||
            !IsSafeRelativePath(HardlinkName)) {
          archive_read_data_skip(Reader);
          continue;
        }
        std::error_code ExistsError;
        if (std::filesystem::exists(HardlinkName, ExistsError)) {
          CopyHardlink(HardlinkName, Name,
                       static_cast<mode_t>(archive_entry_mode(Entry)));
        } else {
          PendingHardlinks.emplace_back(Name, HardlinkName);
          PendingModes.push_back(
              static_cast<mode_t>(archive_entry_mode(Entry)));
        }
        archive_read_data_skip(Reader);
        continue;
      }

      Result = archive_write_header(Writer, Entry);
      if (Result < ARCHIVE_WARN) {
        throw std::runtime_error(
            ArchiveError(Writer, "failed to write archive entry"));
      }

      const void* Block = nullptr;
      size_t Size = 0;
      la_int64_t Offset = 0;
      while ((Result = archive_read_data_block(Reader, &Block, &Size,
                                               &Offset)) == ARCHIVE_OK) {
        if (archive_write_data_block(Writer, Block, Size, Offset) <
            ARCHIVE_WARN) {
          throw std::runtime_error(
              ArchiveError(Writer, "failed to write archive data"));
        }
      }
      if (Result < ARCHIVE_WARN) {
        throw std::runtime_error(
            ArchiveError(Reader, "failed to read archive data"));
      }
      if (archive_write_finish_entry(Writer) < ARCHIVE_WARN) {
        throw std::runtime_error(
            ArchiveError(Writer, "failed to finish archive entry"));
      }
    }
    for (size_t Index = 0; Index < PendingHardlinks.size(); ++Index) {
      const auto& Link = PendingHardlinks[Index];
      std::error_code ExistsError;
      if (!std::filesystem::exists(Link.second, ExistsError)) {
        throw std::runtime_error("hardlink target not found: " + Link.second);
      }
      CopyHardlink(Link.second, Link.first, PendingModes[Index]);
    }
    if (HandleWhiteouts && !Whiteouts.empty()) {
      ApplyWhiteouts(Whiteouts, Extracted);
    }
    archive_write_close(Writer);
    archive_write_free(Writer);
  } catch (...) {
    archive_write_free(Writer);
    throw;
  }
}

struct archive* CreateReader() {
  struct archive* Reader = archive_read_new();
  if (Reader == nullptr) {
    throw std::runtime_error("failed to create archive reader");
  }
  archive_read_support_filter_all(Reader);
  archive_read_support_format_tar(Reader);
  return Reader;
}

}  // namespace

void ExtractArchive(const ArchiveReadCallback& Read,
                    const std::string& Destination, bool HandleWhiteouts) {
  if (!Read) {
    throw std::runtime_error("archive read callback is empty");
  }
  struct archive* Reader = CreateReader();
  ArchiveReadContext Context;
  Context.Read = &Read;
  int Result = archive_read_open(Reader, &Context, ArchiveReadOpen,
                                 ArchiveReadData, ArchiveReadClose);
  if (Result != ARCHIVE_OK) {
    std::string Error = ArchiveError(Reader, "failed to open archive");
    archive_read_free(Reader);
    throw std::runtime_error(Error);
  }
  try {
    ExtractReader(Reader, Destination, HandleWhiteouts);
    archive_read_close(Reader);
    archive_read_free(Reader);
  } catch (...) {
    archive_read_free(Reader);
    throw;
  }
}

void ExtractArchiveFromMemory(const void* Data, size_t Size,
                              const std::string& Destination,
                              bool HandleWhiteouts) {
  const auto* Bytes = static_cast<const unsigned char*>(Data);
  size_t Offset = 0;
  ExtractArchive(
      [Bytes, Size, &Offset](char* Buffer, size_t Capacity) -> ssize_t {
        if (Offset >= Size) {
          return 0;
        }
        size_t Count = std::min(Capacity, Size - Offset);
        std::memcpy(Buffer, Bytes + Offset, Count);
        Offset += Count;
        return static_cast<ssize_t>(Count);
      },
      Destination, HandleWhiteouts);
}

}  // namespace Daijin
