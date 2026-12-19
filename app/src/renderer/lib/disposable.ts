// Disposables and a tiny typed emitter. Erasable TypeScript only.

export interface Disposable {
  dispose(): void;
}

export function toDisposable(fn: () => void): Disposable {
  let done = false;
  return { dispose() { if (!done) { done = true; fn(); } } };
}

export class DisposableStore implements Disposable {
  private items = new Set<Disposable>();
  private disposed = false;

  add<T extends Disposable>(d: T): T {
    if (this.disposed) d.dispose();
    else this.items.add(d);
    return d;
  }

  addFn(fn: () => void): void {
    this.add(toDisposable(fn));
  }

  clear(): void {
    const all = [...this.items];
    this.items.clear();
    for (const d of all) {
      try { d.dispose(); } catch (e) { console.error('[scrub] dispose failed', e); }
    }
  }

  dispose(): void {
    this.disposed = true;
    this.clear();
  }
}

export type Listener<T> = (e: T) => void;

export class Emitter<T> {
  private listeners = new Set<Listener<T>>();

  /** Subscribes; returns a disposable. Usable as a function: `emitter.event(fn)`. */
  readonly event = (fn: Listener<T>): Disposable => {
    this.listeners.add(fn);
    return toDisposable(() => { this.listeners.delete(fn); });
  };

  fire(e: T): void {
    for (const l of [...this.listeners]) {
      try { l(e); } catch (err) { console.error('[scrub] listener threw', err); }
    }
  }

  get size(): number {
    return this.listeners.size;
  }

  clear(): void {
    this.listeners.clear();
  }
}

export type Event<T> = (fn: Listener<T>) => Disposable;
