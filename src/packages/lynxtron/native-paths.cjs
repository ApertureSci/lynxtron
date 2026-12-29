const path = require('node:path');
const { DEFAULT_RUNTIME_VARIANT, getRuntimeExecutableRelativePath, normalizeRuntimeVariant } = require('./runtime-artifacts.cjs');

const packageRoot = __dirname;
const distRoot = path.join(packageRoot, 'dist');

function getRuntimeRoot(variant = DEFAULT_RUNTIME_VARIANT) {
  return path.join(distRoot, normalizeRuntimeVariant(variant));
}

function getExecutablePath(variant) {
  return path.join(getRuntimeRoot(variant), getRuntimeExecutableRelativePath(process.platform));
}

const executablePath = getExecutablePath();

const dllPath =
  process.platform === 'win32'
    ? path.join(getRuntimeRoot(), 'lynxtron.dll')
    : undefined;

const importLibraryPath =
  process.platform === 'win32'
    ? path.join(getRuntimeRoot(), 'lynxtron.dll.lib')
    : undefined;

module.exports = {
  packageRoot,
  distRoot,
  getRuntimeRoot,
  getExecutablePath,
  executablePath,
  dllPath,
  importLibraryPath,
};
