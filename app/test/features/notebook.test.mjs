// Notebook format, model, queue, staleness, keys and output state. Run: node --test app/test/features/notebook.test.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';

import { parseNotebook, serializeNotebook, escapeMarkers, trimBlankLines, newNotebookText, HEADER } from '../../src/renderer/features/notebook/format.ts';
import { NotebookModel } from '../../src/renderer/features/notebook/model.ts';
import { CellQueue, planRun } from '../../src/renderer/features/notebook/queue.ts';
import { changedTypes, identifiersOf, staleCells, usesAny, varTypeMap } from '../../src/renderer/features/notebook/stale.ts';
import { CommandModeKeys } from '../../src/renderer/features/notebook/keymap.ts';
import {
  appendText, beginRun, collapseText, emptyState, finishRun, fromCache, stripAnsi, summaryParts,
} from '../../src/renderer/features/notebook/outputs-model.ts';

// ---------------------------------------------------------------- format

const SAMPLE = `#%% scrub-notebook v1
#%% markdown
# Title
Some *markdown* text.

#%% code
load "nq_1m.parquet" as nq

#%% code
over nq ... end
`;

test('parses the documented example', () => {
  const nb = parseNotebook(SAMPLE);
  assert.equal(nb.hadHeader, true);
  assert.equal(nb.version, 1);
  assert.deepEqual(nb.cells, [
    { type: 'markdown', source: '# Title\nSome *markdown* text.' },
    { type: 'code', source: 'load "nq_1m.parquet" as nq' },
    { type: 'code', source: 'over nq ... end' },
  ]);
});

test('serializes to exactly the documented layout', () => {
  const nb = parseNotebook(SAMPLE);
  assert.equal(serializeNotebook(nb.cells), SAMPLE);
});

test('round trip is stable for generated notebooks', () => {
  const cases = [
    [],
    [{ type: 'code', source: '' }],
    [{ type: 'markdown', source: '' }, { type: 'code', source: '' }],
    [{ type: 'code', source: 'a = 1\n\nb = 2' }, { type: 'markdown', source: '$$x^2$$\n\n- a\n- b' }],
    [{ type: 'code', source: '  indented first line\n\ttabbed' }],
    [{ type: 'code', source: 'say "# not a marker"' }, { type: 'code', source: 'x = 1 # %% inside' }],
  ];
  for (const cells of cases) {
    const text = serializeNotebook(cells);
    const back = parseNotebook(text);
    assert.deepEqual(back.cells, cells);
    assert.equal(serializeNotebook(back.cells), text, 'serialize(parse(x)) is a fixed point');
  }
});

test('blank lines at the ends of a cell are not part of it', () => {
  const nb = parseNotebook('#%% scrub-notebook v1\n#%% code\n\n\nx = 1\ny = 2\n\n\n#%% code\n   \nz\n');
  assert.deepEqual(nb.cells.map((c) => c.source), ['x = 1\ny = 2', 'z']);
  assert.deepEqual(trimBlankLines(['', ' ', 'a', '', 'b', ' ', '']), ['a', '', 'b']);
});

test('CRLF files keep their line endings', () => {
  const text = SAMPLE.replace(/\n/g, '\r\n');
  const nb = parseNotebook(text);
  assert.equal(nb.eol, '\r\n');
  assert.equal(nb.cells.length, 3);
  assert.ok(!nb.cells[0].source.includes('\r'));
  assert.equal(serializeNotebook(nb.cells, nb.eol), text);
});

test('a byte order mark is ignored', () => {
  assert.equal(parseNotebook('\uFEFF' + SAMPLE).cells.length, 3);
});

test('odd input: no header, no markers, markers without a type, unknown types', () => {
  assert.deepEqual(parseNotebook('say "hi"\n').cells, [{ type: 'code', source: 'say "hi"' }]);
  assert.equal(parseNotebook('say "hi"\n').hadHeader, false);
  assert.deepEqual(parseNotebook('').cells, []);
  assert.deepEqual(parseNotebook('\n\n  \n').cells, []);
  assert.deepEqual(parseNotebook(HEADER + '\n').cells, []);
  const odd = parseNotebook('#%%\na = 1\n#%% [markdown]\n# hi\n#%% raw\nstuff\n#%% md\nm\n');
  assert.deepEqual(odd.cells.map((c) => c.type), ['code', 'markdown', 'code', 'markdown']);
  // text before the first marker is kept as a code cell
  const pre = parseNotebook('x = 1\n#%% markdown\nhello\n');
  assert.deepEqual(pre.cells, [{ type: 'code', source: 'x = 1' }, { type: 'markdown', source: 'hello' }]);
  // a header that is not first is dropped, a future version number is read
  const twice = parseNotebook(HEADER + '\n#%% code\na\n' + HEADER + '\n#%% code\nb\n');
  assert.deepEqual(twice.cells.map((c) => c.source), ['a', 'b']);
  assert.equal(parseNotebook('#%% scrub-notebook v7\n#%% code\na\n').version, 7);
  // markers need `#%%` at the start of the line
  assert.equal(parseNotebook('#%% code\n  #%% code\n').cells.length, 1);
});

