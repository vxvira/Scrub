// Table and plot models. Run: node --test app/test/features/outputs.test.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';

import {
  alignFor, clampWidth, cycleSort, formatCell, initialWidths, normalizeRange, parseTableJson, scrollToRow, searchRows,
  selectionToTsv, sortOrder, toCsv, truncationNote, visibleRange,
} from '../../src/renderer/features/outputs/table-model.ts';
import {
  clampDomain, columnPath, emptyView, imageFileName, isZoomed, nearest2d, nearestSorted, panDomain, pixelsToDomain, resetView,
  toggleLayer, wheelFactor, zoomDomain,
} from '../../src/renderer/features/outputs/plot-model.ts';

const TABLE = parseTableJson({
  title: 'trades',
  rows_total: 2500,
  columns: [{ name: 'time', dtype: 'time' }, { name: 'side', dtype: 'text' }, { name: 'qty', dtype: 'int' }, { name: 'pnl', dtype: 'float' }, { name: 'win', dtype: 'bool' }],
  rows: [
    ['2024-03-15T09:30:00.000Z', 'long', 2, 12.5, true],
    ['2024-03-15T09:35:00.000Z', 'short', 10, -3.25, false],
    ['2024-03-15T09:40:00.000Z', 'long', 1, null, true],
    ['2024-03-15T09:45:00.000Z', 'short', 3, 100, true],
    ['2024-03-15T09:50:00.000Z', 'long', 3, 7, false],
  ],
});

test('parseTableJson reads the documented shape and tolerates junk', () => {
  assert.equal(TABLE.columns.length, 5);
  assert.equal(TABLE.rows.length, 5);
  assert.equal(TABLE.rowsTotal, 2500);
  const bad = parseTableJson({ columns: [{}, { name: 3 }], rows: [[1], 'x', null], rows_total: 0 });
  assert.deepEqual(bad.columns.map((c) => c.name), ['c0', 'c1']);
  assert.equal(bad.rows.length, 1);
  assert.equal(bad.rowsTotal, 1, 'rows_total never reports fewer rows than are stored');
  assert.deepEqual(parseTableJson(null).rows, []);
});

test('alignment follows the column type', () => {
  assert.equal(alignFor('int'), 'right');
  assert.equal(alignFor('float'), 'right');
  assert.equal(alignFor('f64'), 'right');
  assert.equal(alignFor('text'), 'left');
  assert.equal(alignFor('time'), 'left');
  assert.equal(alignFor('bool'), 'center');
});

test('cell formatting', () => {
  assert.equal(formatCell(12.5, 'float'), '12.5');
  assert.equal(formatCell(3, 'int'), '3');
  assert.equal(formatCell(0.1 + 0.2, 'float'), '0.3');
  assert.equal(formatCell(null, 'float'), 'nan');
  assert.equal(formatCell(null, 'text'), '');
  assert.equal(formatCell(true, 'bool'), 'true');
  assert.equal(formatCell('2024-03-15T09:30:00.000Z', 'time'), '2024-03-15 09:30:00');
  // the seconds of a time without a fraction must survive ("09:30:00Z" once became "09:30:")
  assert.equal(formatCell('2024-03-15T09:30:00Z', 'time'), '2024-03-15 09:30:00');
  assert.equal(formatCell('2024-03-15T09:30:10Z', 'time'), '2024-03-15 09:30:10');
  assert.equal(formatCell('2024-03-15T09:30:00.500000Z', 'time'), '2024-03-15 09:30:00.5');
  assert.equal(formatCell('2024-03-15T09:30:00.000000001Z', 'time'), '2024-03-15 09:30:00.000000001');
  assert.equal(formatCell('2024-03-15T09:30:00.000000Z', 'time'), '2024-03-15 09:30:00');
  assert.equal(formatCell(1e21, 'float'), '1e+21');
});

test('sorting: numeric, text, descending, missing values last, stable', () => {
  const pnl = sortOrder(TABLE.rows, TABLE.columns, { col: 3, dir: 'asc' });
  assert.deepEqual(Array.from(pnl), [1, 4, 0, 3, 2], 'null (NaN) last');
  const pnlDesc = sortOrder(TABLE.rows, TABLE.columns, { col: 3, dir: 'desc' });
  assert.deepEqual(Array.from(pnlDesc), [3, 0, 4, 1, 2], 'null still last');
  const qty = sortOrder(TABLE.rows, TABLE.columns, { col: 2, dir: 'asc' });
  assert.deepEqual(Array.from(qty), [2, 0, 3, 4, 1], 'numbers compare as numbers (10 after 3)');
  const side = sortOrder(TABLE.rows, TABLE.columns, { col: 1, dir: 'asc' });
  assert.deepEqual(Array.from(side), [0, 2, 4, 1, 3], 'ties keep the original order');
  assert.deepEqual(Array.from(sortOrder(TABLE.rows, TABLE.columns, null)), [0, 1, 2, 3, 4]);
  const sub = sortOrder(TABLE.rows, TABLE.columns, { col: 2, dir: 'desc' }, Uint32Array.from([0, 2, 4]));
  assert.deepEqual(Array.from(sub), [4, 0, 2]);
});

