// Docs: snippet builder, link resolution, example programs, filters and search over the real catalog fixture.
// Run: node --test app/test/features/docs.test.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

import { buildSnippet, escapeSnippetText, functionPlain, functionSnippet, placeholder, syntaxSnippet } from '../../src/renderer/features/docs/snippet.ts';
import { findPage, isRunnable, parseFence, resolveDocLink, slugify } from '../../src/renderer/features/docs/links.ts';
import { exampleProgram, exampleText } from '../../src/renderer/features/docs/example.ts';
import { DocsIndex, categoryLabel, emptyFilters, hasFilters, highlightParts, kindLabel, toggle } from '../../src/renderer/features/docs/docs-model.ts';

const catalog = JSON.parse(readFileSync(new URL('../fixtures/catalog_all.json', import.meta.url), 'utf8'));

// ---------------------------------------------------------------- snippets

test('escaping keeps snippet syntax characters literal', () => {
  assert.equal(escapeSnippetText('a$b}c\\d'), 'a\\$b\\}c\\\\d');
  assert.equal(placeholder(2, 'x}y'), '${2:x\\}y}');
});

test('function snippets use required parameters only', () => {
  const fn = { name: 'zscore', kind: 'pure', sig: '(x: float, mean: float, sd: float) -> float', params: [
    { name: 'x', type: 'float', default: null }, { name: 'mean', type: 'float', default: null }, { name: 'sd', type: 'float', default: null }] };
  assert.equal(functionSnippet(fn), 'zscore(${1:x}, ${2:mean}, ${3:sd})$0');
  assert.equal(functionPlain(fn), 'zscore(x, mean, sd)');
  const opt = { name: 'sma', kind: 'series', sig: '(x: float, n: int, shift: int = 0) -> float', params: [
    { name: 'x', type: 'float' }, { name: 'n', type: 'int' }, { name: 'shift', type: 'int', default: '0' }] };
  assert.equal(functionSnippet(opt), 'sma(${1:x}, ${2:n})$0');
  const none = { name: 'pi_value', kind: 'pure', sig: '() -> float', params: [] };
  assert.equal(functionSnippet(none), 'pi_value($0)');
  // parameters come from the signature when the entry has no params list
  const bare = { name: 'f', kind: 'pure', sig: '(a: int, b: int = 2) -> int' };
  assert.equal(functionSnippet(bare), 'f(${1:a})$0');
});

test('keyword snippets drop optional parts and turn <name> into placeholders', () => {
  assert.equal(syntaxSnippet('over <table> [from e] [to e] [step e]\n    ...\nend'), 'over ${1:table}\n    ...\nend$0');
  assert.equal(syntaxSnippet('load "path" as name [tz "Zone"] [using "map.scrubmap"]'), 'load "path" as name$0');
  assert.equal(syntaxSnippet('say <text>'), 'say ${1:text}$0');
  assert.equal(syntaxSnippet('cost $5'), 'cost \\$5$0');
});

test('buildSnippet covers every kind', () => {
  const k = catalog.keywords.find((x) => x.name === 'over');
  const b = buildSnippet('keyword', k);
  assert.match(b.snippet, /^over \$\{1:table\}/);
  assert.equal(b.plain, k.example.trimEnd());
  const c = catalog.constants[0];
  assert.deepEqual(buildSnippet('const', c), { snippet: `${c.name}$0`, plain: c.name });
  assert.deepEqual(buildSnippet('page', { id: 'x', title: 'x', path: 'x.md', headings: [] }), { snippet: '', plain: '' });
});

// ---------------------------------------------------------------- links

const PAGES = [
  { id: 'getting-started', title: 'Getting started', path: 'C:\\docs\\user\\getting-started.md' },
  { id: 'math', title: 'Math', path: '/docs/user/math.md' },
  { id: 'data', title: 'Data', path: 'data.md' },
];

test('links: external, anchors, page links with anchors, unknown and unsafe', () => {
  assert.deepEqual(resolveDocLink('https://example.com/a', PAGES), { kind: 'external', url: 'https://example.com/a' });
  assert.deepEqual(resolveDocLink('mailto:a@b.c', PAGES), { kind: 'external', url: 'mailto:a@b.c' });
  assert.deepEqual(resolveDocLink('#column-maps', PAGES), { kind: 'anchor', anchor: 'column-maps' });
  assert.deepEqual(resolveDocLink('math.md', PAGES), { kind: 'page', id: 'math', anchor: '' });
  assert.deepEqual(resolveDocLink('./Math.MD#rolling-windows', PAGES), { kind: 'page', id: 'math', anchor: 'rolling-windows' });
  assert.deepEqual(resolveDocLink('../user/getting-started.md#install', PAGES), { kind: 'page', id: 'getting-started', anchor: 'install' });
  assert.deepEqual(resolveDocLink('data.md?x=1#types', PAGES), { kind: 'page', id: 'data', anchor: 'types' });
  assert.deepEqual(resolveDocLink('nowhere.md', PAGES), { kind: 'none' });
  assert.deepEqual(resolveDocLink('image.png', PAGES), { kind: 'none' });
  assert.deepEqual(resolveDocLink('javascript:alert(1)', PAGES), { kind: 'none' });
  assert.deepEqual(resolveDocLink('file:///C:/x.md', PAGES), { kind: 'none' });
  assert.deepEqual(resolveDocLink('', PAGES), { kind: 'none' });
  assert.deepEqual(resolveDocLink('#a%20b', PAGES), { kind: 'anchor', anchor: 'a b' });
  assert.equal(findPage(PAGES, 'sub/dir/MATH.md').id, 'math');
  assert.equal(findPage(PAGES, 'unknown.md'), null);
});