test('a source line that looks like a marker survives a round trip', () => {
  assert.equal(escapeMarkers('a\n#%% code\nb'), 'a\n #%% code\nb');
  const text = serializeNotebook([{ type: 'code', source: 'a\n#%% markdown\nb' }]);
  assert.equal(parseNotebook(text).cells.length, 1);
});

test('a new notebook has a title cell and an empty code cell', () => {
  const nb = parseNotebook(newNotebookText());
  assert.deepEqual(nb.cells.map((c) => c.type), ['markdown', 'code']);
});

// ---------------------------------------------------------------- model

test('model: insert, remove, move, type, undo', () => {
  const m = new NotebookModel([{ type: 'code', source: 'a' }, { type: 'code', source: 'b' }]);
  const [a, b] = m.cells.map((c) => c.id);
  const c = m.insert(1, 'markdown', 'mid');
  assert.deepEqual(m.cells.map((x) => x.source), ['a', 'mid', 'b']);
  assert.ok(m.move(c.id, 1));
  assert.deepEqual(m.cells.map((x) => x.source), ['a', 'b', 'mid']);
  assert.equal(m.move(a, -1), false, 'cannot move above the first cell');
  assert.equal(m.move(c.id, 1), false, 'cannot move below the last cell');
  assert.ok(m.setType(b, 'markdown'));
  assert.equal(m.get(b).type, 'markdown');
  assert.equal(m.setType(b, 'markdown'), false);
  m.remove(a);
  assert.deepEqual(m.cells.map((x) => x.source), ['b', 'mid']);
  // undo all the way back
  assert.ok(m.undo()); assert.deepEqual(m.cells.map((x) => x.source), ['a', 'b', 'mid']);
  assert.ok(m.undo()); assert.equal(m.get(b).type, 'code');
  assert.ok(m.undo()); assert.deepEqual(m.cells.map((x) => x.source), ['a', 'mid', 'b']);
  assert.ok(m.undo()); assert.deepEqual(m.cells.map((x) => x.source), ['a', 'b']);
  assert.equal(m.undo(), false);
});

test('model: ids are stable and unique, toData drops them', () => {
  const m = new NotebookModel([{ type: 'code', source: 'a' }, { type: 'code', source: 'a' }]);
  assert.notEqual(m.cells[0].id, m.cells[1].id);
  assert.deepEqual(m.toData(), [{ type: 'code', source: 'a' }, { type: 'code', source: 'a' }]);
  const events = [];
  m.onDidChange.event((e) => events.push(e.kind));
  m.setSource(m.cells[0].id, 'z');
  m.setSource(m.cells[0].id, 'z');
  assert.deepEqual(events, ['source'], 'unchanged text fires nothing');
});

test('model: split and merge, both undoable', () => {
  const m = new NotebookModel([{ type: 'code', source: 'x = 1\ny = 2' }]);
  const id = m.cells[0].id;
  const created = m.split(id, 'x = 1\n'.length);
  assert.deepEqual(m.cells.map((c) => c.source), ['x = 1', 'y = 2']);
  assert.equal(created.type, 'code');
  m.mergeWithNext(id);
  assert.deepEqual(m.cells.map((c) => c.source), ['x = 1\n\ny = 2']);
  m.undo();
  assert.deepEqual(m.cells.map((c) => c.source), ['x = 1', 'y = 2']);
  m.undo();
  assert.deepEqual(m.cells.map((c) => c.source), ['x = 1\ny = 2']);
  assert.equal(m.mergeWithNext(id), null, 'nothing below to merge');
});

// ---------------------------------------------------------------- queue

test('planRun picks the code cells of the right scope', () => {
  const cells = [
    { id: 'a', type: 'code' }, { id: 'b', type: 'markdown' }, { id: 'c', type: 'code' }, { id: 'd', type: 'code' }, { id: 'e', type: 'markdown' },
  ];
  assert.deepEqual(planRun(cells, 'all'), ['a', 'c', 'd']);
  assert.deepEqual(planRun(cells, 'above', 3), ['a', 'c']);
  assert.deepEqual(planRun(cells, 'below', 2), ['d']);
  assert.deepEqual(planRun(cells, 'cell', 2), ['c']);
  assert.deepEqual(planRun(cells, 'cell', 1), [], 'a markdown cell does not run');
  assert.deepEqual(planRun(cells, 'fromHere', 2), ['c', 'd']);
  assert.deepEqual(planRun(cells, 'above', 0), []);
  assert.deepEqual(planRun([], 'all'), []);
});

