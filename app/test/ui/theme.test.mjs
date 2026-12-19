// Theme pipeline: ui-vars key list, partial-theme resolution, CSS variable mapping, Monaco and xterm themes,
// and every built-in stdlib/themes/*.theme file run through the same resolver.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';

const src = (p) => new URL(`../../src/${p}`, import.meta.url);
const { UI_VARS, SYNTAX_VARS, UI_KEYS, SYNTAX_KEYS, SERIES_MIN, CSS_PREFIX_SERIES } = await import(src('renderer/ui-vars.ts'));
const { resolveTheme, cssVarsFor } = await import(src('renderer/theme/resolve.ts'));
const { DARK, LIGHT } = await import(src('renderer/theme/defaults.ts'));
const { toMonacoTheme } = await import(src('renderer/monaco/theme-map.ts'));
const { xtermTheme } = await import(src('renderer/panels/terminal-theme.ts'));
const { contrast, isHexColor } = await import(src('renderer/lib/color.ts'));

const HEX = /^#[0-9a-f]{6}([0-9a-f]{2})?$/;

/** Parses the flat layout of stdlib/themes/*.theme: name/base, [ui], [syntax], [chart] with string and string-array values. */
function parseThemeFile(text) {
  const out = { ui: {}, syntax: {}, chart: {} };
  let target = out;
  for (const raw of text.split(/\r?\n/)) {
    const line = raw.trim();
    if (!line || line.startsWith('#')) continue;
    const sec = /^\[(\w+)\]$/.exec(line);
    if (sec) { target = out[sec[1]]; continue; }
    const kv = /^(\w+)\s*=\s*(.+)$/.exec(line);
    assert.ok(kv, `unparsable line: ${line}`);
    target[kv[1]] = kv[2].startsWith('[') ? [...kv[2].matchAll(/"([^"]*)"/g)].map((m) => m[1]) : /^"(.*)"$/.exec(kv[2])[1];
  }
  return out;
}

test('ui-vars: keys are unique, css names well formed, series minimum is 6', () => {
  assert.equal(new Set(UI_KEYS).size, UI_KEYS.length);
  assert.equal(new Set(SYNTAX_KEYS).size, SYNTAX_KEYS.length);
  const css = [...UI_VARS, ...SYNTAX_VARS].map((v) => v.css);
  assert.equal(new Set(css).size, css.length);
  for (const c of css) assert.match(c, /^--[a-z-]+$/);
  assert.equal(SERIES_MIN, 6);
  assert.equal(CSS_PREFIX_SERIES, '--chart-series-');
});

test('defaults: DARK and LIGHT define every key with valid colors', () => {
  for (const pal of [DARK, LIGHT]) {
    for (const k of UI_KEYS) assert.match(pal.ui[k] ?? '', HEX, `ui.${k}`);
    for (const k of SYNTAX_KEYS) assert.match(pal.syntax[k] ?? '', HEX, `syntax.${k}`);
    assert.ok(pal.chart.series.length >= SERIES_MIN);
  }
});

test('resolveTheme: a complete theme is used as given and nothing is filled', () => {
  const t = resolveTheme('Scrub Dark', { base: 'dark', ui: DARK.ui, syntax: DARK.syntax, chart: DARK.chart });
  assert.deepEqual(t.filled, []);
  assert.deepEqual(t.warnings, []);
  assert.equal(t.ui.background, '#1e1e1e');
  assert.equal(t.name, 'Scrub Dark');
});

