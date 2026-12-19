// What each command-mode action does to the notebook. Written against a small interface so the editor class stays
// about DOM and lifecycle; the structural logic here is the same for the keyboard, the toolbar and the cell buttons.

import type { CellData } from './format.ts';
import type { NbAction } from './keymap.ts';
import type { NotebookModel } from './model.ts';
import { planRun } from './queue.ts';
import type { NotebookRunner } from './runner.ts';

export interface ActionTarget {
  readonly model: NotebookModel;
  readonly runner: NotebookRunner;
  select(id: string, opts?: { reveal?: boolean }): void;
  /** Focus the editor of the cell (edit mode). */
  edit(id: string): void;
  /** Render a markdown cell (leave edit mode). */
  render(id: string): void;
  /** Back to command mode on the selected cell. */
  commandMode(): void;
}

/** Copied cells. Module level, so cells can be pasted into another notebook. */
let clipboard: CellData[] = [];

export function clipboardCells(): readonly CellData[] {
  return clipboard;
}

export function perform(t: ActionTarget, action: NbAction, id: string): void {
  const m = t.model;
  const i = m.indexOf(id);
  const cell = m.at(i);
  if (!cell) return;
  const selectAt = (idx: number) => { const c = m.at(Math.max(0, Math.min(m.length - 1, idx))); if (c) t.select(c.id, { reveal: true }); };
  const insertAt = (idx: number): string => {
    const c = m.insert(idx, 'code');
    t.select(c.id, { reveal: true });
    return c.id;
  };

  switch (action) {
    case 'edit':
      t.edit(id);
      break;
    case 'run':
      if (cell.type === 'markdown') t.render(id); else t.runner.run([id]);
      break;
    case 'runAdvance': {
      if (cell.type === 'markdown') t.render(id); else t.runner.run([id]);
      if (i === m.length - 1) insertAt(i + 1); else selectAt(i + 1);
      t.commandMode();
      break;
    }
    case 'runInsert': {
      if (cell.type === 'markdown') t.render(id); else t.runner.run([id]);
      const nid = insertAt(i + 1);
      t.edit(nid);
      break;
    }
    case 'runAll':
      t.runner.run(planRun(m.cells, 'all'));
      break;
    case 'insertAbove': insertAt(i); break;
    case 'insertBelow': insertAt(i + 1); break;
    case 'delete': {
      t.runner.forget(id);
      m.remove(id);
      if (m.length === 0) insertAt(0); else selectAt(Math.min(i, m.length - 1));
      break;
    }
    case 'toMarkdown': m.setType(id, 'markdown'); break;
    case 'toCode': m.setType(id, 'code'); break;
    case 'moveUp': m.move(id, -1); t.select(id, { reveal: true }); break;
    case 'moveDown': m.move(id, 1); t.select(id, { reveal: true }); break;
    case 'selectUp': selectAt(i - 1); break;
    case 'selectDown': selectAt(i + 1); break;
    case 'selectFirst': selectAt(0); break;
    case 'selectLast': selectAt(m.length - 1); break;
    case 'undo': {
      m.undo();
      if (m.length === 0) insertAt(0);
      break;
    }
    case 'copy': clipboard = [{ type: cell.type, source: cell.source }]; break;
    case 'cut': {
      clipboard = [{ type: cell.type, source: cell.source }];
      perform(t, 'delete', id);
      break;
    }
    case 'paste': {
      if (clipboard.length === 0) break;
      let at = i + 1;
      let last = id;
      for (const d of clipboard) last = m.insertCell(at++, d).id;
      t.select(last, { reveal: true });
      break;
    }
    case 'mergeBelow': {
      const merged = m.mergeWithNext(id);
      if (merged) t.select(merged.id, { reveal: true });
      break;
    }
    case 'toggleOutput': {
      const st = t.runner.state(id);
      st.collapsed = !st.collapsed;
      t.runner.onDidChangeCell.fire({ id, kind: 'status' });
      break;
    }
    case 'clearOutput': t.runner.clearCell(id); break;
    case 'interrupt': t.runner.interrupt(); break;
    case 'restart': void t.runner.restart().catch(() => undefined); break;
    default:
      break;
  }
}
