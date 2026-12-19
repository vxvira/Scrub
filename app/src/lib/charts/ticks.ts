// Tick generation and label formatting for numeric, log and time (UTC) axes. Pure functions.

export interface NumTick { value: number; label: string; major: boolean }

const SMALL = 1e-12;

/** 1, 2, 5 x 10^k step so that about `count` ticks cover `span` */
export function niceStep(span: number, count: number): number {
  if (!(span > 0) || !(count > 0)) return 1;
  const raw = span / count;
  const pow = Math.pow(10, Math.floor(Math.log10(raw)));
  const f = raw / pow;
  const m = f < 1.5 ? 1 : f < 3.5 ? 2 : f < 7.5 ? 5 : 10;
  return m * pow;
}

export function decimalsForStep(step: number): number {
  if (!(step > 0)) return 0;
  const k = Math.floor(Math.log10(step) + 1e-9);
  const m = step / Math.pow(10, k);
  // 2.5-style steps are never produced, but guard against them anyway
  const extra = Math.abs(m - Math.round(m)) > 1e-6 ? 1 : 0;
  return Math.max(0, Math.min(12, -k + extra));
}

function group(intStr: string): string {
  return intStr.replace(/\B(?=(\d{3})+(?!\d))/g, ',');
}

export function formatPlain(v: number, decimals: number): string {
  if (!Number.isFinite(v)) return String(v);
  const s = Math.abs(v).toFixed(decimals);
  const [i, f] = s.split('.');
  const body = group(i) + (f ? '.' + f : '');
  return (v < 0 && Number(s) !== 0 ? '-' : '') + body;
}

const UNITS: Array<[number, string]> = [[1e12, 'T'], [1e9, 'B'], [1e6, 'M'], [1e3, 'k']];

/** format a tick value given the tick step (so all labels on an axis share decimals) */
export function formatTickNumber(v: number, step: number, maxAbs: number): string {
  if (v === 0) return '0';
  if (Math.abs(v) < 1e-12) return '0';
  if (maxAbs >= 1e15 || (step > 0 && step < 1e-6)) return v.toExponential(2).replace(/\.?0+e/, 'e');
  if (step >= 1e3 && maxAbs >= 1e5) {
    for (const [u, s] of UNITS) {
      if (Math.abs(v) >= u || (u === 1e3 && Math.abs(v) >= 1)) {
        const dec = decimalsForStep(step / u);
        return formatPlain(v / u, dec) + s;
      }
    }
  }
  return formatPlain(v, decimalsForStep(step));
}

export function numericTicks(lo: number, hi: number, count: number): { ticks: NumTick[]; step: number } {
  if (!(hi > lo) || !Number.isFinite(lo) || !Number.isFinite(hi)) return { ticks: [], step: 1 };
  const step = niceStep(hi - lo, Math.max(2, count));
  const first = Math.ceil(lo / step - SMALL);
  const last = Math.floor(hi / step + SMALL);
  const maxAbs = Math.max(Math.abs(lo), Math.abs(hi));
  const dec = Math.min(12, decimalsForStep(step) + 2);
  const ticks: NumTick[] = [];
  for (let k = first; k <= last && ticks.length < 1000; k++) {
    const value = Number((k * step).toFixed(dec));
    ticks.push({ value, label: formatTickNumber(value, step, maxAbs), major: true });
  }
  return { ticks, step };
}

export function formatLogTick(v: number): string {
  if (v >= 1e-3 && v < 1e6) return formatPlain(v, v >= 1 ? 0 : Math.min(6, Math.ceil(-Math.log10(v)) + 0));
  return v.toExponential(0).replace('e+', 'e');
}

/** log10 axis: majors are labelled, minors are plain tick marks. lo and hi must be > 0 */
export function logTicks(lo: number, hi: number, count: number): { ticks: NumTick[]; minor: number[] } {
  if (!(lo > 0) || !(hi > lo)) return { ticks: [], minor: [] };
  const l0 = Math.log10(lo), l1 = Math.log10(hi);
  const decades = l1 - l0;
  const ticks: NumTick[] = [];
  const minor: number[] = [];
  const e0 = Math.floor(l0 - 1e-9), e1 = Math.ceil(l1 + 1e-9);
  if (decades * 3 <= count) {
    for (let e = e0; e <= e1; e++) {
      for (const m of [1, 2, 3, 4, 5, 6, 7, 8, 9]) {
        const v = m * Math.pow(10, e);
        if (v < lo * (1 - 1e-12) || v > hi * (1 + 1e-12)) continue;
        if (m === 1 || m === 2 || m === 5) ticks.push({ value: v, label: formatLogTick(v), major: m === 1 });
        else minor.push(v);
      }
    }
  } else {
    const stride = Math.max(1, Math.ceil(decades / Math.max(2, count)));
    for (let e = e0; e <= e1; e++) {
      const v = Math.pow(10, e);
      if (v < lo * (1 - 1e-12) || v > hi * (1 + 1e-12)) continue;
      if (e % stride === 0) ticks.push({ value: v, label: formatLogTick(v), major: true });
      else minor.push(v);
      if (stride === 1 && decades <= 8) {
        for (let m = 2; m <= 9; m++) {
          const w = m * v;
          if (w >= lo && w <= hi) minor.push(w);
        }
      }
    }
  }
  return { ticks, minor };
}

