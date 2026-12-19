// NDJSON framing for the sidecar protocol (docs/PROTOCOL.md): one JSON object per line, UTF-8.
// Erasable TypeScript only (node strips types in tests).

import { StringDecoder } from 'node:string_decoder';

export const DEFAULT_MAX_LINE = 64 * 1024 * 1024;

/** Splits a byte/text stream into lines. Handles multi-byte characters split across chunks and CRLF. */
export class NdjsonDecoder {
  private buf = '';
  private readonly dec = new StringDecoder('utf8');
  private overflow = false;
  private readonly maxLine: number;
  /** Number of oversized lines that were discarded. */
  dropped = 0;

  constructor(maxLine = DEFAULT_MAX_LINE) {
    this.maxLine = maxLine;
  }

  /** Feeds a chunk; returns every complete non-empty line. */
  push(chunk: Uint8Array | string): string[] {
    const text = typeof chunk === 'string' ? chunk : this.dec.write(chunk as Buffer);
    return this.split(text);
  }

  /** Returns the trailing partial line (if any) at end of stream. */
  flush(): string[] {
    const rest = this.split(this.dec.end() + '\n');
    this.buf = '';
    this.overflow = false;
    return rest;
  }

  private split(text: string): string[] {
    const out: string[] = [];
    let start = 0;
    for (;;) {
      const nl = text.indexOf('\n', start);
      if (nl < 0) break;
      const piece = text.slice(start, nl);
      start = nl + 1;
      if (this.overflow) {
        this.overflow = false;
        this.buf = '';
        continue; // tail of a discarded oversized line
      }
      const line = (this.buf + piece).replace(/\r$/, '');
      this.buf = '';
      if (line.trim().length > 0) out.push(line);
    }
    const tail = text.slice(start);
    if (!this.overflow) {
      this.buf += tail;
      if (this.buf.length > this.maxLine) {
        this.buf = '';
        this.overflow = true;
        this.dropped++;
      }
    }
    return out;
  }
}

export function encodeLine(obj: unknown): string {
  return JSON.stringify(obj) + '\n';
}

export interface WireError {
  code: string;
  message: string;
  hint?: string;
}

export type WireMessage =
  | { kind: 'response'; id: number; result: unknown }
  | { kind: 'error'; id: number; error: WireError }
  | { kind: 'event'; event: string; params: unknown }
  | { kind: 'invalid'; line: string; reason: string };

/** Classifies one decoded line. Never throws. */
export function parseLine(line: string): WireMessage {
  let v: unknown;
  try {
    v = JSON.parse(line);
  } catch (e) {
    return { kind: 'invalid', line: line.slice(0, 200), reason: (e as Error).message };
  }
  if (!v || typeof v !== 'object' || Array.isArray(v)) return { kind: 'invalid', line: line.slice(0, 200), reason: 'not an object' };
  const o = v as Record<string, unknown>;
  if (typeof o.event === 'string') return { kind: 'event', event: o.event, params: o.params ?? {} };
  if (typeof o.id === 'number') {
    if (o.error && typeof o.error === 'object') {
      const e = o.error as Record<string, unknown>;
      const err: WireError = {
        code: typeof e.code === 'string' ? e.code : 'E_UNKNOWN',
        message: typeof e.message === 'string' ? e.message : 'unknown error',
      };
      if (typeof e.hint === 'string') err.hint = e.hint;
      return { kind: 'error', id: o.id, error: err };
    }
    return { kind: 'response', id: o.id, result: o.result ?? {} };
  }
  return { kind: 'invalid', line: line.slice(0, 200), reason: 'neither response nor event' };
}
