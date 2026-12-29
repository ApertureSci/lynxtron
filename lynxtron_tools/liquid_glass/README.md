# Liquid Glass in Lynxtron

`backdrop-filter: glass(...)` is a **Lynxtron desktop extension**. The Linux,
Windows and macOS builds use the same Clay/Skity implementation. A glass view
samples previously painted content in the current render target. Its own
background and children paint afterwards, so keep its background transparent.
It needs no native underlay view, screen capture or operating system hooks.

## Using CSS

Build the patched runtime as described in [BUILD.md](../../BUILD.md). Add
[`postcss.cjs`](postcss.cjs) to the app's PostCSS plugins when using the stock
Lynx encoder. For example, copy the plugin next to `postcss.config.cjs`:

```js
module.exports = {
  plugins: [require('./postcss.cjs')],
};
```

The [Rspeedy example](../../src/spec/case/lynx-card/postcss.config.cjs) enables
the plugin for the `liquid-glass` card. Keep CSS variables enabled. Stock
encoders discard properties outside their ID table. The plugin transports
this declaration through `--lynx-backdrop-filter` or
`--lynx-backdrop-filter-important`. Reserve these two names. The patched
decoder removes them and restores non-inherited property ID 240 before
selector matching and variable resolution. An encoder built from the same
patched Lynx sources can encode the property directly.

```css
.toolbar {
  --amount: 50%;
}
.panel {
  width: 240px;
  height: 56px;
  border-radius: 28px;
  backdrop-filter: glass(regular, tint(var(--amount)), appearance(dark));
}
.lens {
  backdrop-filter: glass(clear, tint(0%));
}
.muted {
  backdrop-filter: glass(
    menu,
    state(inactive),
    blur(16px),
    refraction(120%),
    specular(80%)
  );
}
.off {
  backdrop-filter: none;
}
```

```tsx
<view className="toolbar">
  <view className="panel" flatten={false}>
    <text>Settings</text>
  </view>
</view>
```

`glass()` selects active, light Regular at 50%. Supply the optional preset
first, then any named options, separated by commas. Each option can appear
once. Use lowercase names. Invalid units, duplicate options, values outside
the ranges below and filter chains are rejected.

| Argument       | Accepted values                                          | Effect                                                                                                             |
| -------------- | -------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------ |
| Preset         | `regular`, `clear`, `sidebar`, `menu`, `popover`, `dock` | Selects the size-dependent material recipe.                                                                        |
| `tint()`       | `0%`–`100%`, default `50%`                               | Continuous diffusion control. Adjusts blur fill, face fill and the dark luminance ceiling according to the preset. |
| `appearance()` | `light` (default), `dark`                                | Selects the light or dark recipe.                                                                                  |
| `state()`      | `active` (default), `inactive`                           | Applies inactive overrides to Regular, Menu and Popover.                                                           |
| `blur()`       | `0` or `0px`–`128px`                                     | Replaces the base and fill blur radii. Omit to keep the preset. Edge bleed uses a separate radius.                 |
| `refraction()` | `0%`–`300%`, default `100%`                              | Multiplies both ray displacements.                                                                                 |
| `specular()`   | `0%`–`300%`, default `100%`                              | Scales the dark rim and bright highlights enabled by the preset.                                                   |

`glass(regular, tint(0%))` retains the Regular face and part of its blur
fill. For a sharp lens use `glass(clear, tint(0%))`. Change a CSS variable
or class to adjust the effect; `var(--amount, 50%)`, `blur(var(--radius))`,
whole-value `var(--material)` and `!important` are supported. Use `none`
or remove the class to disable glass. System theme and activity changes
must be supplied by the app. There is no built-in transition interpolation.

Use a uniform `border-radius`. The material takes the horizontal top-left
radius, clamped to half the shorter side. Use normal clipping styles for
children. The experimental `glass-tint` (0–1, negative disables), `glass-dark`,
`glass-radius` and `glass-blur` attributes remain available for older views.
Use one configuration method per view.

## Renderer and reference data

