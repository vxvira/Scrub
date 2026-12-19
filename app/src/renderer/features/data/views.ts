// Sidebar views Datasets and Variables. Both follow the session of the active notebook (`session.vars`); Datasets also
// lists the data files of the open folder (what the placeholder view already did).

import { bus, registerView, type ViewContext } from '../../api.ts';
import { DisposableStore, toDisposable } from '../../lib/disposable.ts';
import { clear, debounce, h, icon } from '../../lib/dom.ts';
import { basename, dirname, extname } from '../../lib/paths.ts';
import { errMessage } from '../common/files.ts';
import { notifyError, openPath, rpc, svc } from '../host.ts';
import { sessions } from '../notebook/sessions.ts';
import { viewPath } from '../common/view-paths.ts';
import { describeDataset, filterVars, isTableVar, normalizeSessionVars, showProgram, type SessionVars, type VarInfo } from './vars-model.ts';
import '../styles/base.css';
import '../styles/data.css';

const DATA_EXT = new Set(['.csv', '.tsv', '.parquet', '.scol', '.scrubmap']);
const MAX_FILES_SHOWN = 400;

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
        if (!ds.length && !fs.length) {
          body.appendChild(h('div.fx-empty', null, !svc().workspace.root ? 'Open a folder to see its data files.' : q ? 'Nothing matches the filter.' : 'No data files (.csv, .tsv, .parquet) in this folder. Datasets loaded by a notebook appear here too.'));
        }
        ctx.setBadge(ds.length + files.length || null);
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
      ctx.setActions([{ icon: 'refresh', title: 'Refresh', run: () => { void loadFiles(); void feed.refresh(); } }]);
      void loadFiles();
      return toDisposable(() => { gone = true; store.dispose(); root.remove(); });
    },
  });
}
