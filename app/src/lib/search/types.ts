// Shared types for the math/docs search. Erasable TypeScript only (node strips types in tests).

export interface CatalogParam {
  name: string;
  type: string;
  default?: string | null;
}

export interface CatalogFn {
  name: string;
  aliases?: string[];
  category: string;
  kind: 'pure' | 'series' | 'stream';
  sig: string;
  summary: string;
  formula?: string;
  description?: string;
  keywords?: string[];
  example?: string;
  example_text?: string;
  result?: string;
  see_also?: string[];
  params?: CatalogParam[];
  returns?: string;
}

export interface CatalogConst {
  name: string;
  aliases?: string[];
  category: string;
  type: string;
  value: string;
  unit?: string;
  summary: string;
  keywords?: string[];
}

export interface CatalogKeyword {
  name: string;
  summary: string;
  syntax?: string;
  example?: string;
  aliases?: string[];
  keywords?: string[];
}

export interface CatalogPage {
  id: string;
  title: string;
  path: string;
  headings: string[];
  summary?: string;
}

export interface Catalog {
  version: number;
  functions: CatalogFn[];
  constants: CatalogConst[];
  keywords?: CatalogKeyword[];
  pages?: CatalogPage[];
}

export type Kind = 'pure' | 'series' | 'stream' | 'const' | 'keyword' | 'page';
export const ALL_KINDS: readonly Kind[] = ['pure', 'series', 'stream', 'const', 'keyword', 'page'];

export type Entry = CatalogFn | CatalogConst | CatalogKeyword | CatalogPage;

export type Range = [number, number];

export type MatchVia = 'term' | 'synonym' | 'fuzzy' | 'prefix' | 'formula';

export interface FieldMatch {
  field: 'name' | 'alias' | 'keyword' | 'summary' | 'category' | 'formula' | 'description' | 'params' | 'syntax';
  text: string;
  ranges: Range[];
  via: MatchVia;
}

export interface Snippet {
  field: FieldMatch['field'];
  text: string;
  ranges: Range[];
}

export interface Result {
  id: string;
  kind: Kind;
  name: string;
  score: number;
  summary: string;
  category: string;
  /** Present for functions: `name(a: float) -> float`. */
  signature?: string;
  exact?: boolean;
  matches: FieldMatch[];
  snippet: Snippet | null;
  entry: Entry;
}

export interface SearchOptions {
  limit?: number;
  offset?: number;
  /** Restrict to these kinds. */
  kind?: Kind | Kind[];
  /** Category prefix ("statistics" matches "statistics/normalization"). */
  category?: string | string[];
  /** Skip highlight/snippet computation (faster, used by internal callers). */
  noHighlight?: boolean;
}

export interface FacetCount {
  key: string;
  count: number;
}

export interface SearchResponse {
  results: Result[];
  /** Total matches before limit/offset. */
  total: number;
  /** Counts over the matches ignoring the kind and category filters so chips can show alternatives. */
  facets: { kinds: FacetCount[]; categories: FacetCount[] };
  /** Spell-corrected query when some token was not found, else null. */
  correction: string | null;
  /** The query after operators and intent phrases were removed. */
  core: string;
  /** True when the query was interpreted as a formula/symbol query. */
  formulaMode: boolean;
  /** True when the query was interpreted as a signature query. */
  sigMode: boolean;
  ms: number;
}

export interface Suggestion {
  text: string;
  type: 'name' | 'alias' | 'phrase' | 'category' | 'term';
  kind?: Kind;
}

export interface RelatedItem {
  id: string;
  name: string;
  kind: Kind;
  reason: 'see_also' | 'linked_from' | 'similar' | 'category';
  score: number;
  summary: string;
}

export interface CategoryNode {
  path: string;
  label: string;
  count: number;
  children: CategoryNode[];
}

export interface BuildOptions {
  pages?: CatalogPage[];
  keywords?: CatalogKeyword[];
}
