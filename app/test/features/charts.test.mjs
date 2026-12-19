// Every built-in chart type (stdlib/charts/*.chart) must parse, build a scene from sample data, draw something and take
// all its colors from the theme. Run: node --test app/test/features/charts.test.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { parseChart, chartTakes, chartOptional, chartTitle } from '../../src/lib/charts/parser.ts';
import { buildScene, buildPlotScene } from '../../src/lib/charts/scene.ts';
import { makeDataset, timeColumn } from '../../src/lib/charts/data.ts';
import { darkTheme } from '../../src/lib/charts/theme.ts';

const here = path.dirname(fileURLToPath(import.meta.url));
const DIR = path.resolve(here, '..', '..', '..', 'stdlib', 'charts');

// A theme whose colors cannot be mistaken for defaults: every color a chart draws must come from this set.
const THEME = {
  ...darkTheme,
  name: 'probe',
  bg: '#101112', fg: '#e1e2e3', muted: '#707172', grid: '#202122', accent: '#a1a2a3',
  up: '#00aa11', down: '#bb2200',
  series: ['#112233', '#223344', '#334455', '#445566', '#556677', '#667788'],
  tooltipBg: '#303132',
};
const PALETTE = new Set([THEME.fg, THEME.bg, THEME.muted, THEME.grid, THEME.accent, THEME.up, THEME.down, ...THEME.series].map((c) => c.toLowerCase()));

