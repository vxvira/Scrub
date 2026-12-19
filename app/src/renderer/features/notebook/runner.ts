// Executes the cells of one notebook in its own sidecar session: a sequential queue, per-cell output state, interrupt,
// restart and type-change staleness. The sidecar protocol is docs/PROTOCOL.md ("run", "run.stop", "session.*").

import { Emitter, type Disposable } from '../../lib/disposable.ts';
import { basename } from '../../lib/paths.ts';
import { errMessage } from '../common/files.ts';
import { api, rpc } from '../host.ts';
import { normalizeSessionVars } from '../data/vars-model.ts';
import type { NotebookModel } from './model.ts';
import {
  appendText, beginRun, emptyState, finishRun, type CellRunState, type DoneInfo, type OutItem, type OutputPayload, type Diag,
} from './outputs-model.ts';
import { CellQueue, planRun, type CellRunResult, type RunScope } from './queue.ts';
import { sessions, type ScratchResult } from './sessions.ts';
import { changedTypes, staleCells, varTypeMap } from './stale.ts';

export type CellEvent =
  | { id: string; kind: 'status' | 'cleared' | 'stale' | 'modified' }
  | { id: string; kind: 'text'; item: OutItem }
  | { id: string; kind: 'output'; item: OutItem }
  | { id: string; kind: 'diag' };

export type Kernel = 'idle' | 'busy' | 'restarting';

interface ScratchJob {
  text: string;
  resolve: (r: ScratchResult) => void;
}

let sessionCounter = 0;

function hash(s: string): string {
  let h = 5381;
  for (let i = 0; i < s.length; i++) h = ((h << 5) + h + s.charCodeAt(i)) | 0;
  return (h >>> 0).toString(36);
}

export class NotebookRunner implements Disposable {
  readonly session: string;
  readonly states = new Map<string, CellRunState>();
  readonly onDidChangeCell = new Emitter<CellEvent>();
  readonly onDidChangeKernel = new Emitter<void>();
  readonly queue: CellQueue;
  kernel: Kernel = 'idle';
  /** Summary of the most recent finished run, for the toolbar. */
  lastDone: DoneInfo | null = null;
  private order = 0;
  private vars: Map<string, string> | null = null;
  private readonly runToTarget = new Map<string, { cell?: string; scratch?: string }>();
  private activeRunId: string | null = null;
  private stopRequested = false;
  private scratchJobs = new Map<string, ScratchJob>();
  private scratchOut = new Map<string, ScratchResult>();
  private scratchCounter = 0;
  private readonly subs: Disposable[] = [];
  private disposed = false;
  private readonly path: string;
  private readonly model: NotebookModel;

  constructor(path: string, model: NotebookModel) {
    this.path = path;
    this.model = model;
    this.session = `nb-${hash(path)}-${(++sessionCounter).toString(36)}${Math.random().toString(36).slice(2, 6)}`;
    this.queue = new CellQueue((id) => this.exec(id), () => this.stopActive());
    this.subs.push(this.queue.onDidChange.event(() => this.syncQueueStatus()));
    this.subs.push(api().services.runs.onDidEvent.event((e) => this.onRunEvent(e as RunEvt)));
    this.subs.push(api().bus.on('sidecar.restarted', () => this.onEngineRestarted()));
    sessions.add({ id: this.session, path, scratch: (text) => this.scratch(text) });
  }

  // ------------------------------------------------------------------ state

  state(id: string): CellRunState {
    let s = this.states.get(id);
    if (!s) { s = emptyState(); this.states.set(id, s); }
    return s;
  }

  hasRun(id: string): boolean {
    return (this.states.get(id)?.runs ?? 0) > 0;
  }

  private setKernel(k: Kernel): void {
    if (this.kernel === k) return;
    this.kernel = k;
    this.onDidChangeKernel.fire();
  }

  private syncQueueStatus(): void {
    if (this.kernel !== 'restarting') this.setKernel(this.queue.busy ? 'busy' : 'idle');
    for (const id of this.queue.pending) {
      if (!this.model.get(id)) continue; // a scratch program of the Variables view, not a cell
      const s = this.state(id);
      if (s.status !== 'queued') { s.status = 'queued'; this.onDidChangeCell.fire({ id, kind: 'status' }); }
    }
  }

  // ------------------------------------------------------------------ running

  run(ids: readonly string[]): void {
    if (this.disposed || ids.length === 0) return;
    this.queue.enqueue(ids);
  }

