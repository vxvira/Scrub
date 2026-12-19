import { bus, registerCommand, registerEditor } from '../../api.ts';
import { DisposableStore, type Disposable } from '../../lib/disposable.ts';
import { basename } from '../../lib/paths.ts';
import { errMessage, writeText } from '../common/files.ts';
import { notifyError, openPath, svc } from '../host.ts';
import type { NbAction } from './keymap.ts';
import { newNotebookText } from './format.ts';
import { activeNotebook, createNotebookEditor } from './notebook-editor.ts';
import { sessions } from './sessions.ts';

function onActive(fn: (nb: NonNullable<ReturnType<typeof activeNotebook>>) => void): () => void {
  return () => {
    const nb = activeNotebook();
    if (nb) fn(nb);
    else svc().notifications.info('Open a notebook (.scrubnb) first.');
  };
}

/** Registers the `.scrubnb` editor, the notebook commands and the session tracking for the Variables view. */
export function registerNotebook(): Disposable {
  const store = new DisposableStore();

  store.add(registerEditor({
    id: 'scrub.notebook', label: 'Notebook',
    match: (p) => (/\.scrubnb$/i.test(p) ? 100 : 0),
    create: (p, ctx) => createNotebookEditor(p, ctx),
  }));

  store.add(bus.on('editor.activeChanged', (e) => { if (e.type === 'notebook') sessions.setActivePath(e.path); }));

  const act = (id: string, title: string, action: NbAction, keywords: string[] = []) =>
    store.add(registerCommand(id, onActive((nb) => nb.doAction(action)), { title, category: 'Notebook', keywords }));

  act('scrub.cell.run', 'Notebook: Run Cell', 'run', ['execute']);
  act('scrub.cell.runAdvance', 'Notebook: Run Cell and Select Next', 'runAdvance');
  act('notebook.runInsert', 'Notebook: Run Cell and Insert Below', 'runInsert');
  act('notebook.runAll', 'Notebook: Run All Cells', 'runAll', ['execute', 'everything']);
  act('notebook.interrupt', 'Notebook: Interrupt', 'interrupt', ['stop']);
  act('notebook.restart', 'Notebook: Restart Session', 'restart', ['reset', 'kernel']);
  act('notebook.clearOutput', 'Notebook: Clear Cell Output', 'clearOutput');
  act('notebook.insertAbove', 'Notebook: Insert Cell Above', 'insertAbove');
  act('notebook.insertBelow', 'Notebook: Insert Cell Below', 'insertBelow');
  act('notebook.deleteCell', 'Notebook: Delete Cell', 'delete');
  act('notebook.toMarkdown', 'Notebook: Change Cell to Markdown', 'toMarkdown');
  act('notebook.toCode', 'Notebook: Change Cell to Code', 'toCode');
  act('notebook.moveUp', 'Notebook: Move Cell Up', 'moveUp');
  act('notebook.moveDown', 'Notebook: Move Cell Down', 'moveDown');
  act('notebook.mergeBelow', 'Notebook: Merge Cell with Below', 'mergeBelow');
  act('notebook.undo', 'Notebook: Undo Cell Operation', 'undo');
  act('notebook.toggleOutput', 'Notebook: Collapse or Expand Output', 'toggleOutput');

  store.add(registerCommand('notebook.new', async () => {
    const base = svc().workspace.root ?? window.scrub.app.paths.documents;
    const sep = base.includes('\\') ? '\\' : '/';
    const target = await window.scrub.dialog.save({
      title: 'New Notebook', defaultPath: `${base}${sep}untitled.scrubnb`,
      filters: [{ name: 'Scrub notebook', extensions: ['scrubnb'] }],
    });
    if (!target) return;
    try {
      await writeText(target, newNotebookText());
    } catch (e) {
      notifyError(`Could not create ${basename(target)}: ${errMessage(e)}`);
      return;
    }
    await openPath(target, { preview: false });
  }, { title: 'Notebook: New Notebook', category: 'File', keywords: ['create', 'scrubnb'] }));

  return store;
}
