// Runs a throwaway program through the run service and collects everything it reports (Docs "Try it", the Run button
// of code blocks). The program has no file: diagnostics are not attached to any editor.

import type { RunDoneInfo, RunOutput } from '../../api.ts';
import { api } from '../host.ts';

export interface DiagLike {
  line: number;
  col: number;
  endLine: number;
  endCol: number;
  severity: 'error' | 'warning' | 'info';
  code: string;
  message: string;
  hint?: string;
}

export interface ScratchOutcome {
  ok: boolean;
  /** stdout and stderr in arrival order. */
  text: string;
  outputs: RunOutput[];
  diagnostics: DiagLike[];
  done: RunDoneInfo;
}

export interface ScratchOptions {
  label?: string;
  /** Called with each chunk of text as it arrives. */
  onText?: (text: string, stream: 'stdout' | 'stderr') => void;
}

export async function runScratch(text: string, opts: ScratchOptions = {}): Promise<ScratchOutcome> {
  const { bus, services } = api();
  // `run.started` fires synchronously inside start(), before the request is sent: that is how the run id is learned
  // early enough to see every event.
  const early: { id: string | null } = { id: null };
  const sub = bus.on('run.started', (e) => { if (early.id === null) early.id = e.runId; });
  const started = services.runs.start({ text, mode: 'script', path: null, label: opts.label ?? 'example', diagnosticsPath: null });
  sub.dispose();
  const out: ScratchOutcome = { ok: false, text: '', outputs: [], diagnostics: [], done: null as unknown as RunDoneInfo };
  const ev = services.runs.onDidEvent.event((e) => {
    if (e.runId !== early.id) return;
    if (e.event === 'run.stdout' || e.event === 'run.stderr') {
      out.text += e.text;
      opts.onText?.(e.text, e.event === 'run.stdout' ? 'stdout' : 'stderr');
    } else if (e.event === 'run.output') out.outputs.push(e.output);
    else if (e.event === 'run.diagnostic') out.diagnostics.push(...(e.diagnostics as DiagLike[]));
  });
  try {
    const handle = await started;
    out.done = await handle.done;
    out.ok = out.done.ok;
  } finally {
    ev.dispose();
  }
  return out;
}
