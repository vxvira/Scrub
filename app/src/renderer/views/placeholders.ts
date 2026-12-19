// Sidebar views whose real implementation is a later module (variables inspector, docs search). They exist so the
// activity bar is complete; registering a view with the same id replaces them (see api.ts registerView).
// Datasets is already useful: it lists the data files of the workspace.

import { registerView, services, type ViewContext } from '../api.ts';
import { debounce, h, icon } from '../lib/dom.ts';
import { rankItems } from '../lib/fuzzy.ts';
import { basename, dirname, extname } from '../lib/paths.ts';
import { VirtualList } from '../workbench/virtual-list.ts';

const DATA_EXT = new Set(['.csv', '.tsv', '.parquet', '.scol', '.scrubmap']);

function message(container: HTMLElement, title: string, body: string): void {
  container.classList.add('placeholder-view');
  container.append(h('div.placeholder', null, h('strong', null, title), h('p', null, body)));
}

export function activatePlaceholders(): void {
  registerView('sidebar', {
    id: 'datasets', title: 'Datasets', icon: 'database', order: 30, fallback: true,
    render(container: HTMLElement, ctx: ViewContext) {
      const input = h<HTMLInputElement>('input.view-filter', { type: 'search', placeholder: 'Filter data files', 'aria-label': 'Filter data files' });
      const list = new VirtualList<string>({
        rowHeight: 22, ariaLabel: 'Data files',
        render: (rel) => {
          const path = services.workspace.resolve(rel);
          const mapped = rel.endsWith('.scrubmap');
          const dir = dirname(rel);
          return h('div.tree-row.dataset-row', { role: 'listitem', title: path, onclick: () => void services.editors.openFile(path, { preview: true }) },
            icon(mapped ? 'settings-gear' : 'table', 'tree-icon'), h('span.tree-label', null, basename(rel)), h('span.search-dir', null, dir === '.' ? '' : dir));
        },
      });
      const empty = h('div.placeholder', null, 'No data files (.csv, .tsv, .parquet) in this folder.');
      container.append(h('div.view-toolbar', null, input), empty, list.element);
      const refresh = async () => {
        if (!services.workspace.root) { empty.textContent = 'Open a folder to see its datasets.'; empty.style.display = ''; list.setItems([]); return; }
        const all = (await services.workspace.listFiles()).filter((f) => DATA_EXT.has(extname(f).toLowerCase()));
        const q = input.value.trim();
        const shown = q ? rankItems(q, all, (f) => f).map((r) => r.item) : all;
        empty.style.display = shown.length ? 'none' : '';
        if (!shown.length && all.length) empty.textContent = 'No data file matches the filter.';
        list.setItems(shown);
        ctx.setBadge(all.length || null);
      };
      const later = debounce(() => void refresh(), 200);
      input.addEventListener('input', later);
      ctx.store.add(services.workspace.onDidChangeRoot.event(later));
      ctx.store.add(services.workspace.onDidChangeFiles.event(later));
      ctx.store.add(ctx.onDidShow(later));
      ctx.setActions([{ icon: 'refresh', title: 'Refresh', run: () => { void refresh(); } }]);
      void refresh();
      return { dispose() { later.cancel(); list.dispose(); } };
    },
  });

  registerView('sidebar', {
    id: 'variables', title: 'Variables', icon: 'symbol-variable', order: 40, fallback: true,
    render(container: HTMLElement) {
      message(container, 'No variables yet', 'The variable inspector shows the values of a notebook session after you run its cells.');
    },
  });

  registerView('sidebar', {
    id: 'docs', title: 'Docs', icon: 'book', order: 50, fallback: true,
    render(container: HTMLElement) {
      message(container, 'Documentation', 'Function reference and language guide search will appear here.');
    },
  });

}
