# Copyright 2024 RuriOSS
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
cmake_minimum_required(VERSION 3.16)
project(daijin VERSION 1.6 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Termux paths. Override with -DDAIJIN_PREFIX=... when building elsewhere.
set(DAIJIN_PREFIX "/data/data/com.termux/files/usr" CACHE STRING
    "Install prefix used by the installed binary")
set(DAIJIN_HOME "/data/data/com.termux/files/home" CACHE STRING
    "Termux home directory")
set(DAIJIN_VERSION "1.6" CACHE STRING "Daijin version")

set(DAIJIN_FIXUP_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/share/fixup.sh")
set(DAIJIN_PROC_ARCHIVE "${CMAKE_CURRENT_SOURCE_DIR}/share/proc.tar.xz")

add_subdirectory(libdfmt)
add_subdirectory(third_party)

add_executable(daijin
  src/main.cpp
  src/cli/arguments.cpp
  src/cli/command_line.cpp
  src/cli/help.cpp
  src/core/commands.cpp
  src/core/config.cpp
  src/core/create.cpp
  src/core/fixup.cpp
  src/core/guest.cpp
  src/core/pull.cpp
  src/backend/download.cpp
  src/backend/json.cpp
  src/backend/procfs.cpp
  src/backend/proot.cpp
  src/backend/registry.cpp
  src/system/archive.cpp
  src/system/environment.cpp
  src/system/filesystem.cpp
  src/system/process.cpp
  src/system/strings.cpp
  src/system/ui.cpp)

set_source_files_properties(
  src/core/fixup.cpp
  src/backend/procfs.cpp
  PROPERTIES OBJECT_DEPENDS "${DAIJIN_FIXUP_SCRIPT};${DAIJIN_PROC_ARCHIVE}")

target_include_directories(daijin PRIVATE include)
target_link_libraries(daijin PRIVATE dfmt daijin_third_party)
target_compile_definitions(daijin PRIVATE
  DAIJIN_PREFIX="${DAIJIN_PREFIX}"
  DAIJIN_HOME="${DAIJIN_HOME}"
  DAIJIN_VERSION="${DAIJIN_VERSION}"
  DAIJIN_FIXUP_SCRIPT="${DAIJIN_FIXUP_SCRIPT}"
  DAIJIN_PROC_ARCHIVE="${DAIJIN_PROC_ARCHIVE}")
target_compile_options(daijin PRIVATE -Wall -Wextra)

option(DAIJIN_STRIP "Strip the daijin binary" ON)
if(DAIJIN_STRIP)
  target_link_options(daijin PRIVATE -s)
endif()

install(TARGETS daijin RUNTIME DESTINATION bin)
