// Outline section under the explorer tree. A stub: it lists declarations found with a line scan (define, record, chart,
// module and `#` section comments) until the engine offers document symbols.

import { bus, services } from '../api.ts';
import { debounce, h, icon } from '../lib/dom.ts';
import type { CodeEditor } from '../monaco/setup.ts';

interface Symbol {
  name: string;
  line: number;
  kind: 'declaration' | 'section';
}

const DECL = /^\s*(define|record|module|chart)\s+([A-Za-z_]\w*)/;
const SECTION = /^#\s*[-=#]{3,}\s*(\S.*?)\s*[-=#]*\s*$/;

export function scanSymbols(lines: string[]): Symbol[] {
  const out: Symbol[] = [];
  lines.forEach((text, i) => {
    const d = DECL.exec(text);
    if (d) { out.push({ name: `${d[1]} ${d[2]}`, line: i + 1, kind: 'declaration' }); return; }
    const s = SECTION.exec(text);
    if (s) out.push({ name: s[1]!, line: i + 1, kind: 'section' });
  });
  return out;
}

export function createOutline(): { element: HTMLElement; dispose(): void } {
  const list = h('div.outline-list', { role: 'list' });
  let open = services.storage.get('outline.open', false);
  const header = h('button.outline-header', {
    'aria-expanded': String(open),
    onclick: () => { open = !open; services.storage.set('outline.open', open); sync(); },
  });
  const element = h('div.outline', null, header, list);

  const sync = () => {
    header.replaceChildren(icon(open ? 'chevron-down' : 'chevron-right'), h('span', null, 'OUTLINE'));
    header.setAttribute('aria-expanded', String(open));
    list.style.display = open ? '' : 'none';
    element.classList.toggle('open', open);
    if (open) render();
  };

  const render = () => {
    if (!open) return;
    const ed = services.editors.activeEditor();
    const mon = ed?.getMonaco?.() as CodeEditor | undefined;
    const model = mon?.getModel();
    list.replaceChildren();
    if (!ed || !model || model.getLanguageId() !== 'scrub') {
      list.appendChild(h('div.outline-empty', null, 'The active editor cannot provide outline information.'));
      return;
    }
    const symbols = scanSymbols(model.getLinesContent());
    if (symbols.length === 0) { list.appendChild(h('div.outline-empty', null, 'No symbols found in the document.')); return; }
    for (const s of symbols.slice(0, 500)) {
      list.appendChild(h('button.outline-item', { role: 'listitem', onclick: () => ed.reveal?.(s.line, 1) },
        icon(s.kind === 'section' ? 'symbol-namespace' : 'symbol-function'), h('span', null, s.name), h('span.outline-line', null, String(s.line))));
    }
  };

  const refresh = debounce(render, 250);
  let modelSub: { dispose(): void } | null = null;
  const rebind = () => {
    modelSub?.dispose();
    const mon = services.editors.activeEditor()?.getMonaco?.() as CodeEditor | undefined;
    modelSub = mon?.getModel()?.onDidChangeContent(() => refresh()) ?? null;
    refresh();
  };
  const sub = bus.on('editor.activeChanged', rebind);
  sync();
  rebind();
  return { element, dispose() { refresh.cancel(); modelSub?.dispose(); sub.dispose(); } };
}
