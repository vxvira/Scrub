//! Operational transformation for plain text (the classic retain / insert / delete model).
//!
//! Positions and lengths are UTF-16 code units, the unit Monaco uses, so offsets mean the same thing on every
//! device. An operation covers the whole document: it retains, deletes or inserts text from the start to the end.
//! Wire format (JSON array): a positive integer retains that many units, a negative integer deletes that many, a
//! string inserts it. `[3, "x", -2, 10]` keeps 3 units, inserts "x", deletes 2 and keeps 10.
//!
//! Tie rule for two inserts at the same position: the first argument of [`transform`] goes first. The server always
//! passes the incoming client operation first and the history second, and a client passes its own pending operation
//! first and the server's second, so the "client wins ties against concurrent server history" rule is the same
//! everywhere and every replica converges.

use serde_json::Value as Json;
use std::fmt;

#[derive(Debug, Clone, PartialEq, Eq)]
pub enum Comp {
    Retain(usize),
    Insert(Vec<u16>),
    Delete(usize),
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct OtError(pub String);

impl fmt::Display for OtError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.write_str(&self.0)
    }
}

impl std::error::Error for OtError {}

fn bad<T>(m: impl Into<String>) -> Result<T, OtError> {
    Err(OtError(m.into()))
}

#[derive(Debug, Clone, Default, PartialEq, Eq)]
pub struct TextOp {
    comps: Vec<Comp>,
    base_len: usize,
    target_len: usize,
}

pub fn to_u16(s: &str) -> Vec<u16> {
    s.encode_utf16().collect()
}

pub fn from_u16(v: &[u16]) -> String {
    String::from_utf16_lossy(v)
}

impl TextOp {
    pub fn new() -> TextOp {
        TextOp::default()
    }

    /// The identity operation on a document of `len` units.
    pub fn identity(len: usize) -> TextOp {
        let mut o = TextOp::new();
        o.retain(len);
        o
    }

    pub fn comps(&self) -> &[Comp] {
        &self.comps
    }

    /// Length of the document this operation applies to.
    pub fn base_len(&self) -> usize {
        self.base_len
    }

    /// Length of the document after it.
    pub fn target_len(&self) -> usize {
        self.target_len
    }

    pub fn is_noop(&self) -> bool {
        self.comps.is_empty() || (self.comps.len() == 1 && matches!(self.comps[0], Comp::Retain(_)))
    }

    pub fn retain(&mut self, n: usize) -> &mut Self {
        if n == 0 {
            return self;
        }
        self.base_len += n;
        self.target_len += n;
        if let Some(Comp::Retain(last)) = self.comps.last_mut() {
            *last += n;
        } else {
            self.comps.push(Comp::Retain(n));
        }
        self
    }

    pub fn insert(&mut self, s: &[u16]) -> &mut Self {
        if s.is_empty() {
            return self;
        }
        self.target_len += s.len();
        let n = self.comps.len();
        if n >= 1 {
            if let Comp::Insert(last) = &mut self.comps[n - 1] {
                last.extend_from_slice(s);
                return self;
            }
            if matches!(self.comps[n - 1], Comp::Delete(_)) {
                // canonical order: insert before delete (an insert next to a delete commutes)
                if n >= 2 {
                    if let Comp::Insert(prev) = &mut self.comps[n - 2] {
                        prev.extend_from_slice(s);
                        return self;
                    }
                }
                let del = self.comps.pop().unwrap();
                self.comps.push(Comp::Insert(s.to_vec()));
                self.comps.push(del);
                return self;
            }
        }
        self.comps.push(Comp::Insert(s.to_vec()));
        self
    }

    pub fn delete(&mut self, n: usize) -> &mut Self {
        if n == 0 {
            return self;
        }
        self.base_len += n;
        if let Some(Comp::Delete(last)) = self.comps.last_mut() {
            *last += n;
        } else {
            self.comps.push(Comp::Delete(n));
        }
        self
    }

    /// Applies the operation to a document.
    pub fn apply(&self, doc: &[u16]) -> Result<Vec<u16>, OtError> {
        if doc.len() != self.base_len {
            return bad(format!("operation expects a document of {} units, got {}", self.base_len, doc.len()));
        }
        let mut out = Vec::with_capacity(self.target_len);
        let mut at = 0usize;
        for c in &self.comps {
            match c {
                Comp::Retain(n) => {
                    out.extend_from_slice(&doc[at..at + n]);
                    at += n;
                }
                Comp::Insert(s) => out.extend_from_slice(s),
                Comp::Delete(n) => at += n,
            }
        }
        Ok(out)
    }

