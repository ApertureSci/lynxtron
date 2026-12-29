// Stage the fork outside the source tree so the workspace and upstream release
// workflow keep their original package names and DevTool defaults.
const fs = require('node:fs');
const path = require('node:path');
const { prepare } = require('./prepare.cjs');
const framework = require('../lynxtron/package.json');

const name = '@aperture-sci/lynxtron';
const repository = { type: 'git', url: 'git+https://github.com/ApertureSci/lynxtron.git' };
const platforms = [['linux', 'x64'], ['win32', 'x64']];
const variants = ['release'];

function prepareAlpha(version, artifactsDirectory, outputDirectory) {
  if (!/^\d+\.\d+\.\d+-alpha\.(0|[1-9]\d*)$/.test(version)) {
    throw new Error('Expected an alpha version, e.g. 0.0.35-alpha.0');
  }
  if (fs.existsSync(outputDirectory) && fs.readdirSync(outputDirectory).length) {
    throw new Error('Use an empty output directory for each release');
  }
  const runtimes = prepare({
    version, artifactsDirectory, outputDirectory, platforms, variants,
    frameworkName: name, repository, tag: 'alpha',
  });
  const directory = path.join(outputDirectory, 'lynxtron');
  fs.mkdirSync(directory);
  for (const file of framework.files) {
    if (file === 'package.json' || file === 'README.md') continue;
    fs.cpSync(path.join(__dirname, '../lynxtron', file), path.join(directory, file), { recursive: true });
  }
  fs.copyFileSync(path.join(__dirname, 'alpha.md'), path.join(directory, 'README.md'));
  fs.copyFileSync(path.resolve(__dirname, '../../../LICENSE'), path.join(directory, 'LICENSE'));
  const manifest = {
    ...framework, name, version, repository,
    license: 'ISC AND Apache-2.0',
    description: 'Lynxtron with Liquid Glass for Linux GTK4 and Windows x64',
    scripts: { postinstall: framework.scripts.postinstall },
    os: platforms.map(([platform]) => platform),
    cpu: ['x64'],
    lynxtronRuntimeDistribution: 'npm',
    lynxtronRuntimeVariants: variants,
    optionalDependencies: Object.fromEntries(runtimes.map(pkg => [pkg.name, version])),
    publishConfig: { access: 'public', tag: 'alpha' },
  };
  delete manifest.devDependencies;
  fs.writeFileSync(path.join(directory, 'package.json'), JSON.stringify(manifest, null, 2) + '\n');
}

module.exports = { prepareAlpha };
if (require.main === module) {
  if (process.argv.length !== 5) {
    throw new Error('Usage: node prepare-alpha.cjs VERSION ARTIFACTS_DIRECTORY OUTPUT_DIRECTORY');
  }
  prepareAlpha(...process.argv.slice(2));
}