function gate() {
  let open;
  const p = new Promise((r) => { open = r; });
  return { p, open };
}

test('queue runs cells one at a time in order', async () => {
  const log = [];
  let active = 0;
  let maxActive = 0;
  const q = new CellQueue(async (id) => {
    active++; maxActive = Math.max(maxActive, active);
    log.push(`start ${id}`);
    await new Promise((r) => setTimeout(r, 2));
    log.push(`end ${id}`);
    active--;
    return { ok: true };
  });
  q.enqueue(['a', 'b', 'c']);
  assert.equal(q.state('a'), 'running');
  assert.equal(q.state('b'), 'queued');
  assert.equal(q.state('z'), 'idle');
  await q.idle();
  assert.equal(maxActive, 1);
  assert.deepEqual(log, ['start a', 'end a', 'start b', 'end b', 'start c', 'end c']);
  assert.equal(q.busy, false);
});

test('queue: a failure drops the rest of its batch only', async () => {
  const ran = [];
  const g = gate();
  const q = new CellQueue(async (id) => {
    ran.push(id);
    if (id === 'a') await g.p;
    return { ok: id !== 'a' };
  });
  q.enqueue(['a', 'b', 'c']); // batch 1: a fails
  q.enqueue(['x']); // batch 2 must still run
  g.open();
  await q.idle();
  assert.deepEqual(ran, ['a', 'x']);
});

test('queue: stop clears everything and interrupts the running cell', async () => {
  let interrupted = 0;
  const g = gate();
  const ran = [];
  const q = new CellQueue(async (id) => { ran.push(id); await g.p; return { ok: false, stopped: true }; }, () => { interrupted++; });
  q.enqueue(['a', 'b', 'c']);
  q.enqueue(['d']);
  q.stop();
  assert.deepEqual(q.pending, []);
  assert.equal(interrupted, 1);
  g.open();
  await q.idle();
  assert.deepEqual(ran, ['a']);
});

test('queue: duplicates are ignored, removing a queued cell works, a throwing executor does not wedge the queue', async () => {
  const ran = [];
  const g = gate();
  const q = new CellQueue(async (id) => { ran.push(id); if (id === 'a') await g.p; if (id === 'boom') throw new Error('x'); return { ok: true }; });
  q.enqueue(['a', 'b']);
  q.enqueue(['a', 'b', 'c']);
  assert.deepEqual(q.pending, ['b', 'c']);
  q.remove('b');
  q.enqueue(['boom', 'd']);
  g.open();
  await q.idle();
  assert.deepEqual(ran, ['a', 'c', 'boom']);
  q.enqueue(['e']);
  await q.idle();
  assert.deepEqual(ran, ['a', 'c', 'boom', 'e']);
});

// ---------------------------------------------------------------- staleness

test('identifiersOf skips comments and string text but reads interpolations', () => {
  const ids = identifiersOf('x = count(trades) # ignore hidden\nsay "wins: {wins / total} of text"\ny = 3e5 + z1');
  for (const n of ['x', 'count', 'trades', 'say', 'wins', 'total', 'y', 'z1']) assert.ok(ids.has(n), n);
  for (const n of ['ignore', 'hidden', 'of', 'text', 'e5']) assert.ok(!ids.has(n), `should not include ${n}`);
  assert.ok(identifiersOf('say "a \\" {b}"').has('b'));
  assert.ok(!identifiersOf('say "{ }" # c').has('c'));
});

test('changedTypes reports only variables whose type changed', () => {
  const prev = varTypeMap([{ name: 'a', type: 'int' }, { name: 'b', type: 'float' }, { name: 't', type: 'table' }]);
  const next = [{ name: 'a', type: 'float' }, { name: 'b', type: 'float' }, { name: 'n', type: 'int' }];
  assert.deepEqual(changedTypes(prev, next), ['a']);
  assert.deepEqual(changedTypes(null, next), []);
});

test('staleCells marks cells that use a changed variable and have run', () => {
  const cells = [
    { id: '1', type: 'code', source: 'a = 1' },
    { id: '2', type: 'code', source: 'b = a + 1' },
    { id: '3', type: 'code', source: 'say "{a}"' },
    { id: '4', type: 'code', source: 'c = 3' },
    { id: '5', type: 'markdown', source: 'a is great' },
    { id: '6', type: 'code', source: 'show a' },
  ];
  const ran = new Set(['1', '2', '3', '4']);
  assert.deepEqual(staleCells(cells, ['a'], '1', (id) => ran.has(id)), ['2', '3']);
  assert.deepEqual(staleCells(cells, [], '1', () => true), []);
  assert.ok(usesAny('x = a', new Set(['a'])));
  assert.ok(!usesAny('x = "a"', new Set(['a'])));
});

