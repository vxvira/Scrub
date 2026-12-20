// The settings the Settings editor offers. `toml` settings live in scrub.toml (docs/FORMATS.md section 2); `app`
// settings are local to this installation (localStorage) and never written to scrub.toml.

export type SettingType = 'bool' | 'enum' | 'number' | 'string' | 'list';

export interface SettingDef {
  /** Dotted scrub.toml key ("ui.font_size"), or the local preference name for `app` settings. */
  key: string;
  store: 'toml' | 'app';
  group: string;
  label: string;
  description: string;
  type: SettingType;
  default: unknown;
  options?: readonly string[];
  /** Enum choices computed at render time (themes). */
  dynamicOptions?: 'themes';
  min?: number;
  max?: number;
  /** Takes effect only after the next run / restart. */
  note?: string;
}

export const SETTINGS: readonly SettingDef[] = [
  { key: 'ui.theme', store: 'toml', group: 'Appearance', label: 'Color Theme', description: 'The workbench and editor color theme.', type: 'enum', default: 'Scrub Dark', dynamicOptions: 'themes' },
  { key: 'ui.font', store: 'toml', group: 'Appearance', label: 'Editor Font', description: 'Font family of the editor and terminal.', type: 'string', default: 'Cascadia Code' },
  { key: 'ui.font_size', store: 'toml', group: 'Appearance', label: 'Editor Font Size', description: 'Font size in pixels.', type: 'number', default: 14, min: 8, max: 40 },
  { key: 'ui.minimap', store: 'toml', group: 'Appearance', label: 'Minimap', description: 'Show the minimap at the right edge of the editor.', type: 'bool', default: true },
  { key: 'ui.word_wrap', store: 'toml', group: 'Appearance', label: 'Word Wrap', description: 'Wrap long lines in the editor.', type: 'bool', default: false },

  { key: 'pref.formatOnSave', store: 'app', group: 'Editor', label: 'Format on Save', description: 'Run the Scrub formatter when saving .scrub files.', type: 'bool', default: false },
  { key: 'pref.maxFileMb', store: 'app', group: 'Editor', label: 'Largest Openable File (MB)', description: 'Bigger files are not opened in the text editor.', type: 'number', default: 16, min: 1, max: 256 },

  { key: 'run.optimize', store: 'toml', group: 'Run', label: 'Optimization', description: 'fast compiles quickly (-O1); max produces the fastest program (-O3 -march=native).', type: 'enum', default: 'fast', options: ['fast', 'max'] },
  { key: 'run.debug', store: 'toml', group: 'Run', label: 'Debug Build', description: 'Include debug information and runtime checks.', type: 'bool', default: false },
  { key: 'run.max_branch_depth', store: 'toml', group: 'Run', label: 'Maximum Branch Depth', description: 'Deepest nesting of branch statements before a run stops.', type: 'number', default: 8, min: 1, max: 64 },
  { key: 'run.max_jumps', store: 'toml', group: 'Run', label: 'Maximum Jumps', description: 'A run stops with an error after this many jumps (guards against endless loops).', type: 'number', default: 100000000, min: 1 },
  { key: 'run.cwd', store: 'toml', group: 'Run', label: 'Working Directory', description: 'Relative paths in a script resolve against the script folder or the project folder.', type: 'enum', default: 'file', options: ['file', 'project'] },

  { key: 'cache.enabled', store: 'toml', group: 'Cache', label: 'Enable Cache', description: 'Master switch for all caches.', type: 'bool', default: true },
  { key: 'cache.dir', store: 'toml', group: 'Cache', label: 'Cache Folder', description: '"auto" uses the platform cache folder.', type: 'string', default: 'auto' },
  { key: 'cache.max_size', store: 'toml', group: 'Cache', label: 'Maximum Cache Size', description: 'For example "10 GB". Oldest entries are evicted first.', type: 'string', default: '10 GB' },
  { key: 'cache.compile', store: 'toml', group: 'Cache', label: 'Cache Compiled Programs', description: 'Reuse the compiled program when the script did not change.', type: 'bool', default: true },
  { key: 'cache.data', store: 'toml', group: 'Cache', label: 'Cache Loaded Data', description: 'Keep a memory-mappable columnar copy of loaded files.', type: 'bool', default: true },
  { key: 'cache.results', store: 'toml', group: 'Cache', label: 'Cache Results', description: 'Reuse results of unchanged runs.', type: 'bool', default: true },

  { key: 'plots.window_rows', store: 'toml', group: 'Plots', label: 'Windowed Plot Threshold (rows)', description: 'Line, step, area, band, equity, candles, ohlc and volume layers with at least this many rows are read window by window while you pan and zoom, instead of whole. 0 turns it off.', type: 'number', default: 100000, min: 0, note: 'Plots with compress_gaps always load whole.' },

  { key: 'terminal.shell', store: 'toml', group: 'Terminal', label: 'Shell', description: '"auto" prefers Git Bash if installed, else the system shell. Or give a path.', type: 'string', default: 'auto', note: 'Applies to new terminals.' },
  { key: 'terminal.args', store: 'toml', group: 'Terminal', label: 'Shell Arguments', description: 'One argument per line.', type: 'list', default: [], note: 'Applies to new terminals.' },

  { key: 'python.exe', store: 'toml', group: 'Python', label: 'Python Executable', description: '"auto" finds the py launcher or python on PATH.', type: 'string', default: 'auto' },
  { key: 'python.paths', store: 'toml', group: 'Python', label: 'Extra Module Paths', description: 'Added to sys.path, one per line.', type: 'list', default: [] },
  { key: 'python.tables_as', store: 'toml', group: 'Python', label: 'Tables Passed As', description: 'How tables reach Python code.', type: 'enum', default: 'dict', options: ['dict', 'pandas', 'numpy'] },

  { key: 'toolchain.cxx', store: 'toml', group: 'Toolchain', label: 'C++ Compiler', description: 'auto, zig, clang, gcc, msvc, or a path to a compiler.', type: 'string', default: 'auto' },
  { key: 'toolchain.zig_version', store: 'toml', group: 'Toolchain', label: 'Zig Version', description: 'The pinned zig release downloaded by "Install Toolchain".', type: 'string', default: '0.17.1' },
];

export function matchesFilter(s: SettingDef, filter: string): boolean {
  const f = filter.trim().toLowerCase();
  if (!f) return true;
  return `${s.key} ${s.label} ${s.description} ${s.group}`.toLowerCase().includes(f);
}

/** "a, b" or one per line -> list. */
export function parseList(text: string): string[] {
  return text.split(/\r?\n/).map((l) => l.trim()).filter(Boolean);
}

export function coerceNumber(text: string, def: SettingDef): number | null {
  const n = Number(text.replace(/_/g, ''));
  if (!Number.isFinite(n)) return null;
  if (def.min !== undefined && n < def.min) return null;
  if (def.max !== undefined && n > def.max) return null;
  return n;
}
