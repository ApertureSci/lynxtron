// Copyright 2026 The Lynxtron Authors. All rights reserved.
// Licensed under the Apache License Version 2.0.

const { app, LynxWindow, nativeImage } = require('lynxtron');
const assert = require('node:assert/strict');
const { once } = require('node:events');
const path = require('node:path');
const fs = require('node:fs');

const width = 512;
const height = 808;
const bundle = path.resolve(
  __dirname,
  '../../src/spec/case/lynx-card/dist/liquid-glass.lynx.bundle'
);
const output = path.resolve(process.env.GLASS_OUTPUT || 'liquid-glass.png');

function check(image) {
  assert.deepEqual(image.getSize(), { width, height });
  const pixels = image.toBitmap();
  assert.equal(pixels.length, width * height * 4);
  // Green is channel 1 for both BGRA and RGBA.
  const green = (x, y) => pixels[4 * (y * width + x) + 1];
  function near(x, y, expected, label, tolerance = 5) {
    const actual = green(x, y);
    assert.ok(
      Math.abs(actual - expected) <= tolerance,
      `${label} (${x}, ${y}): expected ${expected} ± ${tolerance}, got ${actual}`
    );
  }
  near(8, 10, 0, 'outside rounded corner');
  // Regular on flat black: face black .4, white fill alpha 0/.2/.5.
  near(40, 68, 102, 'regular light 0%');
  near(208, 68, 133, 'regular light 50%');
  near(376, 68, 179, 'regular light 100%');
  // At 116pt the dark SDR ceiling moves from .45 to .35.
  near(128, 204, 147, 'regular dark 0%');
  near(296, 204, 121, 'regular dark 50%');
  near(464, 204, 77, 'regular dark 100%', 7);
  const marker = 4 * (68 * width + 88);
  assert.deepEqual([...pixels.subarray(marker, marker + 4)], [0, 255, 0, 255]);
  assert.ok(green(254, 48) > green(208, 68) + 15, 'blur across step');
  assert.ok(green(11, 330) > 150, 'straight edge refracted marker');
  near(18, 330, 102, 'zero blur away from marker');
  near(212, 340, 179, 'changed tint');
  near(300, 340, 0, 'disabled material');
  near(424, 340, 121, 'changed background');
  near(66, 464, 32, 'clear preset');
  near(190, 464, 26, 'dark sidebar');
  near(314, 464, 206, 'inactive menu');
  near(438, 464, 133, 'default glass(), non-inherited');
  near(66, 568, 117, 'popover, variable fallback and !important');
  near(190, 568, 38, 'dock from var(--material)');
  near(300, 568, 0, 'class removed');
  near(347, 566, 102, 'refraction disabled');
  assert.ok(green(372, 566) > 235, 'original marker remains sharp');
  near(424, 510, 102, 'specular disabled');
  assert.ok(green(88, 282) > green(424, 510) + 30, 'top highlight');
  near(96, 650, 174, 'unfiltered orange');
  // Infer the native bitmap order from the orange band, then check all
  // channels of the Clear face matrix on the green band (#0bd571).
  const red = pixels[4 * (650 * width + 96)] === 255 ? 0 : 2;
  const sample = 4 * (724 * width + 200);
  assert.ok(Math.abs(pixels[sample + red] - 26) <= 4, 'clear red');
  near(200, 724, 241, 'clear green');
  assert.ok(Math.abs(pixels[sample + 2 - red] - 135) <= 4, 'clear blue');
  assert.ok(green(127, 724) + 40 < green(128, 724), 'sharp clear color step');
  assert.ok(
    Math.abs(green(383, 724) - green(384, 724)) < 5,
    'defocused color step'
  );
}

async function run() {
  assert.ok(fs.existsSync(bundle), `Build the card first: ${bundle}`);
  await app.whenReady();
  const win = new LynxWindow({
    width,
    height,
    deviceScaleFactor: 1,
    windowless: true,
    windowless_mode: 'export',
    show: false,
  });
  const done = once(win, 'export-complete');
  assert.ok(
    win.loadFile(bundle, {
      exportOptions: {
        output_path: output,
        export_mode: 'picture',
        picture_mode: 'ui',
      },
    }),
    'UI export load failed. Check enable_export and EGL initialization.'
  );
  const [result] = await done;
  assert.ok(result.success, result.error);
  console.log('Composed UI:', output);
  check(nativeImage.createFromPath(output));
  console.log('Liquid Glass E2E passed');
}

setTimeout(() => {
  console.error('Liquid Glass E2E timed out');
  app.exit(1);
}, 20000);
run().then(
  () => app.exit(0),
  (error) => {
    console.error(error);
    app.exit(1);
  }
);
