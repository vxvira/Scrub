// Status bar: items on the left and right, ordered by priority (higher = closer to the window edge's start side).
// Text may contain codicons as $(name) or $(name~spin).

import { executeCommand } from '../api.ts';
import { toDisposable, type Disposable } from '../lib/disposable.ts';
import { clear, h, icon } from '../lib/dom.ts';

export interface StatusItemSpec {
  id: string;
  side: 'left' | 'right';
  /** Higher priority sits further left on the left side and further left on the right side too. */
  priority: number;
  text?: string;
  tooltip?: string;
  command?: string;
  args?: unknown;
  visible?: boolean;
  /** Tints the item: 'error' | 'warning' | 'prominent'. */
  tone?: 'error' | 'warning' | 'prominent' | null;
  ariaLabel?: string;
}

export interface StatusItemHandle extends Disposable {
  update(patch: Partial<Omit<StatusItemSpec, 'id' | 'side'>>): void;
  readonly element: HTMLElement;
}

interface Item {
  spec: StatusItemSpec;
  el: HTMLElement;
}

export function renderStatusText(text: string): DocumentFragment {
  const frag = document.createDocumentFragment();
  const re = /\$\(([\w-]+)(~spin)?\)/g;
  let last = 0;
  for (let m = re.exec(text); m; m = re.exec(text)) {
    if (m.index > last) frag.append(text.slice(last, m.index));
    frag.append(icon(m[1]!, m[2] ? 'codicon-modifier-spin' : ''));
    last = m.index + m[0].length;
  }
  if (last < text.length) frag.append(text.slice(last));
  return frag;
}

export class StatusBarService {
  private left!: HTMLElement;
  private right!: HTMLElement;
  private message!: HTMLElement;
  private items = new Map<string, Item>();

  mount(bar: HTMLElement): void {
    this.left = h('div.status-left');
    this.right = h('div.status-right');
    this.message = h('div.status-message');
    bar.append(this.left, this.message, this.right);
    this.message.style.display = 'none';
  }

  addItem(spec: StatusItemSpec): StatusItemHandle {
    const existing = this.items.get(spec.id);
    if (existing) existing.el.remove();
    const el = h(spec.command ? 'button.status-item' : 'div.status-item');
    const item: Item = { spec: { visible: true, ...spec }, el };
    this.items.set(spec.id, item);
    const click = () => { if (item.spec.command) void executeCommand(item.spec.command, ...(item.spec.args === undefined ? [] : [item.spec.args])).catch(() => undefined); };
    el.addEventListener('click', click);
    this.render(item);
    this.place(item);
    return {
      element: el,
      update: (patch) => {
        Object.assign(item.spec, patch);
        this.render(item);
        if (patch.priority !== undefined) this.place(item);
      },
      dispose: () => { el.remove(); if (this.items.get(spec.id) === item) this.items.delete(spec.id); },
    };
  }

  /** Temporarily replaces the left side with a message (chord hints, "Saved"). null restores. */
  setMessage(text: string | null, timeoutMs?: number): Disposable {
    if (text === null) {
      this.message.style.display = 'none';
      this.left.style.display = '';
      return toDisposable(() => undefined);
    }
    clear(this.message);
    this.message.appendChild(renderStatusText(text));
    this.message.style.display = '';
    this.left.style.display = 'none';
    let t: number | undefined;
    if (timeoutMs) t = window.setTimeout(() => this.setMessage(null), timeoutMs);
    return toDisposable(() => { if (t !== undefined) window.clearTimeout(t); this.setMessage(null); });
  }

  private render(item: Item): void {
    const s = item.spec;
    const el = item.el;
    clear(el);
    el.appendChild(renderStatusText(s.text ?? ''));
    el.title = s.tooltip ?? '';
    if (s.ariaLabel || s.tooltip) el.setAttribute('aria-label', s.ariaLabel ?? s.tooltip!);
    el.style.display = s.visible === false || !s.text ? 'none' : '';
    el.className = `status-item${s.command ? ' clickable' : ''}${s.tone ? ` tone-${s.tone}` : ''}`;
  }

  private place(item: Item): void {
    const host = item.spec.side === 'left' ? this.left : this.right;
    const peers = [...this.items.values()].filter((i) => i.spec.side === item.spec.side).sort((a, b) => b.spec.priority - a.spec.priority);
    const idx = peers.indexOf(item);
    const next = peers[idx + 1];
    if (next && next.el.parentElement === host) host.insertBefore(item.el, next.el);
    else host.appendChild(item.el);
  }
}
