// The TypeScript operational transformation must agree with the Rust one (shared vectors) and the client state machine
// must make every replica converge. Run: node --test app/test/features/sync-ot.test.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { TextOp, transform } from '../../src/lib/sync/ot.ts';
import { OtClient } from '../../src/lib/sync/ot-client.ts';

const here = path.dirname(fileURLToPath(import.meta.url));
const vectors = JSON.parse(fs.readFileSync(path.join(here, '..', 'fixtures', 'ot-vectors.json'), 'utf8'));
const op = (w) => TextOp.fromJSON(w);

test('shared vectors: every result equals the Rust implementation', () => {
  assert.equal(vectors.version, 1);
  const seen = {};
  for (const c of vectors.cases) {
    seen[c.kind] = (seen[c.kind] ?? 0) + 1;
    switch (c.kind) {
      case 'apply':
        assert.equal(op(c.op).apply(c.doc), c.out);
        break;
      case 'invert':
        assert.deepEqual(op(c.op).invert(c.doc).toJSON(), c.inv);
        break;
      case 'compose':
        assert.deepEqual(op(c.a).compose(op(c.b)).toJSON(), c.c);
        break;
      case 'transform': {
        const [a2, b2] = transform(op(c.a), op(c.b));
        assert.deepEqual(a2.toJSON(), c.a2);
        assert.deepEqual(b2.toJSON(), c.b2);
        assert.equal(b2.apply(op(c.a).apply(c.doc)), c.after);
        assert.equal(a2.apply(op(c.b).apply(c.doc)), c.after, 'both orders converge');
        break;
      }
      case 'edits': {
        const o = op(c.op);
        assert.deepEqual(o.toEdits(), c.edits);
        assert.deepEqual(TextOp.fromEdits(c.docLen, c.edits).toJSON(), c.op);
        break;
      }
      case 'diff':
        assert.deepEqual(TextOp.diff(c.old, c.new).toJSON(), c.op);
        assert.equal(TextOp.diff(c.old, c.new).apply(c.old), c.new);
        break;
      default:
        assert.fail(`unknown vector kind ${c.kind}`);
    }
  }
  assert.ok(Object.keys(seen).length === 6 && Object.values(seen).every((n) => n >= 100), JSON.stringify(seen));
});

test('builders are canonical and errors are typed', () => {
  assert.deepEqual(new TextOp().retain(2).retain(3).insert('a').insert('b').delete(1).insert('c').toJSON(), [5, 'abc', -1]);
  assert.throws(() => op([2]).apply('abc'), /expects a document of 2/);
  assert.throws(() => op([1, 'x']).compose(op([5])), /compose/);
  assert.throws(() => transform(op([1]), op([2])), /transform/);
  assert.throws(() => TextOp.fromJSON({}), /JSON array/);
  assert.throws(() => TextOp.fromJSON([1.5]), /integers and strings/);
  assert.throws(() => TextOp.fromEdits(5, [[2, 2, ''], [3, 1, '']]), /overlap/);
  assert.equal(TextOp.identity(4).isNoop(), true);
  assert.equal(op([]).isNoop(), true);
});

test('Monaco-style simultaneous edits (any order) give one operation', () => {
  const doc = '0123456789';
  const o = TextOp.fromEdits(10, [[8, 1, 'X'], [2, 0, 'ab'], [5, 2, '']]);
  assert.equal(o.apply(doc), '01ab2347X9');
});

// ---------------------------------------------------------------------------------------------------------------
// convergence fuzz: a host that transforms against history, three clients, random delivery delays

class Rng {
  constructor(seed) { this.s = BigInt(seed) * 0x9e3779b97f4a7c15n | 1n; }
  next() {
    const M = (1n << 64n) - 1n;
    this.s ^= (this.s << 13n) & M; this.s ^= this.s >> 7n; this.s ^= (this.s << 17n) & M; this.s &= M;
    return Number(this.s % 1000003n);
  }
  below(n) { return this.next() % n; }
}

function randEdit(r, doc) {
  const at = r.below(doc.length + 1);
  const del = doc.length > at && r.below(3) === 0 ? 1 + r.below(Math.min(doc.length - at, 4)) : 0;
  let ins = '';
  for (let i = r.below(4); i > 0; i--) ins += 'abcdef\n'[r.below(7)];
  return TextOp.fromEdits(doc.length, [[at, del, ins]]);
}

test('three clients converge under random delays, with acknowledgements overtaken by later events', () => {
  for (let seed = 1; seed <= 80; seed++) {
    const r = new Rng(seed);
    const host = { text: 'start\n', rev: 0, hist: [] };
    const hostApply = (baseRev, o) => {
      for (const h of host.hist) if (h.rev > baseRev) o = transform(o, h.op)[0];
      host.text = o.apply(host.text);
      host.rev += 1;
      host.hist.push({ rev: host.rev, op: o });
      return { rev: host.rev, op: o };
    };
    const clients = [0, 1, 2].map((id) => ({ id, text: host.text, c: new OtClient(0, `c${id}`), events: [], acks: [], wire: [] }));
    const deliverStep = (cl, st) => {
      for (const o of st.apply) cl.text = o.apply(cl.text);
      if (st.send) cl.wire.push(st.send);
    };
    for (let step = 0; step < 220; step++) {
      const cl = clients[r.below(3)];
      switch (r.below(4)) {
        case 0: {
          const o = randEdit(r, cl.text);
          cl.text = o.apply(cl.text);
          const send = cl.c.localEdit(o);
          if (send) cl.wire.push(send);
          break;
        }
        case 1:
          if (cl.wire.length) {
            const s = cl.wire.shift();
            const res = hostApply(s.baseRev, s.op);
            for (const other of clients) if (other !== cl) other.events.push(res);
            cl.acks.push({ rev: res.rev });
          }
          break;
        case 2:
          if (cl.events.length) {
            const e = cl.events.shift();
            deliverStep(cl, cl.c.remoteOp(e.rev, e.op));
          }
          break;
        default:
          // an ack may be delivered late, but never before the events that precede it
          if (cl.acks.length && !cl.events.some((e) => e.rev < cl.acks[0].rev)) {
            deliverStep(cl, cl.c.ack(cl.acks.shift().rev));
          }
      }
    }
    // drain everything
    for (let spin = 0; spin < 10_000 && clients.some((c) => c.wire.length || c.events.length || c.acks.length); spin++) {
      for (const cl of clients) {
        if (cl.wire.length) {
          const s = cl.wire.shift();
          const res = hostApply(s.baseRev, s.op);
          for (const other of clients) if (other !== cl) other.events.push(res);
          cl.acks.push({ rev: res.rev });
        } else if (cl.events.length) {
          const e = cl.events.shift();
          deliverStep(cl, cl.c.remoteOp(e.rev, e.op));
        } else if (cl.acks.length) {
          deliverStep(cl, cl.c.ack(cl.acks.shift().rev));
        }
      }
    }
    for (const cl of clients) {
      assert.equal(cl.text, host.text, `seed ${seed}: client ${cl.id} diverged`);
      assert.equal(cl.c.hasPending(), false);
      assert.equal(cl.c.rev, host.rev);
    }
  }
});

test('an acknowledgement that overtakes earlier events is reported', () => {
  const c = new OtClient(0, 'x');
  const send = c.localEdit(op(['a']));
  assert.ok(send);
  c.remoteOp(2, op([1, 'z']));
  assert.throws(() => c.ack(3), /overtook/);
  assert.throws(() => new OtClient(0, 'y').ack(1), /without an outstanding/);
});
