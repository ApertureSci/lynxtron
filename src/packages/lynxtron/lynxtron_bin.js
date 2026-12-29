import { getRuntimeExecutablePath } from './runtime-manager.js';
import runtimeArtifacts from './runtime-artifacts.cjs';

export default getRuntimeExecutablePath(runtimeArtifacts.DEFAULT_RUNTIME_VARIANT);