    /// The operation that undoes this one on `doc` (the document it applies to).
    pub fn invert(&self, doc: &[u16]) -> Result<TextOp, OtError> {
        if doc.len() != self.base_len {
            return bad("invert: wrong document length");
        }
        let mut inv = TextOp::new();
        let mut at = 0usize;
        for c in &self.comps {
            match c {
                Comp::Retain(n) => {
                    inv.retain(*n);
                    at += n;
                }
                Comp::Insert(s) => {
                    inv.delete(s.len());
                }
                Comp::Delete(n) => {
                    inv.insert(&doc[at..at + n]);
                    at += n;
                }
            }
        }
        Ok(inv)
    }

    /// One operation equivalent to applying `self` and then `next`.
    pub fn compose(&self, next: &TextOp) -> Result<TextOp, OtError> {
        if self.target_len != next.base_len {
            return bad(format!("compose: first operation produces {} units, second expects {}", self.target_len, next.base_len));
        }
        let mut res = TextOp::new();
        let (a, b) = (&self.comps, &next.comps);
        let (mut i, mut j) = (0usize, 0usize);
        // remaining part of the current component of each side
        let mut ca: Option<Comp> = a.first().cloned();
        let mut cb: Option<Comp> = b.first().cloned();
        let advance_a = |i: &mut usize, ca: &mut Option<Comp>| {
            *i += 1;
            *ca = a.get(*i).cloned();
        };
        let advance_b = |j: &mut usize, cb: &mut Option<Comp>| {
            *j += 1;
            *cb = b.get(*j).cloned();
        };
        loop {
            if ca.is_none() && cb.is_none() {
                break;
            }
            if let Some(Comp::Delete(n)) = &ca {
                res.delete(*n);
                advance_a(&mut i, &mut ca);
                continue;
            }
            if let Some(Comp::Insert(s)) = &cb {
                res.insert(s);
                advance_b(&mut j, &mut cb);
                continue;
            }
            let (Some(x), Some(y)) = (ca.clone(), cb.clone()) else {
                return bad("compose: operations have different lengths");
            };
            match (x, y) {
                (Comp::Retain(p), Comp::Retain(q)) => {
                    let m = p.min(q);
                    res.retain(m);
                    ca = shrink(Comp::Retain(p), m);
                    cb = shrink(Comp::Retain(q), m);
                    if ca.is_none() {
                        advance_a(&mut i, &mut ca);
                    }
                    if cb.is_none() {
                        advance_b(&mut j, &mut cb);
                    }
                }
                (Comp::Insert(s), Comp::Delete(q)) => {
                    let m = s.len().min(q);
                    ca = shrink(Comp::Insert(s), m);
                    cb = shrink(Comp::Delete(q), m);
                    if ca.is_none() {
                        advance_a(&mut i, &mut ca);
                    }
                    if cb.is_none() {
                        advance_b(&mut j, &mut cb);
                    }
                }
                (Comp::Insert(s), Comp::Retain(q)) => {
                    let m = s.len().min(q);
                    res.insert(&s[..m]);
                    ca = shrink(Comp::Insert(s), m);
                    cb = shrink(Comp::Retain(q), m);
                    if ca.is_none() {
                        advance_a(&mut i, &mut ca);
                    }
                    if cb.is_none() {
                        advance_b(&mut j, &mut cb);
                    }
                }
                (Comp::Retain(p), Comp::Delete(q)) => {
                    let m = p.min(q);
                    res.delete(m);
                    ca = shrink(Comp::Retain(p), m);
                    cb = shrink(Comp::Delete(q), m);
                    if ca.is_none() {
                        advance_a(&mut i, &mut ca);
                    }
                    if cb.is_none() {
                        advance_b(&mut j, &mut cb);
                    }
                }
                _ => return bad("compose: unreachable component pair"),
            }
        }
        Ok(res)
    }

    pub fn to_json(&self) -> Json {
        Json::Array(
            self.comps
                .iter()
                .map(|c| match c {
                    Comp::Retain(n) => Json::from(*n as i64),
                    Comp::Delete(n) => Json::from(-(*n as i64)),
                    Comp::Insert(s) => Json::String(from_u16(s)),
                })
                .collect(),
        )
    }

    pub fn from_json(v: &Json) -> Result<TextOp, OtError> {
        let arr = v.as_array().ok_or_else(|| OtError("an operation is a JSON array".into()))?;
        let mut op = TextOp::new();
        for c in arr {
            if let Some(n) = c.as_i64() {
                if n > 0 {
                    op.retain(n as usize);
                } else if n < 0 {
                    op.delete(n.unsigned_abs() as usize);
                }
            } else if let Some(s) = c.as_str() {
                op.insert(&to_u16(s));
            } else {
                return bad("an operation holds integers and strings only");
            }
        }
        Ok(op)
    }

