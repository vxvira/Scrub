// Command-mode actions against a stub target, and the live editor pool. Run: node --test app/test/features/notebook-actions.test.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';

import { perform, clipboardCells } from '../../src/renderer/features/notebook/actions.ts';
import { LivePool } from '../../src/renderer/features/notebook/live-pool.ts';
import { NotebookModel } from '../../src/renderer/features/notebook/model.ts';
import { emptyState } from '../../src/renderer/features/notebook/outputs-model.ts';

function target(cells) {
  const model = new NotebookModel(cells);
  const calls = [];
  const states = new Map();
  const t = {
    model,
    calls,
    selected: model.at(0)?.id ?? null,
    runner: {
      run: (ids) => calls.push(['run', ids]),
      forget: (id) => calls.push(['forget', id]),
      state: (id) => { if (!states.has(id)) states.set(id, emptyState()); return states.get(id); },
      onDidChangeCell: { fire: (e) => calls.push(['cell', e.kind, e.id]) },
      clearCell: (id) => calls.push(['clear', id]),
      interrupt: () => calls.push(['interrupt']),
      restart: () => { calls.push(['restart']); return Promise.resolve(); },
    },
    select(id) { this.selected = id; },
    edit(id) { calls.push(['edit', id]); this.selected = id; },
    render(id) { calls.push(['render', id]); },
    commandMode() { calls.push(['command']); },
  };
  return t;
}

const code = (s) => ({ type: 'code', source: s });
const md = (s) => ({ type: 'markdown', source: s });

test('run runs a code cell and renders a markdown cell', () => {
  const t = target([code('a'), md('# t')]);
  perform(t, 'run', t.model.at(0).id);
  assert.deepEqual(t.calls[0], ['run', [t.model.at(0).id]]);
  perform(t, 'run', t.model.at(1).id);
  assert.deepEqual(t.calls[1], ['render', t.model.at(1).id]);
});

test('runAdvance selects the next cell, or adds one after the last', () => {
  const t = target([code('a'), code('b')]);
  perform(t, 'runAdvance', t.model.at(0).id);
  assert.equal(t.selected, t.model.at(1).id);
  perform(t, 'runAdvance', t.model.at(1).id);
  assert.equal(t.model.length, 3);
  assert.equal(t.selected, t.model.at(2).id);
  assert.equal(t.model.at(2).type, 'code');
});

test('runInsert inserts below and edits the new cell', () => {
  const t = target([code('a'), code('b')]);
  perform(t, 'runInsert', t.model.at(0).id);
  assert.equal(t.model.length, 3);
  assert.deepEqual(t.calls.at(-1), ['edit', t.model.at(1).id]);
});

test('delete keeps a cell around and selects a neighbour', () => {
  const t = target([code('a'), code('b'), code('c')]);
  perform(t, 'delete', t.model.at(1).id);
  assert.deepEqual(t.model.toData().map((c) => c.source), ['a', 'c']);
  assert.equal(t.selected, t.model.at(1).id);
  perform(t, 'delete', t.model.at(1).id);
  perform(t, 'delete', t.model.at(0).id);
  assert.equal(t.model.length, 1);
  assert.equal(t.model.at(0).source, '');
});

test('copy, cut and paste', () => {
  const t = target([code('a'), md('b')]);
  perform(t, 'copy', t.model.at(0).id);
  assert.deepEqual(clipboardCells(), [{ type: 'code', source: 'a' }]);
  perform(t, 'paste', t.model.at(1).id);
  assert.deepEqual(t.model.toData().map((c) => c.source), ['a', 'b', 'a']);
  perform(t, 'cut', t.model.at(1).id);
  assert.deepEqual(t.model.toData().map((c) => c.source), ['a', 'a']);
  assert.deepEqual(clipboardCells(), [{ type: 'markdown', source: 'b' }]);
  perform(t, 'undo', t.model.at(0).id);
  assert.deepEqual(t.model.toData().map((c) => c.source), ['a', 'b', 'a']);
});

test('move, type change, merge, selection', () => {
  const t = target([code('a'), code('b'), code('c')]);
  const [a, b, c] = t.model.cells.map((x) => x.id);
  perform(t, 'moveDown', a);
  assert.deepEqual(t.model.cells.map((x) => x.id), [b, a, c]);
  perform(t, 'moveUp', a);
  assert.deepEqual(t.model.cells.map((x) => x.id), [a, b, c]);
  perform(t, 'toMarkdown', b);
  assert.equal(t.model.get(b).type, 'markdown');
  perform(t, 'toCode', b);
  assert.equal(t.model.get(b).type, 'code');
  perform(t, 'mergeBelow', a);
  assert.equal(t.model.length, 2);
  assert.equal(t.model.at(0).source, 'a\n\nb');
  perform(t, 'selectLast', a);
  assert.equal(t.selected, c);
  perform(t, 'selectUp', c);
  assert.equal(t.selected, a);
  perform(t, 'selectUp', a);
  assert.equal(t.selected, a, 'clamped at the top');
});

test('toggleOutput flips the collapsed flag and notifies', () => {
  const t = target([code('a')]);
  const id = t.model.at(0).id;
  perform(t, 'toggleOutput', id);
  assert.equal(t.runner.state(id).collapsed, true);
  perform(t, 'toggleOutput', id);
  assert.equal(t.runner.state(id).collapsed, false);
  assert.equal(t.calls.filter((c) => c[0] === 'cell').length, 2);
});

test('runAll queues every code cell, interrupt and restart go to the runner', () => {
  const t = target([code('a'), md('x'), code('b')]);
  perform(t, 'runAll', t.model.at(0).id);
  assert.deepEqual(t.calls[0], ['run', [t.model.at(0).id, t.model.at(2).id]]);
  perform(t, 'interrupt', t.model.at(0).id);
  perform(t, 'restart', t.model.at(0).id);
  assert.deepEqual(t.calls.slice(1).map((c) => c[0]), ['interrupt', 'restart']);
});

// ---------------------------------------------------------------- pool

function item(name, pinned = false) {
  return { name, pinned, downgraded: 0, downgrade() { this.downgraded++; } };
}

test('pool evicts the least recently used entry over the limit', () => {
  const pool = new LivePool(2);
  const [a, b, c] = [item('a'), item('b'), item('c')];
  pool.touch(a); pool.touch(b);
  assert.equal(pool.size, 2);
  const ev = pool.touch(c);
  assert.deepEqual(ev.map((x) => x.name), ['a']);
  assert.equal(a.downgraded, 1);
  assert.equal(pool.has(a), false);
  pool.touch(b); // b is now the most recent
  const ev2 = pool.touch(a);
  assert.deepEqual(ev2.map((x) => x.name), ['c']);
});

test('pool never evicts pinned entries or the entry just touched', () => {
  const pool = new LivePool(2);
  const a = item('a', true);
  const b = item('b', true);
  const c = item('c');
  pool.touch(a); pool.touch(b);
  const ev = pool.touch(c);
  assert.equal(ev.length, 0, 'everything else is pinned, the pool may grow');
  assert.equal(pool.size, 3);
  b.pinned = false;
  const d = item('d');
  const ev2 = pool.touch(d);
  assert.deepEqual(ev2.map((x) => x.name), ['b', 'c']);
  assert.equal(pool.size, 2);
});

test('pool drop and clear', () => {
  const pool = new LivePool(3);
  const a = item('a');
  pool.touch(a);
  pool.drop(a);
  assert.equal(pool.size, 0);
  pool.touch(a);
  pool.clear();
  assert.equal(pool.size, 0);
  assert.equal(a.downgraded, 0, 'dropping is not downgrading');
});
