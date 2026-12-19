// Live synchronisation of one open text document with the engine's document store (docs/SYNC.md): the editor and the
// host (and every other device) edit the same text at the same time, converging by operational transformation.
//
// The Monaco model of a synced document always holds LF text; the file's real line ending and BOM are remembered next
// to it and put back when the host saves. Local edits become operations (OtClient keeps at most one in flight and
// composes the rest), remote ones are applied with pushEditOperations so cursors, folds and decorations follow.

import { OtClient, type Send, type Step } from '../../lib/sync/ot-client.ts';
import { TextOp } from '../../lib/sync/ot.ts';
import { pathKey } from '../lib/paths.ts';
import { monaco, type TextModel } from '../monaco/setup.ts';
import { bus } from '../api.ts';

export interface WireDocOp { rev: number; ops: Array<number | string>; by?: number }

export interface OpenReply {
  path: string;
  rev: number;
  eol: 'lf' | 'crlf';
  bom: boolean;
  mtime: number;
  dirty: boolean;
  epoch: string;
  text?: string;
  ops?: WireDocOp[];
  ack?: number;
}

/** What a synced document needs from the document service around it. */
export interface DocSyncHost {
  /** The text equals what the host has on disk. */
  markClean(mtime: number): void;
  /** The text has changes that are not on disk. */
  markDirty(): void;
  /** Whether the editor currently shows changes that are not on disk. */
  isDirty(): boolean;
  /** The file changed on disk while there are unsaved edits. */
  diskConflict(mtime: number): void;
  /** Line ending / BOM / mtime after a full resync. */
  meta(m: { eol: 'lf' | 'crlf'; bom: boolean; mtime: number }): void;
  /** A device changed the line ending the file is saved with: an unsaved change. */
  eolChanged(eol: 'lf' | 'crlf'): void;
  /** Local edits could not be merged and were replaced by the host's text: keep them somewhere. */
  keepLocalCopy(text: string): void;
  /** The document cannot be synced any more (deleted on the host, no access). */
  failed(message: string): void;
}

interface RpcFail { code?: string; message?: string }

const rpc = <T>(method: string, params: object): Promise<T> => window.scrub.rpc<T>(method, params);
const code = (e: unknown): string => (e as RpcFail)?.code ?? '';

let tag = '';
function opidPrefix(): string {
  tag ||= Math.random().toString(36).slice(2, 8);
  return `${tag}${Math.random().toString(36).slice(2, 5)}`;
}

export class DocSync {
  readonly path: string;
  readonly model: TextModel;
  private readonly host: DocSyncHost;
  private client: OtClient;
  private epoch: string;
  private applying = false;
  private len: number;
  private saved: { rev: number; mtime: number } | null = null;
  private resyncing = false;
  private offline = false;
  private disposed = false;
  private waiters: Array<() => void> = [];
  private readonly sub: { dispose(): void };

  constructor(path: string, model: TextModel, open: OpenReply, host: DocSyncHost) {
    this.path = path;
    this.model = model;
    this.host = host;
    this.client = new OtClient(open.rev, opidPrefix());
    this.epoch = open.epoch;
    this.len = model.getValueLength();
    this.sub = model.onDidChangeContent((e) => this.onLocal(e));
    hub.add(this);
  }

  get rev(): number {
    return this.client.rev;
  }

  hasPending(): boolean {
    return this.client.hasPending();
  }

  dispose(): void {
    if (this.disposed) return;
    this.disposed = true;
    this.sub.dispose();
    hub.remove(this);
    for (const w of this.waiters.splice(0)) w();
    void rpc('doc.close', { path: this.path }).catch(() => undefined);
  }

  // ---- local edits ---------------------------------------------------------------------------------------------

  private onLocal(e: monaco.editor.IModelContentChangedEvent): void {
    if (this.applying || this.disposed) return;
    try {
      const edits: Array<[number, number, string]> = e.isFlush
        ? [[0, this.len, this.model.getValue()]]
        : e.changes.map((c) => [c.rangeOffset, c.rangeLength, c.text.replace(/\r\n?/g, '\n')]);
      const op = TextOp.fromEdits(this.len, edits);
      if (this.model.getValueLength() !== op.targetLen) throw new Error('the editor and the sync state disagree about the length');
      this.len = op.targetLen;
      const send = this.client.localEdit(op);
      if (send) this.transmit(send);
    } catch (err) {
      console.error('[scrub] doc sync lost track of', this.path, err);
      void this.resync(true);
    }
  }

  private transmit(s: Send): void {
    if (this.offline) return; // retransmitted by resync() when the connection is back
    rpc<{ rev: number }>('doc.op', { path: this.path, rev: s.baseRev, ops: s.op.toJSON(), opid: s.opid }).then(
      (r) => this.onAck(r.rev),
      (err) => this.onSendError(err),
    );
  }

