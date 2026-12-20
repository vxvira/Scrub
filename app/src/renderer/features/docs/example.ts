// The program behind "Try it": the catalog example wrapped so that it prints its value. Pure.

import type { CatalogConst, CatalogFn, CatalogKeyword, Entry, Kind } from '../../../lib/search/types.ts';

/**
 * A catalog `example` is one expression (`zscore(1.2, 1, 0.5)`), so it runs as `say <expr>;`. Stream functions carry an
 * `example_text` with an `over` snippet, and keywords an `example` made of statements: those run as they are.
 * Returns null when the entry has nothing to run.
 */
export function exampleProgram(kind: Kind, entry: Entry): string | null {
  if (kind === 'pure' || kind === 'series') {
    const ex = (entry as CatalogFn).example?.trim();
    return ex ? `say ${ex};\n` : null;
  }
  if (kind === 'stream') {
    const t = ((entry as CatalogFn).example_text ?? (entry as CatalogFn).example)?.trim();
    return t ? `${t}\n` : null;
  }
  if (kind === 'const') return `say ${(entry as CatalogConst).name};\n`;
  if (kind === 'keyword') {
    const ex = (entry as CatalogKeyword).example?.trim();
    return ex ? `${ex}\n` : null;
  }
  return null;
}

/** The text shown as the example of an entry (before running it). */
export function exampleText(kind: Kind, entry: Entry): string | null {
  if (kind === 'stream') {
    const f = entry as CatalogFn;
    return (f.example_text ?? f.example ?? '').trim() || null;
  }
  if (kind === 'pure' || kind === 'series') return (entry as CatalogFn).example?.trim() || null;
  if (kind === 'keyword') return (entry as CatalogKeyword).example?.trim() || null;
  return null;
}
