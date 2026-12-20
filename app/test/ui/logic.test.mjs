// Pure logic behind the workbench: sidecar path resolution, call context for signature help, find-in-files text
// search/replace, problems grouping, outline scan, settings schema helpers.
import test from 'node:test';
import assert from 'node:assert/strict';
import path from 'node:path';

const src = (p) => new URL(`../../src/${p}`, import.meta.url);
const { resolveSidecar, repoRootOf, missingSidecarMessage } = await import(src('main/paths.ts'));
const { findCallContext, maskStringsAndComments } = await import(src('renderer/monaco/call-context.ts'));
const T = await import(src('renderer/lib/text-search.ts'));
const { groupDiagnostics } = await import(src('renderer/panels/problems.ts'));
const { scanSymbols } = await import(src('renderer/views/outline.ts'));
const S = await import(src('renderer/views/settings-schema.ts'));

// ------------------------------------------------------------------------------------ main/paths.ts

const REPO = path.resolve(path.sep, 'repo');
const APP = path.join(REPO, 'app');
const RES = path.resolve(path.sep, 'res');
const base = (over = {}) => ({
  env: {}, platform: 'win32', isPackaged: false, resourcesPath: RES, appPath: APP,
  execPath: 'electron.exe', mock: false, exists: () => false, ...over,
});

test('resolveSidecar: dev build prefers target/release, then dev/release, dev/debug, debug', () => {
  const repo = repoRootOf(base().appPath);
  assert.equal(repo, REPO);
  const r = resolveSidecar(base());
  assert.equal(r.launch, null);
  assert.deepEqual(r.tried.map((t) => path.relative(repo, t)), [
    path.join('target', 'release', 'scrub.exe'), path.join('target', 'dev', 'release', 'scrub.exe'),
    path.join('target', 'dev', 'debug', 'scrub.exe'), path.join('target', 'debug', 'scrub.exe'),
  ]);
  const debugOnly = path.join(repo, 'target', 'debug', 'scrub.exe');
  const found = resolveSidecar(base({ exists: (p) => p === debugOnly }));
  assert.equal(found.launch.kind, 'binary');
  assert.equal(found.launch.command, debugOnly);
  assert.deepEqual(found.launch.args, ['serve']);
});

test('resolveSidecar: SCRUB_BIN wins over everything; unix binary name has no extension', () => {
  const r = resolveSidecar(base({ env: { SCRUB_BIN: '/opt/scrub' }, platform: 'linux', exists: () => true }));
  assert.equal(r.launch.command, '/opt/scrub');
  assert.equal(r.tried[0], '/opt/scrub');
  const u = resolveSidecar(base({ platform: 'darwin' }));
  assert.ok(u.tried.every((t) => t.endsWith('scrub')));
});

test('resolveSidecar: packaged app looks in resources/bin only', () => {
  const r = resolveSidecar(base({ isPackaged: true, exists: () => false }));
  assert.deepEqual(r.tried, [path.join(RES, 'bin', 'scrub.exe')]);
});

test('resolveSidecar: mock runs the node script under the electron binary', () => {
  const mockPath = path.join(APP, 'dev', 'mock-sidecar.mjs');
  const r = resolveSidecar(base({ mock: true, exists: (p) => p === mockPath }));
  assert.equal(r.launch.kind, 'mock');
  assert.equal(r.launch.command, 'electron.exe');
  assert.deepEqual(r.launch.args, [mockPath]);
  assert.equal(r.launch.env.ELECTRON_RUN_AS_NODE, '1');
  assert.equal(resolveSidecar(base({ mock: true })).launch, null);
});

test('missingSidecarMessage lists every place searched and the remedies', () => {
  const m = missingSidecarMessage(['/a/scrub', '/b/scrub']);
  assert.match(m, /\/a\/scrub/);
  assert.match(m, /\/b\/scrub/);
  assert.match(m, /cargo build/);
  assert.match(m, /--mock/);
});

// ------------------------------------------------------------------------------------ call context

test('findCallContext: innermost call and argument index', () => {
  const text = 'x = mean(price, window: 5)';
  assert.deepEqual(findCallContext(text, text.indexOf('price') + 2), { name: 'mean', argIndex: 0 });
  assert.deepEqual(findCallContext(text, text.length - 1), { name: 'mean', argIndex: 1 });
  const nested = 'a = round(mean(x, y), ';
  assert.deepEqual(findCallContext(nested, nested.length), { name: 'round', argIndex: 1 });
  assert.deepEqual(findCallContext(nested, nested.indexOf('y')), { name: 'mean', argIndex: 1 });
});

