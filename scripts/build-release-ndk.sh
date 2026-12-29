#!/usr/bin/env bash
# Builds daijin with the Android NDK and Bazel, then assembles a Termux .deb.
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
    BAZEL_CPU="aarch64"
    BAZEL_PLATFORM="//:target_aarch64"
    ;;
  x86_64)
    ANDROID_TRIPLE="x86_64-linux-android"
    BAZEL_CPU="k8"
    BAZEL_PLATFORM="//:target_x86_64"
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
    if [ -n "$candidate" ] && [ -d "$candidate/toolchains/llvm/prebuilt" ]; then
      echo "$candidate"
      return 0
    fi
  done
  for candidate in $(ls -d /usr/local/lib/android/sdk/ndk/* 2>/dev/null | sort -V | tail -1); do
    if [ -d "$candidate/toolchains/llvm/prebuilt" ]; then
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

NDK_BIN="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin"
NDK_CLANG="$NDK_BIN/${ANDROID_TRIPLE}${API_LEVEL}-clang"
NDK_CLANGXX="$NDK_BIN/${ANDROID_TRIPLE}${API_LEVEL}-clang++"
NDK_AR="$NDK_BIN/llvm-ar"
for tool in "$NDK_CLANG" "$NDK_CLANGXX" "$NDK_AR"; do
  if [ ! -x "$tool" ]; then
    echo "error: NDK tool not found: $tool" >&2
    exit 1
  fi
done

WORK_DIR="$ROOT_DIR/build-ndk-$TERMUX_ARCH"
rm -rf "$WORK_DIR"
cleanup() {
  rm -rf "$WORK_DIR"
}
trap cleanup EXIT

mkdir -p "$WORK_DIR"

# Bazel's local C/C++ toolchain is selected through CC. This wrapper uses the
# NDK C driver for C sources, the C++ driver for C++ sources and links, and
# leaves probing invocations on the C driver.
CC_WRAPPER="$WORK_DIR/android-clang"
cat > "$CC_WRAPPER" <<EOF
#!/bin/sh
set -eu
clang="$NDK_CLANG"
clangxx="$NDK_CLANGXX"
has_c=0
has_cxx=0
for arg in "\$@"; do
  case "\$arg" in
    -xc++|*.cc|*.cpp|*.cxx|*.C) has_cxx=1 ;;
    *.c) has_c=1 ;;
  esac
done
if [ "\$has_cxx" = 1 ]; then
  exec "\$clangxx" "\$@"
fi
if [ "\$has_c" = 1 ]; then
  exec "\$clang" "\$@"
fi
# Link actions (often using @params response files) and generic compiler
# probes default to the C++ driver so libc++ is linked in automatically.
exec "\$clangxx" "\$@"
EOF
chmod 755 "$CC_WRAPPER"

echo "Building daijin package..."
bazel build //:daijin-deb \
  --compilation_mode=opt \
  --linkopt=-s \
  --cpu="$BAZEL_CPU" \
  --platforms="$BAZEL_PLATFORM" \
  --symlink_prefix="$WORK_DIR/bazel-" \
  --repo_env=CC="$CC_WRAPPER" \
  --repo_env=AR="$NDK_AR" \
  --repo_env=BAZEL_TARGET_CPU="$BAZEL_CPU" \
  --repo_env=BAZEL_TARGET_LIBC=bionic \
  --repo_env=BAZEL_TARGET_SYSTEM=android \
  --repo_env=BAZEL_LINKLIBS=-lm \
  --repo_env=BAZEL_CXXOPTS=-std=c++20

mkdir -p "$ROOT_DIR/dist"
cp "$WORK_DIR/bazel-bin/daijin.deb" "$ROOT_DIR/dist/daijin-${TERMUX_ARCH}.deb"
echo "Built $ROOT_DIR/dist/daijin-${TERMUX_ARCH}.deb"
