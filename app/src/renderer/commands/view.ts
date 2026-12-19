// View, layout, edit and go commands.

import { executeCommand, registerCommand, resolveViewId, services } from '../api.ts';
import { getPrefs, setPref } from '../editors/text-editor.ts';
import type { CodeEditor } from '../monaco/setup.ts';
import { registerMenuCheck } from '../workbench/menu-state.ts';
import { quickAccess } from './quick-access.ts';

function activeMonaco(): CodeEditor | undefined {
  return services.editors.activeEditor()?.getMonaco?.() as CodeEditor | undefined;
}

/** Runs a Monaco action on the active editor (menu items and commands without a Monaco focus). */
function trigger(action: string): void {
  const ed = activeMonaco();
  if (!ed) return;
  ed.focus();
  ed.trigger('menu', action, null);
}

const MONACO_ACTIONS = [
  'actions.find', 'editor.action.startFindReplace', 'editor.action.commentLine', 'editor.action.blockComment',
  'editor.action.formatDocument', 'editor.action.smartSelect.expand', 'editor.action.smartSelect.shrink',
  'editor.action.copyLinesUpAction', 'editor.action.copyLinesDownAction', 'editor.action.moveLinesUpAction',
  'editor.action.moveLinesDownAction', 'editor.action.insertCursorAbove', 'editor.action.insertCursorBelow',
  'editor.action.insertCursorAtEndOfEachLineSelected', 'editor.action.addSelectionToNextFindMatch', 'editor.action.selectHighlights',
];

const MONACO_TITLES: Record<string, string> = {
  'actions.find': 'Find', 'editor.action.startFindReplace': 'Replace', 'editor.action.commentLine': 'Toggle Line Comment',
  'editor.action.blockComment': 'Toggle Block Comment', 'editor.action.formatDocument': 'Format Document',
};

