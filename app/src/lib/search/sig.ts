// Signature helpers shared by the engine and the panel.

import type { CatalogFn, CatalogParam, CatalogConst, CatalogKeyword, Entry, Kind } from './types.ts';

export interface ParsedSig {
  params: CatalogParam[];
  returns: string;
}

/** Parse `(a: float, n: int = 2) -> float`. Tolerant: returns null when the text does not look like a signature. */
export function parseSignature(sig: string): ParsedSig | null {
  const m = /^\s*\(([\s\S]*)\)\s*->\s*([\s\S]+?)\s*$/.exec(sig);
  if (!m) return null;
  const parts: string[] = [];
  let depth = 0;
  let cur = '';
  for (const ch of m[1]) {
    if (ch === ',' && depth === 0) { parts.push(cur); cur = ''; continue; }
    if (ch === '(' || ch === '[' || ch === '<') depth++;
    if (ch === ')' || ch === ']' || ch === '>') depth--;
    cur += ch;
  }
  if (cur.trim()) parts.push(cur);
  const params: CatalogParam[] = [];
  for (const p of parts) {
    const pm = /^\s*([A-Za-z_][A-Za-z0-9_]*)\s*:\s*([A-Za-z_][A-Za-z0-9_]*)\s*(?:=\s*([\s\S]+?))?\s*$/.exec(p);
    if (!pm) return null;
    params.push({ name: pm[1], type: pm[2], default: pm[3] ?? null });
  }
  return { params, returns: m[2] };
}

export function fnParams(e: CatalogFn): CatalogParam[] {
  if (e.params && e.params.length) return e.params;
  return parseSignature(e.sig)?.params ?? [];
}

export function fnReturns(e: CatalogFn): string {
  return e.returns ?? parseSignature(e.sig)?.returns ?? '';
}

/** `zscore(x: float, mean: float, sd: float) -> float` */
export function fullSignature(e: CatalogFn): string {
  const ps = fnParams(e).map((p) => `${p.name}: ${p.type}${p.default != null && p.default !== '' ? ` = ${p.default}` : ''}`);
  return `${e.name}(${ps.join(', ')}) -> ${fnReturns(e)}`;
}

/** Call with placeholder arguments for the required parameters: `zscore(x, mean, sd)`. */
export function callSnippet(e: CatalogFn): string {
  const ps = fnParams(e).filter((p) => p.default == null || p.default === '');
  return `${e.name}(${ps.map((p) => p.name).join(', ')})`;
}

export function constValueText(e: CatalogConst): string {
  return e.unit ? `${e.value} ${e.unit}` : String(e.value);
}

/** Text the panel inserts for an entry of any kind. */
export function insertSnippet(kind: Kind, entry: Entry): string {
  if (kind === 'pure' || kind === 'series' || kind === 'stream') return callSnippet(entry as CatalogFn);
  if (kind === 'const') return (entry as CatalogConst).name;
  if (kind === 'keyword') {
    const k = entry as CatalogKeyword;
    return (k.example ?? k.syntax ?? k.name).trimEnd();
  }
  return '';
}
