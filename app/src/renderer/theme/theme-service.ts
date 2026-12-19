// Themes: resolved from config.load().themes, applied as CSS variables on :root plus a Monaco theme. The last theme's
// variables are cached in localStorage so boot.ts can paint the right colors before the workbench loads.

import { bus, registerCommand, services } from '../api.ts';
import { Emitter } from '../lib/disposable.ts';
import { toMonacoTheme } from '../monaco/theme-map.ts';
import { monaco } from '../monaco/setup.ts';
import type { QuickItem } from '../workbench/quickinput.ts';
import { DARK, LIGHT } from './defaults.ts';
import { cssVarsFor, resolveTheme, type RawTheme, type ResolvedTheme } from './resolve.ts';

const CACHE_KEY = 'scrub.theme.cache';
const FALLBACK = 'Scrub Dark';

function builtinRaw(p: typeof DARK, base: 'dark' | 'light'): RawTheme {
  return { base, ui: { ...p.ui }, syntax: { ...p.syntax }, chart: { up: p.chart.up, down: p.chart.down, series: [...p.chart.series] } };
}

export class ThemeService {
  readonly onDidChange = new Emitter<ResolvedTheme>();
  current: ResolvedTheme = resolveTheme(FALLBACK, builtinRaw(DARK, 'dark'));
  private themes = new Map<string, ResolvedTheme>();
  private previewing = false;
  private monacoDefined = new Set<string>();
  private monacoIds = new Map<string, string>();

  /** Resolves every theme from the config (call after config.load) and applies the configured one. */
  refresh(): void {
    this.themes.clear();
    this.monacoDefined.clear(); // an edited theme file must be defined again, not reused

    const raw = services.config.themes();
    for (const [name, t] of Object.entries(raw)) this.themes.set(name, resolveTheme(name, t));
    // The sidecar normally ships the built-ins; keep the app usable when it does not.
    if (!this.themes.has('Scrub Dark')) this.themes.set('Scrub Dark', resolveTheme('Scrub Dark', builtinRaw(DARK, 'dark')));
    if (!this.themes.has('Scrub Light')) this.themes.set('Scrub Light', resolveTheme('Scrub Light', builtinRaw(LIGHT, 'light')));
    for (const t of this.themes.values()) {
      for (const w of t.warnings) console.warn(`[scrub] theme "${t.name}": ${w}`);
    }
    this.monacoDefined.clear();
    if (!this.previewing) this.applyByName(this.configuredName());
  }

  list(): ResolvedTheme[] {
    return [...this.themes.values()].sort((a, b) => a.name.localeCompare(b.name));
  }

  get(name: string): ResolvedTheme | undefined {
    return this.themes.get(name);
  }

  configuredName(): string {
    const n = services.config.get<string>('ui.theme', FALLBACK);
    return this.themes.has(n) ? n : FALLBACK;
  }

  /** Applies a theme now without saving it. */
  applyByName(name: string): void {
    const t = this.themes.get(name) ?? this.themes.get(FALLBACK);
    if (!t) return;
    this.apply(t);
  }

  /** Applies and saves in the global scrub.toml (`[ui] theme`). */
  async setTheme(name: string): Promise<void> {
    this.applyByName(name);
    await services.config.set('ui.theme', name, 'global');
  }

  private apply(t: ResolvedTheme): void {
    this.current = t;
    const vars = cssVarsFor(t);
    const root = document.documentElement;
    for (const [k, v] of Object.entries(vars)) root.style.setProperty(k, v);
    root.dataset.themeBase = t.base;
    root.style.colorScheme = t.base;
    if (!this.previewing) {
      try { localStorage.setItem(CACHE_KEY, JSON.stringify({ vars, base: t.base })); } catch { /* quota: next start flashes once */ }
    }
    const id = this.monacoThemeId(t);
    monaco.editor.setTheme(id);
    this.onDidChange.fire(t);
    bus.emit('theme.changed', { theme: t });
  }

  /** Monaco accepts only [a-z0-9-] in theme ids, so "Scrub Dark" becomes "theme-scrub-dark"; two names that slug alike get a number. */
  private monacoThemeId(t: ResolvedTheme): string {
    let id = this.monacoIds.get(t.name);
    if (!id) {
      const slug = `theme-${t.name.toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-+|-+$/g, '')}`;
      let candidate = slug;
      for (let n = 2; [...this.monacoIds.values()].includes(candidate); n++) candidate = `${slug}-${n}`;
      id = candidate;
      this.monacoIds.set(t.name, id);
    }
    if (!this.monacoDefined.has(id)) {
      monaco.editor.defineTheme(id, toMonacoTheme(t));
      this.monacoDefined.add(id);
    }
    return id;
  }

  /** "Preferences: Color Theme": live preview while moving through the list, Esc restores. */
  async pick(): Promise<void> {
    const original = this.current.name;
    const items: Array<QuickItem & { name: string }> = this.list().map((t) => ({
      label: t.name,
      description: t.name === original ? 'current' : '',
      detail: t.base === 'light' ? 'Light' : 'Dark',
      icon: 'symbol-color',
      name: t.name,
    }));
    this.previewing = true;
    let accepted = false;
    try {
      const chosen = await services.quickInput.pick({
        placeholder: 'Select Color Theme (Up/Down to preview)',
        items,
        activeLabel: original,
        onActive: (it) => { if (it) this.applyByName((it as { name: string }).name); },
        onCancel: () => { this.applyByName(original); },
      });
      if (chosen) accepted = true;
      if (chosen) {
        this.previewing = false;
        await this.setTheme(chosen.name);
      }
    } finally {
      this.previewing = false;
      if (!accepted) this.applyByName(original);
    }
  }
}

export function activateThemeCommands(): void {
  registerCommand('preferences.colorTheme', () => services.theme.pick(), { title: 'Preferences: Color Theme', category: 'Preferences', keywords: ['theme', 'colors'] });
}