test('findCallContext: outside a call, in brackets, strings and comments', () => {
  assert.equal(findCallContext('x = 5', 5), null);
  assert.equal(findCallContext('x = mean(a) + ', 14), null, 'the call is already closed');
  assert.equal(findCallContext('x = [1, 2, ', 11), null, 'a list is not a call');
  assert.deepEqual(findCallContext('f(a, "b, c(d", ', 15), { name: 'f', argIndex: 2 }, 'commas and parens inside text do not count');
  assert.deepEqual(findCallContext('f(a, # x, y\n  b', 15), { name: 'f', argIndex: 1 }, 'comments are skipped');
  assert.deepEqual(findCallContext('f(g(1), [2, 3], ', 16), { name: 'f', argIndex: 2 });
});

test('maskStringsAndComments keeps length and newlines', () => {
  const s = 'a "x(y)" # c(\nb';
  const m = maskStringsAndComments(s);
  assert.equal(m.length, s.length);
  assert.equal(m.indexOf('\n'), s.indexOf('\n'));
  assert.ok(!m.includes('x') && !m.includes('c'));
  assert.ok(m.startsWith('a "'));
});

// ------------------------------------------------------------------------------------ text search

const opts = (o = {}) => ({ regex: false, caseSensitive: false, wholeWord: false, ...o });

test('buildSearchRegex: literal, case, whole word and regex errors', () => {
  assert.deepEqual(T.buildSearchRegex('', opts()), { re: null, error: null });
  const lit = T.buildSearchRegex('a.b', opts()).re;
  assert.ok(lit.test('xa.bx') && !lit.test('xaxbx'), 'dots are literal unless regex mode');
  assert.ok(T.buildSearchRegex('A', opts()).re.test('a'));
  assert.ok(!T.buildSearchRegex('A', opts({ caseSensitive: true })).re.test('a'));
  const ww = T.buildSearchRegex('cat', opts({ wholeWord: true })).re;
  assert.ok(ww.test('a cat sat') && !ww.test('concatenate') && !ww.test('cat_2'));
  assert.ok(T.buildSearchRegex('#tag', opts({ wholeWord: true })).re.test('see #tag here'), 'non-word characters at the edge still work');
  const bad = T.buildSearchRegex('(', opts({ regex: true }));
  assert.equal(bad.re, null);
  assert.ok(bad.error && !bad.error.startsWith('Invalid regular expression'));
});

test('findInText: 1-based line and column, CRLF, empty matches, max', () => {
  const re = T.buildSearchRegex('ab', opts()).re;
  assert.deepEqual(T.findInText('xab\r\nab ab\n', re), [
    { line: 1, col: 2, length: 2 }, { line: 2, col: 1, length: 2 }, { line: 2, col: 4, length: 2 },
  ]);
  assert.equal(T.findInText('ab ab ab', re, 2).length, 2);
  assert.deepEqual(T.findInText('abc', /x*/g), [], 'empty matches are ignored (and do not hang)');
  assert.deepEqual(T.findInText('', re), []);
});

test('replaceInText: literal replacement keeps $ as text, regex mode expands groups, line endings survive', () => {
  const lit = T.buildSearchRegex('price', opts()).re;
  assert.deepEqual(T.replaceInText('price Price\r\nprice', lit, '$1', false), { text: '$1 $1\r\n$1', count: 3 });
  const rx = T.buildSearchRegex('(\\w+)=(\\d+)', opts({ regex: true })).re;
  assert.deepEqual(T.replaceInText('a=1 bb=22', rx, '$2:$1 [$&] $$', true), { text: '1:a [a=1] $ 22:bb [bb=22] $', count: 2 });
  const named = T.buildSearchRegex('(?<k>\\w+)=', opts({ regex: true })).re;
  assert.equal(T.replaceInText('a=', named, '<$<k>>', true).text, '<a>');
  assert.equal(T.replaceInText('a=1', rx, '$9', true).text, '$9', 'a group that does not exist stays as written');
  assert.deepEqual(T.replaceInText('nothing', lit, 'x', false), { text: 'nothing', count: 0 });
});

test('previewParts: shortens long lines around the match', () => {
  const line = `${'x'.repeat(100)}NEEDLE${'y'.repeat(200)}`;
  const [before, match, after] = T.previewParts(line, 101, 6);
  assert.equal(match, 'NEEDLE');
  assert.ok(before.startsWith('\u2026') && before.length <= 42);
  assert.equal(after.length, 120);
  assert.deepEqual(T.previewParts('  a b', 3, 1), ['', 'a', ' b']);
});

// ------------------------------------------------------------------------------------ problems

const entry = (path, line, col, severity, message, code = '') => ({ source: 'editor', path, diag: { line, col, endLine: line, endCol: col + 1, severity, code, message } });

