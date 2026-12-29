# @aperture-sci/lynxtron

[ApertureSci's Lynxtron fork](https://github.com/ApertureSci/lynxtron) adds native
GTK4 windows on Linux and `backdrop-filter: glass(regular)` on Linux and Windows.
This alpha ships Release builds for x64. It does not include the DevTool runtime.

```sh
npm install @aperture-sci/lynxtron@alpha
npx lynxtron ./path/to/app
```

Keep optional dependencies enabled. The package manager selects the matching
runtime at the same version. If lifecycle scripts are disabled, the CLI extracts
the installed ZIP on first launch. For an existing app that imports
`@lynx-js/lynxtron`, use an npm alias:

```sh
pnpm add -D @lynx-js/lynxtron@npm:@aperture-sci/lynxtron@alpha
```

Use Node.js 22.18+, 24 or 26. Linux requires glibc, GTK4, libepoxy, an OpenGL
driver and the system Vulkan loader. On Debian/Ubuntu, install `libgtk-4-1`,
`libepoxy0`, `libegl1`, `libgl1`, `libgl1-mesa-dri` and `libvulkan1`. A native
window needs Wayland or X11. For display-free rendering, create a `LynxWindow`
with `windowless: true, softwareRendering: true` and listen for `paint`.

On NixOS, enable `programs.nix-ld` and include `gtk4`, `libepoxy`, `glib`,
`pango`, `expat`, `libglvnd` and `vulkan-loader` in `programs.nix-ld.libraries`
or expose their library directories through `NIX_LD_LIBRARY_PATH`.
