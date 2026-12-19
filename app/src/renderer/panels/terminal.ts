// Integrated terminals: xterm.js frontends for ptys owned by the sidecar (pty.open / pty.write / pty.resize / pty.close
// plus pty.data and pty.exit events). Multiple terminals, a tab list, split view, kill and rename.

import { Terminal } from '@xterm/xterm';
import { FitAddon } from '@xterm/addon-fit';
import { bus, registerCommand, registerView, services, type ViewContext } from '../api.ts';
import { DisposableStore } from '../lib/disposable.ts';
import { clear, h, icon, rafThrottle } from '../lib/dom.ts';
import { basename } from '../lib/paths.ts';
import { xtermTheme } from './terminal-theme.ts';

const SCROLLBACK = 5000;

interface Instance {
  id: string;
  title: string;
  customTitle: string | null;
  term: Terminal;
  fit: FitAddon;
  el: HTMLElement;
  /** Terminals that share a split group have the same group number. */
  group: number;
  exited: boolean;
  killed: boolean;
  store: DisposableStore;
  warnedWrite: boolean;
}

class TerminalManager {
  readonly element: HTMLElement;
  private stage: HTMLElement;
  private list: HTMLElement;
  private instances: Instance[] = [];
  private active: Instance | null = null;
  private nextNum = 1;
  private nextGroup = 1;
  private store = new DisposableStore();
  private ctx: ViewContext;
  private fitAll = rafThrottle(() => this.fitVisible());

  constructor(ctx: ViewContext) {
    this.ctx = ctx;
    this.stage = h('div.terminal-stage');
    this.list = h('div.terminal-list', { role: 'tablist', 'aria-label': 'Terminals' });
    this.element = h('div.terminal-view', null, this.stage, this.list);
    const ro = new ResizeObserver(() => this.fitAll());
    ro.observe(this.stage);
    this.store.addFn(() => ro.disconnect());
    this.store.add(services.rpc.on<{ id: string; data: string }>('pty.data', (e) => this.onData(e)));
    this.store.add(services.rpc.on<{ id: string; code: number }>('pty.exit', (e) => this.onExit(e)));
    this.store.add(bus.on('theme.changed', (e) => {
      const t = xtermTheme((e as { theme: Parameters<typeof xtermTheme>[0] }).theme);
      for (const i of this.instances) i.term.options.theme = t;
    }));
    this.store.add(bus.on('sidecar.restarted', () => {
      for (const i of this.instances) {
        if (i.exited) continue;
        i.exited = true;
        i.term.write('\r\n\x1b[33m[The scrub engine restarted; this terminal session ended. Open a new terminal.]\x1b[0m\r\n');
      }
    }));
    this.store.add(bus.on('config.changed', () => this.applyFont()));
    this.store.add(ctx.onDidShow(() => this.fitAll()));
    this.store.add(ctx.onDidResize(() => this.fitAll()));
    this.syncActions();
  }

  dispose(): void {
    for (const i of [...this.instances]) this.destroy(i, true);
    this.store.dispose();
  }

  get count(): number { return this.instances.length; }

  // ------------------------------------------------------------------------------------------

  private fontOptions(): { fontFamily: string; fontSize: number } {
    const fam = services.config.get<string>('ui.font', 'Cascadia Code');
    return {
      fontFamily: `'${fam}', Consolas, 'Courier New', monospace`,
      fontSize: Math.max(8, services.config.get<number>('ui.font_size', 14) - 1),
    };
  }

  private applyFont(): void {
    const f = this.fontOptions();
    for (const i of this.instances) { i.term.options.fontFamily = f.fontFamily; i.term.options.fontSize = f.fontSize; }
    this.fitAll();
  }

