// What is shown under a cell: streamed text, structured outputs, compile diagnostics and the run summary. Pure state
// handling for the events of one run (docs/PROTOCOL.md "run events").

export interface Diag {
  line: number;
  col: number;
  endLine: number;
  endCol: number;
  severity: 'error' | 'warning' | 'info';
  code: string;
  message: string;
  hint?: string;
}

export interface OutputPayload {
  kind: string;
  title?: string;
  file?: string;
  name?: string;
  text?: string;
  rows?: number;
  cols?: number;
  [key: string]: unknown;
}

export type OutItem =
  | { t: 'text'; stream: 'stdout' | 'stderr'; text: string }
  | { t: 'output'; output: OutputPayload; runId?: string };

export interface DoneInfo {
  ok: boolean;
  exitCode: number;
  ms: { compile: number; run: number; total: number };
  cache: { compile: string; data: string };
  error?: string;
}

export type RunStatus = 'idle' | 'queued' | 'running' | 'ok' | 'error' | 'stopped';

export interface CellRunState {
  status: RunStatus;
  phase: string;
  items: OutItem[];
  diagnostics: Diag[];
  done: DoneInfo | null;
  /** A variable this cell uses changed type in a later run. */
  stale: boolean;
  /** The source changed after the last run. */
  modified: boolean;
  /** Runs finished since the notebook opened; 0 means never run. */
  runs: number;
  /** Order of the last run in this session (shown as `[3]`), or null. */
  order: number | null;
  startedAt: number | null;
  collapsed: boolean;
}

export function emptyState(): CellRunState {
  return { status: 'idle', phase: '', items: [], diagnostics: [], done: null, stale: false, modified: false, runs: 0, order: null, startedAt: null, collapsed: false };
}

/** Appends streamed text, merging with the previous chunk of the same stream. Returns the changed item. */
export function appendText(items: OutItem[], stream: 'stdout' | 'stderr', text: string): OutItem {
  const last = items[items.length - 1];
  if (last && last.t === 'text' && last.stream === stream) {
    last.text += text;
    return last;
  }
  const item: OutItem = { t: 'text', stream, text };
  items.push(item);
  return item;
}

/** Marks the start of a run: outputs and diagnostics are cleared. */
export function beginRun(st: CellRunState, now: number): void {
  st.status = 'running';
  st.phase = 'compiling';
  st.items = [];
  st.diagnostics = [];
  st.done = null;
  st.stale = false;
  st.modified = false;
  st.startedAt = now;
}

export function finishRun(st: CellRunState, info: DoneInfo, order: number): void {
  st.done = info;
  st.runs++;
  st.order = order;
  st.status = info.ok ? 'ok' : info.exitCode === 130 || info.error === 'stopped' ? 'stopped' : 'error';
  st.phase = '';
  st.startedAt = null;
}

/** One line for the cell footer: `124 ms  compile hit  data miss`. */
export function summaryParts(info: DoneInfo): { ms: number; compile: string; data: string } {
  return { ms: info.ms?.total ?? 0, compile: info.cache?.compile ?? 'none', data: info.cache?.data ?? 'none' };
}

/** True when the whole run was served from caches (nothing was compiled and no data was parsed). */
export function fromCache(info: DoneInfo | null): boolean {
  if (!info || !info.ok) return false;
  return info.cache?.compile === 'hit' && info.cache?.data !== 'miss';
}

export function errorDiagnostics(d: readonly Diag[]): Diag[] {
  return d.filter((x) => x.severity === 'error');
}

/** Text of the first lines of a long text, for the collapsed view. */
export function collapseText(text: string, maxLines: number): { shown: string; hidden: number } {
  const lines = text.split('\n');
  if (lines.length <= maxLines) return { shown: text, hidden: 0 };
  return { shown: lines.slice(0, maxLines).join('\n'), hidden: lines.length - maxLines };
}

/** Removes ANSI escape sequences (colors, cursor moves) so output is plain monospace text. */
export function stripAnsi(text: string): string {
  // eslint-disable-next-line no-control-regex
  return text.replace(/\u001b\[[0-9;?]*[ -\/]*[@-~]|\u001b\][^\u0007\u001b]*(?:\u0007|\u001b\\)|\u001b[@-Z\\-_]/g, '');
}
