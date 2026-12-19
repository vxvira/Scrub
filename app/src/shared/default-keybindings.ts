// Default keybindings (VS Code defaults where an equivalent exists). Shared by the renderer (resolver, menus,
// keyboard-shortcuts list) and the main process (native menu accelerators on macOS).
//
// Key syntax: lowercase modifiers joined with "+": ctrl, shift, alt, meta, and `ctrlcmd` = Ctrl on Windows/Linux,
// Cmd on macOS. A space separates the two strokes of a chord ("ctrlcmd+k ctrlcmd+s").
// `native: true` marks bindings the browser/Monaco already handles when the editor is focused: they are shown in menus
// and the shortcuts list but the workbench resolver does not intercept them.
// User bindings (config.load().keybindings) are written literally (ctrl means Ctrl) and win over these.
// A user binding whose command starts with "-" removes the default binding of that command and key.

export interface KeybindingDef {
  key: string;
  command: string;
  when?: string;
  args?: unknown;
  native?: boolean;
}

export const DEFAULT_KEYBINDINGS: KeybindingDef[] = [
  // File
  { key: 'ctrlcmd+n', command: 'file.new' },
  { key: 'ctrlcmd+o', command: 'file.open' },
  { key: 'ctrlcmd+k ctrlcmd+o', command: 'file.openFolder' },
  { key: 'ctrlcmd+r', command: 'file.openRecent' },
  { key: 'ctrlcmd+k f', command: 'file.closeFolder' },
  { key: 'ctrlcmd+s', command: 'file.save' },
  { key: 'ctrlcmd+shift+s', command: 'file.saveAs' },
  { key: 'ctrlcmd+k s', command: 'file.saveAll' },
  { key: 'ctrlcmd+w', command: 'editor.close' },
  { key: 'ctrlcmd+k ctrlcmd+w', command: 'editor.closeAll' },
  { key: 'ctrlcmd+k u', command: 'editor.closeSaved' },
  { key: 'ctrlcmd+shift+t', command: 'editor.reopenClosed' },
  { key: 'ctrlcmd+shift+w', command: 'app.closeWindow' },

  // Edit (native when a Monaco editor / input has focus)
  { key: 'ctrlcmd+z', command: 'edit.undo', native: true },
  { key: 'ctrlcmd+y', command: 'edit.redo', native: true },
  { key: 'ctrlcmd+x', command: 'edit.cut', native: true },
  { key: 'ctrlcmd+c', command: 'edit.copy', native: true },
  { key: 'ctrlcmd+v', command: 'edit.paste', native: true },
  { key: 'ctrlcmd+f', command: 'actions.find', native: true },
  { key: 'ctrlcmd+h', command: 'editor.action.startFindReplace', native: true },
  { key: 'ctrlcmd+shift+f', command: 'view.search' },
  { key: 'ctrlcmd+shift+h', command: 'search.replaceInFiles' },
  { key: 'ctrlcmd+/', command: 'editor.action.commentLine', native: true },
  { key: 'shift+alt+a', command: 'editor.action.blockComment', native: true },
  { key: 'shift+alt+f', command: 'editor.action.formatDocument', native: true },

  // Selection (Monaco handles these itself)
  { key: 'ctrlcmd+a', command: 'edit.selectAll', native: true },
  { key: 'shift+alt+right', command: 'editor.action.smartSelect.expand', native: true },
  { key: 'shift+alt+left', command: 'editor.action.smartSelect.shrink', native: true },
  { key: 'shift+alt+up', command: 'editor.action.copyLinesUpAction', native: true },
  { key: 'shift+alt+down', command: 'editor.action.copyLinesDownAction', native: true },
  { key: 'alt+up', command: 'editor.action.moveLinesUpAction', native: true },
  { key: 'alt+down', command: 'editor.action.moveLinesDownAction', native: true },
  { key: 'ctrlcmd+alt+up', command: 'editor.action.insertCursorAbove', native: true },
  { key: 'ctrlcmd+alt+down', command: 'editor.action.insertCursorBelow', native: true },
  { key: 'shift+alt+i', command: 'editor.action.insertCursorAtEndOfEachLineSelected', native: true },
  { key: 'ctrlcmd+d', command: 'editor.action.addSelectionToNextFindMatch', native: true },
  { key: 'ctrlcmd+shift+l', command: 'editor.action.selectHighlights', native: true },

  // View
  { key: 'ctrlcmd+shift+p', command: 'view.commandPalette' },
  { key: 'f1', command: 'view.commandPalette' },
  // Later bindings win, so with a word under the cursor F1 looks it up in the docs instead of opening the palette.
  { key: 'f1', command: 'docs.lookup', when: 'docWordUnderCursor' },
  { key: 'ctrlcmd+shift+d', command: 'docs.search' },
  { key: 'ctrlcmd+shift+e', command: 'view.explorer' },
  { key: 'ctrlcmd+b', command: 'view.toggleSidebar' },
  { key: 'ctrlcmd+j', command: 'view.togglePanel' },
  { key: 'ctrlcmd+`', command: 'terminal.toggle' },
  { key: 'ctrlcmd+shift+u', command: 'view.output' },
  { key: 'ctrlcmd+shift+m', command: 'view.problems' },
  { key: 'ctrlcmd+\\', command: 'view.splitRight' },
  { key: 'ctrlcmd+k ctrlcmd+\\', command: 'view.splitDown' },
  { key: 'ctrlcmd+1', command: 'view.focusGroup', args: 1 },
  { key: 'ctrlcmd+2', command: 'view.focusGroup', args: 2 },
  { key: 'ctrlcmd+3', command: 'view.focusGroup', args: 3 },
  { key: 'alt+z', command: 'view.toggleWordWrap' },
  { key: 'f11', command: 'view.toggleFullScreen' },
  { key: 'ctrlcmd+=', command: 'view.zoomIn' },
  { key: 'ctrlcmd+shift+=', command: 'view.zoomIn' },
  { key: 'ctrlcmd+-', command: 'view.zoomOut' },
  { key: 'ctrlcmd+numpad0', command: 'view.zoomReset' },
  { key: 'ctrl+tab', command: 'editor.nextTab' },
  { key: 'ctrl+shift+tab', command: 'editor.prevTab' },
  { key: 'ctrlcmd+pagedown', command: 'editor.nextTab' },
  { key: 'ctrlcmd+pageup', command: 'editor.prevTab' },

  // Go
  { key: 'ctrlcmd+p', command: 'go.file' },
  { key: 'ctrlcmd+g', command: 'go.line' },
  { key: 'ctrlcmd+shift+o', command: 'go.symbol' },
  { key: 'f8', command: 'go.nextProblem' },
  { key: 'shift+f8', command: 'go.prevProblem' },

  // Run
  { key: 'f5', command: 'scrub.run.file' },
  { key: 'ctrlcmd+f5', command: 'scrub.run.debug' },
  { key: 'shift+f5', command: 'scrub.run.stop' },
  { key: 'ctrlcmd+enter', command: 'scrub.cell.run', when: "activeEditorType == 'notebook'" },
  { key: 'shift+enter', command: 'scrub.cell.runAdvance', when: "activeEditorType == 'notebook'" },

  // Terminal
  { key: 'ctrlcmd+shift+`', command: 'terminal.new' },
  { key: 'ctrlcmd+shift+5', command: 'terminal.split', when: 'terminalFocus' },

  // Preferences / help
  { key: 'ctrlcmd+,', command: 'preferences.openSettings' },
  { key: 'ctrlcmd+k ctrlcmd+s', command: 'preferences.openKeybindings' },
  { key: 'ctrlcmd+k ctrlcmd+t', command: 'preferences.colorTheme' },
  { key: 'ctrlcmd+shift+i', command: 'help.toggleDevTools' },
  { key: 'escape', command: 'notifications.clear', when: 'notificationVisible' },
];
