// Problems panel: diagnostics from the editor checker and from runs, grouped by file. Click to jump.

import { registerView, services, type ViewContext } from '../api.ts';
import { debounce, h, icon } from '../lib/dom.ts';
import { basename, dirname, relative } from '../lib/paths.ts';
import type { DiagEntry } from '../services/diagnostics.ts';
import { VirtualList } from '../workbench/virtual-list.ts';

type Filter = 'all' | 'errors' | 'warnings';

type Row = { kind: 'file'; path: string; count: number; collapsed: boolean } | { kind: 'diag'; entry: DiagEntry };

export function groupDiagnostics(entries: DiagEntry[], filter: Filter, text: string): Map<string, DiagEntry[]> {
  const q = text.trim().toLowerCase();
  const out = new Map<string, DiagEntry[]>();
  for (const e of entries) {
    const sev = e.diag.severity;
    if (filter === 'errors' && sev !== 'error') continue;
    if (filter === 'warnings' && sev !== 'warning') continue;
    if (q && !`${e.diag.message} ${e.diag.code} ${e.path}`.toLowerCase().includes(q)) continue;
    const list = out.get(e.path) ?? [];
    list.push(e);
    out.set(e.path, list);
  }
  for (const list of out.values()) list.sort((a, b) => a.diag.line - b.diag.line || a.diag.col - b.diag.col);
  return out;
}

export function activateProblems(): void {
  registerView('panel', {
    id: 'problems', title: 'Problems', icon: 'warning', order: 30, eager: true,
    render(container: HTMLElement, ctx: ViewContext) {
      let filter: Filter = 'all';
      let text = '';
      const collapsed = new Set<string>();

      const list = new VirtualList<Row>({
        rowHeight: 22, ariaLabel: 'Problems',
        render: (row) => {
          if (row.kind === 'file') {
            const root = services.workspace.root;
            const rel = root ? relative(root, row.path) : null;
            return h('div.tree-row.problem-file', { role: 'listitem', onclick: () => { if (collapsed.has(row.path)) collapsed.delete(row.path); else collapsed.add(row.path); refresh(); } },
              icon(row.collapsed ? 'chevron-right' : 'chevron-down', 'tree-twistie'),
              h('span.tree-label', null, row.path.startsWith('untitled:') ? row.path.slice(9) : basename(row.path)),
              h('span.search-dir', null, rel ? dirname(rel) === '.' ? '' : dirname(rel) : dirname(row.path)),
              h('span.search-count', null, String(row.count)));
          }
          const d = row.entry.diag;
          const sev = d.severity;
          const el = h(`div.tree-row.problem.${sev}`, {
            role: 'listitem', title: d.hint ? `${d.message}\nhint: ${d.hint}` : d.message,
            onclick: () => void services.editors.openFile(row.entry.path, { preview: true, line: d.line, col: d.col }),
          },
          icon(sev === 'error' ? 'error' : sev === 'warning' ? 'warning' : 'info', 'problem-icon'),
          h('span.problem-msg', null, d.message),
          d.hint ? h('span.problem-hint', null, `hint: ${d.hint}`) : null,
          h('span.problem-meta', null, `${d.code ? `${d.code} ` : ''}[${d.line}, ${d.col}]`));
          el.style.paddingLeft = '28px';
          return el;
        },
      });

      const empty = h('div.panel-empty', null, 'No problems have been detected in the workspace.');
      const filterSel = h<HTMLSelectElement>('select.problems-filter', { 'aria-label': 'Filter problems' },
        h('option', { value: 'all' }, 'All'), h('option', { value: 'errors' }, 'Errors'), h('option', { value: 'warnings' }, 'Warnings'));
      filterSel.addEventListener('change', () => { filter = filterSel.value as Filter; refresh(); });
      const search = h<HTMLInputElement>('input.problems-text', { type: 'search', placeholder: 'Filter (e.g. text, **/*.scrub)', 'aria-label': 'Filter text' });
      search.addEventListener('input', () => { text = search.value; refresh(); });
      container.append(h('div.problems-toolbar', null, filterSel, search), empty, list.element);
      container.classList.add('problems');

      const refresh = () => {
        const all = services.diagnostics.all();
        const counts = services.diagnostics.counts();
        ctx.setBadge(counts.errors + counts.warnings || null);
        const groups = groupDiagnostics(all, filter, text);
        const rows: Row[] = [];
        for (const [path, entries] of [...groups].sort((a, b) => a[0].localeCompare(b[0]))) {
          const isCollapsed = collapsed.has(path);
          rows.push({ kind: 'file', path, count: entries.length, collapsed: isCollapsed });
          if (!isCollapsed) for (const entry of entries) rows.push({ kind: 'diag', entry });
        }
        empty.style.display = rows.length === 0 ? '' : 'none';
        list.element.style.display = rows.length === 0 ? 'none' : '';
        list.setItems(rows);
      };
      const deferred = debounce(refresh, 60);
      ctx.store.add(services.diagnostics.onDidChange.event(() => deferred()));
      ctx.store.addFn(() => deferred.cancel());
      refresh();
      return { dispose() { list.dispose(); } };
    },
  });
}
