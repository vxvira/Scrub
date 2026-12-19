// Configuration as owned by the sidecar (it parses/writes all TOML). `config.load` returns the merged result; `set`
// patches the global or project scrub.toml through `config.save` and reloads.

import { Emitter } from '../lib/disposable.ts';
import type { BindingDef } from '../lib/keybinding-core.ts';
import type { RawTheme } from '../theme/resolve.ts';
import { bus, services } from '../api.ts';

export interface ConfigFiles {
  globalToml: string;
  themesToml: string;
  keybindings: string;
  chartsDirs: string[];
  themesDirs: string[];
}

export interface ConfigData {
  config: Record<string, any>;
  themes: Record<string, RawTheme>;
  keybindings: BindingDef[];
  snippets: Record<string, unknown>;
  files: ConfigFiles;
  errors: Array<{ file: string; message: string }>;
}

/** Builds `{a: {b: value}}` from `a.b`. */
export function nestedPatch(path: string, value: unknown): Record<string, unknown> {
  const parts = path.split('.');
  const root: Record<string, unknown> = {};
  let cur = root;
  parts.forEach((p, i) => {
    if (i === parts.length - 1) cur[p] = value;
    else { const next: Record<string, unknown> = {}; cur[p] = next; cur = next; }
  });
  return root;
}

export class ConfigService {
  data: ConfigData | null = null;
  readonly onDidChange = new Emitter<void>();
  private projectDir: string | null = null;

  async load(projectDir?: string | null): Promise<void> {
    if (projectDir !== undefined) this.projectDir = projectDir;
    // a folder on a host does not exist on this device: the settings are this device's own
    const d = await services.rpc.call<ConfigData>('config.load', this.projectDir && !services.sync?.remote ? { projectDir: this.projectDir } : {});
    this.data = d;
    for (const e of d.errors ?? []) services.notifications.warn(`Config problem in ${e.file}: ${e.message}`, { id: `config:${e.file}` });
    this.onDidChange.fire();
    bus.emit('config.changed', {});
  }

  get<T>(path: string, fallback: T): T {
    let cur: any = this.data?.config;
    for (const p of path.split('.')) {
      if (cur === undefined || cur === null || typeof cur !== 'object') return fallback;
      cur = cur[p];
    }
    return cur === undefined || cur === null ? fallback : (cur as T);
  }

  async set(path: string, value: unknown, scope: 'global' | 'project' = 'global'): Promise<void> {
    const params: Record<string, unknown> = { scope, patch: nestedPatch(path, value) };
    if (scope === 'project') {
      if (!this.projectDir) throw new Error('No folder is open, so there is no project scrub.toml.');
      params.projectDir = this.projectDir;
    }
    await services.rpc.call('config.save', params);
    await this.load();
  }

  files(): ConfigFiles | null {
    return this.data?.files ?? null;
  }

  themes(): Record<string, RawTheme> {
    return this.data?.themes ?? {};
  }
}
