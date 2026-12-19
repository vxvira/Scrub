// Modal confirmation dialogs (unsaved changes, deletes). Focus is trapped; Enter accepts the primary button, Esc cancels.

import '../styles/dialogs.css';
import { h, icon } from '../lib/dom.ts';
import { services } from '../api.ts';

export interface DialogButton<T> {
  label: string;
  value: T;
  primary?: boolean;
  danger?: boolean;
}

export interface ConfirmOptions<T> {
  title: string;
  message: string;
  detail?: string;
  buttons: DialogButton<T>[];
  /** Returned for Esc / clicking outside. */
  cancelValue: T;
  severity?: 'info' | 'warning' | 'error';
}

export class DialogService {
  private open = false;

  confirm<T>(o: ConfirmOptions<T>): Promise<T> {
    return new Promise<T>((resolve) => {
      const previous = document.activeElement as HTMLElement | null;
      const finish = (v: T) => {
        overlay.remove();
        this.open = false;
        services.contextKeys?.set('inDialog', false);
        previous?.focus?.();
        resolve(v);
      };
      const buttons = o.buttons.map((b) => h<HTMLButtonElement>(`button.btn${b.primary ? '.primary' : ''}${b.danger ? '.danger' : ''}`, { onclick: () => finish(b.value) }, b.label));
      const dlg = h('div.dialog', { role: 'alertdialog', 'aria-modal': 'true', 'aria-label': o.title },
        h('div.dialog-head', null, icon(o.severity === 'error' ? 'error' : o.severity === 'info' ? 'info' : 'warning'), h('span', null, o.title)),
        h('div.dialog-body', null, h('div.dialog-message', null, o.message), o.detail ? h('div.dialog-detail', null, o.detail) : null),
        h('div.dialog-buttons', null, buttons));
      const overlay = h('div.dialog-overlay', { onmousedown: (e: MouseEvent) => { if (e.target === overlay) finish(o.cancelValue); } }, dlg);
      overlay.addEventListener('keydown', (e: KeyboardEvent) => {
        if (e.key === 'Escape') { e.preventDefault(); e.stopPropagation(); finish(o.cancelValue); return; }
        if (e.key === 'Tab') {
          const items = [...dlg.querySelectorAll<HTMLElement>('button')];
          const i = items.indexOf(document.activeElement as HTMLElement);
          e.preventDefault();
          const next = e.shiftKey ? (i <= 0 ? items.length - 1 : i - 1) : (i + 1) % items.length;
          items[next]?.focus();
        }
      });
      this.open = true;
      services.contextKeys?.set('inDialog', true);
      document.body.appendChild(overlay);
      const primary = buttons[o.buttons.findIndex((b) => b.primary)] ?? buttons[0];
      primary?.focus();
    });
  }

  isOpen(): boolean {
    return this.open;
  }

  /** "Do you want to save the changes to X?" */
  async promptSave(names: string[]): Promise<'save' | 'discard' | 'cancel'> {
    const one = names.length === 1;
    return this.confirm<'save' | 'discard' | 'cancel'>({
      title: 'Unsaved changes',
      message: one ? `Do you want to save the changes you made to ${names[0]}?` : `Do you want to save the changes to these ${names.length} files?`,
      detail: one ? "Your changes will be lost if you don't save them." : names.slice(0, 12).join('\n') + (names.length > 12 ? `\n... and ${names.length - 12} more` : ''),
      buttons: [
        { label: 'Save', value: 'save', primary: true },
        { label: "Don't Save", value: 'discard' },
        { label: 'Cancel', value: 'cancel' },
      ],
      cancelValue: 'cancel',
    });
  }

  async confirmDelete(name: string, isFolder: boolean, trash: boolean): Promise<boolean> {
    return this.confirm<boolean>({
      title: 'Delete',
      message: `Are you sure you want to delete "${name}"${isFolder ? ' and its contents' : ''}?`,
      detail: trash ? 'You can restore it from the Recycle Bin / Trash.' : 'This action is irreversible.',
      buttons: [{ label: trash ? 'Move to Trash' : 'Delete', value: true, primary: true, danger: true }, { label: 'Cancel', value: false }],
      cancelValue: false,
    });
  }
}