// ---------------------------------------------------------------- time

const SEC = 1000, MIN = 60 * SEC, HOUR = 60 * MIN, DAY = 24 * HOUR;
const MONTHS = ['Jan', 'Feb', 'Mar', 'Apr', 'May', 'Jun', 'Jul', 'Aug', 'Sep', 'Oct', 'Nov', 'Dec'];

type TUnit = 'ms' | 's' | 'm' | 'h' | 'd' | 'w' | 'M' | 'y';
interface TStep { unit: TUnit; k: number; approx: number }

const TSTEPS: TStep[] = [];
for (const k of [1, 2, 5, 10, 20, 50, 100, 200, 500]) TSTEPS.push({ unit: 'ms', k, approx: k });
for (const k of [1, 2, 5, 10, 15, 30]) TSTEPS.push({ unit: 's', k, approx: k * SEC });
for (const k of [1, 2, 5, 10, 15, 30]) TSTEPS.push({ unit: 'm', k, approx: k * MIN });
for (const k of [1, 2, 3, 6, 12]) TSTEPS.push({ unit: 'h', k, approx: k * HOUR });
TSTEPS.push({ unit: 'd', k: 1, approx: DAY }, { unit: 'd', k: 2, approx: 2 * DAY }, { unit: 'w', k: 1, approx: 7 * DAY });
for (const k of [1, 2, 3, 6]) TSTEPS.push({ unit: 'M', k, approx: k * 30.4375 * DAY });
for (let p = 0; p < 6; p++) for (const k of [1, 2, 5]) TSTEPS.push({ unit: 'y', k: k * Math.pow(10, p), approx: k * Math.pow(10, p) * 365.25 * DAY });

export interface TimeTick { t: number; label: string; major: boolean }
export interface TimeTickSet { ticks: TimeTick[]; unit: TUnit; k: number; stepMs: number }

function p2(n: number): string { return n < 10 ? '0' + n : String(n); }
function p3(n: number): string { return n < 10 ? '00' + n : n < 100 ? '0' + n : String(n); }

/** label for a tick, chosen by the largest calendar boundary the tick sits on (multi-scale labels) */
export function timeTickLabel(t: number, offsetMin = 0): { label: string; level: number } {
  const d = new Date(t + offsetMin * MIN);
  const ms = d.getUTCMilliseconds(), s = d.getUTCSeconds(), mi = d.getUTCMinutes(), h = d.getUTCHours();
  const day = d.getUTCDate(), mo = d.getUTCMonth(), y = d.getUTCFullYear();
  if (ms === 0 && s === 0 && mi === 0 && h === 0) {
    if (day === 1 && mo === 0) return { label: String(y), level: 6 };
    if (day === 1) return { label: MONTHS[mo], level: 5 };
    return { label: `${MONTHS[mo]} ${day}`, level: 4 };
  }
  if (ms === 0 && s === 0) return { label: `${p2(h)}:${p2(mi)}`, level: mi === 0 ? 3 : 2 };
  if (ms === 0) return { label: `${p2(h)}:${p2(mi)}:${p2(s)}`, level: 1 };
  return { label: `${p2(h)}:${p2(mi)}:${p2(s)}.${p3(ms)}`, level: 0 };
}

const UNIT_LEVEL: Record<TUnit, number> = { ms: 0, s: 1, m: 2, h: 3, d: 4, w: 4, M: 5, y: 6 };

