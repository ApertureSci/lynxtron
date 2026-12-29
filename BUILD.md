# How to Build

Source builds support macOS, Windows and Linux. Native Linux windows are experimental.

Dependencies:

- Node.js >= 22.18.0
- Python 3
- Xcode >= 15.2 (macOS)
- Visual Studio 2022 (Windows)
- Windows 11 SDK version 10.0.26100 with Debugging Tools for Windows installed (Windows)

## Windows Line Endings (Required)

Before cloning on Windows, configure Git to use LF endings to avoid CRLF issues:

```
git config --global core.autocrlf false
git config --global core.eol lf
```

## Build Steps

### Linux x64

From the root of this checkout, with a native x64 Linux toolchain, `pkg-config`,
Python, Node and the Habitat build prerequisites installed:

```sh
source lynxtron_tools/envsetup.sh
python3 lynxtron_tools/prepare_build_env.py --skip-cache-fill
python3 build/linux/sysroot_scripts/install-sysroot.py --arch=amd64
python3 lynxtron_tools/gn/gn.py --linux-cpu x64 --linux-gtk
ninja -C out/Release lynxtron_app
out/Release/lynxtron /absolute/path/to/app
```

The target sysroot needs GTK ≥ 4.8 and libepoxy headers and pkg-config metadata.
Install the GTK4, libepoxy, Mesa or vendor GL and Vulkan loader runtime libraries
on the host. On Debian 12 the relevant packages include `libgtk-4-1`, `libepoxy0`,
`libegl1`, `libgl1`, `libgl1-mesa-dri` and `libvulkan1`. The system Vulkan loader
must support desktop surfaces. Keep the SwiftShader ICD and its shared library
with the executable. Avoid putting the build directory ahead of system libraries
in `LD_LIBRARY_PATH`: Chromium's headless `libvulkan.so.1` can mask the desktop
loader and make GTK fail at startup.

