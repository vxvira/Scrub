// Find in files: streaming search over the workspace with regex / case / whole-word toggles, include and exclude globs,
// replace, and a virtualized result list.

import { registerCommand, registerView, services, type ViewContext } from '../api.ts';
import { compileGlobs, parseGlobList } from '../lib/glob.ts';
import { debounce, h, icon, rafThrottle } from '../lib/dom.ts';
import { basename, dirname, extname } from '../lib/paths.ts';
import { buildSearchRegex, findInText, previewParts, replaceInText, type LineMatch, type SearchOptions } from '../lib/text-search.ts';
import type { CodeEditor } from '../monaco/setup.ts';
import { monaco } from '../monaco/setup.ts';
import { BINARY_EXTENSIONS, DEFAULT_EXCLUDES, walkFiles } from '../services/workspace.ts';

const ROW_H = 22;
const MAX_FILE_BYTES = 2 * 1024 * 1024;
const MAX_MATCHES = 20_000;
const MAX_FILES = 5_000;
const READ_PARALLEL = 4;

interface Hit extends LineMatch {
  preview: [string, string, string];
}

interface FileResult {
  path: string;
  rel: string;
  hits: Hit[];
  collapsed: boolean;
}

type Row = { kind: 'file'; file: FileResult } | { kind: 'hit'; file: FileResult; hit: Hit };

class SearchView {
  readonly element: HTMLElement;
  private query!: HTMLInputElement;
  private replace!: HTMLInputElement;
  private include!: HTMLInputElement;
  private exclude!: HTMLInputElement;
  private summary!: HTMLElement;
  private scroller!: HTMLElement;
  private canvas!: HTMLElement;
  private rowsHost!: HTMLElement;
  private replaceRow!: HTMLElement;
  private detailsRow!: HTMLElement;
  private toggles: Record<keyof SearchOptions, HTMLButtonElement>;
  private opts: SearchOptions = { regex: false, caseSensitive: false, wholeWord: false };
  private results: FileResult[] = [];
  private rows: Row[] = [];
  private totalHits = 0;
  private generation = 0;
  private running = false;
  private truncated = false;
  private showReplace = false;
  private showDetails = false;
  private redraw = rafThrottle(() => { this.rebuildRows(); this.draw(); });
  private onChangeQuery = debounce(() => void this.start(), 300);
  private resizeObs: ResizeObserver;

  constructor() {
    const toggle = (key: keyof SearchOptions, label: string, title: string): HTMLButtonElement => {
      const b = h<HTMLButtonElement>('button.search-toggle', {
        title, 'aria-label': title, 'aria-pressed': 'false',
        onclick: () => { this.opts[key] = !this.opts[key]; b.classList.toggle('on', this.opts[key]); b.setAttribute('aria-pressed', String(this.opts[key])); void this.start(); },
      }, label);
      return b;
    };
    this.toggles = {
      caseSensitive: toggle('caseSensitive', 'Aa', 'Match Case'),
      wholeWord: toggle('wholeWord', 'ab', 'Match Whole Word'),
      regex: toggle('regex', '.*', 'Use Regular Expression'),
    };
    const input = (ph: string, label: string): HTMLInputElement => h<HTMLInputElement>('input.search-input', { type: 'text', placeholder: ph, 'aria-label': label, spellcheck: 'false' });
    this.query = input('Search', 'Search');
    this.replace = input('Replace', 'Replace');
    this.include = input('e.g. *.scrub, src/**', 'Files to include');
    this.exclude = input('e.g. **/*.log', 'Files to exclude');
    this.summary = h('div.search-summary', { role: 'status', 'aria-live': 'polite' });
    this.canvas = h('div.tree-canvas');
    this.rowsHost = h('div.tree-rows');
    this.canvas.appendChild(this.rowsHost);
    this.scroller = h('div.tree-scroller.search-results', { role: 'tree', tabindex: '0' }, this.canvas);

    this.replaceRow = h('div.search-row', null,
      this.replace,
      h('button.icon-btn', { title: 'Replace All (Ctrl+Alt+Enter)', 'aria-label': 'Replace All', onclick: () => void this.replaceAll() }, icon('replace-all')));
    this.detailsRow = h('div.search-details', null,
      h('label', null, 'files to include', this.include),
      h('label', null, 'files to exclude', this.exclude));

    const expander = h('button.search-expander', {
      title: 'Toggle Replace', 'aria-label': 'Toggle Replace', 'aria-expanded': 'false',
      onclick: () => { this.showReplace = !this.showReplace; this.syncChrome(); expander.setAttribute('aria-expanded', String(this.showReplace)); },
    }, icon('chevron-right'));
    const queryRow = h('div.search-row', null,
      this.query,
      h('div.search-toggles', null, this.toggles.caseSensitive, this.toggles.wholeWord, this.toggles.regex));
    const detailsToggle = h('button.search-details-toggle', {
      title: 'Toggle Search Details', 'aria-label': 'Toggle Search Details',
      onclick: () => { this.showDetails = !this.showDetails; this.syncChrome(); },
    }, icon('ellipsis'));

    this.element = h('div.search-view', null,
      h('div.search-form', null, expander, h('div.search-fields', null, queryRow, this.replaceRow, detailsToggle, this.detailsRow)),
      this.summary, this.scroller);
    this.syncChrome();

    for (const el of [this.query, this.include, this.exclude]) {
      el.addEventListener('input', () => this.onChangeQuery());
      el.addEventListener('keydown', (e) => { if (e.key === 'Enter') { e.preventDefault(); void this.start(); } });
    }
    this.replace.addEventListener('keydown', (e) => {
      if (e.key === 'Enter') { e.preventDefault(); if (e.ctrlKey || e.metaKey) void this.replaceAll(); else void this.start(); }
    });
    this.scroller.addEventListener('scroll', () => this.draw());
    this.resizeObs = new ResizeObserver(() => this.draw());
    this.resizeObs.observe(this.scroller);
  }

