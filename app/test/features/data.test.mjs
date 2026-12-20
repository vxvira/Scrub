// Excerpt model, scrubmap text edits, session variables. Run: node --test app/test/features/data.test.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';

import {
  columnFacts, dataPathForMap, delimiterName, factsOf, formatBytes, isDataFile, isMapFile, mapPathForData, mappedTable, normalizeExcerpt,
  rawLabel, rawTable,
} from '../../src/renderer/features/data/excerpt-model.ts';
import { entryKey, findColumnLine, formatKey, insertColumnLine, suggestName } from '../../src/renderer/features/data/map-edit.ts';
import { cleanDatasetPath, datasetAlias, isAbsolutePath, loadLine, describeDataset, filterVars, isTableVar, normalizeSessionVars, showProgram } from '../../src/renderer/features/data/vars-model.ts';
import { sessions } from '../../src/renderer/features/notebook/sessions.ts';

const EXCERPT = {
  kind: 'csv',
  rowsTotal: 1234567,
  raw: {
    header: true, delimiter: ',',
    columns: [{ index: 0, label: 'ts_event' }, { index: 1, label: 'Last Px' }, { index: 2, label: '' }],
    rows: [['2024-03-15 09:30:00', '4500.25', 'x'], ['2024-03-15 09:31:00', '4501.00', 'y']],
  },
  mapped: {
    columns: [
      { index: 0, source: 'ts_event', name: 'clock', dtype: 'time', mappedBy: 'map' },
      { index: 1, source: 'Last Px', name: 'last_px', dtype: 'float', mappedBy: 'auto' },
      { index: 2, source: '', name: 'c2', dtype: 'text', mappedBy: 'auto' },
    ],
    rows: [['2024-03-15T09:30:00.000Z', 4500.25, 'x'], ['2024-03-15T09:31:00.000Z', 4501, 'y']],
  },
  warnings: ["column 2 '' unmapped, auto-named 'c2'"],
};

test('normalizeExcerpt fills in missing parts', () => {
  const ex = normalizeExcerpt({});
  assert.equal(ex.kind, 'csv');
  assert.equal(ex.rowsTotal, null);
  assert.deepEqual(ex.mapped.rows, []);
  assert.deepEqual(ex.warnings, []);
  assert.equal(normalizeExcerpt(null).raw.header, true);
  assert.equal(normalizeExcerpt({ kind: 'parquet', rowsTotal: 7 }).kind, 'parquet');
});

test('mapped and raw tables for the grid', () => {
  const ex = normalizeExcerpt(EXCERPT);
  const m = mappedTable(ex, 'nq');
  assert.deepEqual(m.columns.map((c) => c.name), ['clock', 'last_px', 'c2']);
  assert.deepEqual(m.columns.map((c) => c.dtype), ['time', 'float', 'text']);
  assert.equal(m.rowsTotal, 1234567);
  assert.equal(m.rows.length, 2);
  const r = rawTable(ex);
  assert.deepEqual(r.columns.map((c) => c.name), ['ts_event', 'Last Px', '[2]']);
  assert.ok(r.columns.every((c) => c.dtype === 'text'));
  assert.equal(rawLabel({ index: 3, label: 'x' }, false), '[3]');
  // a row count smaller than the rows shown is never reported
  assert.equal(mappedTable(normalizeExcerpt({ ...EXCERPT, rowsTotal: 1 })).rowsTotal, 2);
});

test('column facts and the facts strip', () => {
  const ex = normalizeExcerpt(EXCERPT);
  const facts = columnFacts(ex);
  assert.deepEqual(facts.map((f) => [f.name, f.mappedBy]), [['clock', 'map'], ['last_px', 'auto'], ['c2', 'auto']]);
  const strip = Object.fromEntries(factsOf(ex, 5 * 1024 * 1024));
  assert.equal(strip.Rows, '1,234,567');
  assert.equal(strip.Delimiter, 'comma');
  assert.equal(strip.Size, '5.0 MB');
  assert.equal(strip['Mapped by map'], '1 of 3');
  const pq = Object.fromEntries(factsOf(normalizeExcerpt({ kind: 'parquet', rowsTotal: null })));
  assert.equal(pq.Format, 'Parquet');
  assert.match(pq.Rows, /unknown/);
  assert.equal(pq.Delimiter, undefined);
  assert.equal(delimiterName('\t'), 'tab');
  assert.equal(formatBytes(512), '512 B');
  assert.equal(formatBytes(2048), '2.0 KB');
});