Omit `--linux-gtk` for a headless-only build without GTK. The switch sets
`enable_lynx_gtk=true enable_embedder_lite=false angle_use_custom_libvulkan=false`.
The [Lynx dependency](src/dependencies/DEPS.lynx) pins the ApertureSci fork
with the native Linux renderer. Both configurations keep `is_headless=true`
for desktop text input and explicit windowless views. Native windows
work without FFmpeg. For optional export add
`--gn-args='enable_export=true enable_frame_tick_fence=true'` and the
[export dependencies](lynxtron_tools/liquid_glass/README.md#linux-windowless-e2e).
Run `ninja -C out/Release lynxtron_dist_zip` to create `out/Release/dist.zip`.
The GTK archive includes SwiftShader and the glass and key mapping notices;
it uses the system Vulkan loader. In the Linux composite build action,
`enable-gtk: 'true'` selects this configuration. The [Linux GTK4
workflow](.github/workflows/linux-gtk.yml) tests the x64 ZIP on pull requests
and pushes to `feature/linux-gtk4` or `main`. The standard Linux build and
publish jobs still default to headless builds.

For a Linux GTK Release build optimized for speed, replace the GN generation
step above with:

```sh
python3 lynxtron_tools/gn/gn.py --linux-cpu x64 --linux-gtk \
  --gn-args='optimize_for_size=false lynxtron_optimize_min_size_target_patterns=[] use_thin_lto=true thin_lto_enable_optimizations=true'
```

This selects `-O2` for Lynx, Skity and the shell, and `--lto-O2` for the
executable. The default Release profile favors size. Leave
`LYNX_GTK_FRAME_TRACE` unset when measuring performance.

See the [GTK backend notes](src/shell/api/linux/gtk/README.md) for smoke tests,
platform limitations and attribution.

### GitHub-hosted desktop CI

`.github/workflows/desktop.yml` builds macOS arm64, macOS x64 and Windows
x64 on separate GitHub-hosted machines. Each job builds a speed-optimized
Release, extracts its ZIP into a temporary directory, then
loads the Liquid Glass card in a native window and checks the first-screen
event, visibility, teardown and runtime architecture. It requests software
rendering because the VMs may lack GPU access. Windows uses ThinLTO;
macOS retains the upstream workaround for missing Node symbols and
builds without ThinLTO. This smoke test does not
verify shader output or compare pixels. Successful ZIPs are available as
Actions artifacts for seven days. The workflow does not publish to npm.

The hosted desktop jobs and Linux GTK job install `psutil==7.2.2` in the
build virtual environment for `lynxtron_tools/ci_ninja.py`. Search for
`[runner]` in the live log for progress, resource samples and the Ninja
job limit. The monitor is optional for local builds.

### ApertureSci npm alpha

Use the tested `dist.zip` from each of the `lynxtron-linux-x64` (GTK4) and
`lynxtron-win32-x64` artifacts. Verify the downloaded artifacts, then place the
two inner ZIPs in `out/archives/` as `lynxtron-v0.0.35-alpha.0-linux-x64.zip`
and `lynxtron-v0.0.35-alpha.0-win32-x64.zip`, substituting the release version.
From the repository root:

```sh
version=0.0.35-alpha.0
stage="out/npm/$version/stage"
node src/packages/runtime-npm/prepare-alpha.cjs "$version" out/archives "$stage"
mkdir -p "out/npm/$version/tgz"
npm pack "$stage"/lynxtron* --ignore-scripts --pack-destination "out/npm/$version/tgz"
```

Staging requires an empty output directory. It preserves the source workspace
and upstream publisher. Test the tarballs with optional dependencies enabled
and no `LYNXTRON_EXECUTABLE` or `LYNXTRON_BINARY_URL` override. Publish
the two runtime tarballs first with `npm publish ./file.tgz --access public
--tag alpha`. Check the public tarball integrities and `alpha` tags against
`npm pack --json` before publishing the main tarball with the same options.
See [installation and Linux dependencies](src/packages/runtime-npm/alpha.md).

### macOS

```
git clone git@github.com:lynx-family/lynxtron.git
cd lynxtron
source lynxtron_tools/envsetup.sh
python3 lynxtron_tools/prepare_build_env.py
# release build
python3 lynxtron_tools/gn/gn.py --mac-cpu ['x64', 'arm64']
# release build with trace
python3 lynxtron_tools/gn/gn.py --enable-trace --mac-cpu ['x64', 'arm64']
ninja -C out/Release lynxtron_app
# debug build
python3 lynxtron_tools/gn/gn.py --is-debug --mac-cpu ['x64', 'arm64']
# debug build with trace
python3 lynxtron_tools/gn/gn.py --enable-trace --is-debug --mac-cpu ['x64', 'arm64']
ninja -C out/Debug lynxtron_app
```

### Windows (PowerShell)

```
git clone git@github.com:lynx-family/lynxtron.git
cd lynxtron
lynxtron_tools/envsetup.ps1
python3 lynxtron_tools/prepare_build_env.py
$env:DEPOT_TOOLS_WIN_TOOLCHAIN=0
# release build
python lynxtron_tools/gn/gn.py --windows-cpu ['x64', 'x86']
# release build with trace
python lynxtron_tools/gn/gn.py --enable-trace --windows-cpu ['x64', 'x86']
ninja -C out/Release lynxtron_app
# debug build
python lynxtron_tools/gn/gn.py --is-debug --windows-cpu ['x64', 'x86']
# debug build with trace
python lynxtron_tools/gn/gn.py --enable-trace --is-debug --windows-cpu ['x64', 'x86']
ninja -C out/Debug lynxtron_app
```

# Windows GPU preference

Source builds retain the high-performance GPU hint by default. To leave GPU
selection to Windows, build with
`--gn-args 'lynxtron_prefer_discrete_gpu=false use_discrete_gpu=false'`.
For a matching CEF helper build, set `LYNXTRON_PREFER_DISCRETE_GPU=false` in the
build environment; it defaults to `true` for source builds.

The GitHub `publish` workflow exposes `prefer_discrete_gpu` (default `false`)
for both manual and reusable calls. It applies to Release, DevTools, and the
Windows CEF helper. Enabling it exports the NVIDIA/AMD high-performance hints;
disabling it omits them. Windows per-application graphics settings can still
select a GPU. This option does not force integrated graphics or affect macOS.

# Formatting

Format code before committing:

```
cd src/lynxtron
# macOS
source lynxtron_tools/envsetup.sh
# Windows PowerShell
lynxtron_tools/envsetup.ps1

git lynx format --changed
```

If you forgot to format before committing, modify the problematic files slightly and rerun the command above.

To format the entire repo:

```
git lynx format --all
```

To run specific checks (currently supported: `coding-style`, `cpplint`):

```
git lynx check --checkers xxx,yyy
```
