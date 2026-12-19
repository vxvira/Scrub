// Expression compiler: AST -> JS closures over column arrays. No eval of user text anywhere.
//
// A compiled expression is `fn(i)` giving the value at row i. Whole-column helpers (cum, mean(col),
// rolling windows, norm, ...) are computed once at compile time and read by index afterwards.

import { getPalette } from './colors.ts';
import { suggest } from './parser.ts';
import { CONSTANTS, FUNCS } from './funcs.ts';
import { quantileSorted, stdDev } from './stats.ts';
import { ChartError } from './types.ts';
import type { ChartTheme, Column, Dataset, Expr, Pos } from './types.ts';

export type Value = number | string | boolean;
export type VType = 'num' | 'time' | 'text' | 'bool';

export interface Compiled {
  // eslint-disable-next-line @typescript-eslint/no-explicit-any
  fn: (i: number) => any;
  type: VType;
  /** rows of the table this expression reads, -1 when it reads no column */
  len: number;
  isConst: boolean;
  value?: Value;
  /** bare column reference: the backing array (zero-copy materialization) */
  arr?: Float64Array | string[];
}

export interface Scope {
  rows: number;
  theme: ChartTheme;
  cols: Map<string, Column>;
  consts: Map<string, Value>;
  missing: Set<string>; // optional columns that were not supplied
  tables: Map<string, Dataset>;
  chart: string;
}

const truthy = (v: unknown): boolean => (typeof v === 'number' ? v !== 0 && v === v : !!v);

function typeOfValue(v: Value): VType {
  return typeof v === 'string' ? 'text' : typeof v === 'boolean' ? 'bool' : 'num';
}

export function fmtNum(v: number, digits?: number): string {
  if (v !== v) return 'nan';
  if (!Number.isFinite(v)) return v > 0 ? 'inf' : '-inf';
  if (digits !== undefined) return v.toFixed(Math.max(0, Math.min(20, digits)));
  if (Number.isInteger(v) && Math.abs(v) < 1e15) return String(v);
  const a = Math.abs(v);
  if (a !== 0 && (a >= 1e12 || a < 1e-6)) return v.toExponential(3);
  return String(Number(v.toPrecision(6)));
}

const constant = (value: Value, type?: VType): Compiled => ({
  fn: () => value, type: type ?? typeOfValue(value), len: -1, isConst: true, value,
});

function merge(pos: Pos, chart: string, ...cs: Compiled[]): number {
  let len = -1;
  for (const c of cs) {
    if (c.len < 0) continue;
    if (len >= 0 && c.len !== len) {
      throw new ChartError(`this expression mixes columns of different tables (${len} rows and ${c.len} rows)`, pos,
        'use whole-column helpers like mean(col) to combine tables', chart);
    }
    len = c.len;
  }
  return len;
}

export function materializeNum(c: Compiled, n: number): Float64Array {
  const len = c.len >= 0 ? c.len : n;
  if (c.arr instanceof Float64Array && c.arr.length === len) return c.arr;
  const out = new Float64Array(len);
  if (c.isConst) {
    const v = c.value;
    out.fill(typeof v === 'number' ? v : typeof v === 'boolean' ? (v ? 1 : 0) : NaN);
    return out;
  }
  const f = c.fn;
  for (let i = 0; i < len; i++) {
    const v = f(i);
    out[i] = typeof v === 'number' ? v : typeof v === 'boolean' ? (v ? 1 : 0) : NaN;
  }
  return out;
}

export function materializeText(c: Compiled, n: number): string[] {
  const len = c.len >= 0 ? c.len : n;
  if (Array.isArray(c.arr) && c.arr.length === len) return c.arr;
  const out = new Array<string>(len);
  const f = c.fn;
  for (let i = 0; i < len; i++) {
    const v = f(i);
    out[i] = typeof v === 'string' ? v : v === undefined || v === null ? '' : typeof v === 'number' ? fmtNum(v) : String(v);
  }
  return out;
}

export function materializeBool(c: Compiled, n: number): Uint8Array {
  const len = c.len >= 0 ? c.len : n;
  const out = new Uint8Array(len);
  const f = c.fn;
  for (let i = 0; i < len; i++) out[i] = truthy(f(i)) ? 1 : 0;
  return out;
}

// ---------------------------------------------------------------- whole-column helpers (exported for tests)

