// Base class for read-only "page" editors (Welcome, Settings ...): a scrollable element, never dirty.

import type { Editor, EditorContext } from '../api.ts';
import { DisposableStore } from '../lib/disposable.ts';
import { h } from '../lib/dom.ts';

export abstract class PageEditor implements Editor {
  abstract readonly type: string;
  readonly path: string;
  readonly element: HTMLElement;
  protected readonly ctx: EditorContext;
  protected readonly store = new DisposableStore();
  protected readonly body: HTMLElement;

  constructor(path: string, ctx: EditorContext, className: string) {
    this.path = path;
    this.ctx = ctx;
    this.body = h('div.page-body');
    this.element = h(`div.page-editor.${className}`, { tabindex: '-1' }, this.body);
  }

  onShow(): void {}
  onHide(): void {}
  layout(_width: number, _height: number): void {}
  focus(): void { this.element.focus(); }
  isDirty(): boolean { return false; }
  dispose(): void { this.store.dispose(); }
}