export function timeTicks(
  t0: number, t1: number, maxCount: number, offsetMin = 0, labelWidth?: (s: string) => number, pxWidth = 0,
): TimeTickSet {
  const span = t1 - t0;
  if (!(span > 0) || !Number.isFinite(span)) return { ticks: [], unit: 'd', k: 1, stepMs: DAY };
  const sample: Record<TUnit, string> = { ms: '00:00:00.000', s: '00:00:00', m: '00:00', h: '00:00', d: 'Mar 15', w: 'Mar 15', M: 'Mar', y: '2024' };
  let chosen = TSTEPS[TSTEPS.length - 1];
  for (const st of TSTEPS) {
    const count = span / st.approx;
    const allowed = labelWidth && pxWidth > 0 ? Math.max(2, Math.floor(pxWidth / (labelWidth(sample[st.unit]) + 18))) : maxCount;
    if (count <= Math.min(maxCount, allowed) || (count <= 1.5 && st === TSTEPS[TSTEPS.length - 1])) { chosen = st; break; }
  }
  const off = offsetMin * MIN;
  const a = t0 + off, b = t1 + off;
  const out: number[] = []; // local times
  const cap = 4000;
  switch (chosen.unit) {
    case 'ms': case 's': case 'm': case 'h': {
      const unitMs = chosen.unit === 'ms' ? 1 : chosen.unit === 's' ? SEC : chosen.unit === 'm' ? MIN : HOUR;
      const step = chosen.k * unitMs;
      for (let v = Math.ceil(a / step) * step; v <= b && out.length < cap; v += step) out.push(v);
      break;
    }
    case 'd': case 'w': {
      for (let day = Math.ceil(a / DAY); day * DAY <= b && out.length < cap; day++) {
        if (chosen.unit === 'w') { if (((day + 4) % 7 + 7) % 7 !== 1) continue; }
        else if (chosen.k > 1) {
          const dom = new Date(day * DAY).getUTCDate();
          if ((dom - 1) % chosen.k !== 0) continue;
        }
        out.push(day * DAY);
      }
      break;
    }
    case 'M': {
      const d0 = new Date(a);
      let y = d0.getUTCFullYear(), m = d0.getUTCMonth();
      if (Date.UTC(y, m, 1) < a) { m++; if (m > 11) { m = 0; y++; } }
      for (; out.length < cap; ) {
        const v = Date.UTC(y, m, 1);
        if (v > b) break;
        if (m % chosen.k === 0) out.push(v);
        m++;
        if (m > 11) { m = 0; y++; }
      }
      break;
    }
    case 'y': {
      let y = new Date(a).getUTCFullYear();
      if (Date.UTC(y, 0, 1) < a) y++;
      for (; out.length < cap; y++) {
        const v = Date.UTC(y, 0, 1);
        if (v > b) break;
        if (y % chosen.k === 0) out.push(v);
      }
      break;
    }
  }
  const level = UNIT_LEVEL[chosen.unit];
  const ticks: TimeTick[] = out.map((lv) => {
    const t = lv - off;
    const { label, level: lv2 } = timeTickLabel(t, offsetMin);
    return { t, label, major: lv2 > level || chosen.unit === 'y' };
  });
  return { ticks, unit: chosen.unit, k: chosen.k, stepMs: chosen.approx };
}

/** full timestamp for crosshair readouts, trimmed to the needed precision */
export function formatTimeFull(t: number, offsetMin = 0): string {
  if (!Number.isFinite(t)) return '';
  const d = new Date(t + offsetMin * MIN);
  const date = `${d.getUTCFullYear()}-${p2(d.getUTCMonth() + 1)}-${p2(d.getUTCDate())}`;
  const h = d.getUTCHours(), mi = d.getUTCMinutes(), s = d.getUTCSeconds(), ms = d.getUTCMilliseconds();
  if (h === 0 && mi === 0 && s === 0 && ms === 0) return date;
  let out = `${date} ${p2(h)}:${p2(mi)}`;
  if (s !== 0 || ms !== 0) out += `:${p2(s)}`;
  if (ms !== 0) out += `.${p3(ms)}`;
  return out;
}

/** hover / readout number formatting: up to 6 significant digits, grouped thousands */
export function formatReadout(v: number, isInt = false): string {
  if (v !== v) return 'nan';
  if (!Number.isFinite(v)) return v > 0 ? 'inf' : '-inf';
  if (isInt || Number.isInteger(v)) {
    if (Math.abs(v) < 1e15) return formatPlain(v, 0);
  }
  const a = Math.abs(v);
  if (a !== 0 && (a >= 1e12 || a < 1e-5)) return v.toExponential(3);
  const sig = Number(v.toPrecision(7));
  const dec = Math.min(8, Math.max(0, 6 - Math.floor(Math.log10(Math.abs(sig) || 1))));
  const s = formatPlain(sig, dec);
  return s.includes('.') ? s.replace(/\.?0+$/, '') : s;
}