export function cumulative(a: ArrayLike<number>, kind: 'sum' | 'max' | 'min'): Float64Array {
  const n = a.length;
  const out = new Float64Array(n);
  let acc = kind === 'sum' ? 0 : kind === 'max' ? -Infinity : Infinity;
  let seen = kind === 'sum';
  for (let i = 0; i < n; i++) {
    const v = a[i];
    if (v === v) {
      if (kind === 'sum') acc += v;
      else if (kind === 'max') { if (v > acc) acc = v; seen = true; }
      else { if (v < acc) acc = v; seen = true; }
    }
    out[i] = seen ? acc : NaN;
  }
  return out;
}

/** rolling window ending at each row; NaN until `w` rows are available; NaN values are skipped */
export function rolling(a: ArrayLike<number>, w: number, kind: 'mean' | 'sum' | 'min' | 'max'): Float64Array {
  const n = a.length;
  const out = new Float64Array(n).fill(NaN);
  w = Math.max(1, Math.floor(w));
  if (kind === 'mean' || kind === 'sum') {
    let sum = 0, cnt = 0;
    for (let i = 0; i < n; i++) {
      const v = a[i];
      if (v === v) { sum += v; cnt++; }
      if (i >= w) {
        const o = a[i - w];
        if (o === o) { sum -= o; cnt--; }
      }
      if (i >= w - 1 && cnt > 0) out[i] = kind === 'mean' ? sum / cnt : sum;
    }
    return out;
  }
  const dq = new Int32Array(n);
  let head = 0, tail = 0;
  const better = kind === 'max' ? (x: number, y: number) => x >= y : (x: number, y: number) => x <= y;
  for (let i = 0; i < n; i++) {
    const v = a[i];
    if (v === v) {
      while (tail > head && better(v, a[dq[tail - 1]])) tail--;
      dq[tail++] = i;
    }
    while (tail > head && dq[head] <= i - w) head++;
    if (i >= w - 1 && tail > head) out[i] = a[dq[head]];
  }
  return out;
}

function finiteOf(a: ArrayLike<number>): number[] {
  const out: number[] = [];
  for (let i = 0; i < a.length; i++) if (a[i] === a[i] && Math.abs(a[i]) !== Infinity) out.push(a[i]);
  return out;
}

// ---------------------------------------------------------------- compiler

export function compileExpr(e: Expr, sc: Scope): Compiled {
  const err = (message: string, pos: Pos, hint?: string): never => {
    throw new ChartError(message, pos, hint, sc.chart);
  };

  const rec = (x: Expr): Compiled => compileExpr(x, sc);

  switch (e.t) {
    case 'num': return constant(e.v, 'num');
    case 'str': return constant(e.v, 'text');
    case 'bool': return constant(e.v, 'bool');
    case 'ref': {
      const name = e.name;
      if (name === 'idx') return { fn: (i) => i, type: 'num', len: -1, isConst: false };
      if (name === 'rows') return constant(sc.rows, 'num');
      const col = sc.cols.get(name);
      if (col) return colRef(col, col.data.length);
      const k = sc.consts.get(name);
      if (k !== undefined) return constant(k);
      if (sc.missing.has(name)) return constant(NaN, 'num');
      if (name in CONSTANTS) return constant(CONSTANTS[name], 'num');
      const names = [...sc.cols.keys(), ...sc.consts.keys()];
      const s = suggest(name, names);
      return err(`unknown name \`${name}\``, e.pos, s ? `did you mean \`${s}\`?` : undefined);
    }
    case 'dot': {
      if (e.base === 'theme') return constant(themeColor(sc.theme, e.field, 0));
      const t = sc.tables.get(e.base);
      const col = t?.cols[e.field];
      if (!t || !col) return err(`unknown table column \`${e.base}.${e.field}\``, e.pos);
      return colRef(col, t.rows);
    }
    case 'index': {
      const b = e.base;
      if (!(b.t === 'dot' && b.base === 'theme' && b.field === 'series')) return err('only `theme.series[i]` can be indexed', e.pos);
      const k = rec(e.index);
      if (k.isConst) return constant(themeColor(sc.theme, 'series', Number(k.value)));
      const kf = k.fn;
      return { fn: (i) => themeColor(sc.theme, 'series', kf(i)), type: 'text', len: k.len, isConst: false };
    }
    case 'un': {
      const a = rec(e.a);
      if (e.op === '-') {
        if (a.isConst && typeof a.value === 'number') return constant(-a.value);
        const f = a.fn;
        return { fn: (i) => -f(i), type: 'num', len: a.len, isConst: false };
      }
      const f = a.fn;
      if (a.isConst) return constant(!truthy(a.value));
      return { fn: (i) => !truthy(f(i)), type: 'bool', len: a.len, isConst: false };
    }
    case 'bin': return compileBin(e, rec, sc);
    case 'between': {
      const x = rec(e.x), lo = rec(e.lo), hi = rec(e.hi);
      const len = merge(e.pos, sc.chart, x, lo, hi);
      const [xf, lf, hf] = [x.fn, lo.fn, hi.fn];
      return { fn: (i) => { const v = xf(i); return v >= lf(i) && v <= hf(i); }, type: 'bool', len, isConst: false };
    }
    case 'cond': {
      const c = rec(e.c), a = rec(e.a), b = rec(e.b);
      const len = merge(e.pos, sc.chart, c, a, b);
      const type: VType = a.type === b.type ? a.type : a.type === 'text' || b.type === 'text' ? 'text' : 'num';
      const [cf, af, bf] = [c.fn, a.fn, b.fn];
      if (c.isConst) return truthy(c.value) ? a : b;
      return { fn: (i) => (truthy(cf(i)) ? af(i) : bf(i)), type, len, isConst: false };
    }
    case 'call': return compileCall(e, rec, sc, err);
  }
}

