//! The client half of the sync protocol, free of any I/O: one instance per open document on a device.
//!
//! A client sends at most one operation at a time (`outstanding`) and composes everything typed meanwhile into one
//! `buffer`. Remote operations are transformed against both before they are applied locally. Events from the host
//! carry their revision; an event that arrives ahead of the acknowledgement of our own operation (the host assigns
//! the revision, the acknowledgement can be overtaken by later events) waits in `ahead` until it is next in line.

use crate::ot::{self, OtError, TextOp};
use std::collections::BTreeMap;

#[derive(Debug, Clone)]
enum State {
    Synced,
    Awaiting { outstanding: TextOp, opid: String },
    AwaitingBuffer { outstanding: TextOp, opid: String, buffer: TextOp },
}

#[derive(Debug)]
pub struct OtClient {
    /// Last host revision this client has incorporated.
    rev: u64,
    state: State,
    ahead: BTreeMap<u64, TextOp>,
    seq: u64,
    prefix: String,
}

/// What the caller must do after feeding the client an event.
#[derive(Debug, Default)]
pub struct Step {
    /// Operations to apply to the local text, in order.
    pub apply: Vec<TextOp>,
    /// An operation to send to the host: `(base_rev, op, opid)`.
    pub send: Option<(u64, TextOp, String)>,
}

impl OtClient {
    pub fn new(rev: u64, id_prefix: &str) -> OtClient {
        OtClient { rev, state: State::Synced, ahead: BTreeMap::new(), seq: 0, prefix: id_prefix.to_string() }
    }

    pub fn rev(&self) -> u64 {
        self.rev
    }

    pub fn has_pending(&self) -> bool {
        !matches!(self.state, State::Synced)
    }

    /// The operation sent but not yet acknowledged, for a retransmission after a reconnect: `(base_rev, op, opid)`.
    pub fn outstanding(&self) -> Option<(u64, &TextOp, &str)> {
        match &self.state {
            State::Synced => None,
            State::Awaiting { outstanding, opid } | State::AwaitingBuffer { outstanding, opid, .. } => Some((self.rev, outstanding, opid)),
        }
    }

    fn next_opid(&mut self) -> String {
        self.seq += 1;
        format!("{}-{}", self.prefix, self.seq)
    }

    /// The user edited the text locally (the edit is already applied locally). Returns what to send, if anything.
    pub fn local_edit(&mut self, op: TextOp) -> Result<Option<(u64, TextOp, String)>, OtError> {
        if op.is_noop() {
            return Ok(None);
        }
        match std::mem::replace(&mut self.state, State::Synced) {
            State::Synced => {
                let id = self.next_opid();
                self.state = State::Awaiting { outstanding: op.clone(), opid: id.clone() };
                Ok(Some((self.rev, op, id)))
            }
            State::Awaiting { outstanding, opid } => {
                self.state = State::AwaitingBuffer { outstanding, opid, buffer: op };
                Ok(None)
            }
            State::AwaitingBuffer { outstanding, opid, buffer } => {
                self.state = State::AwaitingBuffer { outstanding, opid, buffer: buffer.compose(&op)? };
                Ok(None)
            }
        }
    }

    /// An operation of another device (or the disk) at host revision `rev`.
    pub fn remote_op(&mut self, rev: u64, op: TextOp) -> Result<Step, OtError> {
        if rev <= self.rev {
            return Ok(Step::default()); // already incorporated
        }
        self.ahead.insert(rev, op);
        self.drain()
    }

    /// The host accepted our outstanding operation as revision `rev`.
    pub fn ack(&mut self, rev: u64) -> Result<Step, OtError> {
        let mut step = Step::default();
        if self.ahead.keys().next().is_some_and(|r| *r < rev) {
            return Err(OtError("an acknowledgement overtook earlier events".into()));
        }
        match std::mem::replace(&mut self.state, State::Synced) {
            State::Synced => return Err(OtError("acknowledgement without an outstanding operation".into())),
            State::Awaiting { .. } => {}
            State::AwaitingBuffer { buffer, .. } => {
                let id = self.next_opid();
                self.state = State::Awaiting { outstanding: buffer.clone(), opid: id.clone() };
                step.send = Some((rev, buffer, id));
            }
        }
        self.rev = rev;
        let more = self.drain()?;
        step.apply = more.apply;
        // the drain may not send (it only transforms); the buffered send above used the acknowledged revision
        Ok(step)
    }

