// Quick open (Ctrl+P), the command palette (Ctrl+Shift+P, ">"), go to line (":") and go to symbol ("@") share one
// quick pick: the first character of the text selects the mode.

import { executeCommand, listCommands, services, type CommandInfo } from '../api.ts';
import { rankItems } from '../lib/fuzzy.ts';
import { basename, dirname } from '../lib/paths.ts';
import type { CodeEditor } from '../monaco/setup.ts';
import { scanSymbols } from '../views/outline.ts';
import type { QuickItem } from '../workbench/quickinput.ts';

type Data =
  | { kind: 'file'; rel: string; line?: number; col?: number }
  | { kind: 'command'; id: string }
  | { kind: 'line'; line: number; col: number }
  | { kind: 'symbol'; line: number }
  | { kind: 'none' };

type Item = QuickItem & { data: Data };

const RECENT_KEY = 'recentCommands';

export function commandLabel(c: CommandInfo): string {
  const t = c.title ?? c.id;
  return c.category && !t.startsWith(`${c.category}:`) ? `${c.category}: ${t}` : t;
}

/** "src/a.scrub:12:3" -> path part and position. */
export function splitPosition(q: string): { text: string; line?: number; col?: number } {
  const m = /^(.*?):(\d+)(?::(\d+))?$/.exec(q);
  if (!m || !m[1]) return { text: q };
  return { text: m[1], line: Number(m[2]), col: m[3] ? Number(m[3]) : 1 };
}

function activeMonaco(): CodeEditor | undefined {
  return services.editors.activeEditor()?.getMonaco?.() as CodeEditor | undefined;
}

async function fileItems(value: string): Promise<Item[]> {
  const { text, line, col } = splitPosition(value);
  const files = await services.workspace.listFiles();
  const root = services.workspace.root;
  if (!root) return [{ label: 'Open a folder to find files by name.', data: { kind: 'none' }, icon: 'info' }];
  const pos = (rel: string): Data => ({ kind: 'file', rel, ...(line !== undefined ? { line } : {}), ...(col !== undefined ? { col } : {}) });
  if (!text.trim()) {
    // Recently used files first, then the rest in folder order.
    const seen = new Set<string>();
    const out: Item[] = [];
    const prefix = root.replace(/\\/g, '/').toLowerCase() + '/';
    for (const p of services.editors.mru()) {
      const n = p.replace(/\\/g, '/');
      if (!n.toLowerCase().startsWith(prefix)) continue;
      const rel = n.slice(prefix.length);
      if (seen.has(rel)) continue;
      seen.add(rel);
      out.push({ label: basename(rel), description: dirname(rel) === '.' ? '' : dirname(rel), icon: 'history', data: pos(rel) });
    }
    for (const rel of files.slice(0, 200)) if (!seen.has(rel)) out.push({ label: basename(rel), description: dirname(rel) === '.' ? '' : dirname(rel), icon: 'file', data: pos(rel) });
    return out.slice(0, 200);
  }
  return rankItems(text, files, (f) => basename(f), (f) => (dirname(f) === '.' ? '' : dirname(f)), 100).map((r) => ({
    label: basename(r.item),
    description: dirname(r.item) === '.' ? '' : dirname(r.item),
    icon: 'file',
    labelPositions: r.labelPositions,
    descPositions: r.descPositions,
    data: pos(r.item),
  }));
}

function commandItems(q: string): Item[] {
  const recent = services.storage.get<string[]>(RECENT_KEY, []);
  const all = listCommands().filter((c) => c.title);
  const labelOf = (c: CommandInfo) => commandLabel(c);
  const keyOf = (c: CommandInfo) => services.keybindings.labelFor(c.id);
  if (!q.trim()) {
    const order = new Map(recent.map((id, i) => [id, i] as const));
    all.sort((a, b) => (order.get(a.id) ?? 999) - (order.get(b.id) ?? 999) || labelOf(a).localeCompare(labelOf(b)));
    return all.slice(0, 300).map((c) => ({ label: labelOf(c), keybinding: keyOf(c), description: order.has(c.id) ? 'recently used' : '', data: { kind: 'command', id: c.id } }));
  }
  const ranked = rankItems(q, all, (c) => `${labelOf(c)} ${(c.keywords ?? []).join(' ')}`, undefined, 100);
  return ranked.map((r) => {
    const label = labelOf(r.item);
    return { label, keybinding: keyOf(r.item), labelPositions: r.labelPositions.filter((p) => p < label.length), data: { kind: 'command', id: r.item.id } };
  });
}

function lineItems(q: string): Item[] {
  const model = activeMonaco()?.getModel();
  if (!model) return [{ label: 'Open a text editor first to go to a line.', data: { kind: 'none' } }];
  const m = /^(\d+)(?::(\d+))?$/.exec(q.trim());
  const max = model.getLineCount();
  if (!m) return [{ label: `Type a line number between 1 and ${max} to go to.`, data: { kind: 'none' } }];
  const line = Math.min(max, Math.max(1, Number(m[1])));
  const col = m[2] ? Number(m[2]) : 1;
  return [{ label: `Go to line ${line}${m[2] ? `, column ${col}` : ''}`, data: { kind: 'line', line, col } }];
}

function symbolItems(q: string): Item[] {
  const model = activeMonaco()?.getModel();
  if (!model) return [{ label: 'Open a text editor first to go to a symbol.', data: { kind: 'none' } }];
  const syms = scanSymbols(model.getLinesContent());
  if (syms.length === 0) return [{ label: 'No symbols found in the active editor.', data: { kind: 'none' } }];
  const ranked = rankItems(q, syms, (s) => s.name, undefined, 100);
  return ranked.map((r) => ({
    label: r.item.name, description: `line ${r.item.line}`, icon: r.item.kind === 'section' ? 'symbol-namespace' : 'symbol-function',
    labelPositions: r.labelPositions, data: { kind: 'symbol', line: r.item.line },
  }));
}

export async function quickAccess(initial = ''): Promise<void> {
  const picked = await services.quickInput.pick<Item>({
    placeholder: 'Search files by name (append :line to jump). ">" commands, ":" line, "@" symbols',
    initialValue: initial,
    async provide(value) {
      if (value.startsWith('>')) return commandItems(value.slice(1));
      if (value.startsWith(':')) return lineItems(value.slice(1));
      if (value.startsWith('@')) return symbolItems(value.slice(1));
      return fileItems(value);
    },
  });
  if (!picked) return;
  const d = picked.data;
  switch (d.kind) {
    case 'file':
      await services.editors.openFile(services.workspace.resolve(d.rel), { preview: false, ...(d.line ? { line: d.line, col: d.col ?? 1 } : {}) });
      break;
    case 'command': {
      const recent = [d.id, ...services.storage.get<string[]>(RECENT_KEY, []).filter((x) => x !== d.id)].slice(0, 20);
      services.storage.set(RECENT_KEY, recent);
      await executeCommand(d.id).catch(() => undefined);
      break;
    }
    case 'line':
    case 'symbol': {
      const ed = services.editors.activeEditor();
      ed?.reveal?.(d.line, d.kind === 'line' ? d.col : 1);
      break;
    }
    default: break;
  }
}