function colRef(col: Column, len: number): Compiled {
  const d = col.data;
  const type: VType = col.kind;
  return { fn: (i) => d[i], type, len, isConst: false, arr: d };
}

export function themeColor(theme: ChartTheme, key: string, k: number): string {
  switch (key) {
    case 'up': case 'green': return theme.up;
    case 'down': case 'red': return theme.down;
    case 'fg': return theme.fg;
    case 'bg': return theme.bg;
    case 'grid': return theme.grid;
    case 'accent': return theme.accent;
    case 'muted': return theme.muted;
    case 'series': {
      const n = theme.series.length;
      const kk = Number.isFinite(k) ? Math.floor(k) : 0;
      return theme.series[((kk % n) + n) % n];
    }
    default: return theme.fg;
  }
}

function compileBin(e: Extract<Expr, { t: 'bin' }>, rec: (x: Expr) => Compiled, sc: Scope): Compiled {
  const a = rec(e.a), b = rec(e.b);
  const len = merge(e.pos, sc.chart, a, b);
  const af = a.fn, bf = b.fn;
  const op = e.op;
  const fold = (r: Compiled): Compiled => (a.isConst && b.isConst ? constant(r.fn(0), r.type) : r);
  let type: VType = 'num';
  let fn: (i: number) => unknown;
  switch (op) {
    case '+':
      if (a.type === 'text' || b.type === 'text') {
        type = 'text';
        const s = (v: unknown) => (typeof v === 'string' ? v : typeof v === 'number' ? fmtNum(v) : String(v));
        fn = (i) => s(af(i)) + s(bf(i));
      } else {
        type = a.type === 'time' || b.type === 'time' ? 'time' : 'num';
        fn = (i) => af(i) + bf(i);
      }
      break;
    case '-':
      type = a.type === 'time' && b.type !== 'time' ? 'time' : 'num';
      fn = (i) => af(i) - bf(i);
      break;
    case '*': fn = (i) => af(i) * bf(i); break;
    case '/': fn = (i) => af(i) / bf(i); break;
    case '^': fn = (i) => Math.pow(af(i), bf(i)); break;
    case 'mod': fn = (i) => { const x = af(i), y = bf(i); return x - y * Math.floor(x / y); }; break;
    case 'div': fn = (i) => Math.floor(af(i) / bf(i)); break;
    case '<': type = 'bool'; fn = (i) => af(i) < bf(i); break;
    case '<=': type = 'bool'; fn = (i) => af(i) <= bf(i); break;
    case '>': type = 'bool'; fn = (i) => af(i) > bf(i); break;
    case '>=': type = 'bool'; fn = (i) => af(i) >= bf(i); break;
    case '==': type = 'bool'; fn = (i) => af(i) === bf(i); break;
    case '!=': type = 'bool'; fn = (i) => { const x = af(i), y = bf(i); return x === x && y === y && x !== y; }; break;
    case 'and': type = 'bool'; fn = (i) => truthy(af(i)) && truthy(bf(i)); break;
    case 'or': type = 'bool'; fn = (i) => truthy(af(i)) || truthy(bf(i)); break;
    default: fn = () => NaN;
  }
  return fold({ fn, type, len, isConst: false });
}

type ErrFn = (message: string, pos: Pos, hint?: string) => never;

