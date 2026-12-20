// Language services for `scrub`: hover, completion, signature help and formatting (via the sidecar), plus the
// diagnostics controller that keeps model markers and the Problems list in step with the text.

import { bus, services } from '../api.ts';
import { toDisposable, type Disposable } from '../lib/disposable.ts';
import { callSnippet, fnParams, fullSignature } from '../../lib/search/sig.ts';
import type { Diag } from '../services/diagnostics.ts';
import { findCallContext } from './call-context.ts';
import { fnMarkdown } from './catalog.ts';
import { chartHelpMarkdown, chartTypeAt } from './chart-help.ts';
import { KEYWORDS, TYPES } from './scrub-language.ts';
import { monaco, type TextModel } from './setup.ts';

const OWNER = 'scrub';
const RUN_OWNER = 'scrub-run';

function severityOf(s: Diag['severity']): monaco.MarkerSeverity {
  return s === 'error' ? monaco.MarkerSeverity.Error : s === 'warning' ? monaco.MarkerSeverity.Warning : monaco.MarkerSeverity.Info;
}

export function toMarkers(diags: Diag[]): monaco.editor.IMarkerData[] {
  return diags.map((d) => ({
    severity: severityOf(d.severity),
    message: d.hint ? `${d.message}\nhint: ${d.hint}` : d.message,
    code: d.code,
    source: 'scrub',
    startLineNumber: d.line,
    startColumn: d.col,
    endLineNumber: d.endLine || d.line,
    endColumn: d.endCol > d.col || (d.endLine && d.endLine > d.line) ? d.endCol : d.col + 1,
  }));
}