  runScope(scope: RunScope, index: number): string[] {
    const ids = planRun(this.model.cells, scope, index);
    this.run(ids);
    return ids;
  }

  private async exec(id: string): Promise<CellRunResult> {
    const job = this.scratchJobs.get(id);
    if (job) return this.execScratch(id, job);
    const cell = this.model.get(id);
    if (!cell || cell.type !== 'code') return { ok: true };
    const st = this.state(id);
    beginRun(st, Date.now());
    this.stopRequested = false;
    this.onDidChangeCell.fire({ id, kind: 'cleared' });
    this.onDidChangeCell.fire({ id, kind: 'status' });
    const index = this.model.indexOf(id);
    let info: DoneInfo;
    try {
      const { runId, done } = await this.startRun(cell.source, String(index), `${basename(this.path)} cell ${index + 1}`, { cell: id });
      this.activeRunId = runId;
      info = await done;
    } catch (e) {
      info = { ok: false, exitCode: -1, ms: { compile: 0, run: 0, total: 0 }, cache: { compile: 'none', data: 'none' }, error: errMessage(e) };
    } finally {
      this.activeRunId = null;
    }
    const stopped = this.stopRequested;
    this.stopRequested = false;
    finishRun(st, info, ++this.order);
    if (stopped) st.status = 'stopped';
    this.lastDone = info;
    st.modified = false;
    this.onDidChangeCell.fire({ id, kind: 'status' });
    await this.afterRun(id);
    this.onDidChangeKernel.fire();
    return stopped ? { ok: false, stopped: true } : { ok: info.ok };
  }

  /**
   * Starts a cell program. The run id is read from `run.started`, which the run service emits synchronously inside
   * `start()`, so events of the run can be attributed from the very first one.
   */
  private async startRun(text: string, cellId: string, label: string, target: { cell?: string; scratch?: string }): Promise<{ runId: string; done: Promise<DoneInfo> }> {
    const { bus, services } = api();
    const early: { id: string | null } = { id: null };
    const sub = bus.on('run.started', (e) => { if (early.id === null) early.id = e.runId; });
    const started = services.runs.start({ text, path: this.path, mode: 'cell', session: this.session, cellId, label, diagnosticsPath: null });
    sub.dispose();
    if (early.id !== null) {
      this.runToTarget.set(early.id, target);
      if (target.cell) this.activeRunId = early.id;
    }
    const handle = await started;
    this.runToTarget.set(handle.runId, target);
    const done = handle.done.then((d) => { this.runToTarget.delete(handle.runId); return d as DoneInfo; });
    return { runId: handle.runId, done };
  }

  private onRunEvent(e: RunEvt): void {
    const t = this.runToTarget.get(e.runId);
    if (!t) return;
    if (t.scratch) { this.onScratchEvent(t.scratch, e); return; }
    const id = t.cell!;
    const st = this.states.get(id);
    if (!st) return;
    switch (e.event) {
      case 'run.stdout':
      case 'run.stderr': {
        const item = appendText(st.items, e.event === 'run.stdout' ? 'stdout' : 'stderr', e.text);
        this.onDidChangeCell.fire({ id, kind: 'text', item });
        break;
      }
      case 'run.output': {
        const item: OutItem = { t: 'output', output: e.output as OutputPayload, runId: e.runId };
        st.items.push(item);
        this.onDidChangeCell.fire({ id, kind: 'output', item });
        break;
      }
      case 'run.diagnostic':
        st.diagnostics.push(...(e.diagnostics as Diag[]));
        this.onDidChangeCell.fire({ id, kind: 'diag' });
        break;
      case 'run.progress':
        st.phase = e.phase;
        this.onDidChangeCell.fire({ id, kind: 'status' });
        break;
      default:
        break;
    }
  }

  // ------------------------------------------------------------------ after a run: variables and staleness

  private async afterRun(id: string): Promise<void> {
    try {
      const raw = await rpc('session.vars', { session: this.session }, true);
      const next = normalizeSessionVars(raw).vars;
      const changed = changedTypes(this.vars, next);
      this.vars = varTypeMap(next);
      if (changed.length) {
        const stale = staleCells(this.model.cells, changed, id, (cid) => this.hasRun(cid));
        for (const sid of stale) {
          const s = this.state(sid);
          if (!s.stale) { s.stale = true; this.onDidChangeCell.fire({ id: sid, kind: 'stale' }); }
        }
      }
    } catch {
      /* the session may not exist yet (first run failed to compile): nothing to compare */
    }
    sessions.runFinished(this.session);
  }