  private onAck(rev: number): void {
    if (this.disposed || this.resyncing) return;
    try {
      this.consume(this.client.ack(rev));
    } catch (err) {
      console.error('[scrub] doc sync ack out of order for', this.path, err);
      void this.resync(true);
    }
  }

  private onSendError(err: unknown): void {
    if (this.disposed || this.resyncing) return;
    const c = code(err);
    if (c === 'E_DISCONNECTED' || c === 'E_TIMEOUT') {
      this.offline = true; // the next resync() sends it again
    } else if (c === 'E_DOC' || c === 'E_RESYNC') {
      // a new connection that has not joined the document yet, or a revision the host no longer remembers: re-join
      // asking only for what we missed (falls back to the full text by itself)
      this.offline = true;
      void this.resync();
    } else if (c === 'E_FORBIDDEN') {
      this.host.failed('This device may only view this file; your edit was not sent.');
      void this.resync(true);
    } else {
      void this.resync(true); // E_OP, E_TOOBIG ...: start over from the host's text
    }
  }

  // ---- remote edits --------------------------------------------------------------------------------------------

  /** Called by the hub for `doc.op` events of this path. */
  remoteOp(rev: number, wire: Array<number | string>): void {
    if (this.disposed || this.resyncing) return;
    try {
      this.consume(this.client.remoteOp(rev, TextOp.fromJSON(wire)));
    } catch (err) {
      console.error('[scrub] doc sync could not apply a remote operation to', this.path, err);
      void this.resync(true);
    }
  }

  private consume(step: Step): void {
    for (const op of step.apply) this.applyRemote(op);
    if (step.send) this.transmit(step.send);
    this.evaluateSaved();
    if (!this.client.hasPending()) for (const w of this.waiters.splice(0)) w();
  }

  private applyRemote(op: TextOp): void {
    const m = this.model;
    const edits = op.toEdits();
    if (edits.length === 0) return;
    this.applying = true;
    try {
      m.pushStackElement();
      m.pushEditOperations([], edits.map(([off, del, ins]) => ({
        range: monaco.Range.fromPositions(m.getPositionAt(off), m.getPositionAt(off + del)),
        text: ins,
      })), () => null);
      m.pushStackElement();
    } finally {
      this.applying = false;
    }
    this.len = m.getValueLength();
  }

  // ---- saving --------------------------------------------------------------------------------------------------

  /** Resolves when every local edit reached the host. */
  flush(timeoutMs = 15_000): Promise<void> {
    if (!this.client.hasPending()) return Promise.resolve();
    return new Promise<void>((resolve, reject) => {
      const t = window.setTimeout(() => {
        this.waiters = this.waiters.filter((w) => w !== done);
        reject(Object.assign(new Error('Your latest edits have not reached the host yet (is the connection down?).'), { code: 'E_DISCONNECTED' }));
      }, timeoutMs);
      const done = () => { window.clearTimeout(t); resolve(); };
      this.waiters.push(done);
    });
  }

  async save(): Promise<void> {
    await this.flush();
    const r = await rpc<{ rev: number; mtime: number }>('doc.save', { path: this.path });
    this.saved = { rev: r.rev, mtime: r.mtime };
    this.evaluateSaved();
  }

  /** `doc.saved` of any device: the host wrote revision `rev` to disk. */
  onSaved(rev: number, mtime: number): void {
    this.saved = { rev, mtime };
    this.evaluateSaved();
  }

  /** The editor is clean exactly when it is at the saved revision with nothing in flight. */
  private evaluateSaved(): void {
    const s = this.saved;
    if (!s || this.client.rev < s.rev) return; // the operations up to that revision are still on their way
    this.saved = null;
    if (this.client.rev === s.rev && !this.client.hasPending()) this.host.markClean(s.mtime);
    else this.host.markDirty();
  }

  onDisk(mtime: number): void {
    this.host.diskConflict(mtime);
  }

  /** Changes the line ending the host writes this file with (the editor's text is always LF). */
  async setEol(eol: 'lf' | 'crlf'): Promise<void> {
    await rpc('doc.eol', { path: this.path, eol });
    this.host.eolChanged(eol);
  }

  onEol(eol: 'lf' | 'crlf'): void {
    this.host.eolChanged(eol);
  }

  /** Asks the host to take the disk's content (the user chose "load from disk"). */
  async reloadFromDisk(): Promise<void> {
    await this.flush().catch(() => undefined);
    await rpc('doc.reload', { path: this.path });
  }

  // ---- (re)synchronising ---------------------------------------------------------------------------------------

