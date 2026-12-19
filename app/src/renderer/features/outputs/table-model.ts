// Table output model: parsing of table.json, per-column formatting and alignment, sorting, searching, virtualization
// math, CSV export and clipboard text. Pure (no DOM); the grid in table-view.ts only paints what this computes.

export interface TableColumn {
  name: string;
  dtype: string;
}

export interface TableData {
  title: string;
  /** Rows in the original table; `rows.length` may be smaller (only the head is stored). */
  rowsTotal: number;
  columns: TableColumn[];
  rows: unknown[][];
}

/** Parses the `table.json` of docs/FORMATS.md section 8, tolerating missing fields. */
export function parseTableJson(raw: unknown): TableData {
  const o = (raw ?? {}) as { title?: unknown; rows_total?: unknown; columns?: unknown; rows?: unknown };
  const columns: TableColumn[] = Array.isArray(o.columns)
    ? o.columns.map((c, i) => {
      const cc = (c ?? {}) as { name?: unknown; dtype?: unknown };
      return { name: typeof cc.name === 'string' ? cc.name : `c${i}`, dtype: typeof cc.dtype === 'string' ? cc.dtype : 'text' };
    })
    : [];
  const rows = Array.isArray(o.rows) ? (o.rows.filter((r) => Array.isArray(r)) as unknown[][]) : [];
  const rowsTotal = typeof o.rows_total === 'number' && o.rows_total >= rows.length ? o.rows_total : rows.length;
  return { title: typeof o.title === 'string' ? o.title : '', rowsTotal, columns, rows };
}

export function isNumericDtype(dtype: string): boolean {
  return /^(int|float|f32|f64|i8|i16|i32|i64|u8|u16|u32|u64|double|number|decimal)/i.test(dtype);
}

export function isTimeDtype(dtype: string): boolean {
  return /^(time|date|timestamp|datetime)/i.test(dtype);
}

export type Align = 'left' | 'right' | 'center';

/** Numbers line up on the right, text on the left, booleans in the middle. */
export function alignFor(dtype: string): Align {
  if (isNumericDtype(dtype)) return 'right';
  if (/^bool/i.test(dtype)) return 'center';
  return 'left';
}

function trimFloat(v: number): string {
  if (Number.isInteger(v)) return String(v);
  const a = Math.abs(v);
  if (a !== 0 && (a >= 1e15 || a < 1e-6)) return v.toExponential(6).replace(/\.?0+e/, 'e');
  return String(Number(v.toPrecision(12)));
}

/** Display text of a cell. `null` is a missing value (NaN for numbers). */
export function formatCell(v: unknown, dtype: string): string {
  if (v === null || v === undefined) return isNumericDtype(dtype) ? 'nan' : '';
  if (typeof v === 'number') return Number.isFinite(v) ? trimFloat(v) : v > 0 ? 'inf' : v < 0 ? '-inf' : 'nan';
  if (typeof v === 'boolean') return v ? 'true' : 'false';
  // Trim trailing zeros of the fraction only ("...:00.500000Z" -> "...:00.5"); a time without a fraction keeps its seconds.
  if (typeof v === 'string' && isTimeDtype(dtype)) return v.replace('T', ' ').replace(/(\.\d*?)0+Z$/, '$1Z').replace(/\.Z$/, 'Z').replace(/Z$/, '');
  return String(v);
}

/** Cell text for sorting and CSV (time values stay in their ISO form). */
export function rawCellText(v: unknown): string {
  if (v === null || v === undefined) return '';
  if (typeof v === 'number') return Number.isFinite(v) ? String(v) : '';
  return String(v);
}

export type SortDir = 'asc' | 'desc';

export interface SortSpec {
  col: number;
  dir: SortDir;
}

/** Next state when a header is clicked: asc, then desc, then unsorted. */
export function cycleSort(cur: SortSpec | null, col: number): SortSpec | null {
  if (!cur || cur.col !== col) return { col, dir: 'asc' };
  if (cur.dir === 'asc') return { col, dir: 'desc' };
  return null;
}

function cmpValues(a: unknown, b: unknown, numeric: boolean): number {
  const an = a === null || a === undefined || (typeof a === 'number' && Number.isNaN(a));
  const bn = b === null || b === undefined || (typeof b === 'number' && Number.isNaN(b));
  if (an || bn) return an === bn ? 0 : an ? 1 : -1; // missing values last (in either direction, see sortOrder)
  if (numeric || (typeof a === 'number' && typeof b === 'number')) return Number(a) - Number(b);
  if (typeof a === 'boolean' && typeof b === 'boolean') return Number(a) - Number(b);
  const x = String(a);
  const y = String(b);
  return x < y ? -1 : x > y ? 1 : 0; // ISO times sort correctly as text
}

/**
 * Row order for a sort: indexes into `rows`, stable, missing values always last. `subset` restricts to those rows
 * (the current search result); null means all.
 */
export function sortOrder(rows: readonly unknown[][], columns: readonly TableColumn[], sort: SortSpec | null, subset: Uint32Array | null = null): Uint32Array {
  const n = subset ? subset.length : rows.length;
  const idx = new Uint32Array(n);
  for (let i = 0; i < n; i++) idx[i] = subset ? subset[i]! : i;
  if (!sort) return idx;
  const col = sort.col;
  const numeric = isNumericDtype(columns[col]?.dtype ?? '');
  const sign = sort.dir === 'asc' ? 1 : -1;
  const arr = Array.from(idx);
  arr.sort((a, b) => {
    const va = rows[a]![col];
    const vb = rows[b]![col];
    const missA = va === null || va === undefined || (typeof va === 'number' && Number.isNaN(va));
    const missB = vb === null || vb === undefined || (typeof vb === 'number' && Number.isNaN(vb));
    if (missA || missB) return missA === missB ? a - b : missA ? 1 : -1;
    const c = cmpValues(va, vb, numeric) * sign;
    return c !== 0 ? c : a - b; // stable
  });
  return Uint32Array.from(arr);
}

