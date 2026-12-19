// Output renderers registered with the workbench: table, plot, value, text.

import type { OutputRenderer } from '../../api.ts';
import { toDisposable } from '../../lib/disposable.ts';
import { h } from '../../lib/dom.ts';
import { readJson, errMessage } from '../common/files.ts';
import { PlotView } from './plot-view.ts';
import { TableView, ROW_H } from './table-view.ts';
import { TextBlock, valueRow } from './text-view.ts';
import { parseTableJson } from './table-model.ts';
import '../styles/text.css';
import '../styles/plot.css';

/** Height of an inline table: fits short tables exactly, long ones scroll. */
export function inlineTableHeight(rows: number, truncated: boolean): number {
  const chrome = 30 + 24 + (truncated ? 24 : 0) + 2;
  return Math.max(110, Math.min(380, chrome + rows * ROW_H));
}

export const tableRenderer: OutputRenderer = (output, container) => {
  const file = typeof output.file === 'string' ? output.file : '';
  const msg = h('div.fx-output-msg', null, 'Loading table...');
  const wrap = h('div.fx-output-table', { style: 'height:110px' }, msg);
  container.appendChild(wrap);
  let view: TableView | null = null;
  let gone = false;
  if (!file) {
    msg.textContent = 'This table has no data file.';
    msg.classList.add('error');
  } else {
    readJson(file).then((raw) => {
      if (gone) return;
      const data = parseTableJson(raw);
      wrap.textContent = '';
      wrap.style.height = `${inlineTableHeight(data.rows.length, data.rowsTotal > data.rows.length)}px`;
      view = new TableView(data, { name: output.title ?? data.title });
      wrap.appendChild(view.element);
      view.layout();
    }).catch((e) => {
      if (gone) return;
      msg.textContent = `Cannot read the table: ${errMessage(e)}`;
      msg.classList.add('error');
    });
  }
  return toDisposable(() => { gone = true; view?.dispose(); wrap.remove(); });
};

export const plotRenderer: OutputRenderer = (output, container, ctx) => {
  const file = typeof output.file === 'string' ? output.file : '';
  const wrap = h('div.fx-output-plot');
  container.appendChild(wrap);
  const view = new PlotView(file, { theme: ctx.theme });
  wrap.appendChild(view.element);
  const sub = ctx.onDidChangeTheme((t) => view.setTheme(t));
  void view.load();
  return toDisposable(() => { sub.dispose(); view.dispose(); wrap.remove(); });
};

export const valueRenderer: OutputRenderer = (output, container) => {
  const row = valueRow(typeof output.name === 'string' ? output.name : undefined, String(output.text ?? ''));
  container.appendChild(row);
  return toDisposable(() => row.remove());
};

export const textRenderer: OutputRenderer = (output, container) => {
  const block = new TextBlock(output.stream === 'stderr' ? 'stderr' : 'text');
  block.setText(String(output.text ?? ''));
  container.appendChild(block.element);
  return block;
};