test('clicking a header cycles asc, desc, off', () => {
  let s = cycleSort(null, 2);
  assert.deepEqual(s, { col: 2, dir: 'asc' });
  s = cycleSort(s, 2);
  assert.deepEqual(s, { col: 2, dir: 'desc' });
  assert.equal(cycleSort(s, 2), null);
  assert.deepEqual(cycleSort(s, 3), { col: 3, dir: 'asc' });
});

test('search matches every term anywhere in the row', () => {
  assert.deepEqual(Array.from(searchRows(TABLE.rows, TABLE.columns, 'long')), [0, 2, 4]);
  assert.deepEqual(Array.from(searchRows(TABLE.rows, TABLE.columns, 'LONG true')), [0, 2]);
  assert.deepEqual(Array.from(searchRows(TABLE.rows, TABLE.columns, '09:45')), [3]);
  assert.deepEqual(Array.from(searchRows(TABLE.rows, TABLE.columns, 'zzz')), []);
  assert.equal(searchRows(TABLE.rows, TABLE.columns, '   '), null, 'an empty query shows everything');
});

test('virtualization math', () => {
  const r = visibleRange(0, 200, 20, 1000, 2);
  assert.deepEqual([r.start, r.end, r.offsetTop, r.totalHeight], [0, 12, 0, 20000]);
  const mid = visibleRange(1000, 200, 20, 1000, 2);
  assert.deepEqual([mid.start, mid.end, mid.offsetTop], [48, 62, 960]);
  const bottom = visibleRange(1e9, 200, 20, 1000, 2);
  assert.equal(bottom.end, 1000);
  assert.equal(bottom.start, 988);
  const few = visibleRange(0, 500, 20, 3, 6);
  assert.deepEqual([few.start, few.end], [0, 3]);
  assert.deepEqual(visibleRange(0, 0, 20, 10), { start: 0, end: 0, offsetTop: 0, totalHeight: 200 });
  assert.deepEqual(visibleRange(0, 100, 20, 0), { start: 0, end: 0, offsetTop: 0, totalHeight: 0 });
  assert.equal(scrollToRow(2, 0, 100, 20), null);
  assert.equal(scrollToRow(10, 0, 100, 20), 120);
  assert.equal(scrollToRow(1, 100, 100, 20), 20);
});

test('column widths are clamped and follow the content', () => {
  const w = initialWidths(TABLE, 8);
  assert.equal(w.length, 5);
  assert.ok(w[0] > w[2], 'timestamp column is wider than qty');
  assert.ok(w.every((x) => x >= 48 && x <= 420));
  assert.equal(clampWidth(3), 48);
  assert.equal(clampWidth(99999), 2000);
});

test('CSV export quotes fields and follows the view order', () => {
  const data = parseTableJson({ columns: [{ name: 'a,b', dtype: 'text' }, { name: 'n', dtype: 'float' }], rows: [['x "y"', 1.5], ['multi\nline', null], ['plain', 2]] });
  assert.equal(toCsv(data, [2, 0, 1]), '"a,b",n\r\nplain,2\r\n"x ""y""",1.5\r\n"multi\nline",\r\n');
  assert.equal(toCsv(TABLE, [3]).split('\r\n')[1], '2024-03-15T09:45:00.000Z,short,3,100,true');
  assert.equal(toCsv(TABLE, [0], ';').split('\r\n')[0], 'time;side;qty;pnl;win');
});

test('selection to TSV', () => {
  const order = [4, 3, 2, 1, 0];
  const range = normalizeRange({ r: 1, c: 3 }, { r: 0, c: 2 });
  assert.deepEqual(range, { r0: 0, c0: 2, r1: 1, c1: 3 });
  assert.equal(selectionToTsv(TABLE, order, range), '3\t7\n3\t100');
  assert.equal(selectionToTsv(TABLE, order, range, true), 'qty\tpnl\n3\t7\n3\t100');
  assert.equal(selectionToTsv(TABLE, order, { r0: 2, c0: 3, r1: 2, c1: 3 }), 'nan');
});

test('truncation note appears only when rows are missing', () => {
  assert.match(truncationNote(TABLE), /first 5 of 2,500 rows/);
  assert.equal(truncationNote(parseTableJson({ columns: [], rows: [[1]], rows_total: 1 })), null);
});

