// Bounded set of "live" resources (Monaco editors of notebook cells). Monaco editors are heavy, so only the most
// recently used few exist at any time; the others show a static highlighted copy of their text. Pure bookkeeping.

export interface Evictable {
  /** A pinned entry (focused, being edited) is never evicted. */
  readonly pinned: boolean;
  /** Releases the live resource. Called when the pool needs room. */
  downgrade(): void;
}

export class LivePool<T extends Evictable> {
  private order: T[] = [];
  private readonly max: number;

  constructor(max: number) {
    this.max = Math.max(1, max);
  }

  get size(): number {
    return this.order.length;
  }

  has(v: T): boolean {
    return this.order.includes(v);
  }

  /** Marks `v` as most recently used (adding it) and evicts the least recently used unpinned entries over the limit. */
  touch(v: T): T[] {
    const i = this.order.indexOf(v);
    if (i >= 0) this.order.splice(i, 1);
    this.order.push(v);
    const evicted: T[] = [];
    let guard = this.order.length;
    while (this.order.length > this.max && guard-- > 0) {
      const victim = this.order.find((x) => x !== v && !x.pinned);
      if (!victim) break;
      this.order.splice(this.order.indexOf(victim), 1);
      evicted.push(victim);
      victim.downgrade();
    }
    return evicted;
  }

  drop(v: T): void {
    const i = this.order.indexOf(v);
    if (i >= 0) this.order.splice(i, 1);
  }

  clear(): void {
    this.order = [];
  }
}
