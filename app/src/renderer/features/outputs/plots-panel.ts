// Bottom panel "Plots": every plot a run produced, newest first; select one to inspect it, open it in an editor tab.

import { bus, registerEditor, registerView, type Editor, type EditorContext, type RunOutput } from '../../api.ts';
import { DisposableStore, toDisposable, type Disposable } from '../../lib/disposable.ts';
import { clear, h, icon } from '../../lib/dom.ts';
import { viewPath, isViewPath, parseViewPath } from '../common/view-paths.ts';
import { activeTheme } from '../common/theme.ts';
import { openPath, svc } from '../host.ts';
import { PlotView } from './plot-view.ts';
import '../styles/base.css';
import '../styles/plot.css';

const MAX_HISTORY = 30;

interface Entry {
  id: number;
  title: string;
  file: string;
  at: number;
  runId: string;
}

let nextId = 1;

export function registerPlots(): Disposable {
  const store = new DisposableStore();
  const history: Entry[] = [];
  const listeners = new Set<(follow: boolean) => void>();
  const changed = (follow: boolean) => listeners.forEach((f) => f(follow));

  store.add(bus.on('run.output', (e: { runId: string; output: RunOutput }) => {
    const o = e.output;
    if (o.kind !== 'plot' || typeof o.file !== 'string') return;
    const title = o.title || 'Plot';
    // running again replaces the plot of the same title from an earlier run (several plots of one run all stay)
    for (let i = history.length - 1; i >= 0; i--) if (history[i]!.title === title && history[i]!.runId !== e.runId) history.splice(i, 1);
    history.unshift({ id: nextId++, title, file: o.file, at: Date.now(), runId: e.runId });
    if (history.length > MAX_HISTORY) history.length = MAX_HISTORY;
    changed(true);
    // the workbench's own Plots panel is replaced by this one, so the reveal it did on plot output happens here
    try { svc().layout.showPanelView('plots', false); } catch { /* layout not ready */ }
  }));

  store.add(registerView('panel', {
    id: 'scrub.plots', title: 'Plots', icon: 'graph', order: 40,
    render(container, ctx) {
      const local = new DisposableStore();
      let selected: number | null = null;
      let view: PlotView | null = null;
      let shownFile = '';
      const list = h('div.fx-plots-list', { role: 'listbox', 'aria-label': 'Plot history' });
      const main = h('div.fx-plots-main');
      const root = h('div.fx-plots', null, list, main);
      container.appendChild(root);

      const show = (entry: Entry | undefined) => {
        view?.dispose();
        view = null;
        clear(main);
        if (!entry) { main.appendChild(h('div.fx-empty', null, 'No plots yet. Run a cell or file that draws a chart.')); return; }
        selected = entry.id;
        shownFile = entry.file;
        view = new PlotView(entry.file, { theme: activeTheme() });
        main.appendChild(view.element);
        void view.load();
      };
      const remove = (id: number) => {
        const i = history.findIndex((x) => x.id === id);
        if (i < 0) return;
        history.splice(i, 1);
        if (selected === id) selected = (history[i] ?? history[i - 1])?.id ?? null;
        refresh();
      };
      const refresh = (follow = false) => {
        if (follow && history[0]) selected = history[0].id;
        clear(list);
        ctx.setBadge(history.length || null);
        if (history.length === 0) { show(undefined); return; }
        if (selected === null || !history.some((x) => x.id === selected)) selected = history[0]!.id;
        for (const entry of history) {
          const item = h<HTMLButtonElement>('button.fx-plots-item', {
            type: 'button', role: 'option', 'aria-selected': String(entry.id === selected),
            title: `${entry.title} (${new Date(entry.at).toLocaleTimeString()})`,
            onclick: () => { selected = entry.id; refresh(); },
            ondblclick: () => void openPath(viewPath('plot', entry.file), { preview: false }),
          }, icon('graph'), h('span.fx-plots-title', null, entry.title),
            h('span.fx-plots-del', { role: 'button', title: 'Delete this plot', 'aria-label': 'Delete this plot', onclick: (ev: Event) => { ev.stopPropagation(); remove(entry.id); } }, icon('close')));
          if (entry.id === selected) item.classList.add('selected');
          list.appendChild(item);
        }
        const cur = history.find((x) => x.id === selected)!;
        if (!view || shownFile !== cur.file) show(cur);
      };
      listeners.add(refresh);
      local.addFn(() => listeners.delete(refresh));
      local.add(ctx.onDidResize(() => view?.layout()));
      local.add(bus.on('theme.changed', ({ theme }) => view?.setTheme(theme)));
      ctx.setActions([
        { icon: 'link-external', title: 'Open the selected plot in an editor tab', run: () => { const e = history.find((x) => x.id === selected); if (e) void openPath(viewPath('plot', e.file), { preview: false }); } },
        { icon: 'clear-all', title: 'Delete all plots', run: () => { history.length = 0; selected = null; refresh(); } },
      ]);
      list.addEventListener('keydown', (e) => {
        if (e.key === 'Delete' || e.key === 'Backspace') {
          const cur = history.find((x) => x.id === selected);
          if (cur) { e.preventDefault(); const i = history.indexOf(cur); remove(cur.id); (list.children[Math.min(i, history.length - 1)] as HTMLElement | undefined)?.focus(); }
          return;
        }
        if (e.key !== 'ArrowDown' && e.key !== 'ArrowUp') return;
        const i = history.findIndex((x) => x.id === selected);
        const n = Math.max(0, Math.min(history.length - 1, i + (e.key === 'ArrowDown' ? 1 : -1)));
        if (history[n] && n !== i) { e.preventDefault(); selected = history[n]!.id; refresh(); (list.children[n] as HTMLElement | undefined)?.focus(); }
      });
      refresh();
      return toDisposable(() => { view?.dispose(); local.dispose(); root.remove(); });
    },
  }));

  store.add(registerEditor({
    id: 'scrub.plotView', label: 'Plot',
    match: (p) => (isViewPath(p, 'plot') ? 100 : 0),
    create: (path, ctx) => new PlotEditor(path, ctx),
  }));
  return store;
}

class PlotEditor implements Editor {
  readonly type = 'plot';
  readonly path: string;
  readonly element: HTMLElement;
  private readonly view: PlotView;

  constructor(path: string, ctx: EditorContext) {
    this.path = path;
    const file = parseViewPath(path)?.arg ?? '';
    this.view = new PlotView(file, { theme: activeTheme(), onTitle: (t) => ctx.setTitle(t ? `Plot: ${t}` : 'Plot') });
    this.element = h('div.fx-plot-editor', { style: 'height:100%' }, this.view.element);
    ctx.setTitle('Plot');
    void this.view.load();
  }
  onShow(): void { this.view.layout(); }
  onHide(): void {}
  layout(): void { this.view.layout(); }
  focus(): void { this.view.element.querySelector<HTMLElement>('.fx-plot-stage')?.focus(); }
  isDirty(): boolean { return false; }
  dispose(): void { this.view.dispose(); this.element.remove(); }
}
