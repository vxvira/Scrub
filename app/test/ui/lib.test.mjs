// Pure UI helpers: fuzzy matcher, glob matcher, NDJSON framing, path helpers.
import test from 'node:test';
import assert from 'node:assert/strict';

const src = (p) => new URL(`../../src/${p}`, import.meta.url);
const { fuzzyMatch, rankItems } = await import(src('renderer/lib/fuzzy.ts'));
const { compileGlobs, parseGlobList, normalizePattern } = await import(src('renderer/lib/glob.ts'));
const { NdjsonDecoder, encodeLine, parseLine } = await import(src('shared/ndjson.ts'));
const P = await import(src('renderer/lib/paths.ts'));

// ---------------------------------------------------------------------------------------------- fuzzy

test('fuzzy: empty query matches everything with score 0', () => {
  assert.deepEqual(fuzzyMatch('', 'anything'), { score: 0, positions: [] });
  assert.deepEqual(fuzzyMatch('   ', 'anything'), { score: 0, positions: [] });
});

test('fuzzy: only subsequences match, case-insensitively', () => {
  assert.equal(fuzzyMatch('xyz', 'main.scrub'), null);
  assert.equal(fuzzyMatch('ba', 'ab'), null, 'order matters');
  assert.ok(fuzzyMatch('MAIN', 'main.scrub'));
  assert.equal(fuzzyMatch('toolong', 'tool'), null);
});

test('fuzzy: positions point at the matched characters and prefer word boundaries', () => {
  const m = fuzzyMatch('mf', 'main_file.ts', true);
  assert.ok(m);
  assert.deepEqual(m.positions, [0, 5]);
  const camel = fuzzyMatch('ob', 'openBuffer', true);
  assert.deepEqual(camel.positions, [0, 4]);
});

test('fuzzy: consecutive and boundary matches outrank scattered ones', () => {
  assert.ok(fuzzyMatch('abc', 'abc').score > fuzzyMatch('abc', 'axbxc').score);
  assert.ok(fuzzyMatch('fb', 'foo_bar').score > fuzzyMatch('fb', 'fxxbxx').score);
});

test('fuzzy: rankItems sorts by score, keeps input order on ties and honours the limit', () => {
  const files = ['src/a/readme.md', 'src/main.scrub', 'docs/main-guide.md', 'notes.txt'];
  const r = rankItems('main', files, (f) => f.split('/').pop(), (f) => f.split('/').slice(0, -1).join('/'));
  assert.deepEqual(r.map((x) => x.item), ['src/main.scrub', 'docs/main-guide.md']);
  assert.ok(r[0].labelPositions.length === 4, 'label positions are reported for highlighting');
  assert.equal(rankItems('', files, (f) => f).length, 4);
  assert.equal(rankItems('', files, (f) => f, undefined, 2).length, 2);
  assert.deepEqual(rankItems('zzz', files, (f) => f), []);
});

test('fuzzy: a match through the folder still finds the file', () => {
  const r = rankItems('docsmain', ['docs/main-guide.md', 'src/main.scrub'], (f) => f.split('/').pop(), (f) => f.split('/').slice(0, -1).join('/'));
  assert.equal(r.length, 1);
  assert.equal(r[0].item, 'docs/main-guide.md');
});

// ---------------------------------------------------------------------------------------------- glob

test('glob: a pattern without a slash matches at any depth', () => {
  const m = compileGlobs(['*.ts']);
  assert.ok(m('a.ts'));
  assert.ok(m('src/deep/er/a.ts'));
  assert.ok(!m('a.tsx'));
  assert.ok(!m('ts'));
  assert.equal(normalizePattern('./src/'), '**/src', 'a single folder name matches at any depth');
  assert.equal(normalizePattern('/src/lib/'), 'src/lib', 'a leading slash anchors at the root');
});

test('glob: ** spans folders and a folder pattern covers its contents', () => {
  const m = compileGlobs(['src/**/*.ts']);
  assert.ok(m('src/a.ts'));
  assert.ok(m('src/x/y/z.ts'));
  assert.ok(!m('lib/a.ts'));
  const ex = compileGlobs(['node_modules', '.git']);
  assert.ok(ex('node_modules/pkg/index.js'));
  assert.ok(ex('web/node_modules/pkg/index.js'));
  assert.ok(ex('.git/HEAD'));
  assert.ok(!ex('src/modules/a.js'));
});

test('glob: braces, ?, and character classes', () => {
  const m = compileGlobs(['*.{csv,tsv}', 'data/?.txt', 'logs/[ab]*.log', 'logs/[!ab]*.out']);
  assert.ok(m('x.csv') && m('x.tsv') && !m('x.json'));
  assert.ok(m('data/1.txt') && !m('data/12.txt'));
  assert.ok(m('logs/a1.log') && m('logs/b.log') && !m('logs/c.log'));
  assert.ok(m('logs/c.out') && !m('logs/a.out'));
});

test('glob: matching ignores case and accepts backslash paths', () => {
  const m = compileGlobs(['*.TS']);
  assert.ok(m('SRC\\Main.ts'));
});

test('glob: empty or invalid patterns never throw and match nothing', () => {
  assert.equal(compileGlobs([])('a.ts'), false);
  assert.equal(compileGlobs(['', '  '])('a.ts'), false);
  assert.doesNotThrow(() => compileGlobs(['[', '{a,b', 'a(b']));
});

