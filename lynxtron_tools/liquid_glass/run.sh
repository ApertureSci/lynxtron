#!/usr/bin/env bash
# Run against a patched standalone Skity CMake build on Linux.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
src="${1:?pass the patched Skity source directory}"
build="${2:?pass the Skity CMake build directory}"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
"${CXX:-c++}" -std=c++17 -I"$src/include" -I"$build/include" \
  "$here/smoke.cc" -L"$build" -Wl,-rpath,"$build" -lskity -lEGL -lGL \
  -o "$tmp/glass-smoke"
EGL_PLATFORM=surfaceless "$tmp/glass-smoke"