/** Rows whose displayed text contains `query` (case-insensitive, every whitespace separated term must match). */
export function searchRows(rows: readonly unknown[][], columns: readonly TableColumn[], query: string): Uint32Array | null {
  const terms = query.toLowerCase().split(/\s+/).filter(Boolean);
  if (terms.length === 0) return null;
  const out: number[] = [];
  for (let r = 0; r < rows.length; r++) {
    const row = rows[r]!;
    let hay = '';
    for (let c = 0; c < columns.length; c++) hay += `${formatCell(row[c], columns[c]!.dtype).toLowerCase()}\u0001`;
    if (terms.every((t) => hay.includes(t))) out.push(r);
  }
  return Uint32Array.from(out);
}

// ---------------------------------------------------------------- virtualization

export interface VisibleRange {
  /** First row to render (inclusive). */
  start: number;
  /** One past the last row to render. */
  end: number;
  /** Pixel offset of the first rendered row from the top of the scroll content. */
  offsetTop: number;
  totalHeight: number;
}

export function visibleRange(scrollTop: number, viewportH: number, rowH: number, total: number, overscan = 6): VisibleRange {
  const totalHeight = total * rowH;
  if (total <= 0 || rowH <= 0 || viewportH <= 0) return { start: 0, end: 0, offsetTop: 0, totalHeight };
  const top = Math.max(0, Math.min(scrollTop, Math.max(0, totalHeight - viewportH)));
  const first = Math.floor(top / rowH);
  const last = Math.ceil((top + viewportH) / rowH);
  const start = Math.max(0, first - overscan);
  const end = Math.min(total, last + overscan);
  return { start, end, offsetTop: start * rowH, totalHeight };
}

/** Scroll position that brings row `i` fully into view, or null when it already is. */
export function scrollToRow(i: number, scrollTop: number, viewportH: number, rowH: number): number | null {
  const top = i * rowH;
  const bottom = top + rowH;
  if (top < scrollTop) return top;
  if (bottom > scrollTop + viewportH) return bottom - viewportH;
  return null;
}

// ---------------------------------------------------------------- column widths

export const MIN_COL_PX = 48;
export const MAX_COL_PX = 420;

/** Initial widths from the header and a sample of rows, in pixels (`charPx` is the width of one monospace character). */
export function initialWidths(data: TableData, charPx: number, sample = 200): number[] {
  const widths = data.columns.map((c) => c.name.length + 3); // room for the sort arrow
  const step = Math.max(1, Math.floor(data.rows.length / sample));
  for (let r = 0; r < data.rows.length; r += step) {
    const row = data.rows[r]!;
    for (let c = 0; c < widths.length; c++) {
      const len = formatCell(row[c], data.columns[c]!.dtype).length;
      if (len > widths[c]!) widths[c] = len;
    }
  }
  return widths.map((w) => Math.max(MIN_COL_PX, Math.min(MAX_COL_PX, Math.round(w * charPx + 20))));
}

export function clampWidth(w: number): number {
  return Math.max(MIN_COL_PX, Math.min(2000, Math.round(w)));
}

// ---------------------------------------------------------------- export / copy

function csvField(s: string, delim: string): string {
  return /["\r\n]/.test(s) || s.includes(delim) ? `"${s.replace(/"/g, '""')}"` : s;
}

/** CSV of the given rows (in view order). Header included. Times keep their ISO text; missing values are empty. */
export function toCsv(data: TableData, order: ArrayLike<number>, delim = ','): string {
  const lines: string[] = [data.columns.map((c) => csvField(c.name, delim)).join(delim)];
  for (let i = 0; i < order.length; i++) {
    const row = data.rows[order[i]!]!;
    lines.push(data.columns.map((_, c) => csvField(rawCellText(row[c]), delim)).join(delim));
  }
  return lines.join('\r\n') + '\r\n';
}

export interface CellRange {
  r0: number;
  c0: number;
  r1: number;
  c1: number;
}

export function normalizeRange(a: { r: number; c: number }, b: { r: number; c: number }): CellRange {
  return { r0: Math.min(a.r, b.r), c0: Math.min(a.c, b.c), r1: Math.max(a.r, b.r), c1: Math.max(a.c, b.c) };
}

/** Tab-separated text of a selection (view rows `r0..r1`, columns `c0..c1`), what spreadsheets accept on paste. */
export function selectionToTsv(data: TableData, order: ArrayLike<number>, range: CellRange, withHeader = false): string {
  const lines: string[] = [];
  if (withHeader) lines.push(data.columns.slice(range.c0, range.c1 + 1).map((c) => c.name).join('\t'));
  for (let r = range.r0; r <= range.r1 && r < order.length; r++) {
    const row = data.rows[order[r]!]!;
    const cells: string[] = [];
    for (let c = range.c0; c <= range.c1; c++) cells.push(formatCell(row[c], data.columns[c]!.dtype).replace(/[\t\r\n]+/g, ' '));
    lines.push(cells.join('\t'));
  }
  return lines.join('\n');
}

/** The note shown above the grid when only the head of a longer table is stored. */
export function truncationNote(data: TableData): string | null {
  if (data.rowsTotal > data.rows.length) {
    return `Showing the first ${data.rows.length.toLocaleString('en-US')} of ${data.rowsTotal.toLocaleString('en-US')} rows. Save the table to a file to see all of it.`;
  }
  return null;
}