// ---- sample data (deterministic)
function rng(seed) {
  let a = seed >>> 0;
  return () => {
    a = (a + 0x6d2b79f5) >>> 0;
    let t = a;
    t = Math.imul(t ^ (t >>> 15), t | 1);
    t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}
const N = 120;
const T0 = Date.UTC(2024, 2, 15, 9, 30);
const times = Array.from({ length: N }, (_, i) => T0 + i * 60_000);

function ohlc() {
  const r = rng(1);
  const o = [], h = [], l = [], c = [], v = [];
  let px = 18000;
  for (let i = 0; i < N; i++) {
    const open = px;
    const close = open + (r() - 0.5) * 30;
    o.push(open); c.push(close);
    h.push(Math.max(open, close) + r() * 8);
    l.push(Math.min(open, close) - r() * 8);
    v.push(Math.round(500 + r() * 3000));
    px = close;
  }
  return { o, h, l, c, v };
}
const P = ohlc();
const eq = (() => { const r = rng(2); let e = 100000; return Array.from({ length: N }, () => (e += (r() - 0.45) * 600)); })();
const walk = (() => { const r = rng(3); let e = 0; return Array.from({ length: N }, () => (e += r() - 0.5)); })();
const normals = (() => { const r = rng(4); return Array.from({ length: 400 }, () => { let s = 0; for (let i = 0; i < 12; i++) s += r(); return s - 6; }); })();
const groups = normals.map((_, i) => (i % 3 === 0 ? 'long' : i % 3 === 1 ? 'short' : 'flat'));

const SAMPLES = {
  line: () => makeDataset({ x: timeColumn(times), y: walk }),
  bar: () => makeDataset({ x: ['mon', 'tue', 'wed', 'thu', 'fri'], y: [3, -1, 4, 1.5, -2] }),
  dots: () => makeDataset({ x: normals.slice(0, 80), y: normals.slice(80, 160), size: normals.slice(0, 80).map((v) => 4 + Math.abs(v) * 3), group: groups.slice(0, 80) }),
  candles: () => makeDataset({ time: timeColumn(times), open: P.o, high: P.h, low: P.l, close: P.c }),
  ohlc: () => makeDataset({ time: timeColumn(times), open: P.o, high: P.h, low: P.l, close: P.c }),
  histogram: () => makeDataset({ values: normals }),
  heatmap: () => {
    const x = [], y = [], z = [];
    for (let i = 0; i < 8; i++) for (let j = 0; j < 5; j++) { x.push(i); y.push(j); z.push(Math.sin(i / 2) * Math.cos(j)); }
    return makeDataset({ x, y, z });
  },
  area: () => makeDataset({ x: timeColumn(times), y: walk.map((v) => v + 5) }),
  step: () => makeDataset({ x: timeColumn(times), y: walk.map((v) => Math.round(v)) }),
  equity: () => makeDataset({ time: timeColumn(times), equity: eq }),
  volume: () => makeDataset({ time: timeColumn(times), volume: P.v, open: P.o, close: P.c }),
  band: () => makeDataset({ x: timeColumn(times), lo: walk.map((v) => v - 1), hi: walk.map((v) => v + 1), mid: walk }),
  box: () => makeDataset({ values: normals, group: groups }),
  waterfall: () => makeDataset({ step: ['jan', 'feb', 'mar', 'apr', 'may'], change: [5, -2, 3.5, -4, 6] }),
  density: () => makeDataset({ values: normals, group: groups }),
  violin: () => makeDataset({ values: normals, group: groups }),
};

const files = fs.readdirSync(DIR).filter((f) => f.endsWith('.chart')).sort();
const names = files.map((f) => f.slice(0, -'.chart'.length));

test('the required built-in chart types exist', () => {
  for (const n of ['line', 'bar', 'dots', 'candles', 'ohlc', 'histogram', 'heatmap', 'area', 'step']) {
    assert.ok(names.includes(n), `missing stdlib/charts/${n}.chart`);
  }
  assert.ok(names.length >= 13, `expected 4 or more extra chart types, found ${names.length - 9}`);
});

test('every chart has sample data in this test', () => {
  for (const n of names) assert.ok(SAMPLES[n], `add a sample dataset for ${n}.chart to charts.test.mjs`);
});

for (const file of files) {
  const name = file.slice(0, -'.chart'.length);
  const text = fs.readFileSync(path.join(DIR, file), 'utf8');

  test(`${name}: parses without errors`, () => {
    const def = parseChart(text, name);
    if (Array.isArray(def)) assert.fail(`${file}:\n` + def.map((e) => `  line ${e.line}:${e.col} ${e.message}${e.hint ? ` (${e.hint})` : ''}`).join('\n'));
    assert.ok(def.takes.length > 0);
    assert.ok(def.title, 'has a title');
    assert.ok(def.blocks.length > 0);
  });

  test(`${name}: the takes/title lines are what the Rust side reads`, () => {
    const def = parseChart(text, name);
    assert.deepEqual(chartTakes(text), def.takes);
    assert.deepEqual(chartOptional(text), def.optional);
    assert.equal(chartTitle(text), def.title);
    // the sidecar scans every line starting with `title` / `takes`: exactly one of each, never inside a block
    assert.equal(text.split(/\r?\n/).filter((l) => /^\s*takes\s/.test(l)).length, 1, 'one takes line');
    assert.equal(text.split(/\r?\n/).filter((l) => /^\s*title\s/.test(l)).length, 1, 'one title line');
  });

  test(`${name}: builds a scene with marks`, () => {
    const def = parseChart(text, name);
    const scene = buildScene(def, SAMPLES[name](), {}, THEME, { width: 800, height: 420 });
    assert.ok(scene.panels.length >= 1);
    const cmds = scene.panels.flatMap((p) => p.cmds);
    assert.ok(cmds.length > 0, 'draws something');
    assert.ok(scene.stats.points > 0, 'plots at least one point');
    for (const c of cmds) {
      const pts = c.pts;
      if (pts) {
        let finite = 0;
        for (let i = 0; i < pts.length; i++) if (Number.isFinite(pts[i])) finite++;
        assert.ok(finite > 0 || pts.length === 0, `${c.k} has finite coordinates`);
      }
    }
    assert.ok(scene.xAxis.ticks.length > 0, 'x axis has ticks');
    assert.ok(scene.panels[0].yAxes[0].ticks.length > 0, 'y axis has ticks');
    assert.ok(scene.xAxis.domain[1] > scene.xAxis.domain[0]);
  });

  test(`${name}: every color comes from the theme`, () => {
    const def = parseChart(text, name);
    const scene = buildScene(def, SAMPLES[name](), {}, THEME, { width: 800, height: 420 });
    const colors = new Set();
    for (const p of scene.panels) {
      for (const c of p.cmds) {
        for (const key of ['color', 'fill', 'stroke']) if (typeof c[key] === 'string') colors.add(c[key].toLowerCase());
      }
    }
    for (const l of scene.legend) colors.add(l.color.toLowerCase());
    if (name !== 'heatmap') assert.ok(colors.size > 0, 'uses some color');
    for (const col of colors) assert.ok(PALETTE.has(col), `color ${col} is not a theme color`);
    assert.ok(!/#[0-9a-fA-F]{3,8}\b/.test(text.split(/\r?\n/).filter((l) => !l.trim().startsWith('#')).map((l) => l.replace(/#.*$/, '')).join('\n')),
      'no hard-coded hex colors in the file');
  });

  test(`${name}: survives a changed theme and a tiny viewport`, () => {
    const def = parseChart(text, name);
    const light = { ...THEME, up: '#010101', down: '#fefefe', series: ['#0a0a0a', '#0b0b0b', '#0c0c0c', '#0d0d0d', '#0e0e0e', '#0f0f0f'] };
    const scene = buildScene(def, SAMPLES[name](), {}, light, { width: 120, height: 90 });
    assert.ok(scene.panels.flatMap((p) => p.cmds).length > 0);
  });
}

test('the colors really follow the theme (candles use up/down, bar uses series[0])', () => {
  const candles = parseChart(fs.readFileSync(path.join(DIR, 'candles.chart'), 'utf8'), 'candles');
  const scene = buildScene(candles, SAMPLES.candles(), {}, THEME, { width: 800, height: 420 });
  const used = new Set(scene.panels.flatMap((p) => p.cmds).flatMap((c) => [c.color, c.fill]).filter(Boolean).map((s) => s.toLowerCase()));
  assert.ok(used.has(THEME.up) && used.has(THEME.down), `candles should use both up and down colors, saw ${[...used]}`);
  const bar = parseChart(fs.readFileSync(path.join(DIR, 'bar.chart'), 'utf8'), 'bar');
  const s2 = buildScene(bar, SAMPLES.bar(), {}, THEME, { width: 600, height: 300 });
  const c2 = s2.panels.flatMap((p) => p.cmds).filter((c) => c.k === 'rects').map((c) => c.fill.toLowerCase());
  assert.ok(c2.includes(THEME.series[0]));
});

test('options are overridable (bar signed, histogram bins, candles up color)', () => {
  const load = (n) => parseChart(fs.readFileSync(path.join(DIR, `${n}.chart`), 'utf8'), n);
  const s = buildScene(load('bar'), SAMPLES.bar(), { signed: true }, THEME, { width: 600, height: 300 });
  const fills = new Set(s.panels.flatMap((p) => p.cmds).filter((c) => c.k === 'rects').map((c) => c.fill.toLowerCase()));
  assert.ok(fills.has(THEME.down), 'signed bars paint negatives with `negative`');
  const h10 = buildScene(load('histogram'), SAMPLES.histogram(), { bins: 10 }, THEME, { width: 600, height: 300 });
  const rects = h10.panels.flatMap((p) => p.cmds).filter((c) => c.k === 'rects');
  assert.equal(rects.reduce((n, c) => n + c.pts.length / 4, 0), 10);
  const c = buildScene(load('candles'), SAMPLES.candles(), { up: '#ff0000' }, THEME, { width: 600, height: 300 });
  assert.ok(c.panels.flatMap((p) => p.cmds).some((x) => String(x.fill ?? x.color).toLowerCase() === '#ff0000'));
});

test('layers combine on one set of axes (candles + line)', () => {
  const load = (n) => parseChart(fs.readFileSync(path.join(DIR, `${n}.chart`), 'utf8'), n);
  const scene = buildPlotScene(
    [{ def: load('candles'), data: SAMPLES.candles() }, { def: load('line'), data: SAMPLES.line() }],
    {}, THEME, { width: 800, height: 420 }, 'Combined',
  );
  assert.equal(scene.layers.length, 2);
  assert.ok(scene.panels[0].cmds.length > 2);
});

test('optional columns may be left out (dots, volume, band, box, violin, density)', () => {
  const load = (n) => parseChart(fs.readFileSync(path.join(DIR, `${n}.chart`), 'utf8'), n);
  const vp = { width: 700, height: 360 };
  const count = (def, data, opts = {}) => buildScene(def, data, opts, THEME, vp).panels.flatMap((p) => p.cmds).length;
  assert.ok(count(load('dots'), makeDataset({ x: normals.slice(0, 40), y: normals.slice(40, 80) })) > 0);
  assert.ok(count(load('volume'), makeDataset({ time: timeColumn(times), volume: P.v })) > 0);
  assert.ok(count(load('band'), makeDataset({ x: timeColumn(times), lo: walk.map((v) => v - 1), hi: walk.map((v) => v + 1) })) > 0);
  assert.ok(count(load('box'), makeDataset({ values: normals })) > 0);
  assert.ok(count(load('violin'), makeDataset({ values: normals })) > 0);
  assert.ok(count(load('density'), makeDataset({ values: normals })) > 0);
});

test('grouped charts produce one legend entry per group', () => {
  const load = (n) => parseChart(fs.readFileSync(path.join(DIR, `${n}.chart`), 'utf8'), n);
  const s = buildScene(load('dots'), SAMPLES.dots(), {}, THEME, { width: 700, height: 360 });
  assert.deepEqual(s.legend.map((l) => l.label).sort(), ['flat', 'long', 'short']);
  const d = buildScene(load('density'), SAMPLES.density(), {}, THEME, { width: 700, height: 360 });
  assert.equal(new Set(d.legend.map((l) => l.label)).size, 3);
});
