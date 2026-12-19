// Operational transformation for plain text: the TypeScript twin of crates/scrub-sync/src/ot.rs. The two must agree
// on every result (test/features/sync-ot.test.mjs checks both against shared vectors).
//
// Offsets and lengths are UTF-16 code units, which is what JavaScript strings and Monaco use. An operation covers the
// whole document. Wire format (JSON array): positive integer = retain that many units, negative integer = delete that
// many, string = insert it. [3, "x", -2, 10] keeps 3, inserts "x", deletes 2, keeps 10.
//
// Tie rule for two inserts at the same position: the first argument of transform() goes first. The host passes the
// incoming operation first; a client passes its own pending operation first.

type Comp = { k: 'r'; n: number } | { k: 'i'; s: string } | { k: 'd'; n: number };

export type WireOp = Array<number | string>;
export type Edit = [offset: number, deleteLen: number, insert: string];

export class OtError extends Error {
  constructor(message: string) {
    super(message);
    this.name = 'OtError';
  }
}

export class TextOp {
  comps: Comp[] = [];
  baseLen = 0;
  targetLen = 0;

  static identity(len: number): TextOp {
    return new TextOp().retain(len);
  }

  isNoop(): boolean {
    return this.comps.length === 0 || (this.comps.length === 1 && this.comps[0]!.k === 'r');
  }

  retain(n: number): this {
    if (n === 0) return this;
    this.baseLen += n;
    this.targetLen += n;
    const last = this.comps[this.comps.length - 1];
    if (last && last.k === 'r') last.n += n;
    else this.comps.push({ k: 'r', n });
    return this;
  }

  insert(s: string): this {
    if (s.length === 0) return this;
    this.targetLen += s.length;
    const n = this.comps.length;
    const last = this.comps[n - 1];
    if (last && last.k === 'i') {
      last.s += s;
    } else if (last && last.k === 'd') {
      // canonical order: an insert goes before an adjacent delete
      const prev = this.comps[n - 2];
      if (prev && prev.k === 'i') prev.s += s;
      else this.comps.splice(n - 1, 0, { k: 'i', s });
    } else {
      this.comps.push({ k: 'i', s });
    }
    return this;
  }

  delete(n: number): this {
    if (n === 0) return this;
    this.baseLen += n;
    const last = this.comps[this.comps.length - 1];
    if (last && last.k === 'd') last.n += n;
    else this.comps.push({ k: 'd', n });
    return this;
  }

  apply(doc: string): string {
    if (doc.length !== this.baseLen) throw new OtError(`operation expects a document of ${this.baseLen} units, got ${doc.length}`);
    let out = '';
    let at = 0;
    for (const c of this.comps) {
      if (c.k === 'r') { out += doc.slice(at, at + c.n); at += c.n; }
      else if (c.k === 'i') out += c.s;
      else at += c.n;
    }
    return out;
  }

  /** The operation that undoes this one on `doc` (the document it applies to). */
  invert(doc: string): TextOp {
    if (doc.length !== this.baseLen) throw new OtError('invert: wrong document length');
    const inv = new TextOp();
    let at = 0;
    for (const c of this.comps) {
      if (c.k === 'r') { inv.retain(c.n); at += c.n; }
      else if (c.k === 'i') inv.delete(c.s.length);
      else { inv.insert(doc.slice(at, at + c.n)); at += c.n; }
    }
    return inv;
  }

  /** One operation equivalent to applying this and then `next`. */
  compose(next: TextOp): TextOp {
    if (this.targetLen !== next.baseLen) throw new OtError(`compose: first operation produces ${this.targetLen} units, second expects ${next.baseLen}`);
    const res = new TextOp();
    const a = this.comps.map(clone);
    const b = next.comps.map(clone);
    let i = 0;
    let j = 0;
    while (i < a.length || j < b.length) {
      const x = a[i];
      const y = b[j];
      if (x && x.k === 'd') { res.delete(x.n); i++; continue; }
      if (y && y.k === 'i') { res.insert(y.s); j++; continue; }
      if (!x || !y) throw new OtError('compose: operations have different lengths');
      if (x.k === 'r' && y.k === 'r') {
        const m = Math.min(x.n, y.n);
        res.retain(m);
        if ((x.n -= m) === 0) i++;
        if ((y.n -= m) === 0) j++;
      } else if (x.k === 'i' && y.k === 'd') {
        const m = Math.min(x.s.length, y.n);
        x.s = x.s.slice(m);
        y.n -= m;
        if (x.s.length === 0) i++;
        if (y.n === 0) j++;
      } else if (x.k === 'i' && y.k === 'r') {
        const m = Math.min(x.s.length, y.n);
        res.insert(x.s.slice(0, m));
        x.s = x.s.slice(m);
        y.n -= m;
        if (x.s.length === 0) i++;
        if (y.n === 0) j++;
      } else if (x.k === 'r' && y.k === 'd') {
        const m = Math.min(x.n, y.n);
        res.delete(m);
        x.n -= m;
        y.n -= m;
        if (x.n === 0) i++;
        if (y.n === 0) j++;
      } else {
        throw new OtError('compose: unreachable component pair');
      }
    }
    return res;
  }

