// Monaco helpers shared by the feature modules: the language ids, static (editor-less) highlighting, a tracker for the
// last focused text editor (the Docs view inserts into it) and the "documented word under the cursor" context key.

import { monaco } from '../../monaco/setup.ts';
import type { CodeEditor, TextModel } from '../../monaco/setup.ts';

export { monaco };
export type { CodeEditor, TextModel };

export const LANG_SCRUB = 'scrub';
/** The workbench registers a TOML-like id for `.scrubmap`, `.theme` and `.toml` files; `ini` is Monaco's own fallback. */
export function configLanguageId(): string {
  const ids = new Set(monaco.languages.getLanguages().map((l) => l.id));
  return ids.has('scrub-config') ? 'scrub-config' : ids.has('toml') ? 'toml' : 'ini';
}

/** Highlighted HTML for `text` without creating an editor. Falls back to escaped text. */
export async function colorizeHtml(text: string, language = LANG_SCRUB): Promise<string> {
  try {
    return await monaco.editor.colorize(text, language, { tabSize: 4 });
  } catch {
    return escapeHtml(text);
  }
}

export function escapeHtml(s: string): string {
  return s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');
}

// ---- last focused editor -----------------------------------------------------------------------------------------

let lastFocused: CodeEditor | null = null;
let tracking = false;
const wordListeners = new Set<(word: string | null) => void>();

/** The most recently focused Monaco text editor that is still alive and not read-only. */
export function lastFocusedEditor(): CodeEditor | null {
  if (lastFocused && !lastFocused.getModel()) lastFocused = null;
  return lastFocused;
}

export function wordAtCursor(editor: CodeEditor | null = lastFocusedEditor()): string | null {
  const model = editor?.getModel();
  const pos = editor?.getPosition();
  if (!model || !pos) return null;
  const w = model.getWordAtPosition(pos);
  return w ? w.word : null;
}

export function onDidChangeWordAtCursor(fn: (word: string | null) => void): { dispose(): void } {
  wordListeners.add(fn);
  return { dispose: () => { wordListeners.delete(fn); } };
}

/** Call once. Tracks focus in every editor Monaco creates, notebook cells and text editors alike. */
export function trackEditors(): void {
  if (tracking) return;
  tracking = true;
  let timer: number | undefined;
  const emitWord = (e: CodeEditor) => {
    if (timer !== undefined) window.clearTimeout(timer);
    timer = window.setTimeout(() => {
      if (lastFocused !== e) return;
      const w = wordAtCursor(e);
      for (const fn of [...wordListeners]) fn(w);
    }, 120);
  };
  monaco.editor.onDidCreateEditor((e) => {
    const ed = e as CodeEditor;
    ed.onDidFocusEditorText(() => { lastFocused = ed; emitWord(ed); });
    ed.onDidChangeCursorPosition(() => { if (lastFocused === ed) emitWord(ed); });
    ed.onDidDispose(() => { if (lastFocused === ed) { lastFocused = null; for (const fn of [...wordListeners]) fn(null); } });
  });
}

/** Inserts a snippet (`${1:name}` placeholders) at the caret of `editor`, falling back to plain text. */
export function insertSnippet(editor: CodeEditor, snippet: string, plain: string): boolean {
  if (editor.getOption(monaco.editor.EditorOption.readOnly)) return false;
  editor.focus();
  const ctl = editor.getContribution('snippetController2') as { insert?: (t: string) => void } | null;
  if (ctl && typeof ctl.insert === 'function') {
    ctl.insert(snippet);
    return true;
  }
  const sel = editor.getSelection();
  if (!sel) return false;
  editor.executeEdits('docs-insert', [{ range: sel, text: plain, forceMoveMarkers: true }]);
  return true;
}