  focus(prefill?: string): void {
    if (prefill) { this.query.value = prefill; void this.start(); }
    this.query.focus();
    this.query.select();
  }

  setReplaceVisible(v: boolean): void { this.showReplace = v; this.syncChrome(); }

  private syncChrome(): void {
    this.replaceRow.style.display = this.showReplace ? '' : 'none';
    this.detailsRow.style.display = this.showDetails ? '' : 'none';
    this.element.classList.toggle('replace-open', this.showReplace);
  }

  clear(): void {
    this.generation++;
    this.results = [];
    this.totalHits = 0;
    this.running = false;
    this.query.value = '';
    this.summary.textContent = '';
    this.rebuildRows();
    this.draw();
  }

  collapseAll(): void {
    for (const r of this.results) r.collapsed = true;
    this.rebuildRows();
    this.draw();
  }

  cancel(): void { this.generation++; this.running = false; this.updateSummary(); }

  // ------------------------------------------------------------------------------------------
  // Searching

  async start(): Promise<void> {
    const gen = ++this.generation;
    this.onChangeQuery.cancel();
    this.results = [];
    this.totalHits = 0;
    this.truncated = false;
    this.rebuildRows();
    this.draw();
    const { re, error } = buildSearchRegex(this.query.value, this.opts);
    const root = services.workspace.root;
    if (error) { this.summary.textContent = `Invalid regular expression: ${error}`; this.summary.classList.add('error'); return; }
    this.summary.classList.remove('error');
    if (!re) { this.summary.textContent = ''; return; }
    if (!root) { this.summary.textContent = 'Open a folder to search in its files.'; return; }

    const excludeGlobs = [...DEFAULT_EXCLUDES, ...parseGlobList(this.exclude.value)];
    const includeGlobs = parseGlobList(this.include.value);
    const exclude = compileGlobs(excludeGlobs);
    const include = includeGlobs.length ? compileGlobs(includeGlobs) : null;
    this.running = true;
    this.updateSummary();

    const queue: Array<{ path: string; rel: string; size: number }> = [];
    let crawlDone = false;
    let files = 0;
    const cancelled = () => gen !== this.generation;

    const crawl = walkFiles(root, {
      exclude, include, isCancelled: cancelled, maxFiles: MAX_FILES,
      onBatch: (batch) => {
        for (const f of batch) {
          if (BINARY_EXTENSIONS.has(extname(f.path).toLowerCase()) || f.size > MAX_FILE_BYTES) continue;
          queue.push(f);
        }
        return !cancelled() && this.totalHits < MAX_MATCHES;
      },
    }).then((r) => { this.truncated = r.truncated; crawlDone = true; }).catch((e) => { crawlDone = true; services.notifications.error(`Search failed: ${(e as Error).message}`); });

    const worker = async () => {
      for (;;) {
        if (cancelled() || this.totalHits >= MAX_MATCHES) return;
        const f = queue.shift();
        if (!f) {
          if (crawlDone) return;
          await new Promise((r) => setTimeout(r, 5));
          continue;
        }
        files++;
        try {
          // An open editor's unsaved text wins over the disk.
          const open = services.documents.get(f.path);
          const text = open ? open.model.getValue() : await window.scrub.fs.readFile(f.path, 'utf8', { maxBytes: MAX_FILE_BYTES });
          if (!open && text.slice(0, 4096).includes('\u0000')) continue;
          const matches = findInText(text, re, MAX_MATCHES - this.totalHits);
          if (cancelled()) return;
          if (matches.length) {
            const lines = text.split('\n');
            const hits: Hit[] = matches.map((m) => ({ ...m, preview: previewParts((lines[m.line - 1] ?? '').replace(/\r$/, ''), m.col, m.length) }));
            this.results.push({ path: f.path, rel: f.rel, hits, collapsed: false });
            this.totalHits += hits.length;
            this.redraw();
          }
        } catch {
          // unreadable or vanished file: ignore, the rest still counts
        }
      }
    };
    await Promise.all([crawl, ...Array.from({ length: READ_PARALLEL }, worker)]);
    if (gen !== this.generation) return;
    this.running = false;
    this.results.sort((a, b) => a.rel.localeCompare(b.rel, undefined, { numeric: true }));
    this.rebuildRows();
    this.draw();
    this.updateSummary(files);
  }

