// The complete list of theme variables. The data lives in ui-vars.json (also read by tools/theme_check.py).
//
// UI colors (theme section [ui]) become CSS variables on :root: key `activity_bar` -> `--activity-bar`.
//   background, foreground, muted, accent, accent_foreground, border, focus, selection, hover, list_active,
//   title_bar, title_bar_foreground, activity_bar, activity_bar_foreground, activity_bar_inactive, sidebar,
//   tab_active, tab_inactive, status_bar, status_bar_foreground, panel, input, input_border, button,
//   button_foreground, button_hover, scrollbar, scrollbar_hover, widget, error, warning, info, success,
//   line_highlight, cursor, match_highlight
// Syntax colors ([syntax]) -> `--syntax-<key>` and the Monaco token colors:
//   keyword, number, string, comment, function, type, operator, constant, variable, identifier, time, error
// Chart colors ([chart]) -> `--chart-up`, `--chart-down`, `--chart-series-1..N`.
//
// Plus non-theme variables set by the workbench: --font-ui, --font-mono, --font-size-mono (settings), --titlebar-height,
// --activitybar-width, --statusbar-height, --tab-height.

import vars from './ui-vars.json' with { type: 'json' };

export interface VarDef {
  key: string;
  css: string;
  doc: string;
}

export const UI_VARS: readonly VarDef[] = vars.ui;
export const SYNTAX_VARS: readonly VarDef[] = vars.syntax;
export const CHART_VARS: readonly VarDef[] = vars.chart;
export const SERIES_MIN: number = vars.seriesMin;

export const UI_KEYS: readonly string[] = UI_VARS.map((v) => v.key);
export const SYNTAX_KEYS: readonly string[] = SYNTAX_VARS.map((v) => v.key);

export type UiKey = (typeof vars.ui)[number]['key'];
export type SyntaxKey = (typeof vars.syntax)[number]['key'];

export const CSS_PREFIX_SERIES = '--chart-series-';
