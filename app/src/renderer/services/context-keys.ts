// Context keys feed keybinding `when` clauses and enablement. Focus-derived keys are refreshed from the DOM.

import { Emitter } from '../lib/disposable.ts';

export class ContextKeyService {
  private values = new Map<string, unknown>();
  readonly onDidChange = new Emitter<string>();

  set(key: string, value: unknown): void {
    if (this.values.get(key) === value) return;
    this.values.set(key, value);
    this.onDidChange.fire(key);
  }

  get(key: string): unknown {
    return this.values.get(key);
  }

  readonly lookup = (key: string): unknown => this.values.get(key);

  /** Derives focus keys from document.activeElement. Called on focusin/focusout. */
  refreshFocus(): void {
    const el = document.activeElement as HTMLElement | null;
    const inMonaco = !!el?.closest('.monaco-editor');
    const inTerminal = !!el?.closest('.terminal-instance');
    const inInput = !!el && (el.tagName === 'INPUT' || el.tagName === 'TEXTAREA' || el.isContentEditable) && !inMonaco;
    this.set('editorTextFocus', inMonaco);
    this.set('editorFocus', inMonaco || !!el?.closest('.editor-content'));
    this.set('terminalFocus', inTerminal);
    this.set('inputFocus', inInput);
    this.set('sidebarFocus', !!el?.closest('.sidebar'));
    this.set('panelFocus', !!el?.closest('.panel'));
  }

  install(): void {
    document.addEventListener('focusin', () => this.refreshFocus());
    document.addEventListener('focusout', () => queueMicrotask(() => this.refreshFocus()));
  }
}
