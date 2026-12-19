// Turns a theme as delivered by `config.load` (possibly partial: user themes may define a handful of colors) into a
// complete ResolvedTheme, and maps it to CSS variables. Pure; erasable TypeScript only.

import { contrast, isHexColor, mix, normalizeHex, readableOn } from '../lib/color.ts';
import { CSS_PREFIX_SERIES, SERIES_MIN, SYNTAX_VARS, UI_VARS } from '../ui-vars.ts';
import { DARK, LIGHT, type Palette } from './defaults.ts';

export interface RawTheme {
  base?: string;
  ui?: Record<string, unknown>;
  syntax?: Record<string, unknown>;
  chart?: { up?: unknown; down?: unknown; series?: unknown };
  source?: string;
}

export type ThemeBase = 'dark' | 'light';

export interface ResolvedTheme {
  name: string;
  base: ThemeBase;
  ui: Record<string, string>;
  syntax: Record<string, string>;
  chart: { up: string; down: string; series: string[] };
  source?: string;
  /** Keys that were not defined by the theme and were derived or defaulted. */
  filled: string[];
  /** Problems found (bad color values). */
  warnings: string[];
}

type Get = (key: string) => string;

/** Derivation rules for ui keys the theme did not define. Each returns undefined to fall through to the base default. */
const UI_RULES: Record<string, (g: Get, base: ThemeBase) => string | undefined> = {
  muted: (g) => mix(g('foreground'), g('background'), 0.42),
  accent_foreground: (g) => readableOn(g('accent')),
  focus: (g) => g('accent'),
  hover: (g) => mix(g('background'), g('foreground'), 0.08),
  list_active: (g) => g('selection'),
  title_bar: (g) => g('activity_bar'),
  title_bar_foreground: (g) => g('foreground'),
  activity_bar_foreground: (g) => g('foreground'),
  activity_bar_inactive: (g) => g('muted'),
  tab_active: (g) => g('background'),
  tab_inactive: (g) => g('sidebar'),
  status_bar: (g) => g('sidebar'),
  status_bar_foreground: (g) => {
    const sb = g('status_bar');
    return contrast(sb, g('foreground')) >= 4.5 ? g('foreground') : readableOn(sb);
  },
  panel: (g) => g('background'),
  input: (g) => mix(g('background'), g('foreground'), 0.06),
  input_border: (g) => g('border'),
  button: (g) => g('accent'),
  button_foreground: (g) => readableOn(g('button')),
  button_hover: (g) => mix(g('button'), g('foreground'), 0.14),
  scrollbar: (g) => mix(g('background'), g('foreground'), 0.3),
  scrollbar_hover: (g) => mix(g('background'), g('foreground'), 0.45),
  widget: (g) => g('sidebar'),
  line_highlight: (g) => mix(g('background'), g('foreground'), 0.05),
  cursor: (g) => g('foreground'),
  match_highlight: (g) => mix(g('background'), g('accent'), 0.4),
};

// operator / variable / identifier fall back to the ui foreground (handled in getSyntax).
const SYNTAX_RULES: Record<string, (g: Get) => string | undefined> = {
  time: (g) => g('number'),
  constant: (g) => g('number'),
};

function pickBase(raw: RawTheme): ThemeBase {
  return raw.base === 'light' ? 'light' : 'dark';
}

export function resolveTheme(name: string, raw: RawTheme): ResolvedTheme {
  const base = pickBase(raw);
  const def: Palette = base === 'light' ? LIGHT : DARK;
  const filled: string[] = [];
  const warnings: string[] = [];

  const provided = (section: 'ui' | 'syntax', key: string): string | undefined => {
    const v = raw[section]?.[key];
    if (v === undefined || v === null || v === '') return undefined;
    if (isHexColor(v)) return normalizeHex(v);
    warnings.push(`${section}.${key}: "${String(v)}" is not a #rrggbb color`);
    return undefined;
  };

  const ui: Record<string, string> = {};
  const syntax: Record<string, string> = {};
  const resolving = new Set<string>();

  const getUi: Get = (key) => {
    const have = ui[key];
    if (have) return have;
    const p = provided('ui', key);
    if (p) return (ui[key] = p);
    if (resolving.has(`ui.${key}`)) return def.ui[key]!;
    resolving.add(`ui.${key}`);
    const derived = UI_RULES[key]?.(getUi, base);
    resolving.delete(`ui.${key}`);
    filled.push(`ui.${key}`);
    return (ui[key] = derived ?? def.ui[key]!);
  };
  const getSyntax: Get = (key) => {
    const have = syntax[key];
    if (have) return have;
    const p = provided('syntax', key);
    if (p) return (syntax[key] = p);
    if (resolving.has(`syntax.${key}`)) return def.syntax[key]!;
    resolving.add(`syntax.${key}`);
    // Syntax rules read other syntax keys; fall back to the theme's ui foreground.
    const derived = key === 'operator' || key === 'variable' || key === 'identifier'
      ? getUi('foreground')
      : SYNTAX_RULES[key]?.(getSyntax);
    resolving.delete(`syntax.${key}`);
    filled.push(`syntax.${key}`);
    return (syntax[key] = derived ?? def.syntax[key]!);
  };

  // Primitives first so rules that read them see the theme's own values.
  for (const v of UI_VARS) getUi(v.key);
  for (const v of SYNTAX_VARS) getSyntax(v.key);

  const colorOr = (v: unknown, fallback: string) => (isHexColor(v) ? normalizeHex(v) : fallback);
  const series: string[] = [];
  if (Array.isArray(raw.chart?.series)) {
    for (const c of raw.chart.series) if (isHexColor(c)) series.push(normalizeHex(c));
  }
  for (const c of def.chart.series) {
    if (series.length >= Math.max(SERIES_MIN, def.chart.series.length)) break;
    series.push(c);
  }
  const chart = {
    up: colorOr(raw.chart?.up, def.chart.up),
    down: colorOr(raw.chart?.down, def.chart.down),
    series,
  };

  const out: ResolvedTheme = { name, base, ui, syntax, chart, filled, warnings };
  if (raw.source) out.source = raw.source;
  return out;
}

/** CSS custom properties for :root. */
export function cssVarsFor(t: ResolvedTheme): Record<string, string> {
  const out: Record<string, string> = {};
  for (const v of UI_VARS) out[v.css] = t.ui[v.key]!;
  for (const v of SYNTAX_VARS) out[v.css] = t.syntax[v.key]!;
  out['--chart-up'] = t.chart.up;
  out['--chart-down'] = t.chart.down;
  t.chart.series.forEach((c, i) => { out[`${CSS_PREFIX_SERIES}${i + 1}`] = c; });
  return out;
}
