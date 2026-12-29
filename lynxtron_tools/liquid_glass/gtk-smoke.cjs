// Copyright 2026 The Lynxtron Authors. All rights reserved.
// Licensed under the Apache License Version 2.0.

// Run with Lynxtron on an isolated Wayland or X11 display. The optional
// clipboard check replaces the current clipboard contents.
const { app, LynxWindow, clipboard, dialog, nativeImage } = require('lynxtron');
const assert = require('node:assert/strict');
const { execFileSync } = require('node:child_process');
const { once } = require('node:events');
const path = require('node:path');
const { setTimeout: delay } = require('node:timers/promises');

const fixtures = path.resolve(__dirname, '../../src/spec');
const bundle = path.join(fixtures, 'case/lynx-card/dist/liquid-glass.lynx.bundle');
const softwareRendering = process.env.GTK_TEST_SOFTWARE === '1';
const mixed = process.env.GTK_TEST_MIXED === '1';
const checkPixels = process.env.GTK_TEST_PIXELS === '1';
const cycles = Number(process.env.GTK_TEST_CYCLES || 0);
assert.ok(Number.isSafeInteger(cycles) && cycles >= 0 && cycles <= 1000);

async function open(title, parent) {
  const win = new LynxWindow({
    width: 512, height: 808, show: false, title,
    frame: !parent && !checkPixels,
    softwareRendering: mixed && parent ? !softwareRendering : softwareRendering,
    ...(parent ? { parent } : {}),
  });
  win.on('paint', () => assert.fail('native frames must stay out of JS'));
  assert.equal(win.isVisible(), false);
  assert.equal(win.getTitle(), title);
  win.setContentSize(530, 810);
  assert.deepEqual(win.getContentSize(), [530, 810]);
  const layout = once(win, 'on-first-screen');
  assert.ok(win.loadFile(bundle));
  assert.equal(win.isVisible(), false, 'realizing GL must not show a window');
  win.show();
  await layout;
  assert.ok(win.isVisible());
  assert.equal(win.sendPointerEvent({ type: 'down', x: 5, y: 5 }), false);
  if (checkPixels) await checkNativePixels(title);
  return win;
}

// Optional integration check on an isolated Xvfb display at 1x. Sample the
// actual GTK window after presentation, including blit orientation and tint.
async function checkNativePixels(title) {
  assert.equal(process.env.GDK_BACKEND, 'x11');
  const samples = [40, 88, 208, 376];
  const target = [102, 255, 133, 179];
  let green;
  for (let attempt = 0; attempt < 20; ++attempt) {
    await delay(50);
    const row = execFileSync('magick', [
      'import', '-window', title, '-crop', '400x1+0+68', '-depth', '8', 'rgb:-',
    ], { timeout: 3000 });
    assert.equal(row.length, 400 * 3);
    green = samples.map(x => row[x * 3 + 1]);
    if (green.every((value, i) => Math.abs(value - target[i]) <= 5)) {
      console.log('GTK glass pixels passed', title, green);
      return;
    }
  }
  assert.fail(`Unexpected glass pixels in ${title}: ${green}`);
}

function checkClipboard() {
  const text = 'Lynxtron 玻璃';
  const html = `<b>${text}</b>`;
  const image = nativeImage.createFromPath(path.join(fixtures, 'fixtures/assets/logo.png'));
  assert.ok(!image.isEmpty());
  clipboard.write({ text, html, image });
  assert.equal(clipboard.readText(), text);
  assert.ok(clipboard.readHTML().includes(html));
  assert.deepEqual(clipboard.readImage().getSize(), image.getSize());
  for (const type of ['text/plain', 'text/html', 'image/png']) {
    assert.ok(clipboard.availableFormats().includes(type), type);
  }
  clipboard.clear();
  assert.equal(clipboard.readText(), '');
}

async function checkOffscreen() {
  const win = new LynxWindow({
    width: 512, height: 808, windowless: true, softwareRendering: true,
    deviceScaleFactor: 1,
  });
  const paint = once(win, 'paint');
  assert.ok(win.loadFile(bundle));
  const [frame] = await paint;
  const green = (x, y) => frame.pixels[frame.stride * y + x * 4 + 1];
  assert.equal(green(88, 68), 255, 'windowless foreground marker');
  assert.ok(Math.abs(green(208, 68) - 133) <= 5, 'windowless 50% glass');
  // Destroy directly from the first paint, with frame timing work pending.
  win.destroy();
  assert.ok(win.isDestroyed());
}

async function checkTeardown() {
  // Exercise destruction of the last GL program on the per-view raster thread.
  // No mapped window or explicit app shutdown is needed to trigger the race.
  for (let i = 0; i < cycles; ++i) {
    const win = new LynxWindow({ width: 512, height: 808, show: false, softwareRendering });
    const layout = once(win, 'on-first-screen');
    assert.ok(win.loadFile(bundle));
    await layout;
    await delay(50);
    win.destroy();
    assert.ok(win.isDestroyed());
  }
}

async function run() {
  await app.whenReady();
  if (!process.env.WAYLAND_DISPLAY && !process.env.DISPLAY) {
    assert.throws(() => new LynxWindow(), /windowless: true/);
    for (let i = 0; i < Math.max(1, cycles); ++i) await checkOffscreen();
    console.log('No-display check passed');
    return;
  }
  await checkTeardown();
  if (process.env.GTK_TEST_HIDDEN_ONLY === '1') {
    assert.ok(cycles > 0);
    console.log('Hidden GTK teardown passed', { softwareRendering, cycles });
    return;
  }
  const main = await open('GTK glass');
  if (mixed) {
    await delay(250);
    for (let i = 0; i < Math.max(1, cycles); ++i) await checkOffscreen();
  }
  const child = await open('GTK child', main);
  assert.equal(child.getParentWindow().id, main.id);
  if (process.env.GTK_TEST_CLIPBOARD === '1') checkClipboard();
  const controller = new AbortController();
  const response = dialog.showMessageBox(child, {
    message: 'GTK dialog', signal: controller.signal,
    buttons: ['OK', 'Cancel'], cancelId: 1,
    checkboxLabel: 'Remember', checkboxChecked: true,
  });
  await delay(250);
  controller.abort();
  assert.deepEqual(await response, { response: 1, checkboxChecked: true });
  child.once('close', event => event.preventDefault());
  child.close();
  assert.ok(!child.isDestroyed());
  const closed = once(child, 'closed');
  child.close();
  await closed;
  assert.ok(child.isDestroyed());
  main.hide();
  assert.equal(main.isVisible(), false);
  main.show();
  main.setTitle('GTK restored');
  assert.equal(main.getTitle(), 'GTK restored');
  await delay(250);
  const done = once(main, 'closed');
  main.destroy();
  await done;
  assert.ok(main.isDestroyed());
  console.log('GTK smoke passed', { softwareRendering, mixed, cycles });
}

app.on('window-all-closed', () => {});
setTimeout(() => {
  console.error('GTK smoke timed out');
  app.exit(1);
}, 20000 + 1000 * cycles);
run().then(() => app.quit(), error => {
  console.error(error);
  app.exit(1);
});
