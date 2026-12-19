// A table in an editor tab (a notebook table variable, or any table output opened from the Variables view).
// The path is `scrub:grid:<table.json>`; the grid is the same TableView the outputs use.

import type { Editor, EditorContext } from '../../api.ts';
import { clear, h } from '../../lib/dom.ts';
import { errMessage, readJson } from '../common/files.ts';
import { parseViewPath } from '../common/view-paths.ts';
import { TableView } from '../outputs/table-view.ts';
import { parseTableJson } from '../outputs/table-model.ts';
import { notifyError } from '../host.ts';
import '../styles/base.css';
import '../styles/data.css';

export class GridEditor implements Editor {
  readonly type = 'grid';
  readonly path: string;
  readonly element: HTMLElement;
  private view: TableView | null = null;
  private disposed = false;

  constructor(path: string, ctx: EditorContext) {
    this.path = path;
    this.element = h('div.fx-dataview', { tabindex: '-1' }, h('div.fx-empty', null, 'Loading table...'));
    const file = parseViewPath(path)?.arg ?? '';
    ctx.setTitle('Table');
    readJson(file).then((raw) => {
      if (this.disposed) return;
      const data = parseTableJson(raw);
      ctx.setTitle(data.title ? `Table: ${data.title}` : 'Table');
      clear(this.element);
      this.view = new TableView(data, { name: data.title, onError: (m) => notifyError(m) });
      this.element.appendChild(this.view.element);
      this.view.layout();
    }).catch((e) => {
      if (this.disposed) return;
      clear(this.element);
      this.element.appendChild(h('div.fx-data-error', { role: 'alert' }, `Cannot read the table: ${errMessage(e)}`));
    });
  }

  onShow(): void { this.view?.layout(); }
  onHide(): void {}
  layout(): void { this.view?.layout(); }
  focus(): void { if (this.view) this.view.focusGrid(); else this.element.focus(); }
  isDirty(): boolean { return false; }

  dispose(): void {
    if (this.disposed) return;
    this.disposed = true;
    this.view?.dispose();
    this.element.remove();
  }
}
