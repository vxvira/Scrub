// Command mode keys of the notebook (Jupyter-like). Pure: key event in, action out.

export type NbAction =
  | 'edit' | 'run' | 'runAdvance' | 'runInsert'
  | 'insertAbove' | 'insertBelow' | 'delete' | 'toMarkdown' | 'toCode'
  | 'moveUp' | 'moveDown' | 'selectUp' | 'selectDown' | 'selectFirst' | 'selectLast'
  | 'undo' | 'copy' | 'cut' | 'paste' | 'mergeBelow' | 'toggleOutput'
  | 'interrupt' | 'restart' | 'clearOutput' | 'runAll';

export interface KeyLike {
  key: string;
  ctrlKey?: boolean;
  shiftKey?: boolean;
  altKey?: boolean;
  metaKey?: boolean;
}

export const SEQUENCE_MS = 1000;

/** Chord table, for the help text. */
export const COMMAND_MODE_HELP: Array<[string, string]> = [
  ['Enter', 'edit the cell'], ['Esc', 'leave the editor (command mode)'],
  ['Shift+Enter', 'run the cell and select the next'], ['Ctrl+Enter', 'run the cell'], ['Alt+Enter', 'run the cell and insert one below'],
  ['A / B', 'insert a cell above / below'], ['D D', 'delete the cell'], ['M / Y', 'change to markdown / code'],
  ['Up, K / Down, J', 'select the previous / next cell'], ['Alt+Up / Alt+Down', 'move the cell'],
  ['C / X / V', 'copy / cut / paste the cell'], ['Shift+M', 'merge with the cell below'], ['Z', 'undo a cell operation'],
  ['O', 'collapse or expand the output'], ['I I', 'interrupt the run'], ['0 0', 'restart the session'],
];

export class CommandModeKeys {
  private pending: { key: string; at: number } | null = null;

  /** Returns the action for a key press in command mode, or null when the key is not bound. */
  handle(ev: KeyLike, now = Date.now()): NbAction | null {
    const key = ev.key;
    const ctrl = !!(ev.ctrlKey || ev.metaKey);
    const shift = !!ev.shiftKey;
    const alt = !!ev.altKey;

    if (key === 'Enter') {
      this.pending = null;
      if (ctrl) return 'run';
      if (shift) return 'runAdvance';
      if (alt) return 'runInsert';
      return 'edit';
    }
    if (ctrl) { this.pending = null; return null; } // leave Ctrl+C, Ctrl+A ... to the browser

    if (alt) {
      this.pending = null;
      if (key === 'ArrowUp') return 'moveUp';
      if (key === 'ArrowDown') return 'moveDown';
      return null;
    }

    const k = key.length === 1 ? key.toLowerCase() : key;
    if (shift && k === 'm') { this.pending = null; return 'mergeBelow'; }
    if (shift && key !== 'ArrowUp' && key !== 'ArrowDown') { this.pending = null; return null; }

    // two-key sequences
    if (k === 'd' || k === 'i' || k === '0') {
      const p = this.pending;
      if (p && p.key === k && now - p.at <= SEQUENCE_MS) {
        this.pending = null;
        return k === 'd' ? 'delete' : k === 'i' ? 'interrupt' : 'restart';
      }
      this.pending = { key: k, at: now };
      return null;
    }
    this.pending = null;

    switch (k) {
      case 'ArrowUp': case 'k': return 'selectUp';
      case 'ArrowDown': case 'j': return 'selectDown';
      case 'Home': return 'selectFirst';
      case 'End': return 'selectLast';
      case 'a': return 'insertAbove';
      case 'b': return 'insertBelow';
      case 'm': return 'toMarkdown';
      case 'y': return 'toCode';
      case 'z': return 'undo';
      case 'c': return 'copy';
      case 'x': return 'cut';
      case 'v': return 'paste';
      case 'o': return 'toggleOutput';
      default: return null;
    }
  }

  reset(): void {
    this.pending = null;
  }
}