  // ------------------------------------------------------------------ control

  private stopActive(): void {
    this.stopRequested = true;
    const id = this.activeRunId;
    if (id) void api().services.runs.stop(id);
  }

  /** Stops the running cell and drops everything queued. */
  interrupt(): void {
    this.queue.stop(true);
  }

  /** Drops the session state (variables, datasets): every cell has to run again. */
  async restart(): Promise<void> {
    this.setKernel('restarting');
    this.queue.stop(true);
    await this.queue.idle();
    try {
      await rpc('session.reset', { session: this.session });
    } finally {
      this.vars = null;
      this.order = 0;
      for (const [id, s] of this.states) {
        s.runs = 0;
        s.order = null;
        s.stale = false;
        s.status = 'idle';
        this.onDidChangeCell.fire({ id, kind: 'status' });
      }
      this.lastDone = null;
      this.setKernel('idle');
      sessions.runFinished(this.session);
    }
  }

  private onEngineRestarted(): void {
    this.vars = null;
    for (const [id, s] of this.states) {
      if (s.runs > 0 && !s.stale) { s.stale = true; this.onDidChangeCell.fire({ id, kind: 'stale' }); }
    }
  }

  clearOutputs(): void {
    for (const [id, s] of this.states) {
      if (s.status === 'running') continue;
      s.items = [];
      s.diagnostics = [];
      s.done = null;
      s.status = this.queue.state(id) === 'queued' ? 'queued' : 'idle';
      this.onDidChangeCell.fire({ id, kind: 'cleared' });
    }
  }

  clearCell(id: string): void {
    const s = this.states.get(id);
    if (!s || s.status === 'running') return;
    s.items = [];
    s.diagnostics = [];
    s.done = null;
    s.status = 'idle';
    this.onDidChangeCell.fire({ id, kind: 'cleared' });
  }

  /** The source of a cell changed: its outputs now describe older text. */
  markModified(id: string): void {
    const s = this.states.get(id);
    if (!s || s.runs === 0 || s.modified) return;
    s.modified = true;
    this.onDidChangeCell.fire({ id, kind: 'modified' });
  }

  forget(id: string): void {
    this.queue.remove(id);
    this.states.delete(id);
  }

  // ------------------------------------------------------------------ scratch programs (variable inspector)

  /** Runs `text` in the session between cells and reports what it printed and produced. */
  scratch(text: string): Promise<ScratchResult> {
    return new Promise((resolve) => {
      const id = `__scratch${++this.scratchCounter}`;
      this.scratchJobs.set(id, { text, resolve });
      this.queue.enqueue([id]);
    });
  }

  private async execScratch(id: string, job: ScratchJob): Promise<CellRunResult> {
    this.scratchJobs.delete(id);
    const out: ScratchResult = { ok: false, outputs: [], text: '' };
    this.scratchOut.set(id, out);
    try {
      const { done } = await this.startRun(job.text, id, 'variable', { scratch: id });
      const info = await done;
      out.ok = info.ok;
      if (!info.ok) out.error = info.error ?? 'failed';
    } catch (e) {
      out.error = errMessage(e);
    }
    this.scratchOut.delete(id);
    job.resolve(out);
    return { ok: out.ok };
  }

  private onScratchEvent(id: string, e: RunEvt): void {
    const out = this.scratchOut.get(id);
    if (!out) return;
    if (e.event === 'run.stdout' || e.event === 'run.stderr') out.text += e.text;
    else if (e.event === 'run.output') out.outputs.push(e.output as ScratchResult['outputs'][number]);
    else if (e.event === 'run.diagnostic') { const d = (e.diagnostics as Diag[]).find((x) => x.severity === 'error'); if (d && !out.error) out.error = d.message; }
  }

  dispose(): void {
    if (this.disposed) return;
    this.disposed = true;
    this.queue.stop(true);
    for (const s of this.subs) s.dispose();
    sessions.remove(this.session);
    void rpc('session.close', { session: this.session }, true).catch(() => undefined);
    this.onDidChangeCell.clear();
    this.onDidChangeKernel.clear();
    this.states.clear();
    this.runToTarget.clear();
  }
}

type RunEvt =
  | { runId: string; event: 'run.stdout' | 'run.stderr'; text: string }
  | { runId: string; event: 'run.diagnostic'; diagnostics: unknown[] }
  | { runId: string; event: 'run.output'; output: unknown }
  | { runId: string; event: 'run.progress'; phase: string }
  | { runId: string; event: 'run.done'; info: unknown };