// ---------------------------------------------------------------- command mode keys

test('command mode: run keys, insert, double-d delete, sequences time out', () => {
  const k = new CommandModeKeys();
  assert.equal(k.handle({ key: 'Enter' }), 'edit');
  assert.equal(k.handle({ key: 'Enter', shiftKey: true }), 'runAdvance');
  assert.equal(k.handle({ key: 'Enter', ctrlKey: true }), 'run');
  assert.equal(k.handle({ key: 'Enter', altKey: true }), 'runInsert');
  assert.equal(k.handle({ key: 'a' }), 'insertAbove');
  assert.equal(k.handle({ key: 'B' }), 'insertBelow');
  assert.equal(k.handle({ key: 'm' }), 'toMarkdown');
  assert.equal(k.handle({ key: 'y' }), 'toCode');
  assert.equal(k.handle({ key: 'ArrowUp' }), 'selectUp');
  assert.equal(k.handle({ key: 'j' }), 'selectDown');
  assert.equal(k.handle({ key: 'ArrowDown', altKey: true }), 'moveDown');
  assert.equal(k.handle({ key: 'M', shiftKey: true }), 'mergeBelow');
  assert.equal(k.handle({ key: 'c', ctrlKey: true }), null, 'Ctrl+C stays with the browser');
  assert.equal(k.handle({ key: 'q' }), null);
  assert.equal(k.handle({ key: 'd' }, 1000), null);
  assert.equal(k.handle({ key: 'd' }, 1500), 'delete');
  assert.equal(k.handle({ key: 'd' }, 3000), null);
  assert.equal(k.handle({ key: 'd' }, 5000), null, 'too slow to count as a double press');
  assert.equal(k.handle({ key: 'd' }, 5100), 'delete');
  assert.equal(k.handle({ key: 'd' }, 6000), null);
  assert.equal(k.handle({ key: 'a' }, 6100), 'insertAbove');
  assert.equal(k.handle({ key: 'd' }, 6200), null, 'another key resets the sequence');
  assert.equal(k.handle({ key: 'i' }, 7000), null);
  assert.equal(k.handle({ key: 'i' }, 7100), 'interrupt');
  assert.equal(k.handle({ key: '0' }, 8000), null);
  assert.equal(k.handle({ key: '0' }, 8100), 'restart');
});

// ---------------------------------------------------------------- output state

test('text chunks of one stream merge, a different stream starts a new item', () => {
  const items = [];
  appendText(items, 'stdout', 'a\n');
  appendText(items, 'stdout', 'b\n');
  appendText(items, 'stderr', 'e\n');
  appendText(items, 'stdout', 'c\n');
  assert.deepEqual(items.map((i) => [i.stream, i.text]), [['stdout', 'a\nb\n'], ['stderr', 'e\n'], ['stdout', 'c\n']]);
});

test('run lifecycle: begin clears, finish records the summary', () => {
  const st = emptyState();
  st.items.push({ t: 'text', stream: 'stdout', text: 'old' });
  st.stale = true;
  beginRun(st, 1000);
  assert.deepEqual([st.status, st.items.length, st.stale], ['running', 0, false]);
  finishRun(st, { ok: true, exitCode: 0, ms: { compile: 5, run: 7, total: 12 }, cache: { compile: 'hit', data: 'hit' } }, 3);
  assert.deepEqual([st.status, st.runs, st.order], ['ok', 1, 3]);
  assert.deepEqual(summaryParts(st.done), { ms: 12, compile: 'hit', data: 'hit' });
  assert.equal(fromCache(st.done), true);
  assert.equal(fromCache({ ok: true, exitCode: 0, ms: { compile: 1, run: 1, total: 2 }, cache: { compile: 'miss', data: 'hit' } }), false);
  finishRun(st, { ok: false, exitCode: 130, ms: { compile: 0, run: 0, total: 0 }, cache: { compile: 'none', data: 'none' }, error: 'stopped' }, 4);
  assert.equal(st.status, 'stopped');
  finishRun(st, { ok: false, exitCode: 1, ms: { compile: 0, run: 0, total: 0 }, cache: { compile: 'none', data: 'none' }, error: 'compile failed' }, 5);
  assert.equal(st.status, 'error');
});

test('collapseText and stripAnsi', () => {
  assert.deepEqual(collapseText('a\nb\nc', 5), { shown: 'a\nb\nc', hidden: 0 });
  assert.deepEqual(collapseText('a\nb\nc\nd', 2), { shown: 'a\nb', hidden: 2 });
  assert.equal(stripAnsi('\u001b[31mred\u001b[0m plain \u001b[1;32mgreen\u001b[0m'), 'red plain green');
  assert.equal(stripAnsi('\u001b]0;title\u0007text'), 'text');
});