  /**
   * Re-joins the document after the connection came back (or when the state got out of step). With `hard` the
   * host's text replaces ours; otherwise we ask for only what we missed and re-send what the host never got.
   */
  async resync(hard = false): Promise<void> {
    if (this.disposed || this.resyncing) return;
    this.resyncing = true;
    try {
      const out = this.client.outstanding();
      const r = await rpc<OpenReply>('doc.open', hard
        ? { path: this.path }
        : { path: this.path, since: this.client.rev, epoch: this.epoch, ...(out ? { opid: out.opid } : {}) });
      this.offline = false;
      if (r.text !== undefined || r.epoch !== this.epoch || !r.ops) {
        this.adoptFull(r);
      } else {
        this.resyncing = false;
        this.epoch = r.epoch;
        for (const o of r.ops) this.remoteOp(o.rev, o.ops);
        if (r.ack !== undefined) this.onAck(r.ack);
        else {
          const again = this.client.outstanding();
          if (again) this.transmit(again);
        }
        this.host.meta({ eol: r.eol, bom: r.bom, mtime: r.mtime });
        if (r.dirty && !this.client.hasPending()) { /* others have unsaved edits: the model already differs from savedAlt */ }
        else if (!r.dirty && !this.client.hasPending() && this.client.rev === r.rev) this.host.markClean(r.mtime);
      }
    } catch (err) {
      const c = code(err);
      if (c === 'E_DISCONNECTED' || c === 'E_TIMEOUT') {
        this.offline = true; // the connection dropped again; the next "connected" event retries
      } else {
        this.host.failed(`Lost the connection of ${this.path} to the host: ${(err as RpcFail).message ?? c}`);
      }
    } finally {
      this.resyncing = false;
    }
  }

  /** Replaces the model with the host's text (keeping a copy of local edits that could not be merged). */
  private adoptFull(r: OpenReply): void {
    const hostText = r.text ?? '';
    const local = this.model.getValue();
    // unsaved work that the host no longer has (it restarted, or history ran out) is never dropped silently
    if (local !== hostText && (this.client.hasPending() || this.host.isDirty())) this.host.keepLocalCopy(local);
    if (local !== hostText) {
      const edits = TextOp.diff(local, hostText).toEdits();
      this.applying = true;
      try {
        this.model.pushStackElement();
        this.model.pushEditOperations([], edits.map(([off, del, ins]) => ({
          range: monaco.Range.fromPositions(this.model.getPositionAt(off), this.model.getPositionAt(off + del)),
          text: ins,
        })), () => null);
        this.model.pushStackElement();
      } finally {
        this.applying = false;
      }
    }
    this.len = this.model.getValueLength();
    this.client = new OtClient(r.rev, opidPrefix());
    this.epoch = r.epoch;
    this.saved = null;
    for (const w of this.waiters.splice(0)) w();
    this.host.meta({ eol: r.eol, bom: r.bom, mtime: r.mtime });
    if (r.dirty) this.host.markDirty(); else this.host.markClean(r.mtime);
  }
}

// ------------------------------------------------------------------------------------------------------------------

/** Routes the engine's `doc.*` events to the right document and re-joins everything after a reconnect. */
class DocSyncHub {
  private syncs = new Map<string, DocSync>();
  private installed = false;
  private wasDown = false;

  add(s: DocSync): void {
    this.install();
    this.syncs.set(pathKey(s.path), s);
  }

  remove(s: DocSync): void {
    if (this.syncs.get(pathKey(s.path)) === s) this.syncs.delete(pathKey(s.path));
  }

  get(path: string): DocSync | undefined {
    return this.syncs.get(pathKey(path));
  }

  all(): DocSync[] {
    return [...this.syncs.values()];
  }

  private install(): void {
    if (this.installed) return;
    this.installed = true;
    const on = window.scrub.on;
    on<{ path: string; rev: number; ops: Array<number | string> }>('doc.op', (m) => this.get(m.path)?.remoteOp(m.rev, m.ops));
    on<{ path: string; rev: number; mtime: number }>('doc.saved', (m) => this.get(m.path)?.onSaved(m.rev, m.mtime));
    on<{ path: string; mtime: number }>('doc.disk', (m) => this.get(m.path)?.onDisk(m.mtime));
    on<{ path: string; eol: 'lf' | 'crlf' }>('doc.eol', (m) => this.get(m.path)?.onEol(m.eol));
    on<{ state: string }>('sync.state', (s) => {
      if (s.state === 'reconnecting') this.wasDown = true;
      else if (s.state === 'connected' && this.wasDown) {
        this.wasDown = false;
        for (const d of this.all()) void d.resync();
      }
    });
    // the local engine restarted: its document store is gone, the text of every open file is re-read from it
    bus.on('sidecar.restarted', () => { if (!window.scrub.app.sync) for (const d of this.all()) void d.resync(true); });
  }
}

export const hub = new DocSyncHub();
