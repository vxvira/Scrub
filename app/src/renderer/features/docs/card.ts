// A result card of the Docs view: signature, formula, description, example with Try it, Insert, Copy, see also.

import katex from 'katex';
import 'katex/dist/katex.min.css';
import { h } from '../../lib/dom.ts';
import { fnParams, fullSignature, constValueText } from '../../../lib/search/sig.ts';
import type { CatalogConst, CatalogFn, CatalogKeyword, Kind, Result } from '../../../lib/search/types.ts';
import { colorizeHtml } from '../common/monaco.ts';
import { runScratch } from '../common/scratch-run.ts';
import { button, copyText } from '../common/ui.ts';
import { highlightParts, kindLabel, categoryLabel } from './docs-model.ts';
import { exampleProgram, exampleText } from './example.ts';
import { buildSnippet } from './snippet.ts';
import '../styles/base.css';
import '../styles/docs.css';

export interface CardActions {
  /** Inserts the snippet into the last focused text editor. Returns false when there is none. */
  insert(snippet: string, plain: string): boolean;
  /** Show another entry (see also links). */
  openEntry(name: string): void;
  /** Open a guide page. */
  openPage(id: string): void;
  notify(message: string): void;
}

function highlighted(text: string, ranges: ReadonlyArray<readonly [number, number]>): Array<Node | string> {
  return highlightParts(text, ranges).map((s) => (s.hit ? h('mark.fx-hl', null, s.text) : s.text));
}

function codeBlock(text: string, lang = 'scrub'): HTMLElement {
  const code = h('code', null, text);
  void colorizeHtml(text, lang).then((html) => { code.innerHTML = html; });
  return h('pre.fx-card-code', null, code);
}

function formulaEl(tex: string): HTMLElement {
  const el = h('div.fx-card-formula', { 'aria-label': `Formula ${tex}` });
  try {
    el.innerHTML = katex.renderToString(tex, { displayMode: false, throwOnError: false, output: 'htmlAndMathml', strict: 'ignore', trust: false });
  } catch {
    el.textContent = tex;
  }
  return el;
}

function fieldRanges(r: Result, field: string): Array<[number, number]> {
  return r.matches.filter((m) => m.field === field).flatMap((m) => m.ranges as Array<[number, number]>);
}

