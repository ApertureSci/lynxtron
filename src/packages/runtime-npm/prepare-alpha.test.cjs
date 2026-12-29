const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { pathToFileURL } = require('node:url');
const test = require('node:test');
const { prepareAlpha } = require('./prepare-alpha.cjs');

test('alpha stages exactly two pinned Release packages and an independent CLI', async t => {
  const version = '0.0.35-alpha.0';
  const root = fs.mkdtempSync(path.join(os.tmpdir(), 'lynxtron-alpha-'));
  t.after(() => fs.rmSync(root, { recursive: true, force: true }));
  const out = path.join(root, 'packages');
  assert.throws(() => prepareAlpha('0.0.35', root, out), /alpha version/);
  fs.writeFileSync(path.join(root, `lynxtron-v${version}-linux-x64.zip`), 'linux');
  assert.throws(() => prepareAlpha(version, root, out), /win32-x64.zip/);
  assert.equal(fs.existsSync(out), false);
  fs.writeFileSync(path.join(root, `lynxtron-v${version}-win32-x64.zip`), 'win32');
  prepareAlpha(version, root, out);
  assert.throws(() => prepareAlpha(version, root, out), /empty output/);
  const dir = path.join(out, 'lynxtron');
  const manifest = require(path.join(dir, 'package.json'));
  assert.equal(manifest.name, '@aperture-sci/lynxtron');
  assert.equal(manifest.lynxtronRuntimeDistribution, 'npm');
  assert.equal(manifest.publishConfig.tag, 'alpha');
  assert.deepEqual(manifest.optionalDependencies, {
    '@aperture-sci/lynxtron-runtime-linux-x64': version,
    '@aperture-sci/lynxtron-runtime-win32-x64': version,
  });
  const artifacts = require(path.join(dir, 'runtime-artifacts.cjs'));
  assert.deepEqual(artifacts.VALID_RUNTIME_VARIANTS, ['release']);
  const policy = await import(pathToFileURL(path.join(dir, 'install-policy.js')));
  assert.equal(policy.getPostinstallRuntimeOptions({}).variant, 'release');
  const paths = require(path.join(dir, 'native-paths.cjs'));
  assert.equal(paths.getRuntimeRoot(), path.join(dir, 'dist', 'release'));
  assert.throws(() => artifacts.parseRuntimeArguments(['--lynxtron-runtime=devtool']), /Invalid/);
  assert.throws(() => artifacts.getRuntimePackageName({platform:'darwin', arch:'x64'}), /not available/);
  for (const [platform, arch] of artifacts.RUNTIME_PLATFORMS) {
    const name = artifacts.getRuntimePackageName({ platform, arch });
    const runtime = path.join(out, name.split('/')[1]);
    const pkg = require(path.join(runtime, 'package.json'));
    assert.equal(pkg.name, name);
    assert.equal(pkg.version, manifest.optionalDependencies[name]);
    assert.equal(pkg.publishConfig.tag, 'alpha');
    assert.deepEqual(pkg.os, [platform]);
    assert.deepEqual(pkg.cpu, [arch]);
    assert.equal(fs.readFileSync(path.join(runtime, 'runtime.zip'), 'utf8'), platform);
  }
});
