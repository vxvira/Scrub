// Where the sidecar lives and how it is launched. Pure: the filesystem and environment are injected so it is unit-testable.
// Erasable TypeScript only.

import path from 'node:path';

export interface SidecarLaunch {
  kind: 'binary' | 'mock';
  command: string;
  args: string[];
  /** Extra environment for the child. */
  env: Record<string, string>;
  /** Human readable, for messages. */
  label: string;
}

export interface ResolveInput {
  env: Record<string, string | undefined>;
  platform: NodeJS.Platform;
  isPackaged: boolean;
  /** `process.resourcesPath` (packaged) */
  resourcesPath: string;
  /** Application directory: `<repo>/app` in development. */
  appPath: string;
  /** `process.execPath` (the electron binary; used to run the mock under ELECTRON_RUN_AS_NODE). */
  execPath: string;
  mock: boolean;
  exists: (p: string) => boolean;
}

export interface ResolveResult {
  launch: SidecarLaunch | null;
  tried: string[];
}

export function repoRootOf(appPath: string): string {
  return path.resolve(appPath, '..');
}

export function resolveSidecar(inp: ResolveInput): ResolveResult {
  const exe = inp.platform === 'win32' ? 'scrub.exe' : 'scrub';
  const tried: string[] = [];

  if (inp.mock) {
    const mockPath = path.join(inp.appPath, 'dev', 'mock-sidecar.mjs');
    tried.push(mockPath);
    if (!inp.exists(mockPath)) return { launch: null, tried };
    return {
      launch: {
        kind: 'mock',
        command: inp.execPath,
        args: [mockPath],
        env: { ELECTRON_RUN_AS_NODE: '1' },
        label: `mock sidecar (${mockPath})`,
      },
      tried,
    };
  }

  const candidates: string[] = [];
  const fromEnv = inp.env.SCRUB_BIN;
  if (fromEnv) candidates.push(fromEnv);
  if (inp.isPackaged) {
    candidates.push(path.join(inp.resourcesPath, 'bin', exe));
  } else {
    const repo = repoRootOf(inp.appPath);
    candidates.push(
      path.join(repo, 'target', 'release', exe),
      path.join(repo, 'target', 'dev', 'release', exe),
      path.join(repo, 'target', 'dev', 'debug', exe),
      path.join(repo, 'target', 'debug', exe),
    );
  }
  for (const c of candidates) {
    tried.push(c);
    if (inp.exists(c)) {
      return { launch: { kind: 'binary', command: c, args: ['serve'], env: {}, label: c }, tried };
    }
  }
  return { launch: null, tried };
}

/** Message shown when no sidecar binary could be found. */
export function missingSidecarMessage(tried: string[]): string {
  return `Could not find the scrub engine. Looked in:\n${tried.map((t) => '  ' + t).join('\n')}\n` +
    'Build it with "cargo build --release", set SCRUB_BIN, or start the app with --mock.';
}