/** Builds the card for `r`. `selected` cards are shown with every detail (the lookup target). */
export function buildCard(r: Result, actions: CardActions, seeAlso: string[]): HTMLElement {
  const kind: Kind = r.kind;
  const card = h('article.fx-card', { tabindex: '0', 'aria-label': `${r.name}, ${kindLabel(kind)}. Enter inserts it, Ctrl+Enter tries the example.` });
  card.dataset.id = r.id;

  card.appendChild(h('header.fx-card-head', null,
    h('span.fx-card-name', null, highlighted(r.name, fieldRanges(r, 'name'))),
    h('span.fx-badge', null, kindLabel(kind)),
    r.category ? h('span.fx-card-cat.fx-muted', null, categoryLabel(r.category)) : null));

  if (kind === 'pure' || kind === 'series' || kind === 'stream') {
    const fn = r.entry as CatalogFn;
    card.appendChild(codeBlock(fullSignature(fn)));
    card.appendChild(h('p.fx-card-summary', null, fn.summary));
    if (fn.formula) card.appendChild(formulaEl(fn.formula));
    if (fn.description) card.appendChild(h('p.fx-card-desc', null, fn.description));
    const ps = fnParams(fn);
    if (ps.length) {
      card.appendChild(h('table.fx-card-params', { 'aria-label': 'Parameters' }, ps.map((p) => h('tr', null,
        h('td.fx-mono', null, p.name), h('td.fx-muted', null, p.type), h('td.fx-muted', null, p.default != null && p.default !== '' ? `default ${p.default}` : 'required')))));
    }
  } else if (kind === 'const') {
    const c = r.entry as CatalogConst;
    card.appendChild(codeBlock(`${c.name} = ${constValueText(c)}`));
    card.appendChild(h('p.fx-card-summary', null, c.summary));
    card.appendChild(h('p.fx-muted', null, `Type ${c.type}`));
  } else if (kind === 'keyword') {
    const k = r.entry as CatalogKeyword;
    if (k.syntax) card.appendChild(codeBlock(k.syntax));
    card.appendChild(h('p.fx-card-summary', null, k.summary));
  } else {
    card.appendChild(h('p.fx-card-summary', null, r.summary));
    // a search result's id is `page:<id>`; the page itself is looked up by its plain id
    const pageId = (r.entry as { id?: string }).id ?? r.id.replace(/^page:/, '');
    card.appendChild(button({ icon: 'book', label: 'Read the page', primary: true, onclick: () => actions.openPage(pageId) }));
  }

  const ex = exampleText(kind, r.entry);
  const out = h('div.fx-card-out.fx-hidden', { role: 'status', 'aria-live': 'polite' });
  const program = exampleProgram(kind, r.entry);
  const snip = buildSnippet(kind, r.entry);
  const tryIt = async () => {
    if (!program) return;
    out.classList.remove('fx-hidden', 'error');
    out.textContent = 'Running...';
    try {
      const res = await runScratch(program, { label: `docs: ${r.name}` });
      out.textContent = '';
      const text = res.text.replace(/\n$/, '');
      const values = res.outputs.filter((o) => o.kind === 'value').map((o) => `${o.name ?? ''}${o.name ? ' = ' : ''}${o.text ?? ''}`);
      const err = res.diagnostics.filter((d) => d.severity === 'error');
      if (!res.ok || err.length) {
        out.classList.add('error');
        out.appendChild(h('div', null, err[0]?.message ?? res.done.error ?? 'The example failed.'));
        if (err[0]?.hint) out.appendChild(h('div.fx-muted', null, err[0].hint));
        if (text) out.appendChild(h('pre', null, text));
      } else {
        out.appendChild(h('pre', null, [text, ...values].filter(Boolean).join('\n') || '(no output)'));
      }
    } catch (e) {
      out.classList.add('error');
      out.textContent = `Could not run the example: ${(e as { message?: string }).message ?? String(e)}`;
    }
  };
  const doInsert = () => {
    if (!snip.snippet) return;
    if (!actions.insert(snip.snippet, snip.plain)) actions.notify('Click into a text editor or notebook cell first, then insert.');
  };

  if (ex) {
    const fn = r.entry as CatalogFn;
    card.appendChild(h('div.fx-card-example', null,
      h('div.fx-card-label.fx-muted', null, 'Example'),
      codeBlock(ex),
      kind === 'pure' || kind === 'series' ? (fn.result ? h('div.fx-card-result', null, '\u2192 ', h('span.fx-mono', null, fn.result)) : null) : null));
  }
  const bar = h('div.fx-card-actions', null,
    program ? button({ icon: 'play', label: 'Try it', title: 'Run the example and show its output here (Ctrl+Enter)', onclick: () => void tryIt() }) : null,
    snip.snippet ? button({ icon: 'insert', label: 'Insert', title: 'Insert into the editor with placeholders (Enter)', onclick: doInsert }) : null,
    snip.plain ? button({ icon: 'copy', label: 'Copy', title: 'Copy the call to the clipboard', onclick: () => { void copyText(snip.plain); } }) : null);
  if (bar.childElementCount) card.appendChild(bar);
  card.appendChild(out);

  if (seeAlso.length) {
    card.appendChild(h('div.fx-card-see', null, h('span.fx-muted', null, 'See also '), seeAlso.map((n) =>
      h<HTMLButtonElement>('button.fx-link', { type: 'button', onclick: () => actions.openEntry(n) }, n))));
  }

  card.addEventListener('keydown', (e) => {
    if (e.target !== card) return;
    if (e.key === 'Enter' && (e.ctrlKey || e.metaKey)) { e.preventDefault(); void tryIt(); }
    else if (e.key === 'Enter') { e.preventDefault(); doInsert(); }
  });
  return card;
}