  private updateSummary(files?: number): void {
    if (this.running) { this.summary.textContent = `Searching... ${this.totalHits} results in ${this.results.length} files`; return; }
    if (files === undefined && this.results.length === 0 && !this.query.value) { this.summary.textContent = ''; return; }
    const capped = this.totalHits >= MAX_MATCHES || this.truncated ? ' (results limited; narrow the search)' : '';
    this.summary.textContent = this.totalHits === 0
      ? 'No results found. Review your exclude settings and try a different query.'
      : `${this.totalHits} results in ${this.results.length} files${capped}`;
  }

  // ------------------------------------------------------------------------------------------
  // Rendering

  private rebuildRows(): void {
    const rows: Row[] = [];
    for (const f of this.results) {
      rows.push({ kind: 'file', file: f });
      if (!f.collapsed) for (const hit of f.hits) rows.push({ kind: 'hit', file: f, hit });
    }
    this.rows = rows;
  }

  private draw(): void {
    this.canvas.style.height = `${this.rows.length * ROW_H}px`;
    const top = this.scroller.scrollTop;
    const vh = this.scroller.clientHeight || 600;
    const first = Math.max(0, Math.floor(top / ROW_H) - 6);
    const last = Math.min(this.rows.length, Math.ceil((top + vh) / ROW_H) + 6);
    const frag = document.createDocumentFragment();
    for (let i = first; i < last; i++) frag.appendChild(this.buildRow(this.rows[i]!, i));
    this.rowsHost.replaceChildren(frag);
  }

  private buildRow(row: Row, i: number): HTMLElement {
    const el = h('div.tree-row.search-row-item', { role: 'treeitem', style: `top:${i * ROW_H}px` });
    if (row.kind === 'file') {
      const f = row.file;
      el.classList.add('file');
      el.append(
        icon(f.collapsed ? 'chevron-right' : 'chevron-down', 'tree-twistie'),
        h('span.tree-label', null, basename(f.rel)),
        h('span.search-dir', null, dirname(f.rel) === '.' ? '' : dirname(f.rel)),
        h('span.search-count', null, String(f.hits.length)));
      if (this.showReplace) {
        el.appendChild(h('button.icon-btn.row-action', { title: 'Replace All in File', 'aria-label': 'Replace All in File', onclick: (e: MouseEvent) => { e.stopPropagation(); void this.replaceInFile(f); } }, icon('replace-all')));
      }
      el.addEventListener('click', () => { f.collapsed = !f.collapsed; this.rebuildRows(); this.draw(); });
    } else {
      const { file, hit } = row;
      const [before, match, after] = hit.preview;
      el.classList.add('hit');
      el.append(h('span.search-preview', null, before, h('mark', null, match), after));
      if (this.showReplace) {
        const tpl = this.replace.value;
        el.appendChild(h('button.icon-btn.row-action', { title: 'Replace', 'aria-label': 'Replace', onclick: (e: MouseEvent) => { e.stopPropagation(); void this.replaceOne(file, hit, tpl); } }, icon('replace')));
      }
      el.addEventListener('click', () => void this.openHit(file, hit));
    }
    return el;
  }

  private async openHit(file: FileResult, hit: Hit): Promise<void> {
    const ed = await services.editors.openFile(file.path, { preview: true, line: hit.line, col: hit.col });
    const mon = ed?.getMonaco?.() as CodeEditor | undefined;
    mon?.setSelection(new monaco.Range(hit.line, hit.col, hit.line, hit.col + hit.length));
  }

  // ------------------------------------------------------------------------------------------
  // Replace

  private currentRegex(): RegExp | null {
    const { re, error } = buildSearchRegex(this.query.value, this.opts);
    if (error) { services.notifications.error(`Invalid regular expression: ${error}`); return null; }
    return re;
  }