test('resolveTheme: a sparse theme gets every key, derived from its own colors', () => {
  const t = resolveTheme('Tiny', { base: 'dark', ui: { background: '#101820', foreground: '#e0e0e0', accent: '#ff8800', sidebar: '#0a1018' }, syntax: { keyword: '#ff00aa' } });
  for (const k of UI_KEYS) assert.match(t.ui[k], HEX, `ui.${k}`);
  for (const k of SYNTAX_KEYS) assert.match(t.syntax[k], HEX, `syntax.${k}`);
  assert.equal(t.ui.background, '#101820');
  assert.equal(t.syntax.keyword, '#ff00aa');
  assert.equal(t.ui.focus, '#ff8800', 'focus follows the accent');
  assert.equal(t.ui.tab_inactive, '#0a1018', 'tab strip follows the sidebar');
  assert.equal(t.ui.panel, '#101820');
  assert.equal(t.syntax.identifier, '#e0e0e0', 'plain identifiers use the foreground');
  assert.ok(t.filled.includes('ui.focus') && t.filled.includes('syntax.identifier'));
  assert.ok(!t.filled.includes('ui.accent'));
  assert.ok(contrast(t.ui.accent_foreground, t.ui.accent) >= 4.5, 'text on the accent stays readable');
  assert.ok(contrast(t.ui.status_bar_foreground, t.ui.status_bar) >= 4.5);
  assert.ok(t.chart.series.length >= SERIES_MIN);
});

test('resolveTheme: base picks the fallback palette; unknown base means dark', () => {
  assert.equal(resolveTheme('L', { base: 'light' }).ui.background, LIGHT.ui.background);
  assert.equal(resolveTheme('D', { base: 'dark' }).ui.background, DARK.ui.background);
  assert.equal(resolveTheme('X', { base: 'sepia' }).base, 'dark');
  assert.equal(resolveTheme('N', {}).base, 'dark');
});

test('resolveTheme: bad colors warn and fall back instead of throwing', () => {
  const t = resolveTheme('Bad', { ui: { background: 'blue', foreground: 12, accent: '#abc' }, syntax: { string: '#12' }, chart: { up: 'x', series: ['#fff', 'nope', '#00ff00'] } });
  assert.ok(t.warnings.some((w) => w.includes('ui.background')));
  assert.ok(t.warnings.some((w) => w.includes('ui.foreground')));
  assert.ok(t.warnings.some((w) => w.includes('syntax.string')));
  assert.equal(t.ui.background, DARK.ui.background);
  assert.equal(t.ui.accent, '#aabbcc', 'short hex is expanded');
  assert.equal(t.chart.up, DARK.chart.up);
  assert.deepEqual(t.chart.series.slice(0, 2), ['#ffffff', '#00ff00'], 'valid entries are kept, invalid dropped');
  assert.ok(t.chart.series.length >= SERIES_MIN, 'padded from the default palette');
});

test('cssVarsFor: one variable per ui and syntax key plus the chart palette', () => {
  const t = resolveTheme('Scrub Light', { base: 'light', ui: LIGHT.ui, syntax: LIGHT.syntax, chart: LIGHT.chart });
  const vars = cssVarsFor(t);
  for (const v of UI_VARS) assert.equal(vars[v.css], t.ui[v.key], v.css);
  for (const v of SYNTAX_VARS) assert.equal(vars[v.css], t.syntax[v.key], v.css);
  assert.equal(vars['--chart-up'], LIGHT.chart.up);
  assert.equal(vars['--chart-down'], LIGHT.chart.down);
  LIGHT.chart.series.forEach((c, i) => assert.equal(vars[`--chart-series-${i + 1}`], c));
  assert.equal(vars[`--chart-series-${LIGHT.chart.series.length + 1}`], undefined);
  assert.equal(vars['--background'], '#ffffff');
});

