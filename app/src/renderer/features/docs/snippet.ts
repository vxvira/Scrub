// Snippets the Docs view inserts into the editor, in Monaco snippet syntax (placeholders `${1:name}`, `$0` last).
// Pure.

import type { CatalogConst, CatalogFn, CatalogKeyword, Entry, Kind } from '../../../lib/search/types.ts';
import { fnParams } from '../../../lib/search/sig.ts';

/** Escapes text that is not a placeholder: backslash, dollar and closing brace are special in snippets. */
export function escapeSnippetText(s: string): string {
  return s.replace(/[\\$}]/g, (c) => `\\${c}`);
}

/** Inside `${n:default}` a closing brace must be escaped too, and so must the other specials. */
export function placeholder(n: number, text: string): string {
  return `\${${n}:${escapeSnippetText(text)}}`;
}

/** `zscore(${1:x}, ${2:mean}, ${3:sd})`: required parameters become placeholders; optional ones are left out. */
export function functionSnippet(fn: CatalogFn): string {
  const required = fnParams(fn).filter((p) => p.default == null || p.default === '');
  if (required.length === 0) return `${escapeSnippetText(fn.name)}($0)`;
  return `${escapeSnippetText(fn.name)}(${required.map((p, i) => placeholder(i + 1, p.name)).join(', ')})$0`;
}

/** The same call as plain text (what Copy puts on the clipboard): `zscore(x, mean, sd)`. */
export function functionPlain(fn: CatalogFn): string {
  const required = fnParams(fn).filter((p) => p.default == null || p.default === '');
  return `${fn.name}(${required.map((p) => p.name).join(', ')})`;
}

/**
 * Keyword syntax such as `over <table> [from e] [to e]` -> `over ${1:table}`: optional `[...]` parts are dropped and
 * `<name>` becomes a placeholder.
 */
export function syntaxSnippet(syntax: string): string {
  let s = syntax;
  for (let i = 0; i < 4; i++) {
    const next = s.replace(/\[[^\[\]]*\]/g, '');
    if (next === s) break;
    s = next;
  }
  s = s.split('\n').map((l) => l.replace(/[ \t]+$/g, '').replace(/(\S)[ \t]{2,}/g, '$1 ')).join('\n');
  let n = 0;
  let out = '';
  let last = 0;
  const re = /<([A-Za-z_][\w ]*)>/g;
  for (let m = re.exec(s); m; m = re.exec(s)) {
    out += escapeSnippetText(s.slice(last, m.index)) + placeholder(++n, m[1]!);
    last = m.index + m[0].length;
  }
  out += escapeSnippetText(s.slice(last));
  return `${out.trimEnd()}$0`;
}

/** `{ snippet, plain }` for an entry of any kind; empty strings for pages (nothing to insert). */
export function buildSnippet(kind: Kind, entry: Entry): { snippet: string; plain: string } {
  if (kind === 'pure' || kind === 'series' || kind === 'stream') {
    const f = entry as CatalogFn;
    return { snippet: functionSnippet(f), plain: functionPlain(f) };
  }
  if (kind === 'const') {
    const c = entry as CatalogConst;
    return { snippet: `${escapeSnippetText(c.name)}$0`, plain: c.name };
  }
  if (kind === 'keyword') {
    const k = entry as CatalogKeyword;
    const src = k.syntax && k.syntax.trim() ? k.syntax : k.example ?? k.name;
    return { snippet: syntaxSnippet(src), plain: (k.example ?? k.syntax ?? k.name).trimEnd() };
  }
  return { snippet: '', plain: '' };
}