test('glob: parseGlobList splits on commas outside braces', () => {
  assert.deepEqual(parseGlobList('*.ts, {a,b}.js ,, docs'), ['*.ts', '{a,b}.js', 'docs']);
  assert.deepEqual(parseGlobList(''), []);
});

// ---------------------------------------------------------------------------------------------- ndjson

test('ndjson: splits lines, keeps partial lines, skips blanks and CRLF', () => {
  const d = new NdjsonDecoder();
  assert.deepEqual(d.push('{"a":1}\n{"b"'), ['{"a":1}']);
  assert.deepEqual(d.push(':2}\r\n\n  \n{"c":3}\n'), ['{"b":2}', '{"c":3}']);
  assert.deepEqual(d.flush(), []);
});

test('ndjson: multi-byte characters split across chunks survive', () => {
  const bytes = Buffer.from('{"t":"caf\u00e9 \u20ac \ud83d\ude00"}\n', 'utf8');
  const d = new NdjsonDecoder();
  const out = [];
  for (let i = 0; i < bytes.length; i += 1) out.push(...d.push(bytes.subarray(i, i + 1)));
  assert.equal(out.length, 1);
  assert.equal(JSON.parse(out[0]).t, 'caf\u00e9 \u20ac \ud83d\ude00');
});

test('ndjson: flush returns an unterminated last line', () => {
  const d = new NdjsonDecoder();
  assert.deepEqual(d.push('{"x":1}\n{"y":2}'), ['{"x":1}']);
  assert.deepEqual(d.flush(), ['{"y":2}']);
});

test('ndjson: an oversized line is dropped (and counted) without breaking the next one', () => {
  const d = new NdjsonDecoder(16);
  const out = [...d.push('x'.repeat(40)), ...d.push('y'.repeat(10) + '\n{"ok":1}\n')];
  assert.deepEqual(out, ['{"ok":1}']);
  assert.equal(d.dropped, 1);
});

test('ndjson: encodeLine and parseLine classify the wire messages', () => {
  assert.equal(encodeLine({ id: 1, method: 'x' }), '{"id":1,"method":"x"}\n');
  assert.deepEqual(parseLine('{"id":3,"result":{"a":1}}'), { kind: 'response', id: 3, result: { a: 1 } });
  assert.deepEqual(parseLine('{"id":3}'), { kind: 'response', id: 3, result: {} });
  assert.deepEqual(parseLine('{"id":4,"error":{"code":"E_X","message":"boom","hint":"try again"}}'),
    { kind: 'error', id: 4, error: { code: 'E_X', message: 'boom', hint: 'try again' } });
  assert.deepEqual(parseLine('{"id":4,"error":{}}'), { kind: 'error', id: 4, error: { code: 'E_UNKNOWN', message: 'unknown error' } });
  assert.deepEqual(parseLine('{"event":"run.done","params":{"ok":true}}'), { kind: 'event', event: 'run.done', params: { ok: true } });
  assert.deepEqual(parseLine('{"event":"ping"}'), { kind: 'event', event: 'ping', params: {} });
  for (const bad of ['not json', '[1,2]', '42', '{"foo":1}']) assert.equal(parseLine(bad).kind, 'invalid', bad);
});

// ---------------------------------------------------------------------------------------------- paths

test('paths: windows and posix separators', () => {
  assert.equal(P.basename('C:\\a\\b\\c.scrub'), 'c.scrub');
  assert.equal(P.basename('/a/b/'), 'b');
  assert.equal(P.dirname('C:\\a\\b\\c.scrub'), 'C:\\a\\b');
  assert.equal(P.dirname('/a/b.txt'), '/a');
  assert.equal(P.extname('x/y.tar.gz'), '.gz');
  assert.equal(P.extname('x/.gitignore'), '');
  assert.equal(P.join('C:\\a', 'b', 'c.txt'), 'C:\\a\\b\\c.txt');
  assert.equal(P.join('/a', 'b', 'c.txt'), '/a/b/c.txt');
});

test('paths: relative, isUnder and windows case-insensitive keys', () => {
  assert.equal(P.relative('C:\\proj', 'C:\\proj\\src\\a.scrub'), 'src/a.scrub', 'relative paths always use forward slashes');
  assert.equal(P.relative('/proj', '/other/a'), null);
  assert.ok(P.isUnder('/proj/src/a', '/proj'));
  assert.ok(!P.isUnder('/projx/a', '/proj'), 'a sibling with a common prefix is not inside');
  assert.ok(P.samePath('C:\\Proj\\A.scrub', 'c:\\proj\\a.scrub'));
  assert.equal(P.pathKey('C:\\Proj\\A.scrub'), P.pathKey('c:/proj/a.scrub'));
  assert.ok(P.isUntitled('untitled:Untitled-3'));
  assert.ok(!P.isUntitled('/a/untitled.txt'));
});

test('paths: validFileName rejects separators, reserved names and trailing dots', () => {
  assert.equal(P.validFileName('ok.scrub'), null);
  for (const bad of ['', ' ', 'a/b', 'a\\b', 'con', 'NUL.txt', 'x.', 'a:b', '..']) assert.ok(typeof P.validFileName(bad) === 'string', `rejects "${bad}"`);
});