    /// The smallest single-edit operation that turns `old` into `new` (common prefix and suffix are retained).
    pub fn diff(old: &[u16], new: &[u16]) -> TextOp {
        let mut p = 0;
        let max = old.len().min(new.len());
        while p < max && old[p] == new[p] {
            p += 1;
        }
        let mut s = 0;
        while s < max - p && old[old.len() - 1 - s] == new[new.len() - 1 - s] {
            s += 1;
        }
        let mut op = TextOp::new();
        op.retain(p);
        op.delete(old.len() - p - s);
        op.insert(&new[p..new.len() - s]);
        op.retain(s);
        op
    }

    /// Builds an operation from simultaneous edits `(offset, delete_len, insert)` against a document of `doc_len`
    /// units. Edits must not overlap; they are sorted by offset here (Monaco reports them in reverse order).
    pub fn from_edits(doc_len: usize, edits: &[(usize, usize, Vec<u16>)]) -> Result<TextOp, OtError> {
        let mut e: Vec<&(usize, usize, Vec<u16>)> = edits.iter().collect();
        e.sort_by_key(|x| x.0);
        let mut op = TextOp::new();
        let mut at = 0usize;
        for (off, del, ins) in e {
            if *off < at || off + del > doc_len {
                return bad("edits overlap or lie outside the document");
            }
            op.retain(off - at);
            op.delete(*del);
            op.insert(ins);
            at = off + del;
        }
        op.retain(doc_len - at);
        Ok(op)
    }

    /// The edits `(offset, delete_len, insert)` of this operation in base-document coordinates, ascending.
    pub fn to_edits(&self) -> Vec<(usize, usize, Vec<u16>)> {
        let mut out: Vec<(usize, usize, Vec<u16>)> = vec![];
        let mut at = 0usize;
        let mut cur: Option<(usize, usize, Vec<u16>)> = None;
        for c in &self.comps {
            match c {
                Comp::Retain(n) => {
                    if let Some(e) = cur.take() {
                        out.push(e);
                    }
                    at += n;
                }
                Comp::Insert(s) => {
                    let e = cur.get_or_insert((at, 0, vec![]));
                    e.2.extend_from_slice(s);
                }
                Comp::Delete(n) => {
                    let e = cur.get_or_insert((at, 0, vec![]));
                    e.1 += n;
                    at += n;
                }
            }
        }
        if let Some(e) = cur.take() {
            out.push(e);
        }
        out
    }
}

/// Removes `m` units from the front of a component; `None` when nothing is left.
fn shrink(c: Comp, m: usize) -> Option<Comp> {
    match c {
        Comp::Retain(n) => (n > m).then(|| Comp::Retain(n - m)),
        Comp::Delete(n) => (n > m).then(|| Comp::Delete(n - m)),
        Comp::Insert(s) => (s.len() > m).then(|| Comp::Insert(s[m..].to_vec())),
    }
}

/// Transforms two operations made against the same document: returns `(a', b')` such that applying `a` then `b'`
/// gives the same document as applying `b` then `a'`. Inserts of `a` come first on ties.
pub fn transform(a: &TextOp, b: &TextOp) -> Result<(TextOp, TextOp), OtError> {
    if a.base_len != b.base_len {
        return bad(format!("transform: operations apply to documents of {} and {} units", a.base_len, b.base_len));
    }
    let (mut ap, mut bp) = (TextOp::new(), TextOp::new());
    let (xs, ys) = (&a.comps, &b.comps);
    let (mut i, mut j) = (0usize, 0usize);
    let mut ca: Option<Comp> = xs.first().cloned();
    let mut cb: Option<Comp> = ys.first().cloned();
    loop {
        if ca.is_none() && cb.is_none() {
            break;
        }
        if let Some(Comp::Insert(s)) = &ca {
            ap.insert(s);
            bp.retain(s.len());
            i += 1;
            ca = xs.get(i).cloned();
            continue;
        }
        if let Some(Comp::Insert(s)) = &cb {
            ap.retain(s.len());
            bp.insert(s);
            j += 1;
            cb = ys.get(j).cloned();
            continue;
        }
        let (Some(x), Some(y)) = (ca.clone(), cb.clone()) else {
            return bad("transform: operations have different lengths");
        };
        let (lx, ly) = (comp_len(&x), comp_len(&y));
        let m = lx.min(ly);
        match (&x, &y) {
            (Comp::Retain(_), Comp::Retain(_)) => {
                ap.retain(m);
                bp.retain(m);
            }
            (Comp::Delete(_), Comp::Delete(_)) => {}
            (Comp::Delete(_), Comp::Retain(_)) => {
                ap.delete(m);
            }
            (Comp::Retain(_), Comp::Delete(_)) => {
                bp.delete(m);
            }
            _ => return bad("transform: unreachable component pair"),
        }
        ca = shrink(x, m);
        cb = shrink(y, m);
        if ca.is_none() {
            i += 1;
            ca = xs.get(i).cloned();
        }
        if cb.is_none() {
            j += 1;
            cb = ys.get(j).cloned();
        }
    }
    Ok((ap, bp))
}