// ---------------------------------------------------------------- plot model

test('zoom keeps the anchor fixed, pan shifts', () => {
  const z = zoomDomain([0, 100], 25, 0.5);
  assert.deepEqual(z, [12.5, 62.5]);
  assert.equal((25 - z[0]) / (z[1] - z[0]), 0.25, 'the anchor stays at the same screen fraction');
  assert.deepEqual(panDomain([10, 20], -5), [5, 15]);
  assert.deepEqual(zoomDomain([0, 100], 100, 2), [-100, 100]);
});

test('clampDomain limits span and keeps data in view', () => {
  assert.deepEqual(clampDomain([0, 100], [0, 100]), [0, 100]);
  const wide = clampDomain([-1000, 1000], [0, 100], 2);
  assert.equal(wide[1] - wide[0], 200);
  const tiny = clampDomain([50, 50], [0, 100], 2, 1);
  assert.equal(tiny[1] - tiny[0], 1);
  const away = clampDomain([500, 600], [0, 100]);
  assert.ok(away[0] < 100, 'cannot pan the data out of view');
  const left = clampDomain([-500, -400], [0, 100]);
  assert.ok(left[1] > 0);
});

test('wheel factor is symmetric and bounded', () => {
  assert.ok(wheelFactor(-100) < 1 && wheelFactor(100) > 1);
  assert.ok(Math.abs(wheelFactor(100) * wheelFactor(-100) - 1) < 1e-9);
  assert.equal(wheelFactor(1e9), 2);
  assert.equal(wheelFactor(-1e9), 0.5);
  assert.ok(wheelFactor(3, 1) > wheelFactor(3, 0), 'line deltas count as 16 pixels');
});

test('view state: zoomed, reset keeps legend toggles, last layer cannot be hidden', () => {
  let v = emptyView();
  assert.equal(isZoomed(v), false);
  v.x = [1, 2];
  v.hidden = toggleLayer(v.hidden, 0, 2);
  assert.equal(isZoomed(v), true);
  v = resetView(v);
  assert.equal(isZoomed(v), false);
  assert.ok(v.hidden.has(0));
  assert.ok(!toggleLayer(v.hidden, 1, 2).has(1), 'refuses to hide every layer');
  assert.ok(!toggleLayer(v.hidden, 0, 2).has(0), 'toggles back on');
});

test('pixelsToDomain orders the interval', () => {
  const inv = (p) => p / 10;
  assert.deepEqual(pixelsToDomain(inv, 50, 20), [2, 5]);
});

test('nearestSorted finds the closest value, stepping over NaN', () => {
  const a = [1, 2, 4, 8, 16];
  assert.equal(nearestSorted(a, 3.4), 2);
  assert.equal(nearestSorted(a, 3.0), 1);
  assert.equal(nearestSorted(a, -5), 0);
  assert.equal(nearestSorted(a, 99), 4);
  assert.equal(nearestSorted([], 1), -1);
  assert.equal(nearestSorted([NaN, NaN], 1), -1);
  const nan = [1, NaN, 5, NaN, 9];
  assert.equal(nearestSorted(nan, 4.9), 2);
  assert.equal(nearestSorted(nan, 8), 4);
  assert.equal(nearestSorted(nan, 2), 0);
  const big = Float64Array.from({ length: 100000 }, (_, i) => i * 2);
  assert.equal(nearestSorted(big, 77777.5), 38889, 'binary search on a long array');
});

test('nearest2d picks the closest dot in pixels and respects the radius', () => {
  const xs = [0, 10, 20];
  const ys = [0, 10, 20];
  const id = (v) => v;
  assert.equal(nearest2d(xs, ys, 11, 9, id, id), 1);
  assert.equal(nearest2d(xs, ys, 500, 500, id, id), -1);
  assert.equal(nearest2d([NaN, 5], [1, 5], 5, 5, id, id), 1);
});

test('column files resolve next to plot.json', () => {
  assert.equal(columnPath('C:\\run\\2.plot\\plot.json', 'time.col'), 'C:\\run\\2.plot\\time.col');
  assert.equal(columnPath('/tmp/run/plot.json', 'x.col'), '/tmp/run/x.col');
  assert.equal(columnPath('C:\\run\\plot.json', 'C:\\other\\y.col'), 'C:\\other\\y.col');
  assert.equal(columnPath('C:/run/plot.json', 'sub/y.col'), 'C:/run/sub/y.col');
});

test('image file names are safe', () => {
  assert.equal(imageFileName('Equity curve: NQ/ES'), 'Equity_curve__NQ_ES.png');
  assert.equal(imageFileName('   '), 'plot.png');
});