  toJSON(): WireOp {
    return this.comps.map((c) => (c.k === 'r' ? c.n : c.k === 'd' ? -c.n : c.s));
  }

  static fromJSON(v: unknown): TextOp {
    if (!Array.isArray(v)) throw new OtError('an operation is a JSON array');
    const op = new TextOp();
    for (const c of v) {
      if (typeof c === 'number' && Number.isInteger(c)) {
        if (c > 0) op.retain(c);
        else if (c < 0) op.delete(-c);
      } else if (typeof c === 'string') {
        op.insert(c);
      } else {
        throw new OtError('an operation holds integers and strings only');
      }
    }
    return op;
  }

  /** The smallest single-edit operation that turns `old` into `next` (common prefix and suffix are retained). */
  static diff(old: string, next: string): TextOp {
    let p = 0;
    const max = Math.min(old.length, next.length);
    while (p < max && old.charCodeAt(p) === next.charCodeAt(p)) p++;
    let s = 0;
    while (s < max - p && old.charCodeAt(old.length - 1 - s) === next.charCodeAt(next.length - 1 - s)) s++;
    return new TextOp().retain(p).delete(old.length - p - s).insert(next.slice(p, next.length - s)).retain(s);
  }

  /** From simultaneous edits `[offset, deleteLen, insert]` against a document of `docLen` units (any order, no overlap). */
  static fromEdits(docLen: number, edits: readonly Edit[]): TextOp {
    const sorted = [...edits].sort((a, b) => a[0] - b[0]);
    const op = new TextOp();
    let at = 0;
    for (const [off, del, ins] of sorted) {
      if (off < at || off + del > docLen) throw new OtError('edits overlap or lie outside the document');
      op.retain(off - at).delete(del).insert(ins);
      at = off + del;
    }
    return op.retain(docLen - at);
  }

  /** The edits `[offset, deleteLen, insert]` of this operation in base-document coordinates, ascending. */
  toEdits(): Edit[] {
    const out: Edit[] = [];
    let at = 0;
    let cur: Edit | null = null;
    for (const c of this.comps) {
      if (c.k === 'r') {
        if (cur) { out.push(cur); cur = null; }
        at += c.n;
      } else if (c.k === 'i') {
        (cur ??= [at, 0, ''])[2] += c.s;
      } else {
        cur ??= [at, 0, ''];
        cur[1] += c.n;
        at += c.n;
      }
    }
    if (cur) out.push(cur);
    return out;
  }
}

function clone(c: Comp): Comp {
  return { ...c };
}

/**
 * Transforms two operations made against the same document: returns [a', b'] such that applying a then b' gives the
 * same document as applying b then a'. Inserts of `a` come first on ties.
 */
export function transform(a: TextOp, b: TextOp): [TextOp, TextOp] {
  if (a.baseLen !== b.baseLen) throw new OtError(`transform: operations apply to documents of ${a.baseLen} and ${b.baseLen} units`);
  const ap = new TextOp();
  const bp = new TextOp();
  const xs = a.comps.map(clone);
  const ys = b.comps.map(clone);
  let i = 0;
  let j = 0;
  while (i < xs.length || j < ys.length) {
    const x = xs[i];
    const y = ys[j];
    if (x && x.k === 'i') { ap.insert(x.s); bp.retain(x.s.length); i++; continue; }
    if (y && y.k === 'i') { ap.retain(y.s.length); bp.insert(y.s); j++; continue; }
    if (!x || !y) throw new OtError('transform: operations have different lengths');
    const m = Math.min(x.n, y.n); // inserts were handled above: both are retain or delete here
    if (x.k === 'r' && y.k === 'r') { ap.retain(m); bp.retain(m); }
    else if (x.k === 'd' && y.k === 'r') ap.delete(m);
    else if (x.k === 'r' && y.k === 'd') bp.delete(m);
    else if (!(x.k === 'd' && y.k === 'd')) throw new OtError('transform: unreachable component pair');
    x.n -= m;
    if (x.n === 0) i++;
    y.n -= m;
    if (y.n === 0) j++;
  }
  return [ap, bp];
}
