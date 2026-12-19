// The client half of the sync protocol, free of any I/O: one instance per open document on a device. TypeScript twin
// of crates/scrub-sync/src/client_state.rs.
//
// A client sends at most one operation at a time (`outstanding`) and composes everything typed meanwhile into one
// `buffer`. Remote operations are transformed against both before they are applied locally. Events carry their
// revision; an event that arrives ahead of the acknowledgement of our own operation waits in `ahead`.

import { OtError, TextOp, transform } from './ot.ts';

type State =
  | { s: 'synced' }
  | { s: 'awaiting'; outstanding: TextOp; opid: string }
  | { s: 'buffered'; outstanding: TextOp; opid: string; buffer: TextOp };

export interface Send {
  baseRev: number;
  op: TextOp;
  opid: string;
}

export interface Step {
  /** Operations to apply to the local text, in order. */
  apply: TextOp[];
  /** An operation to send to the host. */
  send: Send | null;
}

export class OtClient {
  rev: number;
  private state: State = { s: 'synced' };
  private ahead = new Map<number, TextOp>();
  private seq = 0;
  private readonly prefix: string;

  constructor(rev: number, idPrefix: string) {
    this.rev = rev;
    this.prefix = idPrefix;
  }

  hasPending(): boolean {
    return this.state.s !== 'synced';
  }

  /** The operation sent but not yet acknowledged, for a retransmission after a reconnect. */
  outstanding(): Send | null {
    return this.state.s === 'synced' ? null : { baseRev: this.rev, op: this.state.outstanding, opid: this.state.opid };
  }

  private nextId(): string {
    return `${this.prefix}-${++this.seq}`;
  }

  /** The user edited the text locally (already applied locally). Returns what to send, if anything. */
  localEdit(op: TextOp): Send | null {
    if (op.isNoop()) return null;
    const st = this.state;
    if (st.s === 'synced') {
      const opid = this.nextId();
      this.state = { s: 'awaiting', outstanding: op, opid };
      return { baseRev: this.rev, op, opid };
    }
    if (st.s === 'awaiting') {
      this.state = { s: 'buffered', outstanding: st.outstanding, opid: st.opid, buffer: op };
    } else {
      this.state = { s: 'buffered', outstanding: st.outstanding, opid: st.opid, buffer: st.buffer.compose(op) };
    }
    return null;
  }

  /** An operation of another device (or the disk) at host revision `rev`. */
  remoteOp(rev: number, op: TextOp): Step {
    if (rev <= this.rev) return { apply: [], send: null };
    this.ahead.set(rev, op);
    return this.drain();
  }

  /** The host accepted our outstanding operation as revision `rev`. */
  ack(rev: number): Step {
    for (const r of this.ahead.keys()) if (r < rev) throw new OtError('an acknowledgement overtook earlier events');
    const st = this.state;
    let send: Send | null = null;
    if (st.s === 'synced') throw new OtError('acknowledgement without an outstanding operation');
    if (st.s === 'buffered') {
      const opid = this.nextId();
      this.state = { s: 'awaiting', outstanding: st.buffer, opid };
      send = { baseRev: rev, op: st.buffer, opid };
    } else {
      this.state = { s: 'synced' };
    }
    this.rev = rev;
    return { apply: this.drain().apply, send };
  }

  private drain(): Step {
    const apply: TextOp[] = [];
    for (let op = this.ahead.get(this.rev + 1); op; op = this.ahead.get(this.rev + 1)) {
      this.ahead.delete(this.rev + 1);
      const st = this.state;
      let local = op;
      if (st.s === 'awaiting') {
        const [out2, op2] = transform(st.outstanding, op);
        this.state = { s: 'awaiting', outstanding: out2, opid: st.opid };
        local = op2;
      } else if (st.s === 'buffered') {
        const [out2, op1] = transform(st.outstanding, op);
        const [buf2, op2] = transform(st.buffer, op1);
        this.state = { s: 'buffered', outstanding: out2, opid: st.opid, buffer: buf2 };
        local = op2;
      }
      this.rev += 1;
      apply.push(local);
    }
    return { apply, send: null };
  }
}