test('groupDiagnostics: groups by file, sorts by position, filters by severity and text', () => {
  const all = [
    entry('b.scrub', 5, 1, 'error', 'Unknown column "pricee"', 'E001'),
    entry('a.scrub', 9, 2, 'warning', 'Unused name', 'W010'),
    entry('b.scrub', 2, 8, 'warning', 'Shadowed name', 'W011'),
    entry('b.scrub', 2, 3, 'error', 'Missing end', 'E002'),
  ];
  const g = groupDiagnostics(all, 'all', '');
  assert.deepEqual([...g.keys()], ['b.scrub', 'a.scrub'], 'files keep first-seen order');
  assert.deepEqual(g.get('b.scrub').map((e) => `${e.diag.line}:${e.diag.col}`), ['2:3', '2:8', '5:1']);
  assert.equal([...groupDiagnostics(all, 'errors', '').values()].flat().length, 2);
  assert.deepEqual([...groupDiagnostics(all, 'warnings', '').keys()].sort(), ['a.scrub', 'b.scrub']);
  assert.deepEqual([...groupDiagnostics(all, 'all', 'e002').keys()], ['b.scrub'], 'text matches code');
  assert.equal([...groupDiagnostics(all, 'all', 'A.SCRUB').values()].flat().length, 1, 'text matches path, case-insensitively');
  assert.equal(groupDiagnostics(all, 'errors', 'unused').size, 0);
  assert.equal(groupDiagnostics([], 'all', '').size, 0);
});

// ------------------------------------------------------------------------------------ outline

test('scanSymbols: declarations and section comments with 1-based lines', () => {
  const lines = [
    '# ---- Load data ----',
    'load "prices.csv" as prices',
    '',
    'define spread(a, b)',
    '  return a - b',
    '  record Point',
    '# plain comment',
    'module stats',
    'chart candles',
    '#=== Report ===',
    'defined = 3',
  ];
  assert.deepEqual(scanSymbols(lines), [
    { name: 'Load data', line: 1, kind: 'section' },
    { name: 'define spread', line: 4, kind: 'declaration' },
    { name: 'record Point', line: 6, kind: 'declaration' },
    { name: 'module stats', line: 8, kind: 'declaration' },
    { name: 'chart candles', line: 9, kind: 'declaration' },
    { name: 'Report', line: 10, kind: 'section' },
  ]);
  assert.deepEqual(scanSymbols([]), []);
});

// ------------------------------------------------------------------------------------ settings schema

test('settings schema: keys unique, defaults match types, enums have options, app prefs are separate', () => {
  const keys = S.SETTINGS.map((s) => s.key);
  assert.equal(new Set(keys).size, keys.length);
  for (const s of S.SETTINGS) {
    assert.ok(s.label && s.description && s.group, s.key);
    if (s.type === 'bool') assert.equal(typeof s.default, 'boolean', s.key);
    if (s.type === 'number') assert.equal(typeof s.default, 'number', s.key);
    if (s.type === 'string') assert.equal(typeof s.default, 'string', s.key);
    if (s.type === 'list') assert.ok(Array.isArray(s.default), s.key);
    if (s.type === 'enum') {
      assert.ok(s.dynamicOptions || (s.options && s.options.includes(s.default)), `${s.key} default is one of its options`);
    }
    if (s.type === 'number' && s.min !== undefined && s.max !== undefined) {
      assert.ok(s.default >= s.min && s.default <= s.max, `${s.key} default in range`);
    }
    if (s.store === 'toml') assert.match(s.key, /^(ui|run|cache|terminal|python|toolchain|plots)\.\w+$/, 'only documented scrub.toml sections');
    else assert.match(s.key, /^pref\./);
  }
});

test('settings helpers: filter, list parsing, number coercion', () => {
  const fontSize = S.SETTINGS.find((s) => s.key === 'ui.font_size');
  assert.ok(S.matchesFilter(fontSize, ''));
  assert.ok(S.matchesFilter(fontSize, 'FONT'));
  assert.ok(S.matchesFilter(fontSize, 'appearance'));
  assert.ok(!S.matchesFilter(fontSize, 'compiler'));
  assert.deepEqual(S.parseList(' -l \r\n\r\n--login\n'), ['-l', '--login']);
  assert.equal(S.coerceNumber('14', fontSize), 14);
  assert.equal(S.coerceNumber('1_6', fontSize), 16);
  assert.equal(S.coerceNumber('7', fontSize), null, 'below the minimum');
  assert.equal(S.coerceNumber('99', fontSize), null, 'above the maximum');
  assert.equal(S.coerceNumber('abc', fontSize), null);
  assert.equal(S.coerceNumber('', fontSize), 0 < fontSize.min ? null : 0, 'empty is not a valid size');
});
