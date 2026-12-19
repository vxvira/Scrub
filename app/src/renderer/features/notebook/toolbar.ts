// Notebook toolbar: run controls, kernel state and the summary of the last run.

import type { Disposable } from '../../lib/disposable.ts';
import { clear, h } from '../../lib/dom.ts';
import { button, fmtMs } from '../common/ui.ts';
import type { Kernel } from './runner.ts';
import { fromCache, type DoneInfo } from './outputs-model.ts';

export interface ToolbarActions {
  runAll(): void;
  runAbove(): void;
  runBelow(): void;
  stop(): void;
  restart(): void;
  clearOutputs(): void;
  addCell(type: 'code' | 'markdown'): void;
  toggleHelp(): void;
  save(): void;
}

export interface ToolbarState {
  kernel: Kernel;
  busy: boolean;
  last: DoneInfo | null;
  dirty: boolean;
}

export class NotebookToolbar implements Disposable {
  readonly element: HTMLElement;
  private readonly stop: HTMLButtonElement;
  private readonly status: HTMLElement;

  constructor(a: ToolbarActions) {
    this.stop = button({ icon: 'debug-stop', label: 'Stop', title: 'Interrupt the running cell and clear the queue (I I)', onclick: () => a.stop(), disabled: true });
    this.status = h('div.nb-status', { role: 'status', 'aria-live': 'polite' });
    this.element = h('div.fx-toolbar.nb-toolbar', { role: 'toolbar', 'aria-label': 'Notebook' },
      button({ icon: 'run-all', label: 'Run all', title: 'Run every code cell in order', primary: true, onclick: () => a.runAll() }),
      button({ icon: 'run-above', title: 'Run the cells above the selected one', onclick: () => a.runAbove() }),
      button({ icon: 'run-below', title: 'Run the selected cell and the cells below it', onclick: () => a.runBelow() }),
      this.stop,
      button({ icon: 'debug-restart', label: 'Restart', title: 'Restart the session: variables and loaded data are dropped (0 0)', onclick: () => a.restart() }),
      button({ icon: 'clear-all', title: 'Clear all outputs', onclick: () => a.clearOutputs() }),
      h('span.fx-sep'),
      button({ icon: 'add', label: 'Code', title: 'Add a code cell below', onclick: () => a.addCell('code') }),
      button({ icon: 'add', label: 'Markdown', title: 'Add a markdown cell below', onclick: () => a.addCell('markdown') }),
      h('span.fx-spacer'),
      this.status,
      button({ icon: 'keyboard', title: 'Keyboard shortcuts', onclick: () => a.toggleHelp() }));
  }

  update(s: ToolbarState): void {
    this.stop.disabled = !s.busy;
    clear(this.status);
    const kernel = s.kernel === 'restarting' ? 'Restarting' : s.busy ? 'Running' : 'Idle';
    this.status.append(h('span.nb-kernel', { class: s.busy ? 'busy' : '' }, `Session: ${kernel}`));
    if (s.last) {
      const d = s.last;
      this.status.append(h('span.fx-muted', null, `${d.ok ? 'Last run' : 'Last run failed'}: ${fmtMs(d.ms.total)}`));
      if (fromCache(d)) this.status.append(h('span.fx-badge.ok', { title: 'The last run came entirely from the cache' }, 'cached'));
    }
    if (s.dirty) this.status.append(h('span.fx-muted', null, 'Unsaved'));
  }

  dispose(): void {
    this.element.remove();
  }
}
