# Linux GTK4 windows

Use the [Linux x64 build instructions](../../../../../BUILD.md#linux-x64)
with `--linux-gtk`. The flag selects the GTK backend at build time. A normal
`LynxWindow` then opens a GTK4 toplevel. Select Wayland or X11 at launch with
`GDK_BACKEND=wayland` or `GDK_BACKEND=x11`. A missing display raises a JS
error when creating a native window. Explicit `windowless: true` views work
without a display in the same build.

## Rendering and input

- `NativeWindowGtk` owns the toplevel, content box and window state. The
  shell runs the GLib main context on its UI thread. `LynxViewBuilder` passes
  the window to `SetParent`. In [the Lynx fork](https://github.com/ApertureSci/lynx/tree/feature/linux-gtk4/platform/linux),
  `LynxUIRendererLinux` owns one Clay `GtkView` and its `EmbedderEngine`.
  `GetNativeWindow()` on the Lynx view returns the child widget. Dialogs
  and parent relationships use the toplevel handle.
- Lynx and Clay request the same GDK frame clock on demand. Hidden windows
  can finish loading before `show()`. The explicit `windowless: true` path
  has its own renderer and does not initialize GTK.
- Each GL view has its own raster thread and GDK producer context.
  Skity renders into one of three shared textures. The GTK GL area blits
  the latest complete texture; fences protect both writing and reuse.
  Native desktop GL and ANGLE have separate function tables on Linux.
- `softwareRendering: true` or failure to create the shared context at
  startup selects ANGLE/SwiftShader and a `GtkPicture`. The renderer
  coalesces pending frames. Only explicit windowless software views send
  [`paint` events](../../../../../lynxtron_tools/liquid_glass/README.md#interactive-linux-preview)
  to JS. Keep `libvk_swiftshader.so` and `vk_swiftshader_icd.json` together
  beside the executable. Both GTK and ANGLE need the system Vulkan loader.
- Size APIs use logical client dimensions. The native widget scale determines
  the render target size and input coordinates. GTK forwards pointer, wheel,
  shortcut and text input events. GTK preedit and commits update the Clay
  text model with UTF-16 selections. Ctrl+V reads from GDK asynchronously;
  changing focus discards a pending paste. The synchronous JS clipboard API
  still pumps the GLib context while waiting for an external provider.

## Smoke tests

From the repository root, after building the runtime and installing the
dependencies for `src/spec/case/lynx-card`:

```sh
(cd src/spec/case/lynx-card && node build-all.js --project liquid-glass)
test_script="$PWD/lynxtron_tools/liquid_glass/gtk-smoke.cjs"
export G_DEBUG=fatal-criticals LYNX_GTK_FRAME_TRACE=1
GDK_BACKEND=wayland GTK_TEST_MIXED=1 out/Release/lynxtron "$test_script"
GDK_BACKEND=x11 GTK_TEST_SOFTWARE=1 GTK_TEST_MIXED=1 out/Release/lynxtron "$test_script"
GTK_TEST_CYCLES=75 out/Release/lynxtron "$test_script"
GTK_TEST_HIDDEN_ONLY=1 GTK_TEST_CYCLES=75 out/Release/lynxtron "$test_script"
GDK_DISABLE=gl GSK_RENDERER=cairo out/Release/lynxtron "$test_script"
env -u DISPLAY -u WAYLAND_DISPLAY out/Release/lynxtron "$test_script"
GDK_BACKEND=x11 GDK_SCALE=1 GTK_TEST_PIXELS=1 GTK_TEST_MIXED=1 \
  xvfb-run -a out/Release/lynxtron "$test_script"
```

Use a desktop session that provides the selected backend. The tests open
and close real windows and cancel a message box. Add `GTK_TEST_CLIPBOARD=1`
only in an isolated session: the text, HTML and PNG checks replace and
clear the system clipboard. Mixed mode opens a second native window with
the opposite software preference and checks foreground and glass pixels in a
windowless view. `GTK_TEST_PIXELS=1` additionally requires ImageMagick's
`import` command with X11 support. It checks the foreground marker and three
tint samples in each presented GTK window at scale 1. `GTK_TEST_CYCLES` repeatedly loads
and destroys hidden views to exercise GL resource cleanup. In mixed mode
or without a display it also destroys offscreen views on the first `paint`.
Check that the log contains no `destroyed thread host` messages. Look for `GTK4 GL texture present PASS`,
`cpu_readback=0` and the driver name, or `GTK4 software present` on fallback.
Software fallback and these tests work without the optional export feature.
Only `LYNX_GTK_FRAME_TRACE=1` enables the frame counters and timing logs.
Unset it or use `0` during normal use and performance measurements.

The [Linux GTK4 workflow](../../../../../.github/workflows/linux-gtk.yml)
builds the x64 Release ZIP on Ubuntu. After building the test card, run
`bash lynxtron_tools/liquid_glass/gtk-ci.sh out/Release/dist.zip` from the
repository root to repeat its checks. The script extracts the ZIP into a
temporary directory, tests without a display, then runs a mixed GL and
SwiftShader session with `xvfb-run` and the Mesa software GL driver.

### Build diagnostics

The GTK workflow runs `python3 lynxtron_tools/ci_ninja.py out/Release
lynxtron_app` and uses the same wrapper for `lynxtron_dist_zip`. Each invocation
sets `-j` to the smaller of the available CPU count and the number of 2 GiB jobs that fit in
`MemAvailable` after a 2 GiB reserve, with a minimum of one job. ThinLTO's
internal linker threads are independent of Ninja's job limit.

In the live Actions log, search for `[runner]`. Samples at startup, every
60 seconds and on exit include Ninja progress, seconds since the last status
line, CPU utilization over the sample interval, one-minute load average,
available memory, swap usage and free space on the build filesystem.
Periodic samples also list up to five build processes by resident memory
(`rss` in MiB, `cpu` averaged over each process's lifetime). Long compiler
or linker steps can keep using CPU while the completed step count stays flat.
The downloadable log may lag behind the live view.

## Scope

Linux x64 checks cover Wayland at 1× and 2× and X11, including an Intel
Arc B390 with Mesa. Verify other GPUs, fractional scale transitions, complex
IME composition and candidate placement, video and external textures before
depending on them. Recovery from GL context loss after startup is unsupported.
The current surface limit is 8192 pixels per dimension.

Window placement and activation depend on the compositor. Global positions,
centering, always-on-top, taskbar control, workspace pinning and independent
shadow control are unsupported. Minimum client size is requested from GTK;
maximum size is applied to programmatic changes. `frame: false` removes the
window decoration. Native menus, tray integration and accessibility mirroring
are outside this backend's current scope.

## Sources and licenses

Adapted from the Apache-2.0 experimental Linux ports by icecreamx10:
[Lynxtron window and desktop services](https://github.com/icecreamx10/lynxtron/tree/e0ee39e945d05938676deb0f553c952b9d1d359c/src/script/linux-public-port),
[Lynx GTK input](https://github.com/icecreamx10/lynx/tree/a20955efd646b528bdf7bc20f055c96389fb0e45/platform/linux/gtk)
and [Clay GTK surface](https://github.com/icecreamx10/lynx/tree/a20955efd646b528bdf7bc20f055c96389fb0e45/clay/shell/platform/linux/gtk).
This integration uses the pinned Lynxtron dependencies. Preserve the
[Flutter key mapping license](https://github.com/ApertureSci/lynx/blob/feature/linux-gtk4/clay/shell/platform/linux/gtk/FLUTTER_KEY_MAPPING_LICENSE)
with the key tables.
