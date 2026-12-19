// Sequential execution queue for notebook cells plus the planning of "run all / above / below". Pure: the executor is
// injected, so the logic is testable without a sidecar.

import { Emitter } from '../../lib/disposable.ts';
import type { CellType } from './format.ts';

export type CellState = 'idle' | 'queued' | 'running';

export interface PlanCell {
  id: string;
  type: CellType;
}

export type RunScope = 'cell' | 'above' | 'below' | 'all' | 'fromHere';

/**
 * Ids of the code cells to run. `above` excludes the cell itself, `below` excludes it too, `fromHere` includes it and
 * everything after (what "run and advance through the rest" needs).
 */
export function planRun(cells: readonly PlanCell[], scope: RunScope, index = -1): string[] {
  let from = 0;
  let to = cells.length;
  switch (scope) {
    case 'cell': from = index; to = index + 1; break;
    case 'above': to = index; break;
    case 'below': from = index + 1; break;
    case 'fromHere': from = index; break;
    case 'all': break;
  }
  return cells.slice(Math.max(0, from), Math.max(0, to)).filter((c) => c.type === 'code').map((c) => c.id);
}

export interface CellRunResult {
  ok: boolean;
  /** The user interrupted the run. */
  stopped?: boolean;
}

export type CellExecutor = (id: string) => Promise<CellRunResult>;

interface Item {
  id: string;
  batch: number;
}

export class CellQueue {
  private items: Item[] = [];
  private current: Item | null = null;
  private nextBatch = 1;
  private pumping = false;
  private idleWaiters: Array<() => void> = [];
  readonly onDidChange = new Emitter<void>();

  private readonly exec: CellExecutor;
  private readonly interrupt: () => void | Promise<void>;

  constructor(exec: CellExecutor, interrupt: () => void | Promise<void> = () => undefined) {
    this.exec = exec;
    this.interrupt = interrupt;
  }

  state(id: string): CellState {
    if (this.current?.id === id) return 'running';
    return this.items.some((i) => i.id === id) ? 'queued' : 'idle';
  }

  get running(): string | null {
    return this.current?.id ?? null;
  }

  get pending(): string[] {
    return this.items.map((i) => i.id);
  }

  get busy(): boolean {
    return this.current !== null || this.items.length > 0;
  }

  /**
   * Queues cells as one batch: when a cell of the batch fails, the rest of that batch is dropped (like "Run all" in
   * Jupyter). A cell that is already queued or running is not queued twice.
   */
  enqueue(ids: readonly string[]): void {
    const batch = this.nextBatch++;
    for (const id of ids) {
      if (this.current?.id === id || this.items.some((i) => i.id === id)) continue;
      this.items.push({ id, batch });
    }
    this.onDidChange.fire();
    void this.pump();
  }

  /** Drops queued cells; with `interruptRunning` the running cell is interrupted too. */
  stop(interruptRunning = true): void {
    this.items = [];
    this.onDidChange.fire();
    if (interruptRunning && this.current) void this.interrupt();
  }

  /** Forgets a cell (it was deleted). A running cell is interrupted. */
  remove(id: string): void {
    const before = this.items.length;
    this.items = this.items.filter((i) => i.id !== id);
    if (this.current?.id === id) void this.interrupt();
    if (this.items.length !== before) this.onDidChange.fire();
  }

  idle(): Promise<void> {
    if (!this.busy) return Promise.resolve();
    return new Promise((r) => this.idleWaiters.push(r));
  }

  private async pump(): Promise<void> {
    if (this.pumping) return;
    this.pumping = true;
    try {
      for (;;) {
        const item = this.items.shift();
        if (!item) break;
        this.current = item;
        this.onDidChange.fire();
        let res: CellRunResult;
        try {
          res = await this.exec(item.id);
        } catch {
          res = { ok: false };
        }
        this.current = null;
        if (!res.ok) {
          if (res.stopped) this.items = [];
          else this.items = this.items.filter((i) => i.batch !== item.batch);
        }
        this.onDidChange.fire();
      }
    } finally {
      this.pumping = false;
      this.current = null;
      this.onDidChange.fire();
      const waiters = this.idleWaiters;
      this.idleWaiters = [];
      for (const w of waiters) w();
    }
  }
}