test('data file and map file naming', () => {
  assert.equal(mapPathForData('C:\\d\\nq.csv'), 'C:\\d\\nq.csv.scrubmap');
  assert.equal(dataPathForMap('C:\\d\\nq.csv.scrubmap'), 'C:\\d\\nq.csv');
  assert.equal(dataPathForMap('/d/odd.scrubmap'), null, 'no data extension in the name: the user chooses the file');
  assert.equal(dataPathForMap('/d/x.parquet.scrubmap'), '/d/x.parquet');
  assert.equal(dataPathForMap('/d/x.csv'), null);
  assert.ok(isDataFile('a.CSV') && isDataFile('a.tsv') && isDataFile('a.parquet') && !isDataFile('a.txt'));
  assert.ok(isMapFile('a.csv.scrubmap') && !isMapFile('a.csv'));
});

// ---------------------------------------------------------------- map edits

const MAP = `version = 1

[file]
header = "auto"

[columns]                          # comment
"Last Px" = "close"
"ts_event" = "clock"
5 = "volume"

[options]
keep_unmapped = true
`;

test('entryKey reads bare, quoted and numeric keys', () => {
  assert.equal(entryKey('"Last Px" = "close"'), 'Last Px');
  assert.equal(entryKey("'a b' = \"x\""), 'a b');
  assert.equal(entryKey('5 = "volume"'), 5);
  assert.equal(entryKey('price = "p"'), 'price');
  assert.equal(entryKey('"a \\"q\\"" = "x"'), 'a "q"');
  assert.equal(entryKey('# "x" = "y"'), null);
  assert.equal(entryKey('[columns]'), null);
  assert.equal(entryKey(''), null);
});

test('findColumnLine finds entries of [columns] only', () => {
  assert.equal(findColumnLine(MAP, 'Last Px'), 7);
  assert.equal(findColumnLine(MAP, 'ts_event'), 8);
  assert.equal(findColumnLine(MAP, 5), 9);
  assert.equal(findColumnLine(MAP, 'header'), null, 'keys of other sections do not count');
  assert.equal(findColumnLine(MAP, 'Missing'), null);
  assert.equal(findColumnLine('', 'x'), null);
  assert.equal(findColumnLine(MAP.replace(/\n/g, '\r\n'), 'ts_event'), 8);
});

test('insertColumnLine appends to an existing section', () => {
  const r = insertColumnLine(MAP, 'Bid Px', 'bid');
  assert.equal(r.inserted, true);
  const lines = r.text.split('\n');
  assert.equal(lines[r.line - 1], '"Bid Px" = "bid"');
  assert.equal(lines[r.line - 2], '5 = "volume"');
  assert.equal(lines[r.line], '', 'the blank line before [options] is kept');
  assert.equal(findColumnLine(r.text, 'Bid Px'), r.line);
  assert.equal(r.text.indexOf('[options]') > r.text.indexOf('"Bid Px"'), true);
  // the name can be selected: its column points just after the opening quote
  assert.equal(lines[r.line - 1].slice(r.nameCol - 1, r.nameCol - 1 + r.nameLength), 'bid');
});

test('insertColumnLine creates the section, keeps CRLF, never duplicates', () => {
  const r = insertColumnLine('version = 1\n', 'Px', 'px');
  assert.equal(r.text, 'version = 1\n\n[columns]\n"Px" = "px"\n');
  assert.equal(r.text.split('\n')[r.line - 1], '"Px" = "px"');
  const empty = insertColumnLine('', 3, 'c3');
  assert.equal(empty.text, '[columns]\n3 = "c3"\n');
  const crlf = insertColumnLine('[columns]\r\n"a" = "b"\r\n', 'c', 'd');
  assert.equal(crlf.text, '[columns]\r\n"a" = "b"\r\n"c" = "d"\r\n');
  const again = insertColumnLine(MAP, 'ts_event', 'other');
  assert.equal(again.inserted, false);
  assert.equal(again.text, MAP);
  assert.equal(again.line, 8);
});