The [Lynx patch](../../src/patches/lynx/skity/lynx/0010-Composite-liquid-glass.patch)
adds the CSS parser, computed style, Clay composition layer and damage bounds.
`BackdropFilterLayer::Paint` calls `Canvas::DrawLiquidGlass` before its children.
The [Skity patch](../../src/patches/lynx/skity/0004-Draw-liquid-glass.patch)
shares `GlassRecipe` between the software rasterizer and a WGSL fragment.
The GPU copies the required background region at a render-pass boundary.
It generates mip levels only when needed. The CPU builds a corresponding
local image pyramid. The shader translator supports explicit texture LOD in
GLSL, Metal shading language and SPIR-V.

The SDR target is the public macOS 27.2.1 reconstruction in
[GoldenGateGlassBackport, revision 053d6dc4](https://github.com/trungkiengrxer/GoldenGateGlassBackport/tree/053d6dc4d435d8bfb7608a28fc5f5bae7b6b4fb7).
See `glass-harness/shaders/glass26_replica.metal`, `ggapp/Legibility/Recipe27.c`
and `measurements/glass-states-25G72.json` in that revision:

- `gg27_params`, `regular_diffusion`, `sidebar_diffusion` and
  `regular_diffusion_fill` supply the size curves, appearance parameters and
  two slider segments on either side of 50%. For example, active Regular
  has inner displacement `-min(60, 0.5 × shortSide)`, inner height
  `min(20, 0.25 × shortSide)` and base blur rising from 0 to 4 over 64–160
  logical units. The fill radius is 8, with a 1.6 texel conversion at 1x.
- `glass_background_base27` samples the inner ray, mixes blur fill at the
  original point, then adds outer refraction. Luminance compression precedes
  the BT.709 face matrix. Edge bleed, drop and ring shadows, the dark rim and
  `gg27_highlight` complete the composite.
- Lynxtron supplies a rounded rectangle distance field, analytical edge
  coverage, target-relative coordinates and explicit blur/refraction/specular
  overrides. Transparent margin handling, precision and mip filtering can
  differ from the reference. The reference's macOS 26.6 comparison results
  do not establish pixel equivalence for 27.2.1.

The Skity patch includes the source attribution and MIT license in
`GLASS_NOTICE`. Retain the notice in distributions and review redistribution
of reverse-engineered material before release.

## Interactive Linux preview

Build with [`--linux-gtk`](../../BUILD.md#linux-x64) to run `new LynxWindow()`
on Wayland or X11. The [GTK tests](../../src/shell/api/linux/gtk/README.md)
cover native GL, software fallback and mixed rendering. Normal windowless mode
with `softwareRendering: true` emits frames on the main process thread.
The Linux Skity build uses SwiftShader for this path. It needs the packaged
ANGLE/Vulkan libraries and ICD. The export GN flags below are only required
for the separate export test.

```js
const win = new LynxWindow({
  width: 800, height: 600, deviceScaleFactor: 1,
  windowless: true, softwareRendering: true,
});
win.on('paint', ({ pixels, stride, height, format }) => {
  // Buffer, bytes per row, physical rows and 'rgba' or 'bgra'.
  // Pixels are premultiplied, top row first. Retaining the Buffer is safe.
});
win.loadFile(bundlePath);
```

`win.sendPointerEvent({ type, x, y })` hit-tests physical pixel coordinates
for a single touch (`down`, `move`, `up`, `cancel`). Use `type: 'wheel'`
with `deltaX` and `deltaY` for pixel scrolling. The return value indicates
dispatch availability. The raster thread keeps only the latest pending
frame, so slow consumers can skip intermediate frames. The default
accelerated renderer and explicit export mode retain their original behavior.

## Linux windowless E2E

Run from the Lynxtron root after preparing dependencies with both patch
series applied. The default Linux build uses a stub export manager. Enable
UI export and make sure the target sysroot provides EGL, GLESv2 and pkg-config
metadata for libavcodec, libavformat, libavutil, libswresample and libswscale.
The stock Bullseye sysroot lacks libswscale.

```sh
python3 lynxtron_tools/gn/gn.py --linux-cpu x64 \
  --gn-args='enable_export=true enable_frame_tick_fence=true enable_embedder_lite=false'
ninja -C out/Release lynxtron_app
(cd src/spec/case/lynx-card && node build-all.js --project liquid-glass)
```

For a **headless-only build** using ANGLE with SwiftShader, use one Vulkan loader for both
`libvulkan.so` and `libvulkan.so.1`. Mixing the host and bundled loaders
caused a crash during initialization on NixOS.
For a **GTK build**, skip the symlink and `LD_LIBRARY_PATH` lines below:
GTK and ANGLE must both resolve the system loader.

```sh
if [ ! -e out/Release/libvulkan.so ]; then
  ln -s libvulkan.so.1 out/Release/libvulkan.so
fi
LD_LIBRARY_PATH="$PWD/out/Release${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
ANGLE_DEFAULT_PLATFORM=swiftshader \
VK_ICD_FILENAMES="$PWD/out/Release/vk_swiftshader_icd.json" \
VK_LOADER_LAYERS_DISABLE='~implicit~' \
GLASS_OUTPUT="$PWD/out/Release/liquid-glass.png" \
  out/Release/lynxtron lynxtron_tools/liquid_glass/e2e.cjs
```

The [ReactLynx fixture](../../src/spec/case/lynx-card/src/liquid-glass/index.tsx)
requests a 512 × 808 UI export at 1x and updates the scene after the first
composite. The first two rows test light and dark tint steps (0%, 50%, 100%),
blur, rounded corners and the foreground markers. Subsequent rows test
refraction, variable updates, disabling the material, background updates,
all six presets, non-inheritance, priority and class removal. The bottom
bands compare Clear with a manually blurred dark surface on color edges.
The process exits nonzero on failure and leaves any exported PNG for inspection.

## Skity pixel checks

After applying the patches through Lynxtron's dependency preparation, build
Skity separately with its software and GL renderers enabled. Use a Skity
checkout with its development dependencies synchronized (`./tools/hab sync
--target dev` in a standalone checkout), plus Linux EGL/OpenGL development files:

```sh
export SKITY="$PWD/third_party/skity"
export BUILD="$PWD/out/glass-skity"
cmake -S "$SKITY" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DSKITY_CAPI_MODULE=OFF \
  -DSKITY_FONTCONFIG=OFF -DSKITY_TEST=ON -DSKITY_TEST_UT=ON \
  -DWGX_SPIRV_BACKEND=ON
cmake --build "$BUILD" --target libpng
export CPATH="$BUILD/third_party/libpng/include:$BUILD/third_party/zlib/include${CPATH:+:$CPATH}"
export LIBRARY_PATH="$BUILD/third_party/libpng/lib64:$BUILD/third_party/libpng/lib${LIBRARY_PATH:+:$LIBRARY_PATH}"
cmake --build "$BUILD" --target skity
(cd "$SKITY" && python3 tools/test-runner.py --suite=unit --build-dir="$BUILD" \
   --no-configure --filter='*Glass*:*ShaderWriter*:*WGSL*:*Wgsl*:*WGX*:*Wgx*:*Canvas*:*BlendPlan*:*TextureCopy*:*Sampler*:GPUBufferGLTest.*:GPURenderPassGLTest.*')
LIBGL_ALWAYS_SOFTWARE=1 bash lynxtron_tools/liquid_glass/run.sh "$SKITY" "$BUILD"
```

The test draws identical scenes at 1x and 2x on a software canvas and a
surfaceless EGL pbuffer. It checks light/dark tint ordering, a blurred step, rounded corners,
foreground preservation, and a marker visible only through refraction under
a translated clip. Omit `LIBGL_ALWAYS_SOFTWARE` to exercise the default driver.
These checks start at the Canvas API; they do not launch Lynxtron.

## Calibration and limitations

Target opaque SDR backgrounds, axis-aligned views and a single render target.
Rotation, perspective and unsupported destination-copy surfaces currently skip
the material. An isolated ancestor layer can hide the background; transparent
destination pixels are preserved. Native child windows and the desktop are
outside the captured target. No shape fusion, dynamic lighting or blur caching
is implemented. Each visible view can trigger a copy and a mip chain.

Linux checks cover software rendering, Mesa llvmpipe, SwiftShader and native
GTK4 on Intel Arc B390 at 1× and 2×. Windows and macOS still need validation.
For native calibration, capture identical SDR step edges, color bands and
markers under `NSGlassEffectView` and Lynxtron at matching scale and geometry.
Compare flat face colors, blur across the steps, marker displacement and rim
profiles separately for each appearance, tint and size.
