// State and queries of the Docs view over the search engine (src/lib/search). Pure: no DOM, no workbench imports.

import {
  buildIndex, categories as indexCategories, lookup, related, searchFull, type Doc, type Index,
} from '../../../lib/search/engine.ts';
import type {
  Catalog, CatalogFn, CategoryNode, Entry, FacetCount, Kind, RelatedItem, Result, SearchResponse,
} from '../../../lib/search/types.ts';
import type { PageRef } from './links.ts';

export interface Filters {
  query: string;
  kinds: Kind[];
  categories: string[];
}

export function emptyFilters(): Filters {
  return { query: '', kinds: [], categories: [] };
}

export function hasFilters(f: Filters): boolean {
  return f.query.trim() !== '' || f.kinds.length > 0 || f.categories.length > 0;
}

export function toggle<T>(list: readonly T[], item: T): T[] {
  return list.includes(item) ? list.filter((x) => x !== item) : [...list, item];
}

const KIND_LABELS: Record<Kind, string> = {
  pure: 'function', series: 'series function', stream: 'stream function', const: 'constant', keyword: 'keyword', page: 'guide',
};

export function kindLabel(k: Kind): string {
  return KIND_LABELS[k] ?? k;
}

/** `statistics/normalization` -> `Statistics / normalization`. */
export function categoryLabel(path: string): string {
  const parts = path.split('/').filter(Boolean).map((p) => p.replace(/_/g, ' '));
  if (parts.length === 0) return '';
  parts[0] = parts[0]!.charAt(0).toUpperCase() + parts[0]!.slice(1);
  return parts.join(' / ');
}

export interface Segment {
  text: string;
  hit: boolean;
}

/** Splits `text` at the match ranges (`[start, end)`, may overlap or be unsorted) for highlighting. */
export function highlightParts(text: string, ranges: ReadonlyArray<readonly [number, number]>): Segment[] {
  const clipped = ranges
    .map(([a, b]) => [Math.max(0, Math.min(text.length, a)), Math.max(0, Math.min(text.length, b))] as [number, number])
    .filter(([a, b]) => b > a)
    .sort((x, y) => x[0] - y[0] || x[1] - y[1]);
  const merged: Array<[number, number]> = [];
  for (const r of clipped) {
    const last = merged[merged.length - 1];
    if (last && r[0] <= last[1]) last[1] = Math.max(last[1], r[1]);
    else merged.push([r[0], r[1]]);
  }
  const out: Segment[] = [];
  let pos = 0;
  for (const [a, b] of merged) {
    if (a > pos) out.push({ text: text.slice(pos, a), hit: false });
    out.push({ text: text.slice(a, b), hit: true });
    pos = b;
  }
  if (pos < text.length) out.push({ text: text.slice(pos), hit: false });
  return out;
}

export interface DocsResult {
  results: Result[];
  total: number;
  facets: { kinds: FacetCount[]; categories: FacetCount[] };
  correction: string | null;
}

export class DocsIndex {
  readonly index: Index;
  readonly catalog: Catalog;
  readonly pages: PageRef[];

  constructor(catalog: Catalog) {
    this.catalog = catalog;
    this.index = buildIndex(catalog);
    this.pages = (catalog.pages ?? []).map((p) => ({ id: p.id, title: p.title, path: p.path }));
  }

  /** Search with the facet filters; with an empty query the filters alone list entries (browse by facet). */
  query(f: Filters, limit = 40): DocsResult | null {
    if (!hasFilters(f)) return null;
    const opts = {
      limit,
      ...(f.kinds.length ? { kind: f.kinds } : {}),
      ...(f.categories.length ? { category: f.categories } : {}),
    };
    if (f.query.trim() === '') return this.listFiltered(f, limit);
    const r: SearchResponse = searchFull(this.index, f.query, opts);
    return { results: r.results, total: r.total, facets: r.facets, correction: r.correction };
  }

  private listFiltered(f: Filters, limit: number): DocsResult {
    const docs = this.index.docs.filter((d) => !d.dead
      && (f.kinds.length === 0 || f.kinds.includes(d.kind))
      && (f.categories.length === 0 || f.categories.some((c) => d.category === c || d.category.startsWith(`${c}/`))));
    docs.sort((a, b) => (a.name < b.name ? -1 : a.name > b.name ? 1 : 0));
    const results = docs.slice(0, limit).map(docToResult);
    const count = (key: (d: Doc) => string) => {
      const m = new Map<string, number>();
      for (const d of docs) m.set(key(d), (m.get(key(d)) ?? 0) + 1);
      return [...m.entries()].map(([k, n]) => ({ key: k, count: n })).sort((a, b) => b.count - a.count);
    };
    return { results, total: docs.length, facets: { kinds: count((d) => d.kind), categories: count((d) => d.category) }, correction: null };
  }

  /** The entry for a name or id (functions first when several kinds share a name). */
  find(nameOrId: string): Result | null {
    const d = lookup(this.index, nameOrId);
    return d ? docToResult(d) : null;
  }

  related(nameOrId: string, limit = 8): RelatedItem[] {
    return related(this.index, nameOrId, limit);
  }

  categoryTree(): CategoryNode[] {
    return indexCategories(this.index);
  }

  /** Entries directly in or below the category `path`, by name. */
  listCategory(path: string): Result[] {
    return this.index.docs
      .filter((d) => !d.dead && d.category && (d.category === path || d.category.startsWith(`${path}/`)))
      .sort((a, b) => (a.name < b.name ? -1 : a.name > b.name ? 1 : 0))
      .map(docToResult);
  }
}

export function docToResult(d: Doc): Result {
  const r: Result = {
    id: d.id, kind: d.kind, name: d.name, score: 0, summary: d.summary, category: d.category, matches: [], snippet: null, entry: d.entry as Entry,
  };
  if (d.kind === 'pure' || d.kind === 'series' || d.kind === 'stream') r.signature = `${d.name}${(d.entry as CatalogFn).sig}`;
  return r;
}