  async create(opts: { split?: boolean } = {}): Promise<void> {
    const group = opts.split && this.active ? this.active.group : this.nextGroup++;
    const num = this.nextNum++;
    const id = `term-${Date.now().toString(36)}-${num}`;
    const el = h('div.terminal-instance', { dataset: { terminal: id } });
    const font = this.fontOptions();
    const term = new Terminal({
      scrollback: SCROLLBACK, cursorBlink: true, allowProposedApi: false, convertEol: false,
      ...font, theme: xtermTheme(services.theme.current), rightClickSelectsWord: false,
    });
    const fit = new FitAddon();
    term.loadAddon(fit);
    const inst: Instance = {
      id, title: `terminal ${num}`, customTitle: null, term, fit, el, group, exited: false, killed: false,
      store: new DisposableStore(), warnedWrite: false,
    };
    this.instances.push(inst);
    this.active = inst;
    this.stage.appendChild(el);
    term.open(el);
    this.layoutStage();
    this.renderList();

    term.attachCustomKeyEventHandler((ev) => {
      if (ev.type !== 'keydown') return true;
      const k = ev.key.toLowerCase();
      if ((ev.ctrlKey || ev.metaKey) && k === 'c' && term.hasSelection() && !ev.shiftKey) { void navigator.clipboard.writeText(term.getSelection()); return false; }
      if (ev.ctrlKey && ev.shiftKey && k === 'c') { void navigator.clipboard.writeText(term.getSelection()); return false; }
      if (ev.ctrlKey && ev.shiftKey && k === 'v') { void navigator.clipboard.readText().then((t) => term.paste(t)).catch(() => undefined); return false; }
      return true;
    });
    inst.store.add(term.onData((data) => void this.write(inst, data)));
    inst.store.add(term.onResize(({ cols, rows }) => { void services.rpc.tryCall('pty.resize', { id, cols, rows }, { silent: true }); }));
    el.addEventListener('mousedown', () => { if (this.active !== inst) { this.active = inst; this.renderList(); } });

    // Fit once visible so the pty starts at the real size.
    try { fit.fit(); } catch { /* hidden panel: sized on show */ }
    const cols = term.cols || 80;
    const rows = term.rows || 24;
    try {
      const r = await services.rpc.call<{ pid: number; shell: string }>('pty.open', {
        id, cols, rows, ...(services.workspace.root ? { cwd: services.workspace.root } : {}),
      });
      if (!inst.customTitle) inst.title = basename(r.shell).replace(/\.exe$/i, '');
      this.renderList();
    } catch {
      inst.exited = true;
      term.write('\x1b[31mCould not start a terminal: the scrub engine did not open a pty. See the notification for details.\x1b[0m\r\n');
    }
    term.focus();
  }

  private async write(inst: Instance, data: string): Promise<void> {
    if (inst.exited) return;
    try {
      await services.rpc.call('pty.write', { id: inst.id, data }, { silent: true });
    } catch (e) {
      if (!inst.warnedWrite) {
        inst.warnedWrite = true;
        inst.term.write(`\r\n\x1b[31m[Cannot send input: ${(e as Error).message}]\x1b[0m\r\n`);
      }
    }
  }

  private onData(e: { id: string; data: string }): void {
    this.instances.find((i) => i.id === e.id)?.term.write(e.data);
  }

  private onExit(e: { id: string; code: number }): void {
    const inst = this.instances.find((i) => i.id === e.id);
    if (!inst || inst.exited) return;
    inst.exited = true;
    if (e.code === 0 || inst.killed) { this.destroy(inst, false); return; }
    inst.term.write(`\r\n\x1b[2m[Process exited with code ${e.code}]\x1b[0m\r\n`);
  }

  /** Terminates the active terminal's pty and removes it. */
  killActive(): void {
    if (this.active) this.kill(this.active);
  }

  kill(inst: Instance): void {
    inst.killed = true;
    if (!inst.exited) void services.rpc.tryCall('pty.close', { id: inst.id }, { silent: true });
    this.destroy(inst, false);
  }

  private destroy(inst: Instance, closing: boolean): void {
    const i = this.instances.indexOf(inst);
    if (i < 0) return;
    this.instances.splice(i, 1);
    if (closing && !inst.exited) void services.rpc.tryCall('pty.close', { id: inst.id }, { silent: true });
    inst.store.dispose();
    inst.term.dispose();
    inst.el.remove();
    if (this.active === inst) this.active = this.instances.find((x) => x.group === inst.group) ?? this.instances[Math.min(i, this.instances.length - 1)] ?? null;
    if (!closing) {
      this.layoutStage();
      this.renderList();
      if (this.instances.length === 0) services.layout.setPanelVisible(false);
      else this.active?.term.focus();
    }
  }

  clearActive(): void { this.active?.term.clear(); }

  focusActive(): void { this.active?.term.focus(); }

  /** Sends a line to the active terminal (used by "run in terminal" style commands). */
  sendText(text: string): void {
    if (this.active) void this.write(this.active, text);
  }

  // ------------------------------------------------------------------------------------------

  private layoutStage(): void {
    const group = this.active?.group;
    for (const i of this.instances) i.el.style.display = i.group === group ? '' : 'none';
    this.stage.classList.toggle('split', this.instances.filter((i) => i.group === group).length > 1);
    this.fitAll();
  }

  private fitVisible(): void {
    for (const i of this.instances) {
      if (i.el.style.display === 'none' || i.el.clientWidth === 0 || i.el.clientHeight === 0) continue;
      try { i.fit.fit(); } catch { /* not laid out yet */ }
    }
  }

