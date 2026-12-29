// Copyright 2026 The Lynxtron Authors. All rights reserved.
// Licensed under the Apache License Version 2.0.
const { app, LynxWindow } = require('lynxtron');
const assert = require('node:assert/strict');
const { once } = require('node:events');
const fs = require('node:fs');
const path = require('node:path');
const { setTimeout: delay } = require('node:timers/promises');

async function run() {
  await app.whenReady();
  const bundle = path.resolve(
    __dirname, '../../src/spec/case/lynx-card/dist/liquid-glass.lynx.bundle'
  );
  // Hosted VMs may lack a Metal or D3D device. Exercise the native window
  // and the shared software renderer without requiring GPU passthrough.
  const win = new LynxWindow({
    width: 512, height: 808, show: false, frame: false, softwareRendering: true,
  });
  assert.equal(win.isVisible(), false);
  const ready = once(win, 'on-first-screen');
  const failure = once(win, 'receive-lynx-window-error').then(args => {
    throw new Error(`Lynx load failed: ${args.slice(-2).join(' ')}`);
  });
  assert.ok(win.loadFile(bundle));
  win.show();
  await Promise.race([ready.then(() => delay(250)), failure]);
  assert.ok(win.isVisible());
  const closed = once(win, 'closed');
  win.destroy();
  await closed;
  assert.ok(win.isDestroyed());
  fs.writeFileSync(process.env.LYNXTRON_SMOKE_RESULT, `${process.platform}-${process.arch}`);
}

app.on('window-all-closed', () => {});
setTimeout(() => {
  console.error('Liquid Glass window timed out');
  app.exit(1);
}, 30000);
run().then(() => app.quit(), error => {
  console.error(error);
  app.exit(1);
});