function compileCall(e: Extract<Expr, { t: 'call' }>, rec: (x: Expr) => Compiled, sc: Scope, err: ErrFn): Compiled {
  const name = e.fn;
  const info = FUNCS[name];
  if (!info) {
    const s = suggest(name, Object.keys(FUNCS));
    return err(`unknown function \`${name}\``, e.pos, s ? `did you mean \`${s}\`?` : undefined);
  }
  if (e.args.length < info.min || e.args.length > info.max) {
    return err(`\`${name}\` takes ${info.min === info.max ? info.min : `${info.min} to ${info.max}`} argument(s), got ${e.args.length}`, e.pos, info.doc);
  }
  if (name === 'given') {
    const a = e.args[0];
    if (a.t !== 'ref') return err('`given` needs the name of an optional column', a.pos);
    return constant(!sc.missing.has(a.name) && (sc.cols.has(a.name)), 'bool');
  }
  const args = e.args.map(rec);
  const len = merge(e.pos, sc.chart, ...args);
  const f = args.map((a) => a.fn);
  const n0 = (): number => (args[0].len >= 0 ? args[0].len : sc.rows);
  const arrOf = (a: Compiled): Float64Array => materializeNum(a, sc.rows);
  const firstType = args[0]?.type === 'time' ? 'time' : 'num';
  const mk = (fn: (i: number) => unknown, type: VType = 'num'): Compiled => {
    const c: Compiled = { fn, type, len, isConst: false };
    return args.length > 0 && args.every((a) => a.isConst) ? constant(c.fn(0) as Value, type) : c;
  };
  const un = (g: (x: number) => number, type: VType = 'num') => { const a = f[0]; return mk((i) => g(a(i)), type); };
  const windowOf = (a: Compiled, what: string): number => {
    if (!a.isConst || typeof a.value !== 'number' || !(a.value >= 1)) {
      return err(`the window of \`${what}\` must be a constant number of rows (1 or more)`, e.pos, 'e.g. mean(close, 20)');
    }
    return Math.floor(a.value);
  };
  const series = (out: Float64Array, type: VType = 'num'): Compiled => ({
    fn: (i) => out[i], type, len: args[0].len >= 0 ? args[0].len : out.length, isConst: false, arr: out,
  });
  const scalar = (v: number, type: VType = 'num'): Compiled => constant(v, type);

  switch (name) {
    case 'abs': return un(Math.abs);
    case 'sqrt': return un(Math.sqrt);
    case 'log': return un(Math.log);
    case 'log10': return un(Math.log10);
    case 'log2': return un(Math.log2);
    case 'exp': return un(Math.exp);
    case 'floor': return un(Math.floor);
    case 'ceil': return un(Math.ceil);
    case 'sign': return un(Math.sign);
    case 'sin': return un(Math.sin);
    case 'cos': return un(Math.cos);
    case 'isnan': { const a = f[0]; return mk((i) => { const v = a(i); return typeof v === 'number' ? v !== v : false; }, 'bool'); }
    case 'round': {
      if (args.length === 1) return un(Math.round);
      const [a, d] = f;
      return mk((i) => { const p = Math.pow(10, d(i)); return Math.round(a(i) * p) / p; });
    }
    case 'pow': { const [a, b] = f; return mk((i) => Math.pow(a(i), b(i))); }
    case 'clamp': {
      const [a, lo, hi] = f;
      return mk((i) => { const x = a(i), l = lo(i), h = hi(i); return x < l ? l : x > h ? h : x; }, firstType);
    }
    case 'ifnan': { const [a, d] = f; return mk((i) => { const v = a(i); return v !== v ? d(i) : v; }, firstType); }
    case 'min':
    case 'max': {
      const isMax = name === 'max';
      if (args.length === 1) {
        const a = arrOf(args[0]);
        let r = isMax ? -Infinity : Infinity;
        let any = false;
        for (let i = 0; i < a.length; i++) { const v = a[i]; if (v === v) { any = true; if (isMax ? v > r : v < r) r = v; } }
        return scalar(any ? r : NaN, firstType);
      }
      if (args.length === 2 && args[0].len >= 0 && args[1].isConst && typeof args[1].value === 'number' && args[1].value >= 2) {
        return series(rolling(arrOf(args[0]), args[1].value, isMax ? 'max' : 'min'), firstType);
      }
      return mk((i) => {
        let r = f[0](i);
        for (let k = 1; k < f.length; k++) {
          const v = f[k](i);
          if (v !== v || r !== r) return NaN;
          if (isMax ? v > r : v < r) r = v;
        }
        return r;
      }, firstType);
    }
    case 'mean':
    case 'sum': {
      if (args.length === 2) return series(rolling(arrOf(args[0]), windowOf(args[1], name), name === 'mean' ? 'mean' : 'sum'));
      const a = arrOf(args[0]);
      let s = 0, c = 0;
      for (let i = 0; i < a.length; i++) if (a[i] === a[i]) { s += a[i]; c++; }
      return scalar(c === 0 ? NaN : name === 'mean' ? s / c : s);
    }
    case 'rolling_mean': case 'rolling_sum': case 'rolling_min': case 'rolling_max':
      return series(rolling(arrOf(args[0]), windowOf(args[1], name), name.slice(8) as 'mean' | 'sum' | 'min' | 'max'));
    case 'median': return scalar(quantileSorted(Float64Array.from(finiteOf(arrOf(args[0]))).sort(), 0.5));
    case 'std': return scalar(stdDev(arrOf(args[0])));
    case 'first': { const a = arrOf(args[0]); let r = NaN; for (let i = 0; i < a.length; i++) if (a[i] === a[i]) { r = a[i]; break; } return scalar(r, firstType); }
    case 'last': { const a = arrOf(args[0]); let r = NaN; for (let i = a.length - 1; i >= 0; i--) if (a[i] === a[i]) { r = a[i]; break; } return scalar(r, firstType); }
    case 'cum': return series(cumulative(arrOf(args[0]), 'sum'));
    case 'runmax': return series(cumulative(arrOf(args[0]), 'max'), firstType);
    case 'runmin': return series(cumulative(arrOf(args[0]), 'min'), firstType);
    case 'prev':
    case 'next': {
      const sign = name === 'prev' ? -1 : 1;
      const k = args.length === 2 ? Math.floor(Number(args[1].isConst ? args[1].value : NaN)) : 1;
      if (args.length === 2 && !(args[1].isConst && Number.isFinite(k) && k >= 1)) {
        return err(`the step of \`${name}\` must be a constant number of rows (1 or more)`, e.pos);
      }
      const a = f[0];
      const total = n0();
      return { fn: (i) => { const j = i + sign * k; return j >= 0 && j < total ? a(j) : NaN; }, type: firstType, len, isConst: false };
    }
    case 'norm': {
      const a = arrOf(args[0]);
      let mn = Infinity, mx = -Infinity;
      for (let i = 0; i < a.length; i++) { const v = a[i]; if (v === v) { if (v < mn) mn = v; if (v > mx) mx = v; } }
      const out = new Float64Array(a.length);
      const span = mx - mn;
      for (let i = 0; i < a.length; i++) out[i] = span > 0 ? (a[i] - mn) / span : a[i] === a[i] ? 0 : NaN;
      return series(out);
    }
    case 'code': {
      const c = args[0];
      const total = n0();
      const map = new Map<unknown, number>();
      const out = new Float64Array(total);
      for (let i = 0; i < total; i++) {
        const v = c.fn(i);
        let id = map.get(v);
        if (id === undefined) { id = map.size; map.set(v, id); }
        out[i] = id;
      }
      return series(out);
    }
    case 'ramp': {
      const t = f[0];
      let palName = 'viridis';
      if (args.length === 2) {
        if (!args[1].isConst || typeof args[1].value !== 'string') return err('the palette of `ramp` must be a constant name like "viridis"', e.pos);
        palName = args[1].value;
      }
      const pal = getPalette(palName, sc.theme);
      return { fn: (i) => { const v = t(i); if (!(v === v)) return sc.theme.muted; return pal.css[Math.max(0, Math.min(255, Math.round(v * 255)))]; }, type: 'text', len, isConst: false };
    }
    case 'series': { const k = f[0]; return mk((i) => themeColor(sc.theme, 'series', k(i)), 'text'); }
    case 'text': {
      const a = f[0];
      return mk((i) => { const v = a(i); return typeof v === 'string' ? v : typeof v === 'number' ? fmtNum(v) : String(v); }, 'text');
    }
    case 'fmt': {
      const a = f[0];
      const d = args.length === 2 ? f[1] : () => 2;
      return mk((i) => fmtNum(a(i), d(i)), 'text');
    }
  }
  return err(`function \`${name}\` is not implemented`, e.pos);
}

/** evaluate a constant expression (options, layout); throws if it reads columns */
export function evalConst(e: Expr, sc: Scope): Value {
  const c = compileExpr(e, sc);
  if (!c.isConst) {
    throw new ChartError('this value must not depend on data columns', e.pos, undefined, sc.chart);
  }
  return c.value as Value;
}