test('keys are escaped when inserted', () => {
  assert.equal(formatKey('a "b"'), '"a \\"b\\""');
  assert.equal(formatKey(7), '7');
  const r = insertColumnLine('[columns]\n', 'say "hi"', 'hi');
  assert.equal(findColumnLine(r.text, 'say "hi"'), 2);
});

test('suggested names follow the normalization rules', () => {
  assert.equal(suggestName('Last Px'), 'last_px');
  assert.equal(suggestName('2nd bid'), 'c_2nd_bid');
  assert.equal(suggestName('  --  '), 'c_');
  assert.equal(suggestName('ts_event'), 'ts_event');
});

// ---------------------------------------------------------------- session variables

test('session vars: normalization, table detection, filtering', () => {
  const sv = normalizeSessionVars({
    vars: [
      { name: 'trades', type: 'table', summary: '4 columns, 1000 rows' },
      { name: 'n', type: 'int', summary: '42' },
      { name: 'cutoff', type: 'float', summary: '1.5' },
      { name: 'bad' }, null, { type: 'x' },
    ],
    datasets: [{ name: 'nq', path: 'C:\\nq.csv', rows: 1200, cols: 6 }, { name: 'x', path: 3 }],
  });
  assert.equal(sv.vars.length, 4);
  assert.equal(sv.vars[3].type, '');
  assert.ok(isTableVar(sv.vars[0]) && !isTableVar(sv.vars[1]));
  assert.ok(isTableVar({ name: 't', type: 'Table(rows)', summary: '' }));
  assert.deepEqual(filterVars(sv.vars, '').map((v) => v.name), ['bad', 'cutoff', 'n', 'trades']);
  assert.deepEqual(filterVars(sv.vars, 'float').map((v) => v.name), ['cutoff']);
  assert.deepEqual(filterVars(sv.vars, 'table 1000').map((v) => v.name), ['trades']);
  assert.equal(describeDataset(sv.datasets[0]), '1,200 rows, 6 columns');
  assert.equal(describeDataset(sv.datasets[1]), '');
  assert.equal(sv.datasets[1].path, '');
  assert.deepEqual(normalizeSessionVars(undefined), { vars: [], datasets: [] });
  assert.equal(showProgram('trades'), 'show trades;\n');
});

test('session registry follows the active notebook', () => {
  let changes = 0;
  const sub = sessions.onDidChange.event(() => { changes++; });
  sessions.add({ id: 's1', path: 'a.scrubnb' });
  sessions.add({ id: 's2', path: 'b.scrubnb' });
  assert.equal(sessions.active.id, 's2', 'the newest session is the fallback');
  sessions.setActivePath('a.scrubnb');
  assert.equal(sessions.active.id, 's1');
  sessions.setActivePath('notes.txt');
  assert.equal(sessions.active.id, 's1', 'other editors keep the last notebook');
  sessions.remove('s1');
  assert.equal(sessions.active.id, 's2');
  sessions.remove('s2');
  assert.equal(sessions.active, null);
  assert.ok(changes >= 4);
  sub.dispose();
});

test('dataset paths: quotes are stripped, absolute paths recognised, aliases and load lines are valid code', () => {
  assert.equal(cleanDatasetPath('  "C:\\Data\\a b.csv" '), 'C:\\Data\\a b.csv');
  assert.equal(cleanDatasetPath("'/tmp/x.parquet'"), '/tmp/x.parquet');
  assert.ok(isAbsolutePath('C:\\Data\\x.csv') && isAbsolutePath('D:/x.csv') && isAbsolutePath('/home/me/x.csv') && isAbsolutePath('\\\\nas\\share\\x.csv'));
  assert.ok(!isAbsolutePath('data/x.csv') && !isAbsolutePath('x.csv') && !isAbsolutePath('..\\x.csv'));
  assert.equal(datasetAlias('C:\\Data\\nq-ohlcv-1m\\glbx-mdp3-20211210.ohlcv-1m.csv'), 'glbx_mdp3_20211210_ohlcv_1m');
  assert.equal(datasetAlias('/d/2024 prices.parquet'), 'd_2024_prices');
  assert.equal(datasetAlias('C:\\Data\\.csv'), 'data');
  assert.equal(loadLine('C:\\Data\\nq 1m.csv'), 'load "C:/Data/nq 1m.csv" as nq_1m;');
  assert.equal(loadLine('/a/b.csv', 'px'), 'load "/a/b.csv" as px;');
}
);
