#!/usr/bin/env bash
set -euo pipefail

for Tool in clang-format shfmt; do
  if ! command -v "$Tool" >/dev/null 2>&1; then
    echo "error: $Tool is required to format the source tree" >&2
    exit 1
  fi
done

ScriptDir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
Root="${BUILD_WORKSPACE_DIRECTORY:-$ScriptDir/..}"
cd "$Root"

find src -type f \( -name '*.cpp' -o -name '*.hpp' \) \
  -exec clang-format -i {} +

shopt -s nullglob
ShellFiles=(*.sh share/*.sh scripts/*.sh tools/*.sh)
if ((${#ShellFiles[@]} > 0)); then
  shfmt -i 2 -w "${ShellFiles[@]}"
fi
