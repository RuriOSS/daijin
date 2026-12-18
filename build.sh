#!/usr/bin/env bash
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
#

set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT_DIR"

BUILD_DIR="$ROOT_DIR/build"
CPP_BUILD_DIR="$ROOT_DIR/build-cpp"
cleanup() {
  rm -rf "$BUILD_DIR" "$CPP_BUILD_DIR"
}
trap cleanup EXIT

THEME="$(printf '\033[1;38;2;254;228;208m')"
RESET="$(printf '\033[0m')"

# Install build dependencies.
export DEBIAN_FRONTEND=noninteractive
printf '%s%s\n%s\n' "$THEME" "Install dependencies." "$RESET"
pkg install -y coreutils tar xz-utils dpkg clang make cmake

# Start build.
printf '%s%s\n%s\n' "$THEME" "Build." "$RESET"
rm -rf "$BUILD_DIR" "$CPP_BUILD_DIR"

# Create package staging directory.
mkdir -p \
  "$BUILD_DIR/DEBIAN" \
  "$BUILD_DIR/data/data/com.termux/files/usr/bin" \
  "$BUILD_DIR/data/data/com.termux/files/usr/share/daijin/proc" \
  "$BUILD_DIR/data/data/com.termux/files/usr/etc"

# Copy dpkg metadata.
cp -r dpkg-conf/. "$BUILD_DIR/DEBIAN/"
chmod -R 755 "$BUILD_DIR/DEBIAN"
arch="$(dpkg --print-architecture)"

# Build the C++ daijin binary.
cmake -S "$ROOT_DIR" -B "$CPP_BUILD_DIR" -DCMAKE_BUILD_TYPE=Release
cmake --build "$CPP_BUILD_DIR" -j"$(nproc)"
cp "$CPP_BUILD_DIR/daijin" \
  "$BUILD_DIR/data/data/com.termux/files/usr/bin/daijin"
rm -rf "$CPP_BUILD_DIR"

# Decompress dummy files of procfs.
tar -xf "$ROOT_DIR/share/proc.tar.xz" \
  -C "$BUILD_DIR/data/data/com.termux/files/usr/share/daijin/proc/"

# Copy the in-container fixup script (also embedded into the C++ binary).
cp "$ROOT_DIR/share/fixup.sh" \
  "$BUILD_DIR/data/data/com.termux/files/usr/share/daijin/fixup.sh"

# Fix permissions.
chmod 755 "$BUILD_DIR/data/data/com.termux/files/usr/bin/"*
chmod 755 "$BUILD_DIR/data/data/com.termux/files/usr/share/daijin/"*.sh

# Set build info.
size="$(du -sk "$BUILD_DIR" | awk '{print $1}')"
sed -i "s/\[size\]/${size}/" "$BUILD_DIR/DEBIAN/control"
sed -i "s/\[arch\]/${arch}/" "$BUILD_DIR/DEBIAN/control"

# Build deb.
dpkg-deb --build "$BUILD_DIR" "$ROOT_DIR/daijin-${arch}.deb"

printf '%s%s\n%s\n' "$THEME" "Build done, package: daijin-${arch}.deb" "$RESET"