  private async replaceOne(file: FileResult, hit: Hit, replacement: string): Promise<void> {
    const re = this.currentRegex();
    if (!re) return;
    const doc = services.documents.get(file.path);
    try {
      if (doc) {
        const line = doc.model.getLineContent(hit.line);
        const seg = line.slice(hit.col - 1, hit.col - 1 + hit.length);
        const probe = new RegExp(re.source, re.flags.replace('g', ''));
        const text = this.opts.regex ? seg.replace(probe, replacement) : replacement;
        doc.model.pushEditOperations([], [{ range: new monaco.Range(hit.line, hit.col, hit.line, hit.col + hit.length), text }], () => null);
      } else {
        const text = await window.scrub.fs.readFile(file.path, 'utf8', { maxBytes: MAX_FILE_BYTES });
        const lines = text.split('\n');
        const raw = lines[hit.line - 1] ?? '';
        const seg = raw.slice(hit.col - 1, hit.col - 1 + hit.length);
        const probe = new RegExp(re.source, re.flags.replace('g', ''));
        lines[hit.line - 1] = raw.slice(0, hit.col - 1) + (this.opts.regex ? seg.replace(probe, replacement) : replacement) + raw.slice(hit.col - 1 + hit.length);
        await window.scrub.fs.writeFile(file.path, lines.join('\n'));
      }
    } catch (e) {
      services.notifications.error(`Could not replace in ${basename(file.path)}: ${(e as { message?: string }).message ?? String(e)}`);
      return;
    }
    file.hits = file.hits.filter((x) => x !== hit);
    this.totalHits--;
    if (file.hits.length === 0) this.results = this.results.filter((f) => f !== file);
    this.rebuildRows();
    this.draw();
    this.updateSummary(1);
  }

  private async replaceInFile(file: FileResult): Promise<number> {
    const re = this.currentRegex();
    if (!re) return 0;
    const replacement = this.replace.value;
    let count = 0;
    try {
      const doc = services.documents.get(file.path);
      if (doc) {
        const r = replaceInText(doc.model.getValue(), re, replacement, this.opts.regex);
        count = r.count;
        if (count > 0) doc.model.pushEditOperations([], [{ range: doc.model.getFullModelRange(), text: r.text }], () => null);
      } else {
        const text = await window.scrub.fs.readFile(file.path, 'utf8', { maxBytes: MAX_FILE_BYTES });
        const r = replaceInText(text, re, replacement, this.opts.regex);
        count = r.count;
        if (count > 0) await window.scrub.fs.writeFile(file.path, r.text);
      }
    } catch (e) {
      services.notifications.error(`Could not replace in ${basename(file.path)}: ${(e as { message?: string }).message ?? String(e)}`);
      return 0;
    }
    this.totalHits -= file.hits.length;
    this.results = this.results.filter((f) => f !== file);
    this.rebuildRows();
    this.draw();
    this.updateSummary(1);
    return count;
  }

  private async replaceAll(): Promise<void> {
    if (this.totalHits === 0) return;
    const files = [...this.results];
    const ok = await services.dialogs.confirm<boolean>({
      title: 'Replace All',
      message: `Replace ${this.totalHits} occurrences across ${files.length} files with "${this.replace.value}"?`,
      detail: 'Files that are open in an editor are changed in the editor (undoable) and not saved. Other files are written to disk and cannot be undone.',
      buttons: [{ label: 'Replace', value: true, primary: true }, { label: 'Cancel', value: false }],
      cancelValue: false,
    });
    if (!ok) return;
    let total = 0;
    for (const f of files) total += await this.replaceInFile(f);
    services.notifications.info(`Replaced ${total} occurrences in ${files.length} files.`);
  }
}

export function activateSearch(): void {
  let view: SearchView | null = null;
  registerView('sidebar', {
    id: 'search', title: 'Search', icon: 'search', order: 20,
    render(container: HTMLElement, ctx: ViewContext) {
      const v = new SearchView();
      view = v;
      container.appendChild(v.element);
      ctx.setActions([
        { icon: 'refresh', title: 'Refresh', run: () => { void v.start(); } },
        { icon: 'clear-all', title: 'Clear Search Results', run: () => v.clear() },
        { icon: 'collapse-all', title: 'Collapse All', run: () => v.collapseAll() },
      ]);
      return { dispose() { v.cancel(); if (view === v) view = null; } };
    },
  });

  const focusSearch = async (replace: boolean) => {
    services.layout.showSidebarView('search');
    const sel = (services.editors.activeEditor()?.getMonaco?.() as CodeEditor | undefined);
    const model = sel?.getModel();
    const range = sel?.getSelection();
    const text = model && range && !range.isEmpty() && range.startLineNumber === range.endLineNumber ? model.getValueInRange(range) : '';
    view?.setReplaceVisible(replace);
    view?.focus(text || undefined);
  };
  registerCommand('search.findInFiles', () => focusSearch(false), { title: 'Find in Files', category: 'Search' });
  registerCommand('search.replaceInFiles', () => focusSearch(true), { title: 'Replace in Files', category: 'Search' });
  registerCommand('search.clear', () => view?.clear(), { title: 'Clear Search Results', category: 'Search' });
}
