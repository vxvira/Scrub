// Model of a `data.excerpt` answer (docs/PROTOCOL.md): converts it to grid tables, facts and warnings, and relates data
// files to their `.scrubmap`. Pure (no DOM).

import type { TableData } from '../outputs/table-model.ts';

export interface RawColumn { index: number; label: string }
export interface MappedColumn { index: number; source: string; name: string; dtype: string; mappedBy: 'map' | 'auto' }

export interface Excerpt {
  kind: 'csv' | 'parquet';
  rowsTotal: number | null;
  raw: { header: boolean; delimiter: string; columns: RawColumn[]; rows: string[][] };
  mapped: { columns: MappedColumn[]; rows: unknown[][] };
  warnings: string[];
}

/** Accepts what the sidecar sent and fills in whatever is missing, so the views never meet `undefined`. */
export function normalizeExcerpt(raw: unknown): Excerpt {
  const o = (raw ?? {}) as Partial<Excerpt> & { raw?: Partial<Excerpt['raw']>; mapped?: Partial<Excerpt['mapped']> };
  const kind = o.kind === 'parquet' ? 'parquet' : 'csv';
  const rr: Partial<Excerpt['raw']> = o.raw ?? {};
  const mm: Partial<Excerpt['mapped']> = o.mapped ?? {};
  return {
    kind,
    rowsTotal: typeof o.rowsTotal === 'number' ? o.rowsTotal : null,
    raw: {
      header: rr.header !== false,
      delimiter: typeof rr.delimiter === 'string' ? rr.delimiter : ',',
      columns: Array.isArray(rr.columns) ? rr.columns : [],
      rows: Array.isArray(rr.rows) ? (rr.rows as string[][]) : [],
    },
    mapped: {
      columns: Array.isArray(mm.columns) ? mm.columns : [],
      rows: Array.isArray(mm.rows) ? (mm.rows as unknown[][]) : [],
    },
    warnings: Array.isArray(o.warnings) ? o.warnings.map(String) : [],
  };
}

export function mappedTable(ex: Excerpt, title = ''): TableData {
  const rows = ex.mapped.rows;
  return {
    title,
    rowsTotal: ex.rowsTotal !== null && ex.rowsTotal >= rows.length ? ex.rowsTotal : rows.length,
    columns: ex.mapped.columns.map((c) => ({ name: c.name, dtype: c.dtype })),
    rows,
  };
}

/** Header label shown for a raw column: the header text, or `[index]` when the file has none. */
export function rawLabel(c: RawColumn, hasHeader: boolean): string {
  return hasHeader && c.label !== '' ? c.label : `[${c.index}]`;
}

export function rawTable(ex: Excerpt, title = ''): TableData {
  return {
    title,
    rowsTotal: ex.rowsTotal !== null && ex.rowsTotal >= ex.raw.rows.length ? ex.rowsTotal : ex.raw.rows.length,
    columns: ex.raw.columns.map((c) => ({ name: rawLabel(c, ex.raw.header), dtype: 'text' })),
    rows: ex.raw.rows,
  };
}

export interface ColumnFact {
  index: number;
  source: string;
  name: string;
  dtype: string;
  mappedBy: 'map' | 'auto';
}

export function columnFacts(ex: Excerpt): ColumnFact[] {
  return ex.mapped.columns.map((c) => ({ index: c.index, source: c.source, name: c.name, dtype: c.dtype, mappedBy: c.mappedBy }));
}

export function delimiterName(d: string): string {
  switch (d) {
    case ',': return 'comma';
    case '\t': return 'tab';
    case ';': return 'semicolon';
    case '|': return 'pipe';
    case ' ': return 'space';
    default: return d === '' ? 'none' : JSON.stringify(d);
  }
}

export function formatBytes(n: number): string {
  if (!Number.isFinite(n) || n < 0) return '';
  if (n < 1024) return `${n} B`;
  const units = ['KB', 'MB', 'GB', 'TB'];
  let v = n / 1024;
  let u = 0;
  while (v >= 1024 && u < units.length - 1) { v /= 1024; u++; }
  return `${v >= 100 ? v.toFixed(0) : v.toFixed(1)} ${units[u]}`;
}

/** Facts for the header strip of the viewer: `[label, value]` pairs. */
export function factsOf(ex: Excerpt, size?: number): Array<[string, string]> {
  const out: Array<[string, string]> = [['Format', ex.kind === 'parquet' ? 'Parquet' : 'CSV']];
  out.push(['Rows', ex.rowsTotal === null ? 'unknown (not counted yet)' : ex.rowsTotal.toLocaleString('en-US')]);
  out.push(['Columns', String(ex.mapped.columns.length)]);
  if (ex.kind === 'csv') {
    out.push(['Delimiter', delimiterName(ex.raw.delimiter)]);
    out.push(['Header', ex.raw.header ? 'yes' : 'no']);
  }
  if (size !== undefined) out.push(['Size', formatBytes(size)]);
  const mapped = ex.mapped.columns.filter((c) => c.mappedBy === 'map').length;
  if (mapped > 0) out.push(['Mapped by map', `${mapped} of ${ex.mapped.columns.length}`]);
  return out;
}

// ---------------------------------------------------------------- files

const DATA_EXT = /\.(csv|tsv|parquet)$/i;

export function isDataFile(path: string): boolean {
  return DATA_EXT.test(path);
}

export function isMapFile(path: string): boolean {
  return /\.scrubmap$/i.test(path);
}

/** `x.csv` -> `x.csv.scrubmap` */
export function mapPathForData(dataPath: string): string {
  return `${dataPath}.scrubmap`;
}

/** `x.csv.scrubmap` -> `x.csv`; null when the name does not follow the `<datafile>.scrubmap` convention. */
export function dataPathForMap(mapPath: string): string | null {
  if (!isMapFile(mapPath)) return null;
  const stripped = mapPath.slice(0, -'.scrubmap'.length);
  return isDataFile(stripped) ? stripped : null;
}

export function dtypeLabel(dtype: string): string {
  return dtype;
}
