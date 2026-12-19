// Runs scripts and notebook cells through the sidecar `run` method and routes the event stream:
// stdout/stderr -> Output panel, diagnostics -> Problems, structured outputs -> Plots panel / bus, done -> status bar.

import { bus, services, type RunDoneInfo, type RunOutput } from '../api.ts';
import { Emitter } from '../lib/disposable.ts';
import { basename, dirname } from '../lib/paths.ts';
import type { Diag } from './diagnostics.ts';

export interface StartRunParams {
  text: string;
  path?: string | null;
  mode?: 'script' | 'cell';
  session?: string;
  cellId?: string;
  cwd?: string;
  optimize?: 'fast' | 'max';
  debug?: boolean;
  /** Shown in the Output panel header; defaults to the file name. */
  label?: string;
  /** Where compile diagnostics are attached in the Problems panel (defaults to `path`). */
  diagnosticsPath?: string | null;
}

export interface RunHandle {
  readonly runId: string;
  readonly done: Promise<RunDoneInfo>;
  stop(): Promise<void>;
}

export interface ActiveRun {
  runId: string;
  label: string;
  path: string | null;
  mode: 'script' | 'cell';
  phase: string;
  startedAt: number;
  resolve: (d: RunDoneInfo) => void;
}

export type RunEvent =
  | { runId: string; event: 'run.stdout' | 'run.stderr'; text: string }
  | { runId: string; event: 'run.diagnostic'; diagnostics: Diag[] }
  | { runId: string; event: 'run.output'; output: RunOutput }
  | { runId: string; event: 'run.progress'; phase: string; message?: string }
  | { runId: string; event: 'run.done'; info: RunDoneInfo };

let counter = 0;

export class RunService {
  private active = new Map<string, ActiveRun>();
  /** Fires for every event of every run; notebook cells filter by runId. */
  readonly onDidEvent = new Emitter<RunEvent>();
  readonly onDidChangeActive = new Emitter<void>();
  lastDone: RunDoneInfo | null = null;
  lastPath: string | null = null;

  init(): void {
    const rpc = services.rpc;
    const route = <P extends { runId: string }>(name: string, fn: (p: P, run: ActiveRun) => void) =>
      rpc.on<P>(name, (p) => { const run = this.active.get(p.runId); if (run) fn(p, run); });
    // Programs built on Windows print CRLF; everything downstream (Output panel, cell outputs, copy) wants plain LF.
    route<{ runId: string; text: string }>('run.stdout', (p) => {
      const text = p.text.replace(/\r\n/g, '\n');
      services.output.channel('Run').append(text, 'stdout');
      this.onDidEvent.fire({ runId: p.runId, event: 'run.stdout', text });
    });
    route<{ runId: string; text: string }>('run.stderr', (p) => {
      const text = p.text.replace(/\r\n/g, '\n');
      services.output.channel('Run').append(text, 'stderr');
      this.onDidEvent.fire({ runId: p.runId, event: 'run.stderr', text });
    });
    route<{ runId: string; diagnostics: Diag[] }>('run.diagnostic', (p, run) => {
      const target = this.diagPath.get(p.runId) ?? run.path;
      const ch = services.output.channel('Run');
      for (const d of p.diagnostics) {
        const loc = target ? `${target}:${d.line}:${d.col}: ` : '';
        ch.appendLine(`${loc}${d.severity}${d.code ? `[${d.code}]` : ''}: ${d.message}${d.hint ? `\n    hint: ${d.hint}` : ''}`, d.severity === 'error' ? 'error' : 'stderr');
      }
      if (target) services.diagnostics.set('run', target, p.diagnostics);
      this.onDidEvent.fire({ runId: p.runId, event: 'run.diagnostic', diagnostics: p.diagnostics });
    });
    route<{ runId: string; output: RunOutput }>('run.output', (p) => {
      if (p.output.kind === 'value') services.output.channel('Run').appendLine(`${p.output.name ?? 'value'} = ${p.output.text ?? ''}`, 'info');
      bus.emit('run.output', { runId: p.runId, output: p.output });
      this.onDidEvent.fire({ runId: p.runId, event: 'run.output', output: p.output });
    });
    route<{ runId: string; phase: string; message?: string }>('run.progress', (p, run) => {
      run.phase = p.phase;
      this.onDidChangeActive.fire();
      this.onDidEvent.fire({ runId: p.runId, event: 'run.progress', phase: p.phase, ...(p.message ? { message: p.message } : {}) });
    });
    route<RunDoneInfo>('run.done', (p, run) => this.finish(run, p));
  }

