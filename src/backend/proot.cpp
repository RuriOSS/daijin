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
#include "backend/proot.hpp"

#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <iostream>

#include "backend/guest.hpp"
#include "backend/procfs.hpp"
#include "config/paths.hpp"
#include "system/filesystem.hpp"
#include "system/process.hpp"
#include "system/strings.hpp"
#include "system/ui.hpp"

namespace Daijin {
namespace {

const char* const KProcFiles[] = {
    "buddyinfo",    "cgroups",     "consoles",    "crypto",      "devices",
    "diskstats",    "execdomains", "fb",          "filesystems", "interrupts",
    "iomem",        "ioports",     "kallsyms",    "key-users",   "keys",
    "kpageflags",   "loadavg",     "locks",       "misc",        "modules",
    "pagetypeinfo", "partitions",  "sched_debug", "softirqs",    "stat",
    "timer_list",   "uptime",      "version",     "vmallocinfo", "vmstat",
    "zoneinfo",
};

}  // namespace

std::vector<std::string> BuildProotCommand(const ProotOptions& Options) {
  std::vector<std::string> Command = {
      "proot",
      "--link2symlink",
      "--kill-on-exit",
      "--sysvipc",
      "-L",
      "--ashmem-memfd",
      "-0",
      "-r",
      Options.ContainerDir,
      "-b",
      "/dev",
      "-b",
      "/sys",
      "-b",
      "/proc",
      "-w",
      "/root",
  };
  const std::string ProcDir = EnsureProcFiles();
  for (const char* File : KProcFiles) {
    Command.push_back("--mount=" + ProcDir + "/" + File + ":/proc/" + File);
  }
  MakeDirs(Paths::Tmp);
  Command.push_back("--mount=" + Paths::Tmp + ":/tmp");
  Command.push_back("--mount=" + Options.ContainerDir + ":/");

  for (const auto& Arg : SplitShellWords(Options.ExtraArgs)) {
    Command.push_back(Arg);
  }

  if (Options.Command.empty()) {
    Command.push_back(GuestRootShell(Options.ContainerDir));
  } else {
    Command.insert(Command.end(), Options.Command.begin(),
                   Options.Command.end());
  }
  return Command;
}

int LaunchProot(const ProotOptions& Options, bool ReplaceProcess) {
  std::vector<std::string> Command = BuildProotCommand(Options);
  // Resolve the proot binary with the host environment before replacing the
  // process environment with the container environment.
  if (Command[0].find('/') == std::string::npos) {
    std::string Resolved = ResolveExecutable(Command[0]);
    if (!Resolved.empty()) {
      Command[0] = Resolved;
    }
  }
  std::vector<EnvironmentVariable> Environment = ContainerEnvironment("proot");
  std::cout << Ui::KReset << std::flush;
  if (ReplaceProcess) {
    ApplyEnvironment(Environment);
    std::vector<char*> Raw;
    Raw.reserve(Command.size() + 1);
    for (auto& Arg : Command) {
      Raw.push_back(const_cast<char*>(Arg.c_str()));
    }
    Raw.push_back(nullptr);
    unsetenv("LD_PRELOAD");
    execvp(Raw[0], Raw.data());
    std::perror("proot");
    return 127;
  }
  RunOptions Opts;
  Opts.Environment = &Environment;
  return Run(Command, Opts).Status;
}

}  // namespace Daijin
