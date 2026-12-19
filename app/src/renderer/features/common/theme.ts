// Chart theme for the current workbench theme. The workbench exposes the active theme as `services.theme.current`
// (a ResolvedTheme: ui colors plus the `chart` palette of the theme file); charts follow it.

import { themeFromScrub } from '../../../lib/charts/theme.ts';
import type { ChartTheme } from '../../../lib/charts/types.ts';
import type { ResolvedTheme } from '../../theme/resolve.ts';
import { svc } from '../host.ts';

export function activeTheme(): ResolvedTheme | null {
  try {
    return (svc().theme?.current as ResolvedTheme | undefined) ?? null;
  } catch {
    return null;
  }
}

function cssVar(name: string): string {
  return getComputedStyle(document.documentElement).getPropertyValue(name).trim();
}

/** ChartTheme from the theme, or from the CSS variables when no theme object is at hand. */
export function chartTheme(theme?: ResolvedTheme | null): ChartTheme {
  const t = theme ?? activeTheme();
  const base = t ? themeFromScrub(t) : themeFromScrub({
    base: document.documentElement.dataset.themeBase,
    ui: { background: cssVar('--background'), foreground: cssVar('--foreground'), muted: cssVar('--muted'), border: cssVar('--border'), accent: cssVar('--accent'), panel: cssVar('--panel') },
    chart: { up: cssVar('--chart-up'), down: cssVar('--chart-down'), series: [1, 2, 3, 4, 5, 6, 7, 8].map((i) => cssVar(`--chart-series-${i}`)).filter(Boolean) },
  });
  const font = cssVar('--font-ui');
  return font ? { ...base, font } : base;
}

export function monoFont(): string {
  return cssVar('--font-mono') || 'Consolas, "Cascadia Mono", monospace';
}