fn comp_len(c: &Comp) -> usize {
    match c {
        Comp::Retain(n) | Comp::Delete(n) => *n,
        Comp::Insert(s) => s.len(),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Tiny deterministic generator (the tests must not depend on a rand crate).
    pub struct Rng(pub u64);
    impl Rng {
        pub fn next(&mut self) -> u64 {
            self.0 ^= self.0 << 13;
            self.0 ^= self.0 >> 7;
            self.0 ^= self.0 << 17;
            self.0
        }
        pub fn below(&mut self, n: usize) -> usize {
            (self.next() % n as u64) as usize
        }
    }

    pub fn rand_text(r: &mut Rng, max: usize) -> Vec<u16> {
        let n = r.below(max + 1);
        (0..n).map(|_| *b"abc \nxyz\xc3".get(r.below(9)).unwrap() as u16).collect()
    }

    pub fn rand_op(r: &mut Rng, doc: &[u16]) -> TextOp {
        let mut op = TextOp::new();
        let mut at = 0;
        while at < doc.len() || r.below(3) == 0 {
            match r.below(4) {
                0 => {
                    let n = rand_text(r, 4);
                    op.insert(&n);
                }
                1 if at < doc.len() => {
                    let n = 1 + r.below((doc.len() - at).min(5));
                    op.delete(n);
                    at += n;
                }
                _ if at < doc.len() => {
                    let n = 1 + r.below((doc.len() - at).min(6));
                    op.retain(n);
                    at += n;
                }
                _ => break,
            }
            if r.below(8) == 0 {
                break;
            }
        }
        op.retain(doc.len() - at);
        op
    }

    #[test]
    fn json_round_trip_and_apply() {
        let doc = to_u16("hello world");
        let op = TextOp::from_json(&serde_json::json!([5, ", big", -6, "there", 0])).unwrap();
        assert_eq!(op.base_len(), 11);
        assert_eq!(from_u16(&op.apply(&doc).unwrap()), "hello, bigthere");
        assert_eq!(TextOp::from_json(&op.to_json()).unwrap(), op);
        assert!(op.apply(&to_u16("short")).is_err());
    }

    #[test]
    fn utf16_units_not_chars() {
        let doc = to_u16("a😀b");
        assert_eq!(doc.len(), 4);
        let op = TextOp::diff(&doc, &to_u16("a😀xb"));
        assert_eq!(op.to_edits(), vec![(3, 0, to_u16("x"))]);
    }

    #[test]
    fn diff_is_minimal_and_correct() {
        let mut r = Rng(7);
        for _ in 0..500 {
            let a = rand_text(&mut r, 12);
            let b = rand_text(&mut r, 12);
            let op = TextOp::diff(&a, &b);
            assert_eq!(op.apply(&a).unwrap(), b);
        }
    }

    #[test]
    fn edits_round_trip() {
        let doc = to_u16("0123456789");
        let op = TextOp::from_edits(10, &[(8, 1, to_u16("X")), (2, 0, to_u16("ab")), (5, 2, vec![])]).unwrap();
        assert_eq!(from_u16(&op.apply(&doc).unwrap()), "01ab2347X9");
        let back = TextOp::from_edits(10, &op.to_edits()).unwrap();
        assert_eq!(back, op);
        assert!(TextOp::from_edits(10, &[(2, 4, vec![]), (3, 1, vec![])]).is_err());
    }

    #[test]
    fn compose_matches_sequential_apply() {
        let mut r = Rng(11);
        for _ in 0..3000 {
            let d = rand_text(&mut r, 14);
            let a = rand_op(&mut r, &d);
            let d1 = a.apply(&d).unwrap();
            let b = rand_op(&mut r, &d1);
            let c = a.compose(&b).unwrap();
            assert_eq!(c.apply(&d).unwrap(), b.apply(&d1).unwrap());
        }
    }

    #[test]
    fn transform_converges() {
        let mut r = Rng(23);
        for _ in 0..5000 {
            let d = rand_text(&mut r, 14);
            let a = rand_op(&mut r, &d);
            let b = rand_op(&mut r, &d);
            let (ap, bp) = transform(&a, &b).unwrap();
            let x = bp.apply(&a.apply(&d).unwrap()).unwrap();
            let y = ap.apply(&b.apply(&d).unwrap()).unwrap();
            assert_eq!(x, y, "a={a:?} b={b:?}");
            assert_eq!(a.compose(&bp).unwrap(), b.compose(&ap).unwrap().clone(), "compose symmetry");
        }
    }

    /// Cases both implementations (this file and app/src/lib/sync/ot.ts) must reproduce exactly.
    fn build_vectors() -> serde_json::Value {
        use serde_json::json;
        let mut r = Rng(99);
        let mut cases = vec![];
        let fixed = ["", "hello world", "line one\nline two\n", "a\u{1F600}b", "tab\tand \"quotes\" and \\ backslash"];
        for round in 0..140 {
            let doc = if round < fixed.len() * 2 { to_u16(fixed[round % fixed.len()]) } else { rand_text(&mut r, 16) };
            let doc_s = from_u16(&doc);
            // operations that never split a surrogate pair: random ones only on the plain alphabet
            let plain = !doc.iter().any(|u| (0xD800..0xE000).contains(u));
            let a = if plain { rand_op(&mut r, &doc) } else { TextOp::diff(&doc, &to_u16(&format!("{doc_s}!"))) };
            let b = if plain { rand_op(&mut r, &doc) } else { TextOp::identity(doc.len()) };
            let after_a = a.apply(&doc).unwrap();
            let b2 = if plain { rand_op(&mut r, &after_a) } else { TextOp::identity(after_a.len()) };
            let (a2, b3) = transform(&a, &b).unwrap();
            cases.push(json!({"kind": "apply", "doc": doc_s, "op": a.to_json(), "out": from_u16(&after_a)}));
            cases.push(json!({"kind": "invert", "doc": doc_s, "op": a.to_json(), "inv": a.invert(&doc).unwrap().to_json()}));
            cases.push(json!({"kind": "compose", "doc": doc_s, "a": a.to_json(), "b": b2.to_json(), "c": a.compose(&b2).unwrap().to_json()}));
            cases.push(json!({"kind": "transform", "doc": doc_s, "a": a.to_json(), "b": b.to_json(), "a2": a2.to_json(), "b2": b3.to_json(),
                "after": from_u16(&b3.apply(&after_a).unwrap())}));
            cases.push(json!({"kind": "edits", "docLen": doc.len(), "op": a.to_json(), "edits": a.to_edits().iter().map(|(o, d, i)| json!([o, d, from_u16(i)])).collect::<Vec<_>>()}));
            let other = if plain { rand_text(&mut r, 16) } else { to_u16("x\u{1F600}y") };
            cases.push(json!({"kind": "diff", "old": doc_s, "new": from_u16(&other), "op": TextOp::diff(&doc, &other).to_json()}));
        }
        json!({"version": 1, "cases": cases})
    }

    #[test]
    fn vectors_match_the_checked_in_file() {
        let path = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("..").join("..").join("app").join("test").join("fixtures").join("ot-vectors.json");
        let text = serde_json::to_string(&build_vectors()).unwrap();
        if std::env::var("SCRUB_WRITE_VECTORS").is_ok() {
            std::fs::write(&path, &text).unwrap();
            return;
        }
        let on_disk = std::fs::read_to_string(&path).expect("app/test/fixtures/ot-vectors.json is missing: run this test once with SCRUB_WRITE_VECTORS=1");
        assert!(on_disk.trim() == text, "the OT vectors changed: the TypeScript port must follow; regenerate with SCRUB_WRITE_VECTORS=1");
    }

    #[test]
    fn tie_goes_to_first_argument() {
        let d = to_u16("");
        let a = TextOp::from_json(&serde_json::json!(["A"])).unwrap();
        let b = TextOp::from_json(&serde_json::json!(["B"])).unwrap();
        let (_, bp) = transform(&a, &b).unwrap();
        assert_eq!(from_u16(&bp.apply(&a.apply(&d).unwrap()).unwrap()), "AB");
    }

    #[test]
    fn invert_undoes() {
        let mut r = Rng(5);
        for _ in 0..500 {
            let d = rand_text(&mut r, 12);
            let a = rand_op(&mut r, &d);
            let inv = a.invert(&d).unwrap();
            assert_eq!(inv.apply(&a.apply(&d).unwrap()).unwrap(), d);
        }
    }
}
