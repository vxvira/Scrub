// The built-in status bar items. Each one subscribes to the service it reflects and updates itself.

import { bus, registerCommand, services } from '../api.ts';
import { languageIds, languageLabel } from '../monaco/scrub-language.ts';
import { monaco, type CodeEditor } from '../monaco/setup.ts';
import type { QuickItem } from './quickinput.ts';

function activeModel(): { ed: CodeEditor; model: monaco.editor.ITextModel } | null {
  const ed = services.editors.activeEditor()?.getMonaco?.() as CodeEditor | undefined;
  const model = ed?.getModel();
  return ed && model ? { ed, model } : null;
}

export function activateStatusItems(): void {
  const sb = services.statusBar;

  // Left ---------------------------------------------------------------------------------------
  const engine = sb.addItem({ id: 'engine', side: 'left', priority: 100, command: 'scrub.engine.restart', text: '$(sync~spin) Engine' });
  const renderEngine = () => {
    const s = services.rpc.state;
    if (s.state === 'ready') engine.update({ text: '$(zap) Scrub', tooltip: 'Scrub engine is running. Click to restart it.', tone: null });
    else if (s.state === 'failed') engine.update({ text: '$(error) Engine stopped', tooltip: `${s.message ?? 'The scrub engine is not running.'} Click to restart.`, tone: 'error' });
    else engine.update({ text: '$(sync~spin) Engine', tooltip: s.state === 'restarting' ? 'The scrub engine is restarting.' : 'Starting the scrub engine...' });
  };
  bus.on('sidecar.state', renderEngine);
  renderEngine();

  const problems = sb.addItem({ id: 'problems', side: 'left', priority: 90, command: 'view.problems', text: '$(error) 0 $(warning) 0', tooltip: 'Problems' });
  const renderProblems = () => {
    const c = services.diagnostics.counts();
    problems.update({ text: `$(error) ${c.errors} $(warning) ${c.warnings}`, tooltip: `${c.errors} errors, ${c.warnings} warnings. Click to open Problems.` });
  };
  services.diagnostics.onDidChange.event(renderProblems);
  renderProblems();

  const run = sb.addItem({ id: 'run', side: 'left', priority: 80, command: 'view.output', text: '' });
  const renderRun = () => {
    const cur = services.runs.current();
    if (cur) { run.update({ text: `$(sync~spin) ${cur.label}: ${cur.phase}`, tooltip: 'Running. Click to show the output.', visible: true }); return; }
    const d = services.runs.lastDone;
    if (!d) { run.update({ text: '', visible: false }); return; }
    const cache = d.cache.compile === 'hit' ? ', cached build' : '';
    run.update({
      text: `${d.ok ? '$(check)' : '$(error)'} ${d.ms.total} ms${cache}`,
      tooltip: d.ok ? `Last run finished in ${d.ms.total} ms (compile ${d.ms.compile}, run ${d.ms.run}); build cache: ${d.cache.compile}, data cache: ${d.cache.data}.` : (d.error ?? 'The last run failed.'),
      visible: true, tone: d.ok ? null : 'error',
    });
  };
  services.runs.onDidChangeActive.event(renderRun);
  bus.on('run.done', renderRun);
  renderRun();

  // Right --------------------------------------------------------------------------------------
  const bell = sb.addItem({ id: 'bell', side: 'right', priority: 10, text: '$(bell)', tooltip: 'Notifications', ariaLabel: 'Notifications' });
  bell.element.addEventListener('click', () => services.notifications.toggleCenter(bell.element));
  const renderBell = () => {
    const n = services.notifications.unreadCount();
    bell.update({ text: n > 0 ? `$(bell-dot) ${n}` : '$(bell)', tooltip: n > 0 ? `${n} notifications` : 'No new notifications' });
  };
  services.notifications.onDidChange.event(renderBell);

  const theme = sb.addItem({ id: 'theme', side: 'right', priority: 20, command: 'preferences.colorTheme', text: '', tooltip: 'Color Theme' });
  const renderTheme = () => theme.update({ text: `$(symbol-color) ${services.theme.current.name}` });
  services.theme.onDidChange.event(renderTheme);
  renderTheme();

  const lang = sb.addItem({ id: 'language', side: 'right', priority: 40, command: 'editor.changeLanguage', text: '', tooltip: 'Select Language Mode' });
  const eol = sb.addItem({ id: 'eol', side: 'right', priority: 50, command: 'editor.changeEOL', text: '', tooltip: 'Select End of Line Sequence' });
  const enc = sb.addItem({ id: 'encoding', side: 'right', priority: 60, text: '', tooltip: 'File encoding' });
  const sel = sb.addItem({ id: 'selection', side: 'right', priority: 70, text: '' });
  const pos = sb.addItem({ id: 'position', side: 'right', priority: 80, command: 'go.line', text: '', tooltip: 'Go to Line/Column' });

  const renderEditor = () => {
    const ed = services.editors.activeEditor();
    if (!ed) {
      for (const i of [lang, eol, enc, sel, pos]) i.update({ text: '' });
      return;
    }
    const cur = ed.getCursor?.();
    pos.update(cur ? { text: `Ln ${cur.line}, Col ${cur.col}` } : { text: '' });
    sel.update(cur && cur.selectionLength > 0
      ? { text: cur.selectionLines > 1 ? `(${cur.selectionLength} selected, ${cur.selectionLines} lines)` : `(${cur.selectionLength} selected)` }
      : { text: '' });
    const m = activeModel();
    if (m) {
      lang.update({ text: languageLabel(m.model.getLanguageId()) });
      eol.update({ text: services.documents.docOf(m.model)?.eol === 'crlf' ? 'CRLF' : 'LF' });
      enc.update({ text: 'UTF-8' });
    } else {
      lang.update({ text: '' });
      eol.update({ text: '' });
      enc.update({ text: '' });
    }
  };
  services.editors.onDidChangeActive.event(renderEditor);
  services.documents.onDidChangeEol.event(renderEditor);
  services.editors.onDidChangeCursor.event(renderEditor);

  registerCommand('editor.changeLanguage', async () => {
    const m = activeModel();
    if (!m) return;
    const items: QuickItem[] = languageIds().map((id) => ({ label: languageLabel(id), description: id, data: id }));
    const pick = await services.quickInput.pick({ placeholder: 'Select Language Mode', items, activeLabel: languageLabel(m.model.getLanguageId()) });
    if (pick) { monaco.editor.setModelLanguage(m.model, pick.data as string); renderEditor(); }
  }, { title: 'Change Language Mode', category: 'View' });

  registerCommand('editor.changeEOL', async () => {
    const m = activeModel();
    if (!m) return;
    const pick = await services.quickInput.pick({ placeholder: 'Select End of Line Sequence', items: [{ label: 'LF', data: 'lf' }, { label: 'CRLF', data: 'crlf' }] });
    const doc = services.documents.docOf(m.model);
    if (pick && doc) {
      try {
        await services.documents.setEol(doc, pick.data === 'crlf' ? 'crlf' : 'lf');
      } catch (e) {
        services.notifications.error(`Could not change the line ending: ${(e as { message?: string }).message ?? String(e)}`);
      }
      renderEditor();
    }
  }, { title: 'Change End of Line Sequence', category: 'View' });
}
