// The notebook document model: ordered cells with stable ids, structural edits and undo. Pure, no DOM.

import { Emitter } from '../../lib/disposable.ts';
import type { CellData, CellType } from './format.ts';

export interface Cell {
  /** Stable for the lifetime of the open notebook (not the positional id of the file format). */
  readonly id: string;
  type: CellType;
  source: string;
}

export type ModelChange =
  | { kind: 'reset' }
  | { kind: 'insert'; index: number; cell: Cell }
  | { kind: 'remove'; index: number; cell: Cell }
  | { kind: 'move'; from: number; to: number; cell: Cell }
  | { kind: 'type'; index: number; cell: Cell }
  | { kind: 'source'; index: number; cell: Cell };

let nextId = 1;

export function newCellId(): string {
  return `c${nextId++}`;
}

export class NotebookModel {
  readonly cells: Cell[] = [];
  readonly onDidChange = new Emitter<ModelChange>();
  private undoStack: Array<() => void> = [];

  constructor(data: readonly CellData[] = []) {
    this.load(data);
  }

  load(data: readonly CellData[]): void {
    this.cells.length = 0;
    for (const d of data) this.cells.push({ id: newCellId(), type: d.type, source: d.source });
    this.undoStack = [];
    this.onDidChange.fire({ kind: 'reset' });
  }

  toData(): CellData[] {
    return this.cells.map((c) => ({ type: c.type, source: c.source }));
  }

  get length(): number {
    return this.cells.length;
  }

  indexOf(id: string): number {
    return this.cells.findIndex((c) => c.id === id);
  }

  get(id: string): Cell | undefined {
    return this.cells.find((c) => c.id === id);
  }

  at(index: number): Cell | undefined {
    return this.cells[index];
  }

  private push(undo: () => void): void {
    this.undoStack.push(undo);
    if (this.undoStack.length > 100) this.undoStack.shift();
  }

  canUndo(): boolean {
    return this.undoStack.length > 0;
  }

  /** Undoes the last structural edit (insert, delete, move, type change, merge, split). Text typing is the editor's own undo. */
  undo(): boolean {
    const u = this.undoStack.pop();
    if (!u) return false;
    u();
    return true;
  }

  // The raw operations do not touch the undo stack; the public ones register their inverse.
  private rawInsert(index: number, cell: Cell): void {
    const i = Math.max(0, Math.min(this.cells.length, index));
    this.cells.splice(i, 0, cell);
    this.onDidChange.fire({ kind: 'insert', index: i, cell });
  }

  private rawRemove(id: string): number {
    const i = this.indexOf(id);
    if (i < 0) return -1;
    const [cell] = this.cells.splice(i, 1);
    this.onDidChange.fire({ kind: 'remove', index: i, cell: cell! });
    return i;
  }

  private rawMove(id: string, to: number): void {
    const from = this.indexOf(id);
    if (from < 0) return;
    const target = Math.max(0, Math.min(this.cells.length - 1, to));
    if (target === from) return;
    const [cell] = this.cells.splice(from, 1);
    this.cells.splice(target, 0, cell!);
    this.onDidChange.fire({ kind: 'move', from, to: target, cell: cell! });
  }

  insert(index: number, type: CellType, source = ''): Cell {
    const cell: Cell = { id: newCellId(), type, source };
    this.rawInsert(index, cell);
    this.push(() => { this.rawRemove(cell.id); });
    return cell;
  }

  /** Inserts a copy of `data` (paste, undo of delete). */
  insertCell(index: number, data: CellData): Cell {
    return this.insert(index, data.type, data.source);
  }

  remove(id: string): boolean {
    const cell = this.get(id);
    if (!cell) return false;
    const index = this.rawRemove(id);
    this.push(() => { this.rawInsert(index, cell); });
    return true;
  }

  /** Moves a cell by `delta` positions. Returns false at the ends. */
  move(id: string, delta: number): boolean {
    const from = this.indexOf(id);
    const to = from + delta;
    if (from < 0 || to < 0 || to >= this.cells.length || delta === 0) return false;
    this.rawMove(id, to);
    this.push(() => { this.rawMove(id, from); });
    return true;
  }

  setType(id: string, type: CellType): boolean {
    const cell = this.get(id);
    if (!cell || cell.type === type) return false;
    const prev = cell.type;
    cell.type = type;
    this.onDidChange.fire({ kind: 'type', index: this.indexOf(id), cell });
    this.push(() => { cell.type = prev; this.onDidChange.fire({ kind: 'type', index: this.indexOf(id), cell }); });
    return true;
  }

  /** Called as the user types; not an undo step. */
  setSource(id: string, source: string): void {
    const cell = this.get(id);
    if (!cell || cell.source === source) return;
    cell.source = source;
    this.onDidChange.fire({ kind: 'source', index: this.indexOf(id), cell });
  }

  /** Splits at a character offset; the second part becomes a new cell of the same type below. */
  split(id: string, offset: number): Cell | null {
    const cell = this.get(id);
    if (!cell) return null;
    const at = Math.max(0, Math.min(cell.source.length, offset));
    const head = cell.source.slice(0, at).replace(/\s+$/, '');
    const tail = cell.source.slice(at).replace(/^\s*\n/, '');
    const before = cell.source;
    cell.source = head;
    this.onDidChange.fire({ kind: 'source', index: this.indexOf(id), cell });
    const created: Cell = { id: newCellId(), type: cell.type, source: tail };
    this.rawInsert(this.indexOf(id) + 1, created);
    this.push(() => {
      this.rawRemove(created.id);
      cell.source = before;
      this.onDidChange.fire({ kind: 'source', index: this.indexOf(id), cell });
    });
    return created;
  }

  /** Joins a cell with the one below it (the first cell's type wins). Returns the surviving cell. */
  mergeWithNext(id: string): Cell | null {
    const i = this.indexOf(id);
    const cell = this.cells[i];
    const next = this.cells[i + 1];
    if (!cell || !next) return null;
    const before = cell.source;
    cell.source = cell.source === '' ? next.source : next.source === '' ? cell.source : `${cell.source}\n\n${next.source}`;
    this.rawRemove(next.id);
    this.onDidChange.fire({ kind: 'source', index: i, cell });
    this.push(() => {
      cell.source = before;
      this.rawInsert(i + 1, next);
      this.onDidChange.fire({ kind: 'source', index: i, cell });
    });
    return cell;
  }
}
