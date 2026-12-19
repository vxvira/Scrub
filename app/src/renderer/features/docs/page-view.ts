// A documentation page (docs/user/*.md from the catalog) rendered in the Docs view. Links to other pages and headings
// stay in the app; ```scrub blocks get Run, Insert and Copy buttons.

import { clear, h } from '../../lib/dom.ts';
import { errMessage, readText } from '../common/files.ts';
import { renderMarkdown } from '../common/markdown.ts';
import { runScratch } from '../common/scratch-run.ts';
import { button, copyText } from '../common/ui.ts';
import { isRunnable, resolveDocLink, slugify, type PageRef } from './links.ts';

export interface PageHost {
  getPages(): PageRef[];
  navigate(id: string, anchor: string): void;
  /** Inserts plain text into the last focused editor; false when there is none. */
  insertPlain(text: string): boolean;
  notify(message: string): void;
}

export class PageView {
  readonly element: HTMLElement;
  private readonly host: PageHost;
  private seq = 0;

  constructor(host: PageHost) {
    this.host = host;
    this.element = h('div.fx-docs-page');
  }

  async show(page: PageRef, anchor = ''): Promise<void> {
    const seq = ++this.seq;
    clear(this.element);
    this.element.appendChild(h('div.fx-empty', null, `Loading ${page.title}...`));
    let text: string;
    try {
      text = await readText(page.path);
    } catch (e) {
      if (seq !== this.seq) return;
      clear(this.element);
      this.element.appendChild(h('div.fx-empty', null, `Cannot read ${page.title}: ${errMessage(e)}`));
      return;
    }
    if (seq !== this.seq) return;
    const md = renderMarkdown(text, {
      onLink: (href) => {
        const t = resolveDocLink(href, this.host.getPages());
        if (t.kind === 'page') { this.host.navigate(t.id, t.anchor); return true; }
        if (t.kind === 'anchor') { this.scrollTo(t.anchor); return true; }
        if (t.kind === 'external') return false;
        return true; // unknown or unsafe: do nothing
      },
      onCodeBlock: (pre, lang, code) => this.decorate(pre, lang, code),
    });
    const used = new Map<string, number>();
    for (const hd of md.querySelectorAll('h1, h2, h3, h4, h5, h6')) {
      const base = slugify(hd.textContent ?? '');
      if (!base) continue;
      const n = used.get(base) ?? 0;
      used.set(base, n + 1);
      hd.id = n === 0 ? base : `${base}-${n}`;
    }
    clear(this.element);
    this.element.appendChild(md);
    if (anchor) this.scrollTo(anchor);
    else this.element.parentElement?.scrollTo({ top: 0 });
  }

  scrollTo(anchor: string): void {
    const el = this.element.querySelector<HTMLElement>(`[id="${anchor.replace(/["\\]/g, '')}"]`);
    if (el) { el.scrollIntoView({ block: 'start' }); el.setAttribute('tabindex', '-1'); el.focus({ preventScroll: true }); }
  }

  private decorate(pre: HTMLPreElement, lang: string, code: string): void {
    const result = h('div.fx-code-result.fx-hidden', { role: 'status', 'aria-live': 'polite' });
    const actions = h('div.fx-code-actions', null,
      isRunnable(lang) ? button({ icon: 'play', title: 'Run this example', onclick: () => void this.run(code, result) }) : null,
      isRunnable(lang) ? button({ icon: 'insert', title: 'Insert into the editor', onclick: () => { if (!this.host.insertPlain(code)) this.host.notify('Click into a text editor or notebook cell first, then insert.'); } }) : null,
      button({ icon: 'copy', title: 'Copy', onclick: () => { void copyText(code); } }));
    pre.appendChild(actions);
    queueMicrotask(() => pre.after(result));
  }

  private async run(code: string, out: HTMLElement): Promise<void> {
    out.classList.remove('fx-hidden', 'error', 'ok');
    out.textContent = 'Running...';
    try {
      const res = await runScratch(code, { label: 'docs example' });
      const err = res.diagnostics.find((d) => d.severity === 'error');
      const values = res.outputs.filter((o) => o.kind === 'value').map((o) => `${o.name ?? ''}${o.name ? ' = ' : ''}${o.text ?? ''}`);
      const body = [res.text.replace(/\n$/, ''), ...values].filter(Boolean).join('\n');
      if (!res.ok || err) {
        out.classList.add('error');
        out.textContent = [err ? `${err.message}${err.hint ? `\n${err.hint}` : ''}` : res.done.error ?? 'The example failed.', body].filter(Boolean).join('\n');
      } else {
        out.classList.add('ok');
        out.textContent = body || '(no output)';
      }
    } catch (e) {
      out.classList.add('error');
      out.textContent = `Could not run the example: ${errMessage(e)}`;
    }
  }

  dispose(): void {
    this.seq++;
    this.element.remove();
  }
}
