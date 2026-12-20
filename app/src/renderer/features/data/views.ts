// Sidebar views Datasets and Variables. Both follow the session of the active notebook (`session.vars`); Datasets also
// lists the data files of the open folder (what the placeholder view already did).

import { bus, registerView, type ViewContext } from '../../api.ts';
import { DisposableStore, toDisposable } from '../../lib/disposable.ts';
import { clear, debounce, h, icon } from '../../lib/dom.ts';
import { basename, dirname, extname, samePath } from '../../lib/paths.ts';
import { errMessage } from '../common/files.ts';
import { notifyError, openPath, rpc, svc } from '../host.ts';
import { sessions } from '../notebook/sessions.ts';
import { viewPath } from '../common/view-paths.ts';
import { cleanDatasetPath, datasetAlias, describeDataset, filterVars, isAbsolutePath, isTableVar, loadLine, normalizeSessionVars, showProgram, type SessionVars, type VarInfo } from './vars-model.ts';
import { pickFiles } from '../../services/path-picker.ts';
import '../styles/base.css';
import '../styles/data.css';

const DATA_EXT = new Set(['.csv', '.tsv', '.parquet', '.scol', '.scrubmap']);
const MAX_FILES_SHOWN = 400;
/** Datasets the user added by path (anywhere on the machine, or on the host); kept per host. */
const EXTRA_KEY = 'datasets.extra';
const DATA_FILE = /\.(csv|tsv|parquet)$/i;

/** `session.vars` of the active notebook, refreshed after each run; shared by both views. */
class VarsFeed {
  value: SessionVars = { vars: [], datasets: [] };
  sessionId: string | null = null;
  error = '';
  private listeners = new Set<() => void>();
  private seq = 0;

  onChange(fn: () => void): { dispose(): void } {
    this.listeners.add(fn);
    return toDisposable(() => { this.listeners.delete(fn); });
  }

  async refresh(): Promise<void> {
    const s = sessions.active;
    const seq = ++this.seq;
    if (!s) {
      this.sessionId = null;
      this.value = { vars: [], datasets: [] };
      this.error = '';
      this.fire();
      return;
    }
    this.sessionId = s.id;
    try {
      const r = await rpc('session.vars', { session: s.id }, true);
      if (seq !== this.seq) return;
      this.value = normalizeSessionVars(r);
      this.error = '';
    } catch (e) {
      if (seq !== this.seq) return;
      this.error = errMessage(e);
      this.value = { vars: [], datasets: [] };
    }
    this.fire();
  }

  private fire(): void { for (const f of [...this.listeners]) f(); }
}

const feed = new VarsFeed();

function wireFeed(ctx: ViewContext, store: DisposableStore): void {
  const later = debounce(() => void feed.refresh(), 150);
  store.addFn(() => later.cancel());
  store.add(sessions.onDidChange.event(later));
  store.add(sessions.onDidRun.event((id) => { if (sessions.active?.id === id) later(); }));
  store.add(ctx.onDidShow(later));
  later();
}

// ------------------------------------------------------------------ Variables

export function registerVariablesView() {
  return registerView('sidebar', {
    id: 'scrub.variables', title: 'Variables', icon: 'symbol-variable', order: 40,
    render(container, ctx) {
      const store = new DisposableStore();
      const filter = h<HTMLInputElement>('input.fx-input', { type: 'search', placeholder: 'Filter variables', 'aria-label': 'Filter variables' });
      const body = h('div.fx-side-body', { role: 'list', 'aria-label': 'Variables' });
      const root = h('div.fx-side', null, h('div.fx-toolbar', null, filter), body);
      container.appendChild(root);
      ctx.setActions([{ icon: 'refresh', title: 'Refresh variables', run: () => { void feed.refresh(); } }]);

      const open = async (v: VarInfo) => {
        const s = sessions.active;
        if (!s?.scratch) { notifyError('The notebook of this session is not available.'); return; }
        try {
          const r = await s.scratch(showProgram(v.name));
          const table = r.outputs.find((o) => o.kind === 'table' && o.file);
          if (!r.ok || !table?.file) throw new Error(r.error || r.text.trim() || `${v.name} could not be shown as a table`);
          await openPath(viewPath('grid', table.file), { preview: false });
        } catch (e) {
          notifyError(`Cannot open ${v.name}: ${errMessage(e)}`);
        }
      };

      const draw = () => {
        clear(body);
        const vars = filterVars(feed.value.vars, filter.value);
        ctx.setBadge(feed.value.vars.length || null);
        if (feed.error) { body.appendChild(h('div.fx-empty', null, `Cannot read the session: ${feed.error}`)); return; }
        if (!sessions.active) { body.appendChild(h('div.fx-empty', null, 'Open a notebook and run a cell. Its variables appear here.')); return; }
        if (vars.length === 0) { body.appendChild(h('div.fx-empty', null, feed.value.vars.length ? 'No variable matches the filter.' : 'No variables yet. Run a cell that sets one.')); return; }
        for (const v of vars) {
          const table = isTableVar(v);
          const row = h<HTMLButtonElement>('button.fx-row-item', {
            type: 'button', role: 'listitem', title: `${v.name}: ${v.type}${v.summary ? ` (${v.summary})` : ''}${table ? '\nClick to open as a grid' : ''}`,
            onclick: table ? () => void open(v) : undefined,
          }, icon(table ? 'table' : 'symbol-variable'), h('span.fx-vname', null, v.name), h('span.fx-vtype', null, v.type), h('span.fx-sub.fx-grow', null, v.summary));
          if (!table) row.style.cursor = 'default';
          body.appendChild(row);
        }
      };
      filter.addEventListener('input', draw);
      store.add(feed.onChange(draw));
      wireFeed(ctx, store);
      draw();
      return toDisposable(() => { store.dispose(); root.remove(); });
    },
  });
}