test('slugify and fences', () => {
  assert.equal(slugify('Column maps (`.scrubmap`)'), 'column-maps-scrubmap');
  assert.equal(slugify('  Types and pinning '), 'types-and-pinning');
  assert.equal(slugify('Über-cool 2'), 'über-cool-2');
  assert.deepEqual(parseFence('scrub nocheck'), { lang: 'scrub', flags: ['nocheck'] });
  assert.deepEqual(parseFence(''), { lang: '', flags: [] });
  assert.ok(isRunnable('scrub') && isRunnable('Scrub') && !isRunnable('toml') && !isRunnable(''));
});

// ---------------------------------------------------------------- example programs

test('example programs', () => {
  const abs = catalog.functions.find((f) => f.name === 'abs');
  assert.equal(exampleProgram('pure', abs), `say ${abs.example};\n`);
  assert.equal(exampleText('pure', abs), abs.example);
  assert.equal(exampleProgram('pure', { ...abs, example: '  ' }), null);
  assert.equal(exampleProgram('stream', { name: 's', example_text: 'over px\n  say close;\nend' }), 'over px\n  say close;\nend\n');
  assert.equal(exampleProgram('const', { name: 'trading_days_per_year' }), 'say trading_days_per_year;\n');
  assert.equal(exampleProgram('keyword', { name: 'say', example: 'say "hi";' }), 'say "hi";\n');
  assert.equal(exampleProgram('keyword', { name: 'x' }), null);
  assert.equal(exampleProgram('page', {}), null);
});

// ---------------------------------------------------------------- search model

test('highlightParts merges, clips and sorts ranges', () => {
  assert.deepEqual(highlightParts('hello world', [[6, 11], [0, 2]]), [
    { text: 'he', hit: true }, { text: 'llo ', hit: false }, { text: 'world', hit: true }]);
  assert.deepEqual(highlightParts('abc', [[1, 2], [1, 3], [2, 99]]), [{ text: 'a', hit: false }, { text: 'bc', hit: true }]);
  assert.deepEqual(highlightParts('abc', []), [{ text: 'abc', hit: false }]);
  assert.deepEqual(highlightParts('abc', [[2, 2], [-5, -1]]), [{ text: 'abc', hit: false }]);
  assert.deepEqual(highlightParts('', [[0, 3]]), []);
});

test('filters toggle and labels', () => {
  assert.deepEqual(toggle(['a'], 'b'), ['a', 'b']);
  assert.deepEqual(toggle(['a', 'b'], 'a'), ['b']);
  const f = emptyFilters();
  assert.equal(hasFilters(f), false);
  assert.equal(hasFilters({ ...f, query: ' x ' }), true);
  assert.equal(hasFilters({ ...f, kinds: ['pure'] }), true);
  assert.equal(kindLabel('const'), 'constant');
  assert.equal(categoryLabel('statistics/rolling_windows'), 'Statistics / rolling windows');
});

test('searching the catalog: query, facets, browse by filter, lookup, related, category tree', () => {
  const ix = new DocsIndex(catalog);
  assert.equal(ix.query(emptyFilters()), null, 'nothing to show without a query or filter');
  const r = ix.query({ query: 'absolute value', kinds: [], categories: [] });
  assert.ok(r.results.length > 0);
  assert.ok(r.results.some((x) => x.name === 'abs'));
  assert.ok(r.facets.kinds.length > 0 && r.facets.categories.length > 0);
  const onlyConst = ix.query({ query: 'days per year', kinds: ['const'], categories: [] });
  assert.ok(onlyConst.results.length > 0 && onlyConst.results.every((x) => x.kind === 'const'));
  // filters alone list entries alphabetically
  const kw = ix.query({ query: '', kinds: ['keyword'], categories: [] });
  assert.equal(kw.total, catalog.keywords.length);
  assert.deepEqual(kw.results.map((x) => x.name), [...kw.results.map((x) => x.name)].sort());
  const cat = ix.query({ query: '', kinds: [], categories: ['elementary'] });
  assert.ok(cat.total > 0 && cat.results.every((x) => x.category.startsWith('elementary')));
  const abs = ix.find('abs');
  assert.equal(abs.kind, 'pure');
  assert.match(abs.signature, /^abs\(/);
  assert.equal(ix.find('definitely_not_a_function'), null);
  assert.ok(ix.related('abs').some((x) => x.name === 'sign'));
  assert.ok(ix.categoryTree().length > 3);
  assert.ok(ix.listCategory('elementary').length > 5);
  assert.equal(ix.pages.length, catalog.pages.length);
});
