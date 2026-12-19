import { registerCommand, registerEditor, registerView, type Editor, type EditorContext } from '../../api.ts';
import { DisposableStore, toDisposable, type Disposable } from '../../lib/disposable.ts';
import { h } from '../../lib/dom.ts';
import { lastFocusedEditor, onDidChangeWordAtCursor, wordAtCursor } from '../common/monaco.ts';
import { isViewPath, parseViewPath, viewPath } from '../common/view-paths.ts';
import { openPath, svc } from '../host.ts';
import { DocsView } from './docs-view.ts';
import { docsService } from './service.ts';

class DocsEditor implements Editor {
  readonly type = 'docs';
  readonly path: string;
  readonly element: HTMLElement;
  private readonly view: DocsView;

  constructor(path: string, ctx: EditorContext) {
    this.path = path;
    this.view = new DocsView({ wide: true, onTitle: (t) => ctx.setTitle(t) });
    this.element = h('div.fx-docs-editor-root', { style: 'height:100%' }, this.view.element);
    ctx.setTitle('Docs');
    const q = parseViewPath(path)?.arg ?? '';
    if (q) this.view.apply({ query: q, exact: true });
  }
  onShow(): void {}
  onHide(): void {}
  layout(): void {}
  focus(): void { this.view.focusSearch(); }
  isDirty(): boolean { return false; }
  dispose(): void { this.view.dispose(); this.element.remove(); }
}

/** Docs sidebar view, Docs editor tab, and the commands `docs.search` / `docs.lookup`. */
export function registerDocs(): Disposable {
  const store = new DisposableStore();

  store.add(registerView('sidebar', {
    id: 'scrub.docs', title: 'Docs', icon: 'book', order: 50,
    render(container) {
      const view = new DocsView();
      container.appendChild(view.element);
      return toDisposable(() => view.dispose());
    },
  }));

  store.add(registerEditor({
    id: 'scrub.docsPage', label: 'Documentation',
    match: (p) => (isViewPath(p, 'docs') ? 100 : 0),
    create: (p, ctx) => new DocsEditor(p, ctx),
  }));

  store.add(registerCommand('docs.search', () => docsService.reveal(null), {
    title: 'Docs: Search', category: 'Help', keywords: ['documentation', 'function', 'reference', 'math'],
  }));

  store.add(registerCommand('docs.lookup', (word?: unknown) => {
    const w = typeof word === 'string' && word ? word : wordAtCursor(lastFocusedEditor());
    docsService.reveal(w ? { query: w, exact: true } : null);
  }, { title: 'Docs: Look Up Word at Cursor', category: 'Help', keywords: ['help', 'f1', 'signature'] }));

  store.add(registerCommand('docs.openTab', (query?: unknown) => {
    void openPath(viewPath('docs', typeof query === 'string' ? query : ''), { preview: false });
  }, { title: 'Docs: Open in Editor Tab', category: 'Help' }));

  // Context key for the F1 binding: true when the word under the caret is something the catalog documents.
  const sub = onDidChangeWordAtCursor((w) => {
    const c = svc().catalog;
    const known = !!w && !!(c.fn(w) || c.constant(w) || c.keyword(w));
    svc().contextKeys.set('docWordUnderCursor', known);
  });
  store.add(sub);
  return store;
}
