// Scrub theme -> Monaco theme data. Pure (no Monaco import) so it is unit-testable; theme-bridge.ts applies it.

import { bare, mix, withAlpha } from '../lib/color.ts';
import type { ResolvedTheme } from '../theme/resolve.ts';

export interface MonacoRule {
  token: string;
  foreground?: string;
  fontStyle?: string;
}

export interface MonacoThemeData {
  base: 'vs' | 'vs-dark';
  inherit: boolean;
  rules: MonacoRule[];
  colors: Record<string, string>;
}

export function toMonacoTheme(t: ResolvedTheme): MonacoThemeData {
  const s = t.syntax;
  const u = t.ui;
  const rule = (token: string, color: string, fontStyle?: string): MonacoRule => ({
    token, foreground: bare(color), ...(fontStyle ? { fontStyle } : {}),
  });

  const rules: MonacoRule[] = [
    { token: '', foreground: bare(u.foreground!) },
    rule('keyword', s.keyword!),
    rule('number', s.number!),
    rule('time', s.time!),
    rule('string', s.string!),
    rule('string.escape', s.constant!),
    rule('string.escape.invalid', s.error!),
    rule('delimiter.interp', s.operator!),
    rule('comment', s.comment!, 'italic'),
    rule('function', s.function!),
    rule('type', s.type!),
    rule('operator', s.operator!),
    rule('delimiter', s.operator!),
    rule('constant', s.constant!),
    rule('variable', s.variable!),
    rule('identifier', s.identifier!),
    rule('invalid', s.error!),
    rule('error', s.error!),
    // Other languages (JSON, Markdown, Python, C++ ...) share the same palette.
    rule('string.key.json', s.variable!),
    rule('string.value.json', s.string!),
    rule('keyword.json', s.constant!),
    rule('tag', s.keyword!),
    rule('attribute.name', s.variable!),
    rule('attribute.value', s.string!),
    rule('predefined', s.function!),
    rule('annotation', s.type!),
    rule('regexp', s.constant!),
    rule('meta', s.comment!),
    rule('metatag', s.keyword!),
    rule('delimiter.bracket', s.operator!),
    rule('number.float', s.number!),
    rule('number.hex', s.number!),
    rule('number.octal', s.number!),
    rule('number.binary', s.number!),
    rule('type.identifier', s.type!),
    rule('variable.predefined', s.constant!),
    rule('string.link', s.function!),
    { token: 'strong', fontStyle: 'bold' },
    { token: 'emphasis', fontStyle: 'italic' },
  ];

  const bg = u.background!;
  const sel = u.selection!;
  const colors: Record<string, string> = {
    'editor.background': bg,
    'editor.foreground': u.foreground!,
    'editor.lineHighlightBackground': u.line_highlight!,
    'editor.lineHighlightBorder': '#00000000',
    'editor.selectionBackground': sel,
    'editor.inactiveSelectionBackground': mix(bg, sel, 0.6),
    'editor.selectionHighlightBackground': withAlpha(sel, 0.55),
    'editor.wordHighlightBackground': withAlpha(sel, 0.45),
    'editor.wordHighlightStrongBackground': withAlpha(sel, 0.7),
    'editor.findMatchBackground': u.match_highlight!,
    'editor.findMatchHighlightBackground': withAlpha(u.match_highlight!, 0.45),
    'editor.findRangeHighlightBackground': withAlpha(sel, 0.3),
    'editor.hoverHighlightBackground': withAlpha(sel, 0.4),
    'editorCursor.foreground': u.cursor!,
    'editorLineNumber.foreground': mix(u.muted!, bg, 0.2),
    'editorLineNumber.activeForeground': u.foreground!,
    'editorIndentGuide.background1': mix(bg, u.border!, 0.7),
    'editorIndentGuide.activeBackground1': u.muted!,
    'editorWhitespace.foreground': mix(bg, u.border!, 0.8),
    'editorBracketMatch.background': withAlpha(sel, 0.6),
    'editorBracketMatch.border': u.accent!,
    'editorGutter.background': bg,
    'editorRuler.foreground': u.border!,
    'editorWidget.background': u.widget!,
    'editorWidget.border': u.border!,
    'editorWidget.foreground': u.foreground!,
    'editorSuggestWidget.background': u.widget!,
    'editorSuggestWidget.border': u.border!,
    'editorSuggestWidget.foreground': u.foreground!,
    'editorSuggestWidget.selectedBackground': u.list_active!,
    'editorSuggestWidget.highlightForeground': u.accent!,
    'editorHoverWidget.background': u.widget!,
    'editorHoverWidget.border': u.border!,
    'editorHoverWidget.foreground': u.foreground!,
    'editorHoverWidget.statusBarBackground': u.widget!,
    'editorError.foreground': u.error!,
    'editorWarning.foreground': u.warning!,
    'editorInfo.foreground': u.info!,
    'editorHint.foreground': u.muted!,
    'editorOverviewRuler.border': '#00000000',
    'editorOverviewRuler.errorForeground': u.error!,
    'editorOverviewRuler.warningForeground': u.warning!,
    'editorOverviewRuler.infoForeground': u.info!,
    'input.background': u.input!,
    'input.border': u.input_border!,
    'input.foreground': u.foreground!,
    'input.placeholderForeground': u.muted!,
    'inputOption.activeBorder': u.accent!,
    'inputOption.activeBackground': withAlpha(u.accent!, 0.25),
    'inputValidation.errorBorder': u.error!,
    'focusBorder': u.focus!,
    'foreground': u.foreground!,
    'descriptionForeground': u.muted!,
    'list.activeSelectionBackground': u.list_active!,
    'list.activeSelectionForeground': u.foreground!,
    'list.inactiveSelectionBackground': u.list_active!,
    'list.hoverBackground': u.hover!,
    'list.focusBackground': u.list_active!,
    'list.highlightForeground': u.accent!,
    'scrollbarSlider.background': u.scrollbar!,
    'scrollbarSlider.hoverBackground': u.scrollbar_hover!,
    'scrollbarSlider.activeBackground': u.scrollbar_hover!,
    'minimap.background': bg,
    'minimap.selectionHighlight': sel,
    'minimap.findMatchHighlight': u.match_highlight!,
    'minimapSlider.background': withAlpha(u.scrollbar!, 0.35),
    'minimapSlider.hoverBackground': withAlpha(u.scrollbar_hover!, 0.45),
    'minimapSlider.activeBackground': withAlpha(u.scrollbar_hover!, 0.55),
    'menu.background': u.widget!,
    'menu.foreground': u.foreground!,
    'menu.selectionBackground': u.list_active!,
    'menu.separatorBackground': u.border!,
    'widget.shadow': '#00000040',
    'peekView.border': u.accent!,
    'peekViewEditor.background': u.panel!,
    'peekViewResult.background': u.widget!,
    'peekViewTitle.background': u.widget!,
    'editorStickyScroll.background': bg,
    'editorStickyScrollHover.background': u.hover!,
  };
  return { base: t.base === 'light' ? 'vs' : 'vs-dark', inherit: true, rules, colors };
}
