// Text edits on a `.scrubmap` for the split editor: find the `[columns]` line of a source column, or add one.
// Line based and tolerant (the file is being edited, so it is often not valid TOML at this moment). Pure.

export type ColumnKey = string | number;

interface Section {
  name: string;
  /** 0-based line index of the `[header]` line, -1 before the first header. */
  start: number;
  /** 0-based index one past the last line of the section. */
  end: number;
}

const HEADER_RE = /^\s*\[{1,2}\s*([^\]]*?)\s*\]{1,2}\s*(#.*)?$/;

function sections(lines: readonly string[]): Section[] {
  const out: Section[] = [];
  let cur: Section = { name: '', start: -1, end: lines.length };
  for (let i = 0; i < lines.length; i++) {
    const m = HEADER_RE.exec(lines[i]!);
    if (m && !/^\s*#/.test(lines[i]!)) {
      cur.end = i;
      out.push(cur);
      cur = { name: m[1]!.replace(/\s+/g, ''), start: i, end: lines.length };
    }
  }
  out.push(cur);
  return out;
}

/** The key of a `key = value` line: bare, "double quoted" or 'single quoted'. null when the line is not an entry. */
export function entryKey(line: string): ColumnKey | null {
  const m = /^\s*(?:"((?:[^"\\]|\\.)*)"|'([^']*)'|([A-Za-z0-9_.-]+))\s*=/.exec(line);
  if (!m) return null;
  if (m[1] !== undefined) return m[1].replace(/\\(["\\])/g, '$1');
  if (m[2] !== undefined) return m[2];
  const bare = m[3]!;
  return /^\d+$/.test(bare) ? Number(bare) : bare;
}

function sameKey(a: ColumnKey, b: ColumnKey): boolean {
  return typeof a === 'number' || typeof b === 'number' ? String(a) === String(b) : a === b;
}

/** 1-based line of the `[columns]` entry for `key`, or null. */
export function findColumnLine(text: string, key: ColumnKey): number | null {
  const lines = text.split(/\r\n|\n/);
  for (const s of sections(lines)) {
    if (s.name !== 'columns') continue;
    for (let i = s.start + 1; i < s.end; i++) {
      const k = entryKey(lines[i]!);
      if (k !== null && sameKey(k, key)) return i + 1;
    }
  }
  return null;
}

export function formatKey(key: ColumnKey): string {
  return typeof key === 'number' ? String(key) : `"${key.replace(/\\/g, '\\\\').replace(/"/g, '\\"')}"`;
}

export interface InsertResult {
  text: string;
  /** 1-based line of the new (or existing) entry. */
  line: number;
  /** 1-based column of the first character of the name value (inside its quotes), for selecting it. */
  nameCol: number;
  nameLength: number;
  inserted: boolean;
}

/** Adds `key = "name"` to `[columns]` (creating the section when needed). An existing entry is left alone. */
export function insertColumnLine(text: string, key: ColumnKey, name: string): InsertResult {
  const eol = text.includes('\r\n') ? '\r\n' : '\n';
  const lines = text.length === 0 ? [] : text.split(/\r\n|\n/);
  const existing = findColumnLine(text, key);
  if (existing !== null) {
    const l = lines[existing - 1]!;
    const eq = l.indexOf('=');
    const q = l.indexOf('"', eq);
    return { text, line: existing, nameCol: q >= 0 ? q + 2 : eq + 2, nameLength: 0, inserted: false };
  }
  const entry = `${formatKey(key)} = "${name}"`;
  const nameCol = entry.indexOf('"', entry.indexOf('=')) + 2;
  const secs = sections(lines);
  const columns = secs.find((s) => s.name === 'columns');
  if (columns) {
    let at = columns.end;
    while (at > columns.start + 1 && lines[at - 1]!.trim() === '') at--;
    lines.splice(at, 0, entry);
    return { text: lines.join(eol), line: at + 1, nameCol, nameLength: name.length, inserted: true };
  }
  while (lines.length > 0 && lines[lines.length - 1]!.trim() === '') lines.pop();
  if (lines.length > 0) lines.push('');
  lines.push('[columns]');
  lines.push(entry);
  lines.push('');
  return { text: lines.join(eol), line: lines.length - 1, nameCol, nameLength: name.length, inserted: true };
}

/** A valid code name for a header: the normalization of docs/FORMATS.md (lowercase, `_` for other characters). */
export function suggestName(header: string): string {
  const n = header.trim().toLowerCase().replace(/[^a-z0-9]+/g, '_').replace(/^_+|_+$/g, '');
  if (n === '') return 'c_';
  return /^[0-9]/.test(n) ? `c_${n}` : n;
}
