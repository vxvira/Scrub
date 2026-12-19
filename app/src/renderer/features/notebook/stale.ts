// Type-aware staleness (docs/user/notebooks.md): when a run changes the type of a session variable, the cells that use
// that variable are marked stale until they are run again. Pure.

import type { CellType } from './format.ts';

export interface VarInfo {
  name: string;
  type: string;
}

/** Names of variables that existed in `prev` and have a different type now. */
export function changedTypes(prev: ReadonlyMap<string, string> | null, next: readonly VarInfo[]): string[] {
  if (!prev) return [];
  const out: string[] = [];
  for (const v of next) {
    const before = prev.get(v.name);
    if (before !== undefined && before !== v.type) out.push(v.name);
  }
  return out;
}

export function varTypeMap(vars: readonly VarInfo[]): Map<string, string> {
  return new Map(vars.map((v) => [v.name, v.type]));
}

const IDENT_START = /[A-Za-z_]/;
const IDENT_PART = /[A-Za-z0-9_]/;

/**
 * Identifiers a cell reads or writes: comments (`# ...`) are skipped, string text is skipped except for the
 * `{expression}` parts of interpolated strings, numbers are not identifiers.
 */
export function identifiersOf(source: string): Set<string> {
  const out = new Set<string>();
  scan(source, out);
  return out;
}

function scan(s: string, out: Set<string>): void {
  const n = s.length;
  let i = 0;
  while (i < n) {
    const c = s[i]!;
    if (c === '#') {
      while (i < n && s[i] !== '\n') i++;
    } else if (c === '"') {
      i = scanString(s, i + 1, out);
    } else if (IDENT_START.test(c)) {
      let j = i + 1;
      while (j < n && IDENT_PART.test(s[j]!)) j++;
      out.add(s.slice(i, j));
      i = j;
    } else if (c >= '0' && c <= '9') {
      i++;
      while (i < n && /[0-9A-Za-z_.]/.test(s[i]!)) i++;
    } else {
      i++;
    }
  }
}

/** Scans a string body starting after the opening quote; returns the index after the closing quote. */
function scanString(s: string, start: number, out: Set<string>): number {
  const n = s.length;
  let i = start;
  while (i < n) {
    const c = s[i]!;
    if (c === '\\') { i += 2; continue; }
    if (c === '"') return i + 1;
    if (c === '\n') return i; // unterminated: stop at the line end
    if (c === '{') {
      let depth = 1;
      let j = i + 1;
      while (j < n && depth > 0 && s[j] !== '\n') {
        if (s[j] === '"') { j = skipQuoted(s, j + 1); continue; }
        if (s[j] === '{') depth++;
        else if (s[j] === '}') depth--;
        j++;
      }
      scan(s.slice(i + 1, depth === 0 ? j - 1 : j), out);
      i = j;
      continue;
    }
    i++;
  }
  return i;
}

function skipQuoted(s: string, start: number): number {
  let i = start;
  while (i < s.length && s[i] !== '"' && s[i] !== '\n') i += s[i] === '\\' ? 2 : 1;
  return i + 1;
}

export function usesAny(source: string, names: ReadonlySet<string>): boolean {
  if (names.size === 0) return false;
  for (const id of identifiersOf(source)) if (names.has(id)) return true;
  return false;
}

export interface StaleCell {
  id: string;
  type: CellType;
  source: string;
}

/** Cells (other than the one that just ran) that use a changed variable and have run before. */
export function staleCells(cells: readonly StaleCell[], changed: readonly string[], exceptId: string, hasRun: (id: string) => boolean): string[] {
  const names = new Set(changed);
  if (names.size === 0) return [];
  return cells.filter((c) => c.type === 'code' && c.id !== exceptId && hasRun(c.id) && usesAny(c.source, names)).map((c) => c.id);
}
