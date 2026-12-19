// Bundles the app into dist/ (no dev server, no watch mode):
//   dist/main/main.js, preload.js           Electron main + sandboxed preload (CommonJS, electron external)
//   dist/renderer/index.html, main.js ...   workbench (ESM, code split), boot.js (classic, applies the cached theme early)
//   dist/renderer/workers/*.js              Monaco editor / json / css workers (classic IIFE workers)
//   dist/renderer/codicons, xterm           icon font + terminal css, copied as-is
//   dist/stdlib/{themes,charts}             built-in themes and chart types
// Usage: node build.mjs [--prod]

import * as esbuild from 'esbuild';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = path.dirname(fileURLToPath(import.meta.url));
const repo = path.resolve(root, '..');
const dist = path.join(root, 'dist');
const prod = process.argv.includes('--prod');

const at = (...p) => path.join(root, ...p);

// Monaco ships its own codicon.css/ttf; the workbench uses @vscode/codicons (copied below) for everything, so the
// bundled duplicate font is dropped. Monaco's runtime-generated icon rules use the same codepoints.
const dropMonacoCodicons = {
  name: 'drop-monaco-codicons',
  setup(b) {
    b.onResolve({ filter: /codicons[\\/]codicon[\\/]codicon\.css$/ }, (a) => ({ path: a.path, namespace: 'empty-css' }));
    b.onLoad({ filter: /.*/, namespace: 'empty-css' }, () => ({ contents: '', loader: 'css' }));
  },
};
const common = {
  bundle: true,
  sourcemap: prod ? false : 'linked',
  minify: prod,
  legalComments: 'none',
  logLevel: 'info',
  absWorkingDir: root,
};

fs.rmSync(dist, { recursive: true, force: true });
fs.mkdirSync(path.join(dist, 'renderer', 'workers'), { recursive: true });

// --- main + preload (node) -----------------------------------------------------------------------
await esbuild.build({
  ...common,
  entryPoints: { main: at('src/main/main.ts'), preload: at('src/main/preload.ts') },
  outdir: at('dist/main'),
  platform: 'node',
  format: 'cjs',
  target: 'node22',
  external: ['electron'],
});

// --- renderer (browser, ESM with code splitting so Monaco language definitions load lazily) -------
await esbuild.build({
  ...common,
  entryPoints: { main: at('src/renderer/main.ts') },
  outdir: at('dist/renderer'),
  platform: 'browser',
  format: 'esm',
  splitting: true,
  target: 'chrome140',
  chunkNames: 'chunks/[name]-[hash]',
  assetNames: 'assets/[name]-[hash]',
  loader: { '.ttf': 'file', '.woff': 'file', '.woff2': 'file', '.svg': 'dataurl', '.png': 'dataurl' },
  plugins: [dropMonacoCodicons],
  define: { 'process.env.NODE_ENV': prod ? '"production"' : '"development"' },
});

// --- boot script: classic, tiny, runs before the bundle to avoid a theme flash --------------------
await esbuild.build({
  ...common,
  entryPoints: { boot: at('src/renderer/boot.ts') },
  outdir: at('dist/renderer'),
  platform: 'browser',
  format: 'iife',
  target: 'chrome140',
});

// --- Monaco workers (classic scripts; Worker('./workers/x.js') relative to index.html) -------------
await esbuild.build({
  ...common,
  entryPoints: {
    'editor.worker': 'monaco-editor/editor/editor.worker.js',
    'json.worker': 'monaco-editor/languages/features/json/json.worker.js',
    'css.worker': 'monaco-editor/languages/features/css/css.worker.js',
  },
  outdir: at('dist/renderer/workers'),
  platform: 'browser',
  format: 'iife',
  target: 'chrome140',
});

// --- static files ----------------------------------------------------------------------------------
function copyFile(from, to) {
  fs.mkdirSync(path.dirname(to), { recursive: true });
  fs.copyFileSync(from, to);
}

function copyTree(from, to, accept) {
  if (!fs.existsSync(from)) return 0;
  let n = 0;
  for (const e of fs.readdirSync(from, { withFileTypes: true })) {
    const src = path.join(from, e.name);
    const dst = path.join(to, e.name);
    if (e.isDirectory()) n += copyTree(src, dst, accept);
    else if (!accept || accept(e.name)) { copyFile(src, dst); n++; }
  }
  return n;
}

copyFile(at('src/renderer/index.html'), at('dist/renderer/index.html'));

const codicons = at('node_modules/@vscode/codicons/dist');
copyFile(path.join(codicons, 'codicon.css'), at('dist/renderer/codicons/codicon.css'));
copyFile(path.join(codicons, 'codicon.ttf'), at('dist/renderer/codicons/codicon.ttf'));
copyFile(at('node_modules/@xterm/xterm/css/xterm.css'), at('dist/renderer/xterm/xterm.css'));

const themes = copyTree(path.join(repo, 'stdlib', 'themes'), at('dist/stdlib/themes'), (n) => n.endsWith('.theme'));
const charts = copyTree(path.join(repo, 'stdlib', 'charts'), at('dist/stdlib/charts'), (n) => n.endsWith('.chart'));
console.log(`copied ${themes} theme(s), ${charts} chart(s)`);
console.log(`build ok${prod ? ' (prod)' : ''} -> ${dist}`);
