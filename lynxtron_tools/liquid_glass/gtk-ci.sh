#!/usr/bin/env bash
# Copyright 2026 The Lynxtron Authors. All rights reserved.
# Licensed under the Apache License Version 2.0.

set -euo pipefail
archive=${1:?Usage: gtk-ci.sh path/to/dist.zip}
smoke=$(realpath "$(dirname "$0")/gtk-smoke.cjs")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
unzip -q "$archive" -d "$tmp"
for file in libvk_swiftshader.so vk_swiftshader_icd.json resources/licenses/{GLASS_NOTICE,FLUTTER_KEY_MAPPING_LICENSE}; do
  test -s "$tmp/$file"
done
if compgen -G "$tmp/libvulkan.so*" >/dev/null; then
  echo 'GTK must use the system Vulkan loader' >&2
  exit 1
fi

unset DISPLAY WAYLAND_DISPLAY
export G_DEBUG=fatal-criticals GTK_A11Y=none GTK_TEST_CYCLES=3
"$tmp/lynxtron" "$smoke" 2>&1 | tee "$tmp/offscreen.log"
grep -q 'No-display check passed' "$tmp/offscreen.log"

# Clipboard and window capture are confined to the new display.
GDK_BACKEND=x11 GDK_SCALE=1 LIBGL_ALWAYS_SOFTWARE=1 LYNX_GTK_FRAME_TRACE=1 \
  GTK_TEST_MIXED=1 GTK_TEST_PIXELS=1 GTK_TEST_CLIPBOARD=1 \
  xvfb-run -a -s '-screen 0 1280x1024x24' "$tmp/lynxtron" "$smoke" \
  2>&1 | tee "$tmp/native.log"
grep -q 'GTK4 GL texture present PASS .*cpu_readback=0' "$tmp/native.log"
grep -q 'GTK4 software present' "$tmp/native.log"
grep -q 'GTK smoke passed' "$tmp/native.log"
if grep -E 'destroyed thread host|GTK4 GL present error' "$tmp"/*.log; then
  exit 1
fi