// ------------------------------------------------------------------ Datasets

export function registerDatasetsView() {
  return registerView('sidebar', {
    id: 'scrub.datasets', title: 'Datasets', icon: 'database', order: 30,
    render(container, ctx) {
      const store = new DisposableStore();
      const filter = h<HTMLInputElement>('input.fx-input', { type: 'search', placeholder: 'Filter datasets and data files', 'aria-label': 'Filter datasets and data files' });
      const body = h('div.fx-side-body');
      const root = h('div.fx-side', null, h('div.fx-toolbar', null, filter), body);
      container.appendChild(root);
      let files: string[] = [];
      let gone = false;
      let extra: string[] = svc().storage.get<string[]>(EXTRA_KEY, []).filter((p) => typeof p === 'string');
      const missing = new Set<string>();

      const saveExtra = () => svc().storage.set(EXTRA_KEY, extra);
      const checkExtra = async () => {
        const gone0 = missing.size;
        missing.clear();
        await Promise.all(extra.map(async (p) => { try { const st = await window.scrub.fs.stat(p); if (st.isDirectory) missing.add(p); } catch { missing.add(p); } }));
        if (!gone && (missing.size || gone0)) draw();
      };

      /** Validates one typed or picked path and remembers it. Returns false (after telling the user) when it is not usable. */
      const addPath = async (raw: string): Promise<boolean> => {
        let p = cleanDatasetPath(raw);
        if (!p) return false;
        if (!isAbsolutePath(p)) {
          const root = svc().workspace.root;
          if (!root) { notifyError('Give the full path of the file (for example C:/Data/prices.csv), or open a folder to use a path relative to it.'); return false; }
          p = svc().workspace.resolve(p);
        }
        if (!DATA_FILE.test(p)) { notifyError(`${basename(p)} is not a data file.`, 'Scrub reads .csv, .tsv and .parquet files.'); return false; }
        try {
          const st = await window.scrub.fs.stat(p);
          if (st.isDirectory) { notifyError(`${basename(p)} is a folder.`, 'Add a single .csv or .parquet file.'); return false; }
        } catch (e) {
          notifyError(`Cannot find ${p}`, errMessage(e));
          return false;
        }
        if (!extra.some((x) => samePath(x, p))) { extra = [...extra, p]; saveExtra(); }
        void checkExtra();
        draw();
        return true;
      };

      const addByTyping = async () => {
        const v = await svc().quickInput.input({
          prompt: 'Path of a CSV or Parquet file', placeholder: 'C:/Users/me/Data/prices.csv',
          validate: (t) => (cleanDatasetPath(t) ? null : 'Type or paste a file path.'),
        });
        if (v) await addPath(v);
      };
      const addByBrowsing = async () => {
        for (const p of await pickFiles('Add datasets')) await addPath(p);
      };
      const copyLoad = async (p: string) => {
        try {
          await navigator.clipboard.writeText(loadLine(p));
          svc().notifications.info(`Copied: ${loadLine(p)}`, { id: 'datasets:copy', timeout: 4000 });
        } catch { notifyError('Could not copy to the clipboard.'); }
      };

      const openFile = (p: string) => void openPath(p, { preview: true });

      const draw = () => {
        if (gone) return;
        clear(body);
        const q = filter.value.trim().toLowerCase();
        const terms = q.split(/\s+/).filter(Boolean);
        const hit = (s: string) => terms.every((t) => s.toLowerCase().includes(t));
        const ds = feed.value.datasets.filter((d) => hit(`${d.name} ${d.path}`));
        if (ds.length) {
          body.appendChild(h('div.fx-side-head', null, 'Loaded in the notebook'));
          for (const d of ds) {
            body.appendChild(h<HTMLButtonElement>('button.fx-row-item', {
              type: 'button', title: d.path, onclick: () => d.path && openFile(d.path),
            }, icon('database'), h('span.fx-vname.fx-grow', null, d.name), h('span.fx-sub', null, describeDataset(d))));
          }
        }
        const ex = extra.filter((p) => hit(p));
        if (ex.length) {
          body.appendChild(h('div.fx-side-head', null, 'Added by path'));
          for (const p of ex) {
            const bad = missing.has(p);
            const act = (ic: string, title: string, run: () => void) => h<HTMLButtonElement>('button.fx-row-act', {
              type: 'button', title, 'aria-label': title, onclick: (e: Event) => { e.stopPropagation(); run(); },
            }, icon(ic));
            const dir = dirname(p);
            const row = h('div.fx-row-item', {
              role: 'button', tabindex: '0', title: bad ? `${p}\nThis file cannot be found any more.` : `${p}\nAs ${datasetAlias(p)} in code`,
              onclick: () => { if (!bad) openFile(p); },
              onkeydown: (e: KeyboardEvent) => { if ((e.key === 'Enter' || e.key === ' ') && !bad) { e.preventDefault(); openFile(p); } },
            }, icon(bad ? 'warning' : 'table'), h('span.fx-grow', null, basename(p)), h('span.fx-sub', null, bad ? 'missing' : dir),
              act('copy', 'Copy the load statement', () => void copyLoad(p)),
              act('close', 'Remove from this list', () => { extra = extra.filter((x) => x !== p); saveExtra(); draw(); }));
            if (bad) row.style.opacity = '0.6';
            body.appendChild(row);
          }
        }
        const fs = files.filter(hit);
        if (fs.length) {
          body.appendChild(h('div.fx-side-head', null, 'Data files in this folder'));
          for (const rel of fs.slice(0, MAX_FILES_SHOWN)) {
            const abs = svc().workspace.resolve(rel);
            const dir = dirname(rel);
            body.appendChild(h<HTMLButtonElement>('button.fx-row-item', {
              type: 'button', title: abs, onclick: () => openFile(abs),
            }, icon(rel.endsWith('.scrubmap') ? 'settings-gear' : 'table'), h('span.fx-grow', null, basename(rel)), h('span.fx-sub', null, dir === '.' ? '' : dir)));
          }
          if (fs.length > MAX_FILES_SHOWN) body.appendChild(h('div.fx-empty', null, `${fs.length - MAX_FILES_SHOWN} more. Type in the filter to narrow the list.`));
        }
        if (!ds.length && !fs.length && !ex.length) {
          body.appendChild(h('div.fx-empty', null, q ? 'Nothing matches the filter.' : 'No data files here yet. Data files in the open folder, datasets loaded by a notebook and files you add by path appear in this list.'));
          if (!q) body.appendChild(h<HTMLButtonElement>('button.fx-link', { type: 'button', onclick: () => void addByTyping() }, 'Add a dataset by path...'));
        }
        ctx.setBadge(ds.length + files.length + extra.length || null);
      };

      const loadFiles = async () => {
        if (!svc().workspace.root) { files = []; draw(); return; }
        try {
          files = (await svc().workspace.listFiles()).filter((f) => DATA_EXT.has(extname(f).toLowerCase()));
        } catch { files = []; }
        draw();
      };
      const later = debounce(() => void loadFiles(), 250);
      store.addFn(() => later.cancel());
      store.add(svc().workspace.onDidChangeRoot.event(later));
      store.add(svc().workspace.onDidChangeFiles.event(later));
      store.add(ctx.onDidShow(later));
      store.add(bus.on('workspace.changed', later));
      store.add(feed.onChange(draw));
      wireFeed(ctx, store);
      filter.addEventListener('input', draw);
      ctx.setActions([
        { icon: 'add', title: 'Add a dataset by path...', run: () => { void addByTyping(); } },
        { icon: 'folder-opened', title: 'Browse for datasets...', run: () => { void addByBrowsing(); } },
        { icon: 'refresh', title: 'Refresh', run: () => { void loadFiles(); void feed.refresh(); void checkExtra(); } },
      ]);
      void checkExtra();
      void loadFiles();
      return toDisposable(() => { gone = true; store.dispose(); root.remove(); });
    },
  });
}
