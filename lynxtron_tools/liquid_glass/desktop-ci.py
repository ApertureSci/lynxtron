# Copyright 2026 The Lynxtron Authors. All rights reserved.
# Licensed under the Apache License Version 2.0 that can be found in the
# LICENSE file in the root directory of this source tree.
"""Exercise the macOS or Windows runtime outside its build directory."""

import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile


def verify_arm64(directory, executable):
    contents = directory / "lynxtron.app/Contents"
    framework = contents / "Frameworks/Lynxtron Framework.framework/Lynxtron Framework"
    for binary in (directory / executable, framework, *contents.rglob("*.dylib")):
        subprocess.run(["lipo", binary, "-verify_arch", "arm64"], check=True)
        print(f"Verified arm64: {binary.relative_to(directory)}")


def main(arch, verify_arch_only=False):
    if verify_arch_only and (sys.platform != "darwin" or arch != "arm64"):
        raise SystemExit("--verify-arch-only requires an arm64 macOS target")
    root = Path(__file__).resolve().parents[2]
    release = root / "out/Release"
    archive = release / "dist.zip"
    if sys.platform == "darwin":
        # Match the upstream app layout and preserve framework symlinks.
        archive.unlink(missing_ok=True)
        subprocess.run(["zip", "-qry", archive, "lynxtron.app"], cwd=release, check=True)
        executable = "lynxtron.app/Contents/MacOS/lynxtron"
    elif sys.platform == "win32":
        # The Windows build already ran the lynxtron_dist_zip target.
        executable = "lynxtron.exe"
    else:
        raise SystemExit("Use gtk-ci.sh for Linux")

    with zipfile.ZipFile(archive, "a") as package:
        for notice in ("LICENSE", "LICENSE.chromium", "LICENSE.chromium_os",
                       "third_party/skity/GLASS_NOTICE"):
            name = "resources/licenses/" + Path(notice).name
            if name not in package.namelist():
                package.write(root / notice, name)

    with tempfile.TemporaryDirectory() as directory:
        tmp = Path(directory)
        if sys.platform == "darwin":
            subprocess.run(["ditto", "-x", "-k", archive, tmp], check=True)
            if verify_arch_only:
                verify_arm64(tmp, executable)
                print("Cross-build: native window smoke test not run on Intel.")
                return
        else:
            with zipfile.ZipFile(archive) as package:
                package.extractall(tmp)
        # A GUI process can return success without executing our JS entry point.
        result = tmp / "smoke-result"
        subprocess.run(
            [tmp / executable, Path(__file__).resolve().with_name("desktop-smoke.cjs")],
            cwd=tmp, check=True, timeout=60,
            env={**os.environ, "LYNXTRON_SMOKE_RESULT": str(result)},
        )
        expected = f"{sys.platform}-{arch}"
        if result.read_text() != expected:
            raise RuntimeError(f"Expected {expected}, got {result.read_text()}")
        print(f"Liquid Glass native window passed: {expected}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("arch", choices=("x64", "arm64"))
    parser.add_argument("--verify-arch-only", action="store_true")
    main(**vars(parser.parse_args()))
