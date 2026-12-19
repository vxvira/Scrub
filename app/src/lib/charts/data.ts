// Column normalization: raw typed arrays from plot.json column files -> Float64Array / string[] columns.

import type { ColKind, Column, ColumnLoader, Dataset, PlotColumnJson, PlotJson, RawColumn } from './types.ts';

export type ColSpec =
  | ArrayLike<number>
  | string[]
  | { kind: ColKind; data: ArrayLike<number> | string[]; int?: boolean; source?: string };

/** Build a Dataset from plain arrays (tests, demo, host code). Arrays of strings become text columns. */
export function makeDataset(spec: Record<string, ColSpec>): Dataset {
  const cols: Record<string, Column> = Object.create(null);
  let rows = -1;
  for (const [name, s] of Object.entries(spec)) {
    let col: Column;
    const obj = s as { kind?: ColKind; data?: ArrayLike<number> | string[] };
    if (obj && !Array.isArray(s) && !ArrayBuffer.isView(s) && obj.kind && obj.data) {
      col = toColumn(obj.kind, obj.data, (s as { int?: boolean }).int, (s as { source?: string }).source);
    } else if (Array.isArray(s) && s.length > 0 && typeof s[0] === 'string') {
      col = { kind: 'text', data: s as string[] };
    } else {
      col = toColumn('num', s as ArrayLike<number>);
    }
    const len = col.data.length;
    if (rows < 0) rows = len;
    else if (len !== rows) throw new Error(`column \`${name}\` has ${len} rows, expected ${rows}`);
    cols[name] = col;
  }
  return { rows: Math.max(rows, 0), cols };
}

function toColumn(kind: ColKind, data: ArrayLike<number> | string[], int?: boolean, source?: string): Column {
  if (kind === 'text') return { kind, data: Array.from(data as string[], String), source };
  const f = data instanceof Float64Array ? data : Float64Array.from(data as ArrayLike<number>);
  return { kind, data: f, int, source };
}

export function timeColumn(ms: ArrayLike<number>): Column {
  return toColumn('time', ms);
}

function reinterpret(u8: Uint8Array, dtype: string): ArrayBufferView {
  let buf = u8.buffer as ArrayBuffer;
  let off = u8.byteOffset;
  let len = u8.byteLength;
  const width = dtype === 'f64' || dtype === 'i64' || dtype === 'time' ? 8 : dtype === 'f32' || dtype === 'i32' ? 4 : 1;
  if (off % width !== 0) {
    buf = buf.slice(off, off + len);
    off = 0;
  }
  const count = Math.floor(len / width);
  switch (dtype) {
    case 'f64': return new Float64Array(buf, off, count);
    case 'f32': return new Float32Array(buf, off, count);
    case 'i64': case 'time': return new BigInt64Array(buf, off, count);
    case 'i32': return new Int32Array(buf, off, count);
    default: return new Uint8Array(buf, off, count);
  }
}

/** Convert whatever the loader returned into a Column. Time columns end up as epoch milliseconds. */
export function normalizeColumn(rawIn: RawColumn, dtype: string, source?: string): Column {
  let raw: unknown = rawIn;
  if (dtype === 'text' || dtype === 'str' || dtype === 'string') {
    return { kind: 'text', data: Array.from(raw as string[], (v) => (v === null || v === undefined ? '' : String(v))), source };
  }
  if (raw instanceof ArrayBuffer) raw = reinterpret(new Uint8Array(raw), dtype);
  else if (raw instanceof Uint8Array && !(dtype === 'u8' || dtype === 'bool')) raw = reinterpret(raw, dtype);
  const isTime = dtype === 'time' || dtype === 'date' || dtype === 'timestamp';
  const isBool = dtype === 'bool' || dtype === 'u8';
  const isInt = dtype === 'i64' || dtype === 'i32' || dtype === 'u8' || dtype === 'i16' || dtype === 'u32';
  let out: Float64Array;
  if (raw instanceof BigInt64Array || raw instanceof BigUint64Array) {
    out = new Float64Array(raw.length);
    if (isTime) for (let i = 0; i < raw.length; i++) out[i] = Number(raw[i]) / 1e6;
    else for (let i = 0; i < raw.length; i++) out[i] = Number(raw[i]);
  } else if (raw instanceof Float64Array) {
    out = raw;
  } else if (ArrayBuffer.isView(raw)) {
    out = Float64Array.from(raw as unknown as ArrayLike<number>);
  } else {
    out = Float64Array.from(raw as ArrayLike<number>, (v) => (v === null || v === undefined ? NaN : Number(v)));
  }
  return { kind: isTime ? 'time' : isBool ? 'bool' : 'num', data: out, int: isInt || undefined, source };
}

function inlineColumn(c: PlotColumnJson): Column {
  const vals = c.values ?? [];
  if (c.dtype === 'text') return { kind: 'text', data: vals.map((v) => (v === null || v === undefined ? '' : String(v))), source: c.source };
  if (c.dtype === 'time') {
    const out = new Float64Array(vals.length);
    for (let i = 0; i < vals.length; i++) {
      const v = vals[i];
      out[i] = typeof v === 'number' ? v : Date.parse(String(v));
    }
    return { kind: 'time', data: out, source: c.source };
  }
  return normalizeColumn(vals as number[], c.dtype, c.source);
}

export interface LoadedLayer {
  type: string;
  title?: string;
  options: Record<string, unknown>;
  data: Dataset;
}

/** Load every column of every layer (files are fetched once even if shared). */
export async function loadPlotData(plot: PlotJson, loader: ColumnLoader): Promise<LoadedLayer[]> {
  const cache = new Map<string, Promise<Column>>();
  const getCol = (c: PlotColumnJson): Promise<Column> => {
    if (c.values && !c.file) return Promise.resolve(inlineColumn(c));
    if (!c.file) return Promise.reject(new Error('plot column has neither `file` nor `values`'));
    const key = `${c.file}|${c.dtype}`;
    let p = cache.get(key);
    if (!p) {
      p = Promise.resolve(loader(c.file, c.dtype)).then((raw) => normalizeColumn(raw, c.dtype, c.source));
      cache.set(key, p);
    }
    return p;
  };
  const layers = plot.layers && plot.layers.length > 0 ? plot.layers : [];
  const out: LoadedLayer[] = [];
  for (const layer of layers) {
    const names = Object.keys(layer.columns ?? {});
    const cols = await Promise.all(names.map((n) => getCol(layer.columns[n])));
    const dsCols: Record<string, Column> = Object.create(null);
    let rows = 0;
    names.forEach((n, i) => {
      dsCols[n] = cols[i];
      rows = Math.max(rows, cols[i].data.length);
    });
    for (const n of names) {
      if (dsCols[n].data.length !== rows) {
        throw new Error(`plot column \`${n}\` has ${dsCols[n].data.length} rows but another has ${rows}`);
      }
    }
    out.push({ type: layer.type, title: layer.title, options: { ...(layer.options ?? {}) }, data: { rows, cols: dsCols } });
  }
  return out;
}

/** Slice rows [a, b) of a dataset (copies). */
export function sliceDataset(ds: Dataset, a: number, b: number): Dataset {
  const cols: Record<string, Column> = Object.create(null);
  for (const [k, c] of Object.entries(ds.cols)) {
    cols[k] = { ...c, data: c.kind === 'text' ? (c.data as string[]).slice(a, b) : (c.data as Float64Array).slice(a, b) };
  }
  return { rows: Math.max(0, Math.min(b, ds.rows) - a), cols };
}