export function registerProviders(): Disposable {
  const subs: Disposable[] = [];
  const L = monaco.languages;

  subs.push(L.registerHoverProvider('scrub', {
    provideHover(model, pos) {
      const w = model.getWordAtPosition(pos);
      if (!w) return null;
      const cat = services.catalog;
      const range = new monaco.Range(pos.lineNumber, w.startColumn, pos.lineNumber, w.endColumn);
      const ct = chartTypeAt(model.getLineContent(pos.lineNumber), w.word, w.startColumn);
      const chartMd = ct ? chartHelpMarkdown(ct) : null;
      if (chartMd) return { range, contents: [{ value: chartMd }] };
      const f = cat.fn(w.word);
      if (f) return { range, contents: [{ value: fnMarkdown(f) }] };
      const c = cat.constant(w.word);
      if (c) return { range, contents: [{ value: `\`\`\`scrub\n${c.name}: ${c.type} = ${c.value}${c.unit ? ` ${c.unit}` : ''}\n\`\`\`\n\n${c.summary}` }] };
      const k = cat.keyword(w.word);
      if (k) return { range, contents: [{ value: `**${k.name}**\n\n${k.summary}${k.syntax ? `\n\n\`\`\`scrub\n${k.syntax}\n\`\`\`` : ''}${k.example ? `\n\n\`\`\`scrub\n${k.example}\n\`\`\`` : ''}` }] };
      return null;
    },
  }));

  subs.push(L.registerCompletionItemProvider('scrub', {
    triggerCharacters: [],
    provideCompletionItems(model, pos) {
      const w = model.getWordUntilPosition(pos);
      const range = new monaco.Range(pos.lineNumber, w.startColumn, pos.lineNumber, w.endColumn);
      const K = L.CompletionItemKind;
      const out: monaco.languages.CompletionItem[] = [];
      const cat = services.catalog;
      const documented = new Set(cat.keywords().map((k) => k.name));
      for (const k of cat.keywords()) {
        out.push({ label: k.name, kind: K.Keyword, insertText: k.name, range, detail: 'keyword', documentation: { value: k.summary }, sortText: `2${k.name}` });
      }
      for (const k of KEYWORDS) {
        if (!documented.has(k)) out.push({ label: k, kind: K.Keyword, insertText: k, range, sortText: `2${k}` });
      }
      for (const t of TYPES) out.push({ label: t, kind: K.TypeParameter, insertText: t, range, sortText: `3${t}` });
      for (const f of cat.functions()) {
        out.push({
          label: { label: f.name, description: f.category }, kind: K.Function, range, sortText: `1${f.name}`,
          insertText: callSnippet(f), insertTextRules: L.CompletionItemInsertTextRule.InsertAsSnippet,
          detail: fullSignature(f), documentation: { value: fnMarkdown(f) },
        });
      }
      for (const c of cat.constants()) {
        out.push({ label: c.name, kind: K.Constant, insertText: c.name, range, sortText: `1${c.name}`, detail: `${c.type} = ${c.value}`, documentation: { value: c.summary } });
      }
      return { suggestions: out };
    },
  }));

  subs.push(L.registerSignatureHelpProvider('scrub', {
    signatureHelpTriggerCharacters: ['(', ','],
    signatureHelpRetriggerCharacters: [','],
    provideSignatureHelp(model, pos) {
      const text = model.getValue();
      const ctx = findCallContext(text, model.getOffsetAt(pos));
      if (!ctx) return null;
      const f = services.catalog.fn(ctx.name);
      if (!f) return null;
      const params = fnParams(f);
      return {
        value: {
          signatures: [{
            label: fullSignature(f),
            documentation: { value: f.summary },
            parameters: params.map((p) => ({ label: `${p.name}: ${p.type}${p.default ? ` = ${p.default}` : ''}` })),
          }],
          activeSignature: 0,
          activeParameter: Math.min(ctx.argIndex, Math.max(0, params.length - 1)),
        },
        dispose() {},
      };
    },
  }));

  subs.push(L.registerDocumentFormattingEditProvider('scrub', {
    async provideDocumentFormattingEdits(model) {
      const text = model.getValue();
      const r = await services.rpc.tryCall<{ text: string }>('format', { text });
      if (!r || r.text === text) return [];
      return [{ range: model.getFullModelRange(), text: r.text }];
    },
  }));

  return toDisposable(() => subs.forEach((s) => s.dispose()));
}

/**
 * Debounced `diagnose` for one model. Responses for older versions are dropped. Call dispose() when the model goes away.
 */
export function attachDiagnostics(model: TextModel, path: string, delayMs = 250): Disposable {
  let timer: number | undefined;
  let seq = 0;
  let disposed = false;
  const run = async () => {
    timer = undefined;
    const mySeq = ++seq;
    const version = model.getVersionId();
    const r = await services.rpc.tryCall<{ diagnostics: Diag[] }>('diagnose', { text: model.getValue(), path: path.startsWith('untitled:') ? undefined : path }, { silent: true });
    if (disposed || mySeq !== seq || model.isDisposed() || model.getVersionId() !== version || !r) return;
    monaco.editor.setModelMarkers(model, OWNER, toMarkers(r.diagnostics));
    services.diagnostics.set('editor', path, r.diagnostics);
  };
  const schedule = () => {
    if (timer !== undefined) window.clearTimeout(timer);
    timer = window.setTimeout(() => { void run(); }, delayMs);
  };
  const sub = model.onDidChangeContent(schedule);
  // Re-check when the engine (re)starts: the first diagnose may have raced the handshake.
  const unReady = bus.on('sidecar.state', () => { if (services.rpc.isReady()) schedule(); });
  schedule();
  return toDisposable(() => {
    disposed = true;
    if (timer !== undefined) window.clearTimeout(timer);
    sub.dispose();
    unReady.dispose();
    if (!model.isDisposed()) monaco.editor.setModelMarkers(model, OWNER, []);
    services.diagnostics.clear('editor', path);
  });
}

/** Mirrors diagnostics from runs (source 'run') into the matching open models. */
export function showRunMarkers(model: TextModel, path: string): void {
  const diags = services.diagnostics.forPath(path).filter((e) => e.source !== 'editor').map((e) => e.diag);
  monaco.editor.setModelMarkers(model, RUN_OWNER, toMarkers(diags));
}
