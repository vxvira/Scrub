// Quick pick / input box (VS Code's quick input): one widget used by the command palette, quick open, go to line,
// theme picker, settings pickers and every "pick one" prompt.

import '../styles/quickinput.css';
import { services } from '../api.ts';
import { clear, h, highlighted, icon } from '../lib/dom.ts';
import { rankItems } from '../lib/fuzzy.ts';

export interface QuickItem {
  label: string;
  description?: string;
  detail?: string;
  icon?: string;
  keybinding?: string;
  /** A non-selectable group header (label only). */
  separator?: boolean;
  data?: unknown;
  labelPositions?: number[];
  descPositions?: number[];
}

export interface QuickPickOptions<T extends QuickItem> {
  placeholder?: string;
  initialValue?: string;
  /** Static list: fuzzy-filtered by what is typed when `provide` is absent; with `provide` the caller filters. */
  items?: T[];
  /** Produces the list for the current text (already ranked). Called on every keystroke. */
  provide?(value: string, token: { cancelled: boolean }): T[] | Promise<T[]>;
  /** Item to pre-select (by label). */
  activeLabel?: string;
  /** Fires when the highlighted item changes (live preview) with undefined for an empty list. */
  onActive?(item: T | undefined): void;
  /** Fires on cancel (Esc/blur), before the promise resolves. */
  onCancel?(): void;
  /** Called with the final text and the picked item: lets prefix modes (">" commands) hand results back. */
  onAccept?(item: T | undefined, value: string): void;
  emptyText?: string;
  /** Accept with no matching item (returns undefined item, value in `onAccept`). */
  acceptRaw?: boolean;
  /** Select all text of the initial value. */
  selectInitial?: boolean;
}

export interface QuickInputOptions {
  prompt?: string;
  placeholder?: string;
  value?: string;
  /** Return an error message to block acceptance, or null/undefined when valid. */
  validate?(value: string): string | null | undefined;
  /** Live callback (go to line preview). */
  onValue?(value: string): void;
  selectStart?: number;
  selectEnd?: number;
  password?: boolean;
}

const ROW_H = 22;
const MAX_ROWS = 10;

/** A static list typed against: fuzzy-ranked by label (and description) with the matched letters marked. Empty text keeps the list. */
function filterStatic<T extends QuickItem>(items: readonly T[], query: string): T[] {
  if (!query.trim()) return [...items];
  const rows = items.filter((it) => !it.separator);
  return rankItems(query, rows, (it) => it.label, (it) => it.description ?? '').map((r) => ({ ...r.item, labelPositions: r.labelPositions, descPositions: r.descPositions }));
}

interface Session {
  close(value: unknown): void;
}

export class QuickInputService {
  private root: HTMLElement | null = null;
  private session: Session | null = null;

  isOpen(): boolean {
    return this.session !== null;
  }

  hide(): void {
    this.session?.close(undefined);
  }

