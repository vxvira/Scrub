// Windowed plot loading: binary search over sorted x, thinning to about one point per bucket, candle aggregation.
// Run: node --test app/test/features/windowed.test.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';

import { planWindowed, fetchWindow, extentOf, lowerBoundRow, upperBoundRow, decodeColumn } from '../../src/lib/charts/windowed.ts';

function memReader(files) {
  const reads = { n: 0, bytes: 0 };
  return {
    reads,
    size: async (f) => files[f].byteLength,
    read: async (f, off, len) => {
      reads.n++; reads.bytes += len;
      const b = files[f];
      return new Uint8Array(b.buffer, b.byteOffset + off, Math.max(0, Math.min(len, b.byteLength - off))).slice();
    },
  };
}

const N = 1_000_000;
function series() {
  const t = new BigInt64Array(N), y = new Float64Array(N);
  for (let i = 0; i < N; i++) { t[i] = BigInt(i) * 1_000_000_000n; y[i] = Math.sin(i / 5000) * 100 + (i === 654321 ? 500 : 0); }
  return { t, y };
}

test('plans a big sorted line layer and thins a window, keeping the spike', async () => {
  const { t, y } = series();
  const files = { 't.col': new Uint8Array(t.buffer), 'y.col': new Uint8Array(y.buffer) };
  const rd = memReader(files);
  const plot = { type: 'line', layers: [{ type: 'line', rows: N, columns: { x: { dtype: 'time', file: 't.col' }, y: { dtype: 'f64', file: 'y.col' } } }] };
  const plan = await planWindowed(plot, 100_000, (f) => f, rd);
  assert.equal(plan.size, 1);
  const l = plan.get(0);
  assert.equal(l.rows, N);
  const [x0, x1] = await extentOf(rd, l);
  assert.equal(x0, 0);
  assert.equal(x1, (N - 1) * 1000);
  const w = await fetchWindow(rd, l, x0, x1, 1000);
  assert.ok(w.data.rows <= 2000, `rows ${w.data.rows}`);
  assert.ok(w.data.rows > 500);
  const ys = w.data.cols.y.data;
  assert.ok(Math.max(...ys) > 400, 'the single-row spike (about 500) is kept, normal values stay under 100');
  const xs = w.data.cols.x.data;
  for (let i = 1; i < xs.length; i++) assert.ok(xs[i] >= xs[i - 1], 'x ascending');
  assert.equal(w.data.cols.x.kind, 'time');
});

test('a narrow window reads few bytes and returns raw rows', async () => {
  const { t, y } = series();
  const rd = memReader({ 't.col': new Uint8Array(t.buffer), 'y.col': new Uint8Array(y.buffer) });
  const plot = { type: 'line', layers: [{ type: 'line', rows: N, columns: { x: { dtype: 'time', file: 't.col' }, y: { dtype: 'f64', file: 'y.col' } } }] };
  const l = (await planWindowed(plot, 100_000, (f) => f, rd)).get(0);
  rd.reads.bytes = 0;
  const w = await fetchWindow(rd, l, 500_000 * 1000, 500_100 * 1000, 1000);
  assert.ok(w.data.rows >= 100 && w.data.rows <= 105, `rows ${w.data.rows}`);
  assert.ok(rd.reads.bytes < 100_000, `read ${rd.reads.bytes} bytes`);
  assert.equal(await lowerBoundRow(rd, l, 10_000), 10);
  assert.equal(await upperBoundRow(rd, l, 10_000), 11);
});

