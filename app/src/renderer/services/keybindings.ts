// Global keyboard handling: default bindings + `config.load().keybindings`, chords and `when` clauses.
// Bindings marked `native` are left to the browser/Monaco. Everything else is intercepted in the capture phase so
// workbench shortcuts (Ctrl+P, Ctrl+S, F5 ...) win over Monaco's own keymap.

import { DEFAULT_KEYBINDINGS } from '../../shared/default-keybindings.ts';
import { executeCommand, hasCommand, services } from '../api.ts';
import {
  bindingsFor, formatStrokes, mergeBindings, resolveStroke, strokeFromEvent,
  type Binding, type BindingDef, type Stroke,
} from '../lib/keybinding-core.ts';

const CHORD_TIMEOUT_MS = 5000;

export class KeybindingService {
  private bindings: Binding[] = [];
  private pending: Stroke[] = [];
  private pendingTimer: number | undefined;
  private readonly isMac: boolean;

  constructor(isMac: boolean) {
    this.isMac = isMac;
  }

  install(): void {
    window.addEventListener('keydown', (e) => this.onKeyDown(e), true);
    this.reload();
    services.config.onDidChange.event(() => this.reload());
  }

  reload(): void {
    const user: BindingDef[] = services.config.data?.keybindings ?? [];
    const r = mergeBindings(DEFAULT_KEYBINDINGS, user, this.isMac);
    this.bindings = r.bindings;
    for (const err of r.errors) console.warn('[scrub] keybindings:', err);
  }

  /** Display label of the first binding for a command ("Ctrl+Shift+P"), or ''. */
  labelFor(command: string): string {
    const b = bindingsFor(this.bindings, command)[0];
    return b ? formatStrokes(b.strokes, this.isMac) : '';
  }

  all(): Binding[] {
    return [...this.bindings];
  }

  private clearPending(): void {
    this.pending = [];
    if (this.pendingTimer !== undefined) { window.clearTimeout(this.pendingTimer); this.pendingTimer = undefined; }
    services.statusBar?.setMessage(null);
  }

  private onKeyDown(e: KeyboardEvent): void {
    if (e.defaultPrevented && this.pending.length === 0) return;
    const stroke = strokeFromEvent(e);
    if (!stroke) return;
    // Plain typing never resolves to a command: bindings need a modifier or be a function/special key.
    const special = stroke.ctrl || stroke.alt || stroke.meta || stroke.key.length > 1;
    if (!special && this.pending.length === 0) return;
    if (services.dialogs?.isOpen()) return;

    const r = resolveStroke(this.bindings, this.pending, stroke, services.contextKeys.lookup);
    if (r.kind === 'pending') {
      e.preventDefault();
      e.stopPropagation();
      this.pending.push(stroke);
      services.statusBar?.setMessage(`(${formatStrokes(this.pending, this.isMac)}) was pressed. Waiting for second key of chord...`);
      window.clearTimeout(this.pendingTimer);
      this.pendingTimer = window.setTimeout(() => this.clearPending(), CHORD_TIMEOUT_MS);
      return;
    }
    const hadPending = this.pending.length > 0;
    this.clearPending();
    if (r.kind === 'none') {
      if (hadPending) { e.preventDefault(); e.stopPropagation(); }
      return;
    }
    const b = r.binding;
    if (!hasCommand(b.command)) return; // not (yet) available: let the key through
    e.preventDefault();
    e.stopPropagation();
    void executeCommand(b.command, ...(b.args === undefined ? [] : [b.args])).catch(() => undefined);
  }
}