  private renderList(): void {
    clear(this.list);
    this.list.style.display = this.instances.length > 1 ? '' : 'none';
    for (const inst of this.instances) {
      const selected = inst === this.active;
      const row = h('div.terminal-tab', { role: 'tab', 'aria-selected': String(selected), class: selected ? 'active' : '', title: inst.title },
        icon('terminal'),
        h('span.tt-title', null, inst.customTitle ?? inst.title),
        h('button.icon-btn', { title: 'Kill Terminal', 'aria-label': 'Kill Terminal', onclick: (e: MouseEvent) => { e.stopPropagation(); this.kill(inst); } }, icon('trash')));
      row.addEventListener('click', () => { this.active = inst; this.layoutStage(); this.renderList(); inst.term.focus(); });
      row.addEventListener('dblclick', () => this.rename(inst, row));
      this.list.appendChild(row);
    }
    this.layoutStage();
    this.syncActions();
    this.ctx.setBadge(this.instances.length > 1 ? this.instances.length : null);
  }

  rename(inst: Instance | null = this.active, row?: HTMLElement): void {
    if (!inst) return;
    const target = row ?? [...this.list.children].find((c) => c.querySelector('.tt-title')?.textContent === (inst.customTitle ?? inst.title)) as HTMLElement | undefined;
    const title = target?.querySelector('.tt-title');
    if (!title) {
      void services.quickInput.input({ prompt: 'Rename Terminal', value: inst.customTitle ?? inst.title }).then((v) => { if (v) { inst.customTitle = v; this.renderList(); } });
      return;
    }
    const input = h<HTMLInputElement>('input.tt-input', { type: 'text', value: inst.customTitle ?? inst.title, 'aria-label': 'Terminal name' });
    title.replaceWith(input);
    input.focus();
    input.select();
    let done = false;
    const finish = (save: boolean) => {
      if (done) return;
      done = true;
      if (save && input.value.trim()) inst.customTitle = input.value.trim();
      this.renderList();
    };
    input.addEventListener('keydown', (e) => { e.stopPropagation(); if (e.key === 'Enter') finish(true); else if (e.key === 'Escape') finish(false); });
    input.addEventListener('blur', () => finish(true));
  }

  private syncActions(): void {
    this.ctx.setActions([
      { icon: 'add', title: 'New Terminal', run: () => { void this.create(); } },
      { icon: 'split-horizontal', title: 'Split Terminal', run: () => { void this.create({ split: true }); } },
      { icon: 'trash', title: 'Kill Terminal', run: () => this.killActive() },
    ]);
  }
}

let manager: TerminalManager | null = null;

async function ensureManager(): Promise<TerminalManager> {
  if (!manager) services.layout.showPanelView('terminal', false);
  if (!manager) throw new Error('The terminal view did not start.');
  return manager;
}

export function activateTerminal(): void {
  registerView('panel', {
    id: 'terminal', title: 'Terminal', icon: 'terminal', order: 10,
    render(container: HTMLElement, ctx: ViewContext) {
      const m = new TerminalManager(ctx);
      manager = m;
      container.appendChild(m.element);
      void m.create();
      return { dispose() { m.dispose(); if (manager === m) manager = null; } };
    },
  });

  registerCommand('terminal.toggle', async () => {
    const layout = services.layout;
    if (layout.panelVisible && layout.activePanelView === 'terminal') { layout.setPanelVisible(false); return; }
    const first = manager === null;
    layout.showPanelView('terminal', true);
    if (!first && manager && manager.count === 0) await manager.create();
    manager?.focusActive();
  }, { title: 'Terminal: Toggle Terminal', category: 'Terminal' });
  registerCommand('terminal.new', async () => {
    const wasOpen = manager !== null;
    const m = await ensureManager();
    services.layout.showPanelView('terminal', true);
    if (wasOpen) await m.create();
  }, { title: 'Terminal: Create New Terminal', category: 'Terminal' });
  registerCommand('terminal.split', async () => { const m = await ensureManager(); services.layout.showPanelView('terminal', true); await m.create({ split: true }); }, { title: 'Terminal: Split Terminal', category: 'Terminal' });
  registerCommand('terminal.kill', async () => { (await ensureManager()).killActive(); }, { title: 'Terminal: Kill the Active Terminal', category: 'Terminal' });
  registerCommand('terminal.clear', async () => { (await ensureManager()).clearActive(); }, { title: 'Terminal: Clear', category: 'Terminal' });
  registerCommand('terminal.rename', async () => { (await ensureManager()).rename(); }, { title: 'Terminal: Rename...', category: 'Terminal' });
}
