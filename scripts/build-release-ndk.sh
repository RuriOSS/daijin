#!/usr/bin/env bash
# Builds daijin with the Android NDK, then a Termux .deb package is assembled.
#
# Usage: scripts/build-release-ndk.sh <termux-arch> <android-abi>
#   e.g. scripts/build-release-ndk.sh aarch64 arm64-v8a
set -euo pipefail

if [ "$#" -lt 2 ]; then
  echo "usage: $0 <termux-arch> <android-abi>" >&2
  exit 1
fi

TERMUX_ARCH="$1"
ANDROID_ABI="$2"
API_LEVEL=24

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

case "$TERMUX_ARCH" in
  aarch64)
    ANDROID_TRIPLE="aarch64-linux-android"
    ;;
  x86_64)
    ANDROID_TRIPLE="x86_64-linux-android"
    ;;
  *)
    echo "error: unsupported architecture: $TERMUX_ARCH" >&2
    exit 1
    ;;
esac

find_ndk() {
  local candidate
  for candidate in "${ANDROID_NDK_LATEST_HOME:-}" "${ANDROID_NDK_HOME:-}" \
                   "${ANDROID_NDK_ROOT:-}" "${ANDROID_NDK:-}"; do
    if [ -n "$candidate" ] && [ -f "$candidate/build/cmake/android.toolchain.cmake" ]; then
      echo "$candidate"
      return 0
    fi
  done
  for candidate in $(ls -d /usr/local/lib/android/sdk/ndk/* 2>/dev/null | sort -V | tail -1); do
    if [ -f "$candidate/build/cmake/android.toolchain.cmake" ]; then
      echo "$candidate"
      return 0
    fi
  done
  return 1
}

NDK="$(find_ndk || true)"
if [ -z "$NDK" ]; then
  echo "error: Android NDK not found; set ANDROID_NDK_HOME" >&2
  exit 1
fi
echo "Using Android NDK: $NDK"

WORK_DIR="$ROOT_DIR/build-ndk-$TERMUX_ARCH"
STAGE_DIR="$ROOT_DIR/build-deb-$TERMUX_ARCH"
rm -rf "$WORK_DIR" "$STAGE_DIR"
cleanup() {
  rm -rf "$WORK_DIR" "$STAGE_DIR"
}
trap cleanup EXIT

mkdir -p "$WORK_DIR"

echo "Building daijin..."
cmake -S "$ROOT_DIR" -B "$WORK_DIR/daijin" \
  -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI="$ANDROID_ABI" \
  -DANDROID_PLATFORM="android-$API_LEVEL" \
  -DANDROID_STL=c++_static \
  -DCMAKE_BUILD_TYPE=Release
cmake --build "$WORK_DIR/daijin" -j"$(nproc)"

# Assemble the Termux package layout.
PREFIX_DIR="$STAGE_DIR/data/data/com.termux/files/usr"
mkdir -p "$STAGE_DIR/DEBIAN" \
  "$PREFIX_DIR/bin" \
  "$PREFIX_DIR/share/daijin/proc" \
  "$PREFIX_DIR/etc"
cp -r dpkg-conf/* "$STAGE_DIR/DEBIAN/"
chmod -R 755 "$STAGE_DIR/DEBIAN"

cp "$WORK_DIR/daijin/daijin" "$PREFIX_DIR/bin/daijin"
tar -xf share/proc.tar.xz -C "$PREFIX_DIR/share/daijin/proc/"
cp share/fixup.sh "$PREFIX_DIR/share/daijin/fixup.sh"

chmod 777 "$PREFIX_DIR"/bin/*
chmod 777 "$PREFIX_DIR"/share/daijin/*.sh

size="$(du -s "$STAGE_DIR" | awk '{print $1}')"
sed -i "s/\[size\]/${size}/" "$STAGE_DIR/DEBIAN/control"
sed -i "s/\[arch\]/${TERMUX_ARCH}/" "$STAGE_DIR/DEBIAN/control"

mkdir -p "$ROOT_DIR/dist"
dpkg-deb --build "$STAGE_DIR" "$ROOT_DIR/dist/daijin-${TERMUX_ARCH}.deb"
echo "Built $ROOT_DIR/dist/daijin-${TERMUX_ARCH}.deb"