test('toMonacoTheme: base, rules and colors follow the theme', () => {
  const dark = resolveTheme('D', { base: 'dark' });
  const light = resolveTheme('L', { base: 'light' });
  const md = toMonacoTheme(dark);
  assert.equal(md.base, 'vs-dark');
  assert.equal(toMonacoTheme(light).base, 'vs');
  assert.equal(md.inherit, true);
  const rule = (tok) => md.rules.find((r) => r.token === tok);
  assert.equal(rule('keyword').foreground, DARK.syntax.keyword.slice(1).toUpperCase(), 'token colors are bare RRGGBB');
  assert.equal(rule('comment').fontStyle, 'italic');
  assert.equal(rule('').foreground, DARK.ui.foreground.slice(1).toUpperCase(), 'default token color is the foreground');
  for (const r of md.rules) if (r.foreground) assert.match(r.foreground, /^[0-9A-F]{6}$/, r.token);
  assert.equal(md.colors['editor.background'], dark.ui.background);
  assert.equal(md.colors['editorCursor.foreground'], dark.ui.cursor);
  for (const [k, v] of Object.entries(md.colors)) assert.match(v, HEX, k);
  for (const tok of ['keyword', 'number', 'string', 'comment', 'function', 'type', 'operator', 'constant', 'variable', 'identifier', 'time', 'error']) {
    assert.ok(rule(tok), `rule for ${tok}`);
  }
});

test('xtermTheme: valid colors, panel background, readable ANSI set in both bases', () => {
  for (const base of ['dark', 'light']) {
    const t = resolveTheme(base, { base });
    const x = xtermTheme(t);
    for (const [k, v] of Object.entries(x)) assert.ok(isHexColor(v), `${base} ${k}=${v}`);
    assert.equal(x.background, t.ui.panel);
    assert.equal(x.foreground, t.ui.foreground);
    assert.equal(x.red, t.ui.error);
    assert.equal(x.selectionBackground, t.ui.selection);
    assert.ok(contrast(x.foreground, x.background) >= 4.5);
    assert.notEqual(x.brightRed, x.red, 'bright variants differ');
  }
  assert.equal(xtermTheme(resolveTheme('D', { base: 'dark' })).brightWhite, DARK.ui.foreground);
  assert.equal(xtermTheme(resolveTheme('L', { base: 'light' })).brightWhite, LIGHT.ui.background);
});

test('built-in themes: 16 files, each complete, resolves with nothing filled or warned', () => {
  const dir = new URL('../../../stdlib/themes/', import.meta.url);
  const files = fs.readdirSync(dir).filter((f) => f.endsWith('.theme')).sort();
  assert.equal(files.length, 16);
  const names = new Set();
  for (const f of files) {
    const raw = parseThemeFile(fs.readFileSync(new URL(f, dir), 'utf8'));
    assert.ok(raw.name && !names.has(raw.name), `${f}: unique name`);
    names.add(raw.name);
    const t = resolveTheme(raw.name, raw);
    assert.deepEqual(t.filled, [], `${f}: every key is defined in the file`);
    assert.deepEqual(t.warnings, [], `${f}: all colors valid`);
    for (const k of SYNTAX_KEYS) {
      const need = k === 'comment' ? 3 : 4.5;
      assert.ok(contrast(t.syntax[k], t.ui.background) >= need, `${f}: syntax.${k} contrast`);
    }
    assert.ok(t.chart.series.length >= SERIES_MIN, f);
  }
  for (const n of ['Scrub Dark', 'Scrub Light', 'Midnight', 'Solarized Dark', 'Solarized Light', 'Monokai', 'Dracula', 'One Dark', 'Nord',
    'Gruvbox Dark', 'Gruvbox Light', 'Tokyo Night', 'High Contrast', 'Ayu Mirage', 'Catppuccin Mocha', 'Synthwave']) {
    assert.ok(names.has(n), `missing built-in theme ${n}`);
  }
});

test('built-in themes: Scrub Dark and Scrub Light equal the app fallbacks', () => {
  const dir = new URL('../../../stdlib/themes/', import.meta.url);
  for (const [file, pal] of [['scrub-dark.theme', DARK], ['scrub-light.theme', LIGHT]]) {
    const raw = parseThemeFile(fs.readFileSync(new URL(file, dir), 'utf8'));
    assert.deepEqual(raw.ui, pal.ui, file);
    assert.deepEqual(raw.syntax, pal.syntax, file);
    assert.deepEqual(raw.chart, pal.chart, file);
  }
});