    fn drain(&mut self) -> Result<Step, OtError> {
        let mut step = Step::default();
        // while we wait for an acknowledgement the next revision may be our own: only apply events that are
        // certainly before it (revision == rev + 1 is always before, see the module comment)
        while let Some(op) = self.ahead.remove(&(self.rev + 1)) {
            let local = match std::mem::replace(&mut self.state, State::Synced) {
                State::Synced => {
                    self.state = State::Synced;
                    op
                }
                State::Awaiting { outstanding, opid } => {
                    let (out2, op2) = ot::transform(&outstanding, &op)?;
                    self.state = State::Awaiting { outstanding: out2, opid };
                    op2
                }
                State::AwaitingBuffer { outstanding, opid, buffer } => {
                    let (out2, op1) = ot::transform(&outstanding, &op)?;
                    let (buf2, op2) = ot::transform(&buffer, &op1)?;
                    self.state = State::AwaitingBuffer { outstanding: out2, opid, buffer: buf2 };
                    op2
                }
            };
            self.rev += 1;
            step.apply.push(local);
        }
        Ok(step)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::docs::{DocStore, Peer};
    use crate::ot::{from_u16, to_u16};
    use serde_json::Value as Json;
    use std::collections::VecDeque;
    use std::path::PathBuf;
    use std::sync::{Arc, Mutex};

    struct Rng(u64);
    impl Rng {
        fn next(&mut self) -> u64 {
            self.0 ^= self.0 << 13;
            self.0 ^= self.0 >> 7;
            self.0 ^= self.0 << 17;
            self.0
        }
        fn below(&mut self, n: usize) -> usize {
            (self.next() % n as u64) as usize
        }
    }

    #[derive(Default)]
    struct Inbox(Mutex<VecDeque<(String, Json)>>);
    impl Peer for Inbox {
        fn event(&self, name: &str, params: Json) {
            self.0.lock().unwrap().push_back((name.to_string(), params));
        }
    }

    struct Sim {
        text: Vec<u16>,
        client: OtClient,
        inbox: Arc<Inbox>,
        /// acknowledgements waiting to be delivered (they can be overtaken by later events)
        acks: VecDeque<u64>,
        /// operations sent but not yet received by the host
        wire: VecDeque<(u64, TextOp, String)>,
    }

    fn rand_edit(r: &mut Rng, doc: &[u16]) -> TextOp {
        let at = r.below(doc.len() + 1);
        let del = if doc.len() > at && r.below(3) == 0 { 1 + r.below((doc.len() - at).min(4)) } else { 0 };
        let ins: Vec<u16> = (0..r.below(4)).map(|_| b"abcdef\n"[r.below(7)] as u16).collect();
        TextOp::from_edits(doc.len(), &[(at, del, ins)]).unwrap()
    }

    #[test]
    fn many_clients_converge_with_random_delays() {
        for seed in 1..=60u64 {
            let mut r = Rng(seed.wrapping_mul(0x9E37_79B9_7F4A_7C15) | 1);
            let dir = tempfile::tempdir().unwrap();
            let path: PathBuf = dir.path().join("f.scrub");
            std::fs::write(&path, "start\n").unwrap();
            let store = DocStore::new();
            let mut sims: Vec<Sim> = (0..3u64)
                .map(|i| {
                    let inbox = Arc::new(Inbox::default());
                    let o = store.open(&path, i + 1, inbox.clone(), None).unwrap();
                    Sim { text: to_u16(&o.text), client: OtClient::new(o.rev, &format!("c{i}")), inbox, acks: VecDeque::new(), wire: VecDeque::new() }
                })
                .collect();
            for _ in 0..400 {
                let i = r.below(sims.len());
                match r.below(4) {
                    0 | 1 => {
                        // local edit
                        let s = &mut sims[i];
                        let op = rand_edit(&mut r, &s.text);
                        s.text = op.apply(&s.text).unwrap();
                        if let Some(m) = s.client.local_edit(op).unwrap() {
                            s.wire.push_back(m);
                        }
                    }
                    2 => {
                        // the host receives one operation of client i
                        if let Some((base, op, id)) = sims[i].wire.pop_front() {
                            let rev = store.apply(&path, i as u64 + 1, base, op, Some(&id)).unwrap();
                            sims[i].acks.push_back(rev);
                        }
                    }
                    _ => {
                        // client i handles its next incoming message (events first, an ack at random)
                        let s = &mut sims[i];
                        let take_ack = !s.acks.is_empty() && (s.inbox.0.lock().unwrap().is_empty() || r.below(2) == 0);
                        let step = if take_ack {
                            let rev = s.acks.pop_front().unwrap();
                            // events older than the ack must already be in: deliver them first
                            let mut st = Step::default();
                            loop {
                                let ev = {
                                    let mut q = s.inbox.0.lock().unwrap();
                                    match q.front() {
                                        Some((_, p)) if p["rev"].as_u64().unwrap() < rev => q.pop_front(),
                                        _ => None,
                                    }
                                };
                                let Some((_, p)) = ev else { break };
                                let step = s.client.remote_op(p["rev"].as_u64().unwrap(), TextOp::from_json(&p["ops"]).unwrap()).unwrap();
                                st.apply.extend(step.apply);
                            }
                            let a = s.client.ack(rev).unwrap();
                            st.apply.extend(a.apply);
                            st.send = a.send;
                            st
                        } else if let Some((_, p)) = s.inbox.0.lock().unwrap().pop_front() {
                            s.client.remote_op(p["rev"].as_u64().unwrap(), TextOp::from_json(&p["ops"]).unwrap()).unwrap()
                        } else {
                            Step::default()
                        };
                        for op in step.apply {
                            s.text = op.apply(&s.text).unwrap();
                        }
                        if let Some(m) = step.send {
                            s.wire.push_back(m);
                        }
                    }
                }
            }
            // quiesce: deliver everything
            for _ in 0..10_000 {
                let mut idle = true;
                for i in 0..sims.len() {
                    if let Some((base, op, id)) = sims[i].wire.pop_front() {
                        let rev = store.apply(&path, i as u64 + 1, base, op, Some(&id)).unwrap();
                        sims[i].acks.push_back(rev);
                        idle = false;
                    }
                }
                for s in sims.iter_mut() {
                    let mut st = Step::default();
                    if let Some(rev) = s.acks.front().copied() {
                        loop {
                            let ev = {
                                let mut q = s.inbox.0.lock().unwrap();
                                match q.front() {
                                    Some((_, p)) if p["rev"].as_u64().unwrap() < rev => q.pop_front(),
                                    _ => None,
                                }
                            };
                            let Some((_, p)) = ev else { break };
                            st.apply.extend(s.client.remote_op(p["rev"].as_u64().unwrap(), TextOp::from_json(&p["ops"]).unwrap()).unwrap().apply);
                        }
                        s.acks.pop_front();
                        let a = s.client.ack(rev).unwrap();
                        st.apply.extend(a.apply);
                        st.send = a.send;
                        idle = false;
                    }
                    loop {
                        let ev = s.inbox.0.lock().unwrap().pop_front();
                        let Some((_, p)) = ev else { break };
                        st.apply.extend(s.client.remote_op(p["rev"].as_u64().unwrap(), TextOp::from_json(&p["ops"]).unwrap()).unwrap().apply);
                        idle = false;
                    }
                    for op in st.apply {
                        s.text = op.apply(&s.text).unwrap();
                    }
                    if let Some(m) = st.send {
                        s.wire.push_back(m);
                    }
                }
                if idle {
                    break;
                }
            }
            let server = store.snapshot(&path).unwrap().1;
            for (i, s) in sims.iter().enumerate() {
                assert!(!s.client.has_pending(), "seed {seed} client {i} still pending");
                assert_eq!(from_u16(&s.text), server, "seed {seed}: client {i} diverged");
            }
        }
    }
}