  pick<T extends QuickItem>(o: QuickPickOptions<T>): Promise<T | undefined> {
    this.hide();
    return new Promise<T | undefined>((resolve) => {
      const previous = document.activeElement as HTMLElement | null;
      const input = h<HTMLInputElement>('input.qi-input', { type: 'text', placeholder: o.placeholder ?? '', spellcheck: 'false', autocomplete: 'off', 'aria-label': o.placeholder ?? 'Quick pick', role: 'combobox' });
      const list = h('div.qi-list', { role: 'listbox' });
      const empty = h('div.qi-empty');
      const box = this.mount(h('div.qi-input-row', null, input), list, empty);
      let items: T[] = [];
      let active = -1;
      let token = { cancelled: false };
      let closed = false;
      let seq = 0;

      const selectable = (i: number) => !!items[i] && !items[i]!.separator;
      const firstSelectable = (from: number, step: 1 | -1) => {
        for (let k = 0, i = from; k < items.length; k++, i += step) {
          if (i < 0) i = items.length - 1;
          if (i >= items.length) i = 0;
          if (selectable(i)) return i;
        }
        return -1;
      };

      const renderRow = (it: T, i: number): HTMLElement => {
        if (it.separator) return h('div.qi-sep', null, it.label);
        const row = h(`div.qi-row${i === active ? '.active' : ''}`, { role: 'option', 'aria-selected': i === active ? 'true' : 'false', dataset: { i: String(i) } },
          it.icon ? h('span.qi-icon', null, icon(it.icon)) : null,
          h('span.qi-label', null, it.labelPositions?.length ? highlighted(it.label, it.labelPositions) : it.label),
          it.description ? h('span.qi-desc', null, it.descPositions?.length ? highlighted(it.description, it.descPositions) : it.description) : null,
          it.keybinding ? h('span.qi-key', null, it.keybinding) : null);
        if (it.detail) row.appendChild(h('div.qi-detail', null, it.detail));
        return row;
      };

      const render = () => {
        clear(list);
        items.forEach((it, i) => list.appendChild(renderRow(it, i)));
        empty.textContent = items.length === 0 ? (o.emptyText ?? 'No results') : '';
        list.style.maxHeight = `${MAX_ROWS * ROW_H + 4}px`;
        list.style.display = items.length === 0 ? 'none' : '';
        scrollActive();
      };

      const scrollActive = () => {
        const row = list.querySelector<HTMLElement>(`.qi-row[data-i="${active}"]`);
        row?.scrollIntoView({ block: 'nearest' });
      };

      const setActive = (i: number, fire = true) => {
        active = i;
        list.querySelectorAll('.qi-row.active').forEach((r) => { r.classList.remove('active'); r.setAttribute('aria-selected', 'false'); });
        const row = list.querySelector<HTMLElement>(`.qi-row[data-i="${i}"]`);
        row?.classList.add('active');
        row?.setAttribute('aria-selected', 'true');
        scrollActive();
        if (fire) o.onActive?.(items[i] as T | undefined);
      };

      const refresh = async (value: string) => {
        token.cancelled = true;
        token = { cancelled: false };
        const mine = token;
        const my = ++seq;
        let next: T[];
        try {
          next = o.provide ? await o.provide(value, mine) : filterStatic(o.items ?? [], value);
        } catch (e) {
          services.notifications.error(`Quick pick failed: ${(e as Error).message}`);
          next = [];
        }
        if (mine.cancelled || my !== seq || closed) return;
        items = next;
        const want = o.activeLabel && value === (o.initialValue ?? '') ? items.findIndex((x) => x.label === o.activeLabel) : -1;
        active = want >= 0 ? want : firstSelectable(0, 1);
        render();
        o.onActive?.(items[active] as T | undefined);
      };

      const close = (value: T | undefined, accepted: boolean) => {
        if (closed) return;
        closed = true;
        token.cancelled = true;
        this.unmount(box);
        services.contextKeys.set('inQuickOpen', false);
        this.session = null;
        if (!accepted) o.onCancel?.();
        else o.onAccept?.(value, input.value);
        resolve(value);
        if (!accepted || !value) previous?.focus?.();
      };
      this.session = { close: (v) => close(v as T | undefined, false) };
      services.contextKeys.set('inQuickOpen', true);

      input.addEventListener('input', () => void refresh(input.value));
      input.addEventListener('keydown', (e) => {
        switch (e.key) {
          case 'ArrowDown': e.preventDefault(); if (items.length) setActive(firstSelectable(active + 1, 1)); break;
          case 'ArrowUp': e.preventDefault(); if (items.length) setActive(firstSelectable(active - 1, -1)); break;
          case 'PageDown': e.preventDefault(); if (items.length) setActive(Math.min(items.length - 1, Math.max(0, active) + MAX_ROWS)); break;
          case 'PageUp': e.preventDefault(); if (items.length) setActive(Math.max(0, active - MAX_ROWS)); break;
          case 'Enter': {
            e.preventDefault();
            const it = selectable(active) ? items[active] : undefined;
            if (it) close(it, true);
            else if (o.acceptRaw) close(undefined, true);
            break;
          }
          case 'Escape': e.preventDefault(); e.stopPropagation(); close(undefined, false); break;
          case 'Tab': e.preventDefault(); break;
        }
      });
      list.addEventListener('mousemove', (e) => {
        const row = (e.target as HTMLElement).closest<HTMLElement>('.qi-row');
        if (row) { const i = Number(row.dataset.i); if (i !== active) setActive(i); }
      });
      list.addEventListener('mousedown', (e) => e.preventDefault()); // keep focus in the input
      list.addEventListener('click', (e) => {
        const row = (e.target as HTMLElement).closest<HTMLElement>('.qi-row');
        if (row) close(items[Number(row.dataset.i)], true);
      });
      input.addEventListener('blur', () => window.setTimeout(() => { if (!closed && !this.root?.contains(document.activeElement)) close(undefined, false); }, 80));

      input.value = o.initialValue ?? '';
      input.focus();
      if (o.selectInitial) input.select();
      void refresh(input.value);
    });
  }

  input(o: QuickInputOptions): Promise<string | undefined> {
    this.hide();
    return new Promise<string | undefined>((resolve) => {
      const previous = document.activeElement as HTMLElement | null;
      const input = h<HTMLInputElement>('input.qi-input', { type: o.password ? 'password' : 'text', placeholder: o.placeholder ?? '', spellcheck: 'false', autocomplete: 'off', 'aria-label': o.prompt ?? o.placeholder ?? 'Input' });
      const msg = h('div.qi-message');
      const rows: HTMLElement[] = [];
      if (o.prompt) rows.push(h('div.qi-prompt', null, o.prompt));
      rows.push(h('div.qi-input-row', null, input), msg);
      const box = this.mount(...rows);
      let closed = false;
      const finish = (v: string | undefined) => {
        if (closed) return;
        closed = true;
        this.unmount(box);
        services.contextKeys.set('inQuickOpen', false);
        this.session = null;
        resolve(v);
        previous?.focus?.();
      };
      this.session = { close: () => finish(undefined) };
      services.contextKeys.set('inQuickOpen', true);
      const check = () => {
        const err = o.validate?.(input.value);
        msg.textContent = err ?? '';
        msg.classList.toggle('error', !!err);
        input.classList.toggle('invalid', !!err);
        return !err;
      };
      input.addEventListener('input', () => { check(); o.onValue?.(input.value); });
      input.addEventListener('keydown', (e) => {
        if (e.key === 'Enter') { e.preventDefault(); if (check()) finish(input.value); }
        else if (e.key === 'Escape') { e.preventDefault(); e.stopPropagation(); finish(undefined); }
      });
      input.addEventListener('blur', () => window.setTimeout(() => { if (!closed && !this.root?.contains(document.activeElement)) finish(undefined); }, 80));
      input.value = o.value ?? '';
      input.focus();
      if (o.selectStart !== undefined) input.setSelectionRange(o.selectStart, o.selectEnd ?? o.selectStart);
      else input.select();
      if (input.value) check();
    });
  }

  // ------------------------------------------------------------------------------------------

  private mount(...children: HTMLElement[]): HTMLElement {
    const box = h('div.quick-input', { role: 'dialog' }, ...children);
    this.root = box;
    document.body.appendChild(box);
    return box;
  }

  private unmount(box: HTMLElement): void {
    box.remove();
    if (this.root === box) this.root = null;
  }
}
