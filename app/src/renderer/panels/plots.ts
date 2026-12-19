// Plots panel: structured outputs of the latest run (plots, tables, values), drawn by registered output renderers.
// Without a renderer for a kind a plain card is shown, and it upgrades itself when a renderer registers later.

import {
  bus, getOutputRenderer, onDidChangeOutputRenderers, registerCommand, registerView, services,
  type Disposable, type OutputRenderContext, type RunOutput, type ViewContext,
} from '../api.ts';
import { Emitter } from '../lib/disposable.ts';
import { clear, h, icon } from '../lib/dom.ts';
import { basename } from '../lib/paths.ts';

const MAX_CARDS = 40;

interface Card {
  runId: string;
  output: RunOutput;
  el: HTMLElement;
  body: HTMLElement;
  rendered: Disposable | undefined;
  usedRenderer: boolean;
  resize: Emitter<{ width: number; height: number }>;
  observer: ResizeObserver;
}

function titleOf(o: RunOutput): string {
  return o.title ?? o.name ?? (o.file ? basename(o.file) : o.kind);
}

export function activatePlots(): void {
  let clearAll: (() => void) | null = null;

  registerView('panel', {
    id: 'plots', title: 'Plots', icon: 'graph', order: 40, eager: true, fallback: true,
    render(container: HTMLElement, ctx: ViewContext) {
      const cards: Card[] = [];
      const empty = h('div.panel-empty', null, 'Run a script that plots or shows a table, and the results appear here.');
      const grid = h('div.plots-grid');
      container.classList.add('plots');
      container.append(empty, grid);

      const renderCtx = (c: Card): OutputRenderContext => ({
        runId: c.runId,
        theme: services.theme.current,
        onDidChangeTheme: (fn) => services.theme.onDidChange.event(fn),
        onDidResize: c.resize.event,
      });

      const draw = (c: Card) => {
        c.rendered?.dispose();
        c.rendered = undefined;
        clear(c.body);
        const renderer = getOutputRenderer(c.output.kind);
        c.usedRenderer = !!renderer;
        if (renderer) {
          try {
            c.rendered = renderer(c.output, c.body, renderCtx(c)) || undefined;
            return;
          } catch (e) {
            c.body.appendChild(h('div.plot-error', null, `The ${c.output.kind} renderer failed: ${(e as Error).message}`));
            console.error('[scrub] output renderer failed', e);
            return;
          }
        }
        const o = c.output;
        if (o.kind === 'value') {
          c.body.appendChild(h('pre.plot-value', null, `${o.name ?? ''}${o.name ? ' = ' : ''}${o.text ?? ''}`));
          return;
        }
        const dims = o.rows !== undefined ? `${o.rows} rows x ${o.cols ?? '?'} columns` : '';
        c.body.append(
          h('div.plot-fallback', null,
            h('div', null, `${o.kind}${dims ? `: ${dims}` : ''}`),
            o.file ? h('div.muted', null, o.file) : null,
            o.file ? h('button.btn-secondary', { onclick: () => void services.editors.openFile(o.file!, { preview: true }) }, 'Open data file') : null,
            h('div.muted', null, `No viewer for "${o.kind}" outputs is installed yet.`)));
      };

      const sync = () => {
        empty.style.display = cards.length ? 'none' : '';
        ctx.setBadge(cards.length || null);
      };

      const remove = (c: Card) => {
        c.observer.disconnect();
        c.rendered?.dispose();
        c.resize.clear();
        c.el.remove();
        cards.splice(cards.indexOf(c), 1);
      };

      const reset = () => { for (const c of [...cards]) remove(c); sync(); };
      clearAll = reset;

      const add = (runId: string, output: RunOutput) => {
        const body = h('div.plot-body');
        const el = h('div.plot-card', { dataset: { kind: output.kind } },
          h('div.plot-head', null,
            h('span.plot-title', null, titleOf(output)),
            h('span.plot-kind', null, output.kind),
            output.file && !services.sync.remote ? h('button.icon-btn', { title: 'Reveal file', 'aria-label': 'Reveal file', onclick: () => void window.scrub.shell.showItemInFolder(output.file!) }, icon('folder-opened')) : null,
            h('button.icon-btn', { title: 'Remove', 'aria-label': 'Remove', onclick: () => { remove(card); sync(); } }, icon('close'))),
          body);
        const resize = new Emitter<{ width: number; height: number }>();
        const observer = new ResizeObserver((entries) => {
          const r = entries[0]?.contentRect;
          if (r) resize.fire({ width: r.width, height: r.height });
        });
        observer.observe(body);
        const card: Card = { runId, output, el, body, rendered: undefined, usedRenderer: false, resize, observer };
        cards.push(card);
        grid.appendChild(el);
        if (cards.length > MAX_CARDS) remove(cards[0]!);
        draw(card);
        sync();
      };

      ctx.store.add(bus.on('run.started', () => reset()));
      ctx.store.add(bus.on('run.output', (e) => {
        const { runId, output } = e as { runId: string; output: RunOutput };
        add(runId, output);
        if (output.kind === 'plot') services.layout.showPanelView('plots', false);
      }));
      ctx.store.add(onDidChangeOutputRenderers(() => { for (const c of cards) if (!c.usedRenderer || getOutputRenderer(c.output.kind)) draw(c); }));
      sync();
      return { dispose() { reset(); clearAll = null; } };
    },
  });

  registerCommand('plots.clear', () => clearAll?.(), { title: 'Plots: Clear', category: 'View' });
}