test('candles aggregate per bucket', async () => {
  const n = 400_000;
  const t = new BigInt64Array(n), o = new Float64Array(n), h = new Float64Array(n), lo = new Float64Array(n), c = new Float64Array(n);
  for (let i = 0; i < n; i++) { t[i] = BigInt(i) * 60_000_000_000n; o[i] = i; h[i] = i + 2; lo[i] = i - 1; c[i] = i + 1; }
  const files = { t: new Uint8Array(t.buffer), o: new Uint8Array(o.buffer), h: new Uint8Array(h.buffer), l: new Uint8Array(lo.buffer), c: new Uint8Array(c.buffer) };
  const rd = memReader(files);
  const plot = { type: 'candles', layers: [{ type: 'candles', rows: n, columns: {
    time: { dtype: 'time', file: 't' }, open: { dtype: 'f64', file: 'o' }, high: { dtype: 'f64', file: 'h' }, low: { dtype: 'f64', file: 'l' }, close: { dtype: 'f64', file: 'c' } } }] };
  const l = (await planWindowed(plot, 100_000, (f) => f, rd)).get(0);
  const [a, b] = await extentOf(rd, l);
  const w = await fetchWindow(rd, l, a, b, 100);
  const d = w.data.cols;
  assert.ok(w.data.rows <= 101 && w.data.rows >= 99);
  assert.equal(d.open.data[0], 0);
  assert.equal(d.low.data[0], -1);
  const k = w.data.rows - 1;
  assert.equal(d.close.data[k], n);
  assert.equal(d.high.data[k], n + 1);
  assert.ok(d.high.data[0] > d.open.data[0]);
});

test('small, unsorted and compress_gaps layers stay eager', async () => {
  const t = new BigInt64Array(200_000);
  for (let i = 0; i < t.length; i++) t[i] = BigInt((i * 7919) % 200_000);
  const y = new Float64Array(t.length);
  const files = { t: new Uint8Array(t.buffer), y: new Uint8Array(y.buffer) };
  const mk = (extra = {}, rows = 200_000) => ({ type: 'line', layers: [{ type: 'line', rows, columns: { x: { dtype: 'time', file: 't' }, y: { dtype: 'f64', file: 'y' } }, ...extra }] });
  assert.equal((await planWindowed(mk(), 100_000, (f) => f, memReader(files))).size, 0, 'unsorted');
  assert.equal((await planWindowed(mk({}, 50), 100_000, (f) => f, memReader(files))).size, 0, 'small');
  const sorted = new BigInt64Array(200_000).map((_, i) => BigInt(i));
  const f2 = { t: new Uint8Array(sorted.buffer), y: new Uint8Array(y.buffer) };
  assert.equal((await planWindowed(mk(), 100_000, (f) => f, memReader(f2))).size, 1);
  assert.equal((await planWindowed(mk({ options: { compress_gaps: true } }), 100_000, (f) => f, memReader(f2))).size, 0, 'compress_gaps');
  assert.equal((await planWindowed(mk(), 0, (f) => f, memReader(f2))).size, 0, 'disabled');
});

test('decodeColumn handles time and unaligned bytes', () => {
  const b = new BigInt64Array([1_500_000_000n, 3_000_000_000n]);
  const raw = new Uint8Array(b.byteLength + 1);
  raw.set(new Uint8Array(b.buffer), 1);
  assert.deepEqual([...decodeColumn(raw.subarray(1), 'time')], [1500, 3000]);
});

test('a nan gap row survives thinning so lines still break', async () => {
  const n = 300_000;
  const t = new BigInt64Array(n), y = new Float64Array(n);
  for (let i = 0; i < n; i++) { t[i] = BigInt(i) * 1_000_000_000n; y[i] = 100 + (i % 7); }
  y[150_000] = NaN; // gap marker
  const rd = memReader({ t: new Uint8Array(t.buffer), y: new Uint8Array(y.buffer) });
  const plot = { type: 'line', layers: [{ type: 'line', rows: n, columns: { x: { dtype: 'time', file: 't' }, y: { dtype: 'f64', file: 'y' } } }] };
  const l = (await planWindowed(plot, 100_000, (f) => f, rd)).get(0);
  const [a, b] = await extentOf(rd, l);
  const w = await fetchWindow(rd, l, a, b, 500);
  const ys = [...w.data.cols.y.data];
  assert.equal(ys.filter((v) => v !== v).length, 1, 'one gap row kept');
  const xs = w.data.cols.x.data;
  for (let i = 1; i < xs.length; i++) assert.ok(xs[i] >= xs[i - 1]);
});
