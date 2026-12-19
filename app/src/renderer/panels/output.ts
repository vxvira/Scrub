// Output panel: named channels ("Run", "Scrub Engine") backed by capped LogModels.

import { registerView, services, type ViewContext } from '../api.ts';
import { Emitter } from '../lib/disposable.ts';
import { clear, h } from '../lib/dom.ts';
import { LogModel, LogView, type LogKind } from '../workbench/log-view.ts';

export class OutputChannel {
  readonly model = new LogModel(2 * 1024 * 1024);
  readonly name: string;
  private readonly svc: OutputService;

  constructor(name: string, svc: OutputService) {
    this.name = name;
    this.svc = svc;
  }

  append(text: string, kind: LogKind = 'stdout'): void { this.model.append(text, kind); }
  appendLine(text: string, kind: LogKind = 'info'): void { this.model.appendLine(text, kind); }
  clear(): void { this.model.clear(); }
  /** Brings the Output panel to the front on this channel. */
  show(): void { this.svc.show(this.name); }
}

export class OutputService {
  private channels = new Map<string, OutputChannel>();
  readonly onDidChangeChannels = new Emitter<void>();
  readonly onDidSelect = new Emitter<string>();
  selected = 'Run';

  channel(name: string): OutputChannel {
    let c = this.channels.get(name);
    if (!c) {
      c = new OutputChannel(name, this);
      this.channels.set(name, c);
      this.onDidChangeChannels.fire();
    }
    return c;
  }

  names(): string[] {
    return [...this.channels.keys()];
  }

  show(name: string): void {
    this.selected = name;
    this.onDidSelect.fire(name);
    services.layout.showPanelView('output');
  }
}

export function activateOutput(): void {
  registerView('panel', {
    id: 'output',
    title: 'Output',
    icon: 'output',
    order: 20,
    render(container: HTMLElement, ctx: ViewContext) {
      const out = services.output;
      const select = h<HTMLSelectElement>('select.output-channel', { 'aria-label': 'Output channel' });
      const view = new LogView({
        onLocation: (path, line, col) => {
          const abs = /^([A-Za-z]:|\/|\\\\)/.test(path) ? path : services.workspace.root ? services.workspace.resolve(path.replace(/\\/g, '/')) : path;
          void services.editors.openFile(abs, { line, col, preview: false });
        },
      });
      const bar = h('div.output-bar', null, select);
      container.append(bar, view.element);
      container.classList.add('output-view');

      const fillSelect = () => {
        clear(select);
        for (const n of out.names()) select.appendChild(h<HTMLOptionElement>('option', { value: n, ...(n === out.selected ? { selected: true } : {}) }, n));
      };
      const select1 = () => {
        const c = out.channel(out.selected);
        select.value = out.selected;
        view.attach(c.model);
      };
      select.addEventListener('change', () => { out.selected = select.value; select1(); });
      fillSelect();
      select1();
      ctx.store.add(out.onDidChangeChannels.event(() => { fillSelect(); select.value = out.selected; }));
      ctx.store.add(out.onDidSelect.event(() => { fillSelect(); select1(); }));
      ctx.store.add(ctx.onDidShow(() => view.layout()));
      ctx.store.add(ctx.onDidResize(() => view.layout()));
      ctx.setActions([
        { icon: 'clear-all', title: 'Clear Output', run: () => out.channel(out.selected).clear() },
      ]);
      return { dispose: () => view.dispose() };
    },
  });
}