export function activateViewCommands(): void {
  const layout = () => services.layout;

  // Edit: delegated to the focused editor or input
  const ed = (id: string, action: string, title: string) => registerCommand(id, () => {
    const m = activeMonaco();
    if (m && document.activeElement?.closest('.monaco-editor')) { m.trigger('menu', action, null); return; }
    document.execCommand(id === 'edit.cut' ? 'cut' : id === 'edit.copy' ? 'copy' : id === 'edit.paste' ? 'paste' : id === 'edit.selectAll' ? 'selectAll' : id === 'edit.undo' ? 'undo' : 'redo');
  }, { title, category: 'Edit' });
  ed('edit.undo', 'undo', 'Undo');
  ed('edit.redo', 'redo', 'Redo');
  ed('edit.cut', 'editor.action.clipboardCutAction', 'Cut');
  ed('edit.copy', 'editor.action.clipboardCopyAction', 'Copy');
  ed('edit.paste', 'editor.action.clipboardPasteAction', 'Paste');
  ed('edit.selectAll', 'editor.action.selectAll', 'Select All');
  for (const id of MONACO_ACTIONS) registerCommand(id, () => trigger(id), MONACO_TITLES[id] ? { title: MONACO_TITLES[id]!, category: 'Edit' } : {});

  // Sidebar views
  for (const [cmd, id, title] of [['view.explorer', 'explorer', 'Show Explorer'], ['view.datasets', 'datasets', 'Show Datasets'], ['view.variables', 'variables', 'Show Variables'], ['view.docs', 'docs', 'Show Docs']] as const) {
    registerCommand(cmd, () => {
      const l = layout();
      if (l.sidebarVisible && l.activeSidebarView === resolveViewId('sidebar', id)) l.focusSidebar(); else l.showSidebarView(id, true);
    }, { title, category: 'View' });
  }
  registerCommand('view.search', () => executeCommand('search.findInFiles'), { title: 'Show Search', category: 'View' });

  // Panel views
  registerCommand('view.output', () => layout().showPanelView('output'), { title: 'Show Output', category: 'View' });
  registerCommand('view.problems', () => layout().showPanelView('problems'), { title: 'Show Problems', category: 'View' });
  registerCommand('view.plots', () => layout().showPanelView('plots'), { title: 'Show Plots', category: 'View' });

  registerCommand('view.commandPalette', () => quickAccess('>'), { title: 'Show All Commands', category: 'View' });
  registerCommand('go.file', () => quickAccess(''), { title: 'Go to File...', category: 'Go' });
  registerCommand('go.line', () => quickAccess(':'), { title: 'Go to Line/Column...', category: 'Go' });
  registerCommand('go.symbol', () => quickAccess('@'), { title: 'Go to Symbol in Editor...', category: 'Go' });
  registerCommand('go.nextProblem', () => trigger('editor.action.marker.next'), { title: 'Go to Next Problem', category: 'Go' });
  registerCommand('go.prevProblem', () => trigger('editor.action.marker.prev'), { title: 'Go to Previous Problem', category: 'Go' });

  // Layout
  registerCommand('view.toggleSidebar', () => layout().toggleSidebar(), { title: 'Toggle Sidebar Visibility', category: 'View' });
  registerCommand('view.togglePanel', () => layout().togglePanel(), { title: 'Toggle Panel Visibility', category: 'View' });
  registerCommand('view.toggleMaximizedPanel', () => layout().toggleMaximizedPanel(), { title: 'Toggle Maximized Panel', category: 'View' });
  registerCommand('view.toggleStatusBar', () => layout().setStatusBarVisible(!layout().statusBarVisible), { title: 'Toggle Status Bar Visibility', category: 'View' });
  registerMenuCheck('view.toggleStatusBar', () => layout().statusBarVisible);
  registerCommand('view.splitRight', async () => { await services.editors.split(services.editors.activeGroup, 'right'); }, { title: 'Split Editor Right', category: 'View' });
  registerCommand('view.splitDown', async () => { await services.editors.split(services.editors.activeGroup, 'down'); }, { title: 'Split Editor Down', category: 'View' });
  registerCommand('view.singleLayout', async () => { await services.editors.singleLayout(); }, { title: 'Single Editor Group', category: 'View' });
  registerCommand('view.focusGroup', (n: unknown) => services.editors.focusGroup(Number(n) || 1), { title: 'Focus Editor Group', category: 'View' });

  // Editor toggles
  registerCommand('view.toggleWordWrap', () => setPref('wordWrap', !getPrefs().wordWrap), { title: 'Toggle Word Wrap', category: 'View' });
  registerCommand('view.toggleMinimap', () => setPref('minimap', !getPrefs().minimap), { title: 'Toggle Minimap', category: 'View' });
  registerCommand('view.toggleBreadcrumbs', () => setPref('breadcrumbs', !getPrefs().breadcrumbs), { title: 'Toggle Breadcrumbs', category: 'View' });
  registerMenuCheck('view.toggleWordWrap', () => getPrefs().wordWrap);
  registerMenuCheck('view.toggleMinimap', () => getPrefs().minimap);
  registerMenuCheck('view.toggleBreadcrumbs', () => getPrefs().breadcrumbs);

  // Window
  registerCommand('view.toggleFullScreen', () => window.scrub.window.action('toggleFullScreen'), { title: 'Toggle Full Screen', category: 'View' });
  registerCommand('view.zoomIn', () => window.scrub.window.action('zoomIn'), { title: 'Zoom In', category: 'View' });
  registerCommand('view.zoomOut', () => window.scrub.window.action('zoomOut'), { title: 'Zoom Out', category: 'View' });
  registerCommand('view.zoomReset', () => window.scrub.window.action('zoomReset'), { title: 'Reset Zoom', category: 'View' });

  registerCommand('notifications.clear', () => services.notifications.clearToasts(), { title: 'Clear Notification Toasts', category: 'Notifications' });
  registerCommand('notifications.toggle', () => services.notifications.toggleCenter(), { title: 'Show Notifications', category: 'Notifications' });
}
