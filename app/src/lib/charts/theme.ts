// Chart themes. The app theme (FORMATS section 6) supplies ui.background/foreground/... and chart.up/down/series.

import { mixColors } from './colors.ts';
import type { ChartTheme } from './types.ts';

const FONT = '"Segoe UI", system-ui, -apple-system, "Helvetica Neue", Arial, sans-serif';

export const darkTheme: ChartTheme = {
  name: 'dark',
  bg: '#0b0e14',
  fg: '#c8d3e6',
  muted: '#7a869a',
  grid: '#1b2230',
  accent: '#7aa2f7',
  up: '#26a69a',
  down: '#ef5350',
  series: ['#7aa2f7', '#f78c6c', '#c3e88d', '#c792ea', '#ffcb6b', '#89ddff'],
  font: FONT,
  fontSize: 11,
  tooltipBg: '#141a26',
};

export const lightTheme: ChartTheme = {
  name: 'light',
  bg: '#ffffff',
  fg: '#24292f',
  muted: '#6e7781',
  grid: '#e3e7ec',
  accent: '#0969da',
  up: '#1a7f37',
  down: '#cf222e',
  series: ['#0969da', '#bc4c00', '#1a7f37', '#8250df', '#9a6700', '#0a7b83'],
  font: FONT,
  fontSize: 11,
  tooltipBg: '#f6f8fa',
};

interface ScrubThemeLike {
  name?: string;
  base?: string;
  ui?: Record<string, string | undefined>;
  chart?: { up?: string; down?: string; series?: string[] };
}

/** Build a ChartTheme from a theme as delivered by `config.load` (base fills the gaps). */
export function themeFromScrub(t: ScrubThemeLike | undefined | null): ChartTheme {
  if (!t) return darkTheme;
  const base = t.base === 'light' ? lightTheme : darkTheme;
  const ui = t.ui ?? {};
  const bg = ui.background ?? base.bg;
  const fg = ui.foreground ?? base.fg;
  return {
    name: t.name ?? base.name,
    bg,
    fg,
    muted: ui.muted ?? mixColors(fg, bg, 0.45),
    grid: ui.border ? mixColors(ui.border, bg, 0.35) : mixColors(bg, fg, 0.1),
    accent: ui.accent ?? base.accent,
    up: t.chart?.up ?? base.up,
    down: t.chart?.down ?? base.down,
    series: t.chart?.series && t.chart.series.length > 0 ? t.chart.series : base.series,
    font: base.font,
    fontSize: base.fontSize,
    tooltipBg: ui.panel ?? ui.input ?? base.tooltipBg,
  };
}
