// Classic script loaded before the bundle: applies the last used theme's CSS variables synchronously so the window
// never flashes the wrong colors while the workbench loads. The theme service writes the cache (see theme/theme-service.ts).

interface ThemeCache {
  vars: Record<string, string>;
  base: 'dark' | 'light';
}

try {
  const raw = localStorage.getItem('scrub.theme.cache');
  if (raw) {
    const cache = JSON.parse(raw) as ThemeCache;
    const root = document.documentElement;
    for (const [k, v] of Object.entries(cache.vars)) root.style.setProperty(k, v);
    root.dataset.themeBase = cache.base;
    root.style.colorScheme = cache.base;
  }
} catch {
  /* a corrupt cache only costs one flash */
}