  private diagPath = new Map<string, string | null>();

  isRunning(): boolean {
    return this.active.size > 0;
  }

  current(): ActiveRun | null {
    return this.active.values().next().value ?? null;
  }

  async start(p: StartRunParams): Promise<RunHandle> {
    const mode = p.mode ?? 'script';
    const runId = `r${++counter}-${Date.now().toString(36)}`;
    const label = p.label ?? (p.path ? basename(p.path) : mode === 'cell' ? 'cell' : 'untitled');
    const cfg = services.config;
    const cwdMode = cfg.get<string>('run.cwd', 'file');
    const cwd = p.cwd ?? (cwdMode === 'project' && services.workspace.root ? services.workspace.root : p.path ? dirname(p.path) : services.workspace.root ?? undefined);

    let resolveDone!: (d: RunDoneInfo) => void;
    const done = new Promise<RunDoneInfo>((r) => { resolveDone = r; });
    const run: ActiveRun = { runId, label, path: p.path ?? null, mode, phase: 'compiling', startedAt: Date.now(), resolve: resolveDone };
    this.active.set(runId, run);
    this.diagPath.set(runId, p.diagnosticsPath === undefined ? p.path ?? null : p.diagnosticsPath);
    const target = this.diagPath.get(runId);
    if (target) services.diagnostics.clear('run', target);

    const out = services.output.channel('Run');
    out.appendLine(`[${new Date().toLocaleTimeString()}] Running ${label}`, 'header');
    this.onDidChangeActive.fire();
    bus.emit('run.started', { runId, path: run.path, mode, ...(p.cellId ? { cellId: p.cellId } : {}) });

    const params: Record<string, unknown> = {
      runId, text: p.text, mode,
      optimize: p.optimize ?? cfg.get<string>('run.optimize', 'fast'),
      debug: p.debug ?? cfg.get<boolean>('run.debug', false),
    };
    if (p.path) params.path = p.path;
    if (p.session) params.session = p.session;
    if (p.cellId) params.cellId = p.cellId;
    if (cwd) params.cwd = cwd;
    try {
      await services.rpc.call('run', params);
    } catch (e) {
      this.finish(run, { runId, ok: false, exitCode: -1, ms: { compile: 0, run: 0, total: 0 }, cache: { compile: 'none', data: 'none' }, error: (e as Error).message });
    }
    return { runId, done, stop: () => this.stop(runId) };
  }

  async stop(runId?: string): Promise<void> {
    const ids = runId ? [runId] : [...this.active.keys()];
    for (const id of ids) {
      if (!this.active.has(id)) continue;
      try { await services.rpc.call('run.stop', { runId: id }); } catch { /* reported */ }
    }
  }

  private finish(run: ActiveRun, info: RunDoneInfo): void {
    if (!this.active.delete(run.runId)) return;
    this.diagPath.delete(run.runId);
    this.lastDone = info;
    this.lastPath = run.path;
    const out = services.output.channel('Run');
    const cache = `cache: compile ${info.cache?.compile ?? 'none'}, data ${info.cache?.data ?? 'none'}`;
    if (info.ok) out.appendLine(`Finished ${run.label} in ${info.ms.total} ms (compile ${info.ms.compile}, run ${info.ms.run}; ${cache})`, 'ok');
    else out.appendLine(`Failed ${run.label}${info.error ? `: ${info.error}` : ''} (exit ${info.exitCode}; ${info.ms.total} ms)`, 'error');
    run.resolve(info);
    this.onDidEvent.fire({ runId: run.runId, event: 'run.done', info });
    bus.emit('run.done', info);
    this.onDidChangeActive.fire();
  }
}
