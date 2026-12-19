// The menu bar as data. The renderer draws it (Windows/Linux); the main process turns it into the native menu
// (macOS, and the hidden accelerator carrier elsewhere). Every leaf is a command id handled by the renderer.
// `&` marks the mnemonic letter (Alt+letter opens the menu). Erasable TypeScript only.

export interface MenuEntry {
  label?: string;
  command?: string;
  args?: unknown;
  separator?: boolean;
  submenu?: MenuEntry[];
}

export interface TopMenu {
  id: string;
  label: string;
  items: MenuEntry[];
}

const sep: MenuEntry = { separator: true };

export const MENU_BAR: TopMenu[] = [
  {
    id: 'file',
    label: '&File',
    items: [
      { label: '&New File', command: 'file.new' },
      sep,
      { label: '&Open File...', command: 'file.open' },
      { label: 'Open &Folder...', command: 'file.openFolder' },
      { label: 'Open &Recent...', command: 'file.openRecent' },
      { label: 'Close F&older', command: 'file.closeFolder' },
      sep,
      { label: '&Save', command: 'file.save' },
      { label: 'Save &As...', command: 'file.saveAs' },
      { label: 'Save A&ll', command: 'file.saveAll' },
      { label: 'Re&vert File', command: 'file.revert' },
      sep,
      { label: 'A&uto Save', command: 'file.toggleAutoSave' },
      sep,
      { label: '&Close Editor', command: 'editor.close' },
      { label: 'Close &All Editors', command: 'editor.closeAll' },
      { label: 'Close &Window', command: 'app.closeWindow' },
      sep,
      { label: 'E&xit', command: 'app.quit' },
    ],
  },
  {
    id: 'edit',
    label: '&Edit',
    items: [
      { label: '&Undo', command: 'edit.undo' },
      { label: '&Redo', command: 'edit.redo' },
      sep,
      { label: 'Cu&t', command: 'edit.cut' },
      { label: '&Copy', command: 'edit.copy' },
      { label: '&Paste', command: 'edit.paste' },
      sep,
      { label: '&Find', command: 'actions.find' },
      { label: 'R&eplace', command: 'editor.action.startFindReplace' },
      sep,
      { label: 'Find &in Files', command: 'view.search' },
      { label: 'Replace in Fi&les', command: 'search.replaceInFiles' },
      sep,
      { label: 'Toggle &Line Comment', command: 'editor.action.commentLine' },
      { label: 'Toggle &Block Comment', command: 'editor.action.blockComment' },
      { label: 'F&ormat Document', command: 'editor.action.formatDocument' },
    ],
  },
  {
    id: 'selection',
    label: '&Selection',
    items: [
      { label: '&Select All', command: 'edit.selectAll' },
      { label: '&Expand Selection', command: 'editor.action.smartSelect.expand' },
      { label: '&Shrink Selection', command: 'editor.action.smartSelect.shrink' },
      sep,
      { label: '&Copy Line Up', command: 'editor.action.copyLinesUpAction' },
      { label: 'Co&py Line Down', command: 'editor.action.copyLinesDownAction' },
      { label: 'Move Line &Up', command: 'editor.action.moveLinesUpAction' },
      { label: 'Move &Line Down', command: 'editor.action.moveLinesDownAction' },
      sep,
      { label: 'Add Cursor &Above', command: 'editor.action.insertCursorAbove' },
      { label: 'Add Cursor &Below', command: 'editor.action.insertCursorBelow' },
      { label: 'Add Cursors to Line &Ends', command: 'editor.action.insertCursorAtEndOfEachLineSelected' },
      { label: 'Add &Next Occurrence', command: 'editor.action.addSelectionToNextFindMatch' },
      { label: 'Select All &Occurrences', command: 'editor.action.selectHighlights' },
    ],
  },
  {
    id: 'view',
    label: '&View',
    items: [
      { label: '&Command Palette...', command: 'view.commandPalette' },
      sep,
      {
        label: '&Appearance',
        submenu: [
          { label: 'Toggle &Full Screen', command: 'view.toggleFullScreen' },
          { label: 'Toggle &Primary Side Bar', command: 'view.toggleSidebar' },
          { label: 'Toggle &Panel', command: 'view.togglePanel' },
          { label: 'Toggle &Maximized Panel', command: 'view.toggleMaximizedPanel' },
          { label: 'Toggle &Status Bar', command: 'view.toggleStatusBar' },
          sep,
          { label: 'Zoom &In', command: 'view.zoomIn' },
          { label: 'Zoom &Out', command: 'view.zoomOut' },
          { label: '&Reset Zoom', command: 'view.zoomReset' },
        ],
      },
      {
        label: 'Editor &Layout',
        submenu: [
          { label: 'Split &Right', command: 'view.splitRight' },
          { label: 'Split &Down', command: 'view.splitDown' },
          { label: '&Single', command: 'view.singleLayout' },
        ],
      },
      sep,
      { label: '&Explorer', command: 'view.explorer' },
      { label: '&Search', command: 'view.search' },
      { label: '&Datasets', command: 'view.datasets' },
      { label: 'V&ariables', command: 'view.variables' },
      { label: 'Doc&umentation', command: 'view.docs' },
      sep,
      { label: '&Terminal', command: 'terminal.toggle' },
      { label: '&Output', command: 'view.output' },
      { label: '&Problems', command: 'view.problems' },
      { label: 'P&lots', command: 'view.plots' },
      sep,
      { label: '&Word Wrap', command: 'view.toggleWordWrap' },
      { label: 'Mini&map', command: 'view.toggleMinimap' },
      { label: '&Breadcrumbs', command: 'view.toggleBreadcrumbs' },
    ],
  },
  {
    id: 'go',
    label: '&Go',
    items: [
      { label: 'Go to &File...', command: 'go.file' },
      { label: 'Go to &Line/Column...', command: 'go.line' },
      { label: 'Go to &Symbol in Editor...', command: 'go.symbol' },
      sep,
      { label: 'Next &Problem', command: 'go.nextProblem' },
      { label: 'Previous P&roblem', command: 'go.prevProblem' },
      sep,
      { label: '&Next Editor', command: 'editor.nextTab' },
      { label: '&Previous Editor', command: 'editor.prevTab' },
    ],
  },
  {
    id: 'run',
    label: '&Run',
    items: [
      { label: '&Run File', command: 'scrub.run.file' },
      { label: 'Run File (&Debug Build)', command: 'scrub.run.debug' },
      { label: '&Stop', command: 'scrub.run.stop' },
      sep,
      { label: 'Run &Cell', command: 'scrub.cell.run' },
      { label: 'Run Cell and &Advance', command: 'scrub.cell.runAdvance' },
      { label: 'Run &All Cells', command: 'notebook.runAll' },
      sep,
      { label: 'Restart &Session', command: 'notebook.restart' },
      { label: 'Install C++ &Toolchain', command: 'scrub.toolchain.install' },
    ],
  },
  {
    id: 'terminal',
    label: '&Terminal',
    items: [
      { label: '&New Terminal', command: 'terminal.new' },
      { label: '&Split Terminal', command: 'terminal.split' },
      { label: '&Kill Terminal', command: 'terminal.kill' },
      { label: '&Clear Terminal', command: 'terminal.clear' },
    ],
  },
  {
    id: 'help',
    label: '&Help',
    items: [
      { label: '&Welcome', command: 'help.welcome' },
      { label: '&Documentation', command: 'view.docs' },
      { label: '&Search Docs and Formulas', command: 'docs.search' },
      { label: 'Show All &Commands', command: 'view.commandPalette' },
      { label: 'Keyboard &Shortcuts', command: 'preferences.openKeybindings' },
      sep,
      { label: 'Open &Settings', command: 'preferences.openSettings' },
      { label: 'Color &Theme', command: 'preferences.colorTheme' },
      { label: 'Open Config &Folder', command: 'help.openConfigFolder' },
      sep,
      { label: '&Reload Window', command: 'help.reload' },
      { label: 'Toggle &Developer Tools', command: 'help.toggleDevTools' },
      sep,
      { label: '&About Scrub', command: 'help.about' },
    ],
  },
];

export function stripMnemonic(label: string): string {
  return label.replace(/&(.)/g, '$1');
}

/** Returns the mnemonic letter (lowercase) or null. */
export function mnemonicOf(label: string): string | null {
  const m = /&(.)/.exec(label);
  return m ? m[1]!.toLowerCase() : null;
}
