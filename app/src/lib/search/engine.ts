// Search engine over the math catalog: BM25F ranking, stemming, concept expansion, typo tolerance,
// formula/symbol matching and signature search. Pure TypeScript, no DOM, erasable syntax only.

import type {
  BuildOptions, Catalog, CatalogConst, CatalogFn, CatalogKeyword, CatalogPage, CategoryNode, Entry, FacetCount, FieldMatch, Kind,
  MatchVia, Range, RelatedItem, Result, SearchOptions, SearchResponse, Snippet, Suggestion,
} from './types.ts';
import { tokenize, nameWords, nameKey, stem, isStopWord, isQueryStopWord, formulaAtoms, looksLikeFormula } from './text.ts';
import type { Tok } from './text.ts';
import { osaDistance, maxEdits, trigrams } from './fuzzy.ts';
import { CONCEPT_GROUPS } from './synonyms.ts';
import { parseQuery } from './query.ts';
import type { ParsedQuery, SigQuery } from './query.ts';
import { fnParams, fnReturns, fullSignature, parseSignature } from './sig.ts';

// ---------------------------------------------------------------------------------------------
// Constants
// ---------------------------------------------------------------------------------------------

const NF = 8;
const FN = 0, FA = 1, FK = 2, FS = 3, FC = 4, FF = 5, FD = 6, FP = 7;
const FIELD_W = [10, 8, 5, 3, 2, 2, 1, 2];
const FIELD_B = [0.15, 0.15, 0.5, 0.6, 0.3, 0.5, 0.75, 0.3];
const K1 = 6;
const KIND_ORDER: Record<Kind, number> = { pure: 0, series: 1, stream: 2, const: 3, keyword: 4, page: 5 };
const FIELD_NAMES: FieldMatch['field'][] = ['name', 'alias', 'keyword', 'summary', 'category', 'formula', 'description', 'params'];

export interface Doc {
  id: string;
  kind: Kind;
  name: string;
  aliases: string[];
  category: string;
  summary: string;
  keywords: string[];
  description: string;
  entry: Entry;
  ptypes: string[];
  pnames: string[];
  ndefaults: number;
  ret: string;
  fatoms: string[];
  seeAlso: string[];
  dead: boolean;
}

interface TermEntry { df: number; post: number[] }

interface Streams { names: string[][]; kws: string[][]; sum: string[]; desc: string[] }

export interface Index {
  v: number;
  docs: Doc[];
  nAlive: number;
  cap: number;
  terms: Map<string, TermEntry>;
  lens: Uint16Array[];
  sumLen: Float64Array;
  invNorm: Float32Array[];
  normDirty: boolean;
  sfWords: string[];
  sfStem: string[];
  sfCount: number[];
  sfMap: Map<string, number>;
  tri: Map<string, number[]>;
  triBuilt: number;
  sfSorted: string[] | null;
  nameMap: Map<string, number[]>;
  sortedKeys: { key: string; d: number }[] | null;
  byId: Map<string, number>;
  byName: Map<string, number[]>;
  fidx: Map<string, number[]>;
  streams: Map<number, Streams>;
  phrases: Map<string, number> | null;
  scratch: Scratch | null;
}

interface Scratch {
  total: Float64Array; cover: Float64Array; tflag: Uint8Array; tlist: number[];
  ub: Float64Array; us: Float64Array; uflag: Uint8Array; ulist: number[];
  aa: Float64Array; ac: Uint8Array; alist: number[];
}

// ---------------------------------------------------------------------------------------------
// Concept groups (synonyms)
// ---------------------------------------------------------------------------------------------

interface ConceptPhrase { stems: string[]; words: string[]; weak: boolean }
interface Concepts {
  groups: ConceptPhrase[][];
  byKey: Map<string, number[]>;
  maxLen: number;
}
let concepts: Concepts | null = null;

function phraseWords(text: string): string[] {
  return tokenize(text).map((t) => t.w);
}

function getConcepts(): Concepts {
  if (concepts) return concepts;
  const groups: ConceptPhrase[][] = [];
  const byKey = new Map<string, number[]>();
  let maxLen = 1;
  for (const line of CONCEPT_GROUPS) {
    let weak = false;
    let body = line;
    if (body.startsWith('~')) { weak = true; body = body.slice(1); }
    const phrases: ConceptPhrase[] = [];
    for (const p of body.split('|')) {
      const words = phraseWords(p.trim());
      if (!words.length) continue;
      phrases.push({ stems: words.map(stem), words, weak });
    }
    if (phrases.length < 2) continue;
    const gi = groups.length;
    groups.push(phrases);
    for (const ph of phrases) {
      const key = ph.stems.join(' ');
      maxLen = Math.max(maxLen, ph.stems.length);
      const arr = byKey.get(key);
      if (arr) { if (!arr.includes(gi)) arr.push(gi); } else byKey.set(key, [gi]);
    }
  }
  concepts = { groups, byKey, maxLen: Math.min(maxLen, 5) };
  return concepts;
}

export function conceptGroupCount(): number {
  return getConcepts().groups.length;
}

// ---------------------------------------------------------------------------------------------
// Index construction
// ---------------------------------------------------------------------------------------------

const INITIAL_CAP = 256;

function emptyIndex(): Index {
  return {
    v: 1, docs: [], nAlive: 0, cap: INITIAL_CAP, terms: new Map(),
    lens: Array.from({ length: NF }, () => new Uint16Array(INITIAL_CAP)), sumLen: new Float64Array(NF),
    invNorm: Array.from({ length: NF }, () => new Float32Array(INITIAL_CAP)), normDirty: true,
    sfWords: [], sfStem: [], sfCount: [], sfMap: new Map(), tri: new Map(), triBuilt: 0, sfSorted: null,
    nameMap: new Map(), sortedKeys: null, byId: new Map(), byName: new Map(), fidx: new Map(), streams: new Map(),
    phrases: null, scratch: null,
  };
}

function grow(ix: Index, need: number): void {
  if (need <= ix.cap) return;
  let cap = ix.cap;
  while (cap < need) cap *= 2;
  ix.lens = ix.lens.map((a) => { const b = new Uint16Array(cap); b.set(a); return b; });
  ix.invNorm = ix.invNorm.map((a) => { const b = new Float32Array(cap); b.set(a); return b; });
  ix.cap = cap;
  ix.scratch = null;
}

function getScratch(ix: Index): Scratch {
  if (ix.scratch) return ix.scratch;
  const n = ix.cap;
  ix.scratch = {
    total: new Float64Array(n), cover: new Float64Array(n), tflag: new Uint8Array(n), tlist: [],
    ub: new Float64Array(n), us: new Float64Array(n), uflag: new Uint8Array(n), ulist: [],
    aa: new Float64Array(n), ac: new Uint8Array(n), alist: [],
  };
  return ix.scratch;
}

function asArray<T>(v: T[] | undefined | null): T[] {
  return Array.isArray(v) ? v : [];
}

function makeFnDoc(e: CatalogFn, skipFormula = false): Doc {
  const ps = fnParams(e);
  let nd = 0;
  for (let i = ps.length - 1; i >= 0; i--) { if (ps[i].default != null && ps[i].default !== '') nd++; else break; }
  return {
    id: '', kind: e.kind === 'stream' || e.kind === 'series' ? e.kind : 'pure', name: e.name, aliases: asArray(e.aliases), category: e.category ?? '',
    summary: e.summary ?? '', keywords: asArray(e.keywords), description: e.description ?? '', entry: e,
    ptypes: ps.map((p) => p.type.toLowerCase()), pnames: ps.map((p) => p.name), ndefaults: nd,
    ret: fnReturns(e).toLowerCase(), fatoms: e.formula && !skipFormula ? formulaAtoms(e.formula) : [], seeAlso: asArray(e.see_also), dead: false,
  };
}

function makeConstDoc(e: CatalogConst): Doc {
  return {
    id: '', kind: 'const', name: e.name, aliases: asArray(e.aliases), category: e.category ?? '', summary: e.summary ?? '',
    keywords: asArray(e.keywords), description: '', entry: e, ptypes: [], pnames: [], ndefaults: 0, ret: (e.type ?? '').toLowerCase(),
    fatoms: [], seeAlso: [], dead: false,
  };
}

function makeKeywordDoc(e: CatalogKeyword): Doc {
  return {
    id: '', kind: 'keyword', name: e.name, aliases: asArray(e.aliases), category: 'language/keywords', summary: e.summary ?? '',
    keywords: asArray(e.keywords), description: e.example ?? '', entry: e, ptypes: [], pnames: [], ndefaults: 0, ret: '', fatoms: [], seeAlso: [], dead: false,
  };
}

function makePageDoc(e: CatalogPage): Doc {
  return {
    id: '', kind: 'page', name: e.title, aliases: [], category: 'docs', summary: e.summary ?? '', keywords: asArray(e.headings),
    description: '', entry: e, ptypes: [], pnames: [], ndefaults: 0, ret: '', fatoms: [], seeAlso: [], dead: false,
  };
}

function docIdFor(ix: Index, d: Doc): string {
  const base = d.kind === 'const' ? `const:${d.name}` : d.kind === 'keyword' ? `kw:${d.name}` : d.kind === 'page' ? `page:${(d.entry as CatalogPage).id}` : `fn:${d.name}`;
  if (!ix.byId.has(base)) return base;
  if (d.kind === 'pure' || d.kind === 'series' || d.kind === 'stream') {
    const withTypes = `${base}(${d.ptypes.join(',')})`;
    if (!ix.byId.has(withTypes)) return withTypes;
  }
  let n = 2;
  while (ix.byId.has(`${base}#${n}`)) n++;
  return `${base}#${n}`;
}

/** Words of a field with stop words dropped (kept when the whole field consists of stop words). */
function fieldWords(text: string, keepStops = false): string[] {
  if (!text) return [];
  const toks = tokenize(text);
  const out: string[] = [];
  for (const t of toks) if (keepStops || !isStopWord(t.w)) out.push(t.w);
  if (!out.length && toks.length) for (const t of toks) out.push(t.w);
  return out;
}

function formulaWords(atoms: string[]): string[] {
  const out: string[] = [];
  for (const a of atoms) {
    if (/^[a-z]{2,}$/.test(a)) out.push(a);
  }
  return out;
}

function addSurface(ix: Index, w: string, st: string): void {
  const id = ix.sfMap.get(w);
  if (id === undefined) {
    ix.sfMap.set(w, ix.sfWords.length);
    ix.sfWords.push(w);
    ix.sfStem.push(st);
    ix.sfCount.push(1);
    ix.sfSorted = null;
  } else ix.sfCount[id]++;
}

const KIND_WORDS: Record<string, string> = { pure: 'scalar', series: '', stream: 'stream rolling running per row online incremental', const: 'constant', keyword: 'keyword language syntax', page: 'documentation guide' };

function addDocRecord(ix: Index, d: Doc): number {
  const di = ix.docs.length;
  grow(ix, di + 1);
  d.id = docIdFor(ix, d);
  ix.docs.push(d);
  ix.byId.set(d.id, di);
  ix.nAlive++;

  // tokens per field
  const nameAllStop = (s: string) => tokenize(s).every((t) => isStopWord(t.w));
  const fw: string[][] = Array.from({ length: NF }, () => []);
  const nm = nameWords(d.name);
  fw[FN] = nameAllStop(d.name) ? nm : nm.filter((w) => !isStopWord(w));
  if (!fw[FN].length) fw[FN] = nm;
  for (const a of d.aliases) {
    const aw = nameWords(a);
    const f = nameAllStop(a) ? aw : aw.filter((w) => !isStopWord(w));
    for (const w of f.length ? f : aw) fw[FA].push(w);
  }
  for (const k of d.keywords) for (const w of fieldWords(k)) fw[FK].push(w);
  fw[FS] = fieldWords(d.summary);
  const catWords = fieldWords(d.category.replace(/\//g, ' '));
  const kw = KIND_WORDS[d.kind];
  if (kw) catWords.push(...kw.split(' '));
  fw[FC] = catWords;
  if (d.kind === 'const') {
    const c = d.entry as CatalogConst;
    fw[FF] = fieldWords(`${c.value} ${c.unit ?? ''}`);
  } else if (d.kind === 'keyword') {
    const k = d.entry as CatalogKeyword;
    fw[FP] = fieldWords(k.syntax ?? '');
    fw[FD] = fieldWords(d.description.slice(0, 600));
  } else {
    fw[FF] = formulaWords(d.fatoms);
    fw[FD] = fieldWords(d.description.slice(0, 1500));
    for (const p of d.pnames) for (const w of fieldWords(p)) fw[FP].push(w);
  }

  const local = new Map<string, number>();
  for (let f = 0; f < NF; f++) {
    const words = fw[f];
    ix.lens[f][di] = Math.min(words.length, 65535);
    ix.sumLen[f] += words.length;
    const shift = 4 * f;
    for (const w of words) {
      const st = stem(w);
      const cur = local.get(st) ?? 0;
      if (((cur >>> shift) & 15) < 15) local.set(st, cur + (1 << shift) >>> 0);
      if (f !== FF || /^[a-z]/.test(w)) addSurface(ix, w, st);
    }
  }
  for (const [st, packed] of local) {
    let te = ix.terms.get(st);
    if (!te) { te = { df: 0, post: [] }; ix.terms.set(st, te); }
    te.df++;
    te.post.push(di, packed);
  }
  ix.normDirty = true;
  registerLookups(ix, di, d);
  return di;
}

function registerLookups(ix: Index, di: number, d: Doc): void {
  const keys = new Set<string>([nameKey(d.name), ...d.aliases.map(nameKey)]);
  for (const k of keys) {
    if (!k) continue;
    const arr = ix.nameMap.get(k);
    if (arr) { if (!arr.includes(di)) arr.push(di); } else ix.nameMap.set(k, [di]);
  }
  ix.sortedKeys = null;
  for (const n of [d.name, ...d.aliases]) {
    const l = n.toLowerCase();
    const arr = ix.byName.get(l);
    if (arr) { if (!arr.includes(di)) arr.push(di); } else ix.byName.set(l, [di]);
  }
  if (d.fatoms.length) addFormulaGrams(ix, di, d.fatoms);
  ix.phrases = null;
}

function atomWeight(a: string): number {
  if (a === '(' || a === ')' || a === ',' || a === '[' || a === ']') return 0;
  if (/^[a-z]{2,}$/.test(a)) return 1.5;
  if (/^[a-z]$/.test(a)) return 0.6;
  if (/^\d/.test(a)) return 0.8;
  if (a === '^' || a === '/' || a === '_') return 0.6;
  return 0.4;
}

/** n-grams of a formula atom list with weights (unigrams of content atoms, bigrams, trigrams). */
function formulaGrams(atoms: string[]): Map<string, number> {
  const out = new Map<string, number>();
  for (let i = 0; i < atoms.length; i++) {
    const w1 = atomWeight(atoms[i]);
    if (w1 > 0) out.set(atoms[i], w1);
    if (i + 1 < atoms.length) {
      const k2 = atoms[i] + '\u0001' + atoms[i + 1];
      if (w1 + atomWeight(atoms[i + 1]) > 0.5) out.set(k2, 2);
    }
    if (i + 2 < atoms.length) out.set(atoms[i] + '\u0001' + atoms[i + 1] + '\u0001' + atoms[i + 2], 3);
  }
  return out;
}

function addFormulaGrams(ix: Index, di: number, atoms: string[]): void {
  for (const k of formulaGrams(atoms).keys()) {
    const arr = ix.fidx.get(k);
    if (arr) arr.push(di); else ix.fidx.set(k, [di]);
  }
}

function pushCatalog(ix: Index, c: { functions?: CatalogFn[]; constants?: CatalogConst[]; keywords?: CatalogKeyword[]; pages?: CatalogPage[] }): void {
  for (const e of c.functions ?? []) if (e && e.name) addDocRecord(ix, makeFnDoc(e));
  for (const e of c.constants ?? []) if (e && e.name) addDocRecord(ix, makeConstDoc(e));
  for (const e of c.keywords ?? []) if (e && e.name) addDocRecord(ix, makeKeywordDoc(e));
  for (const e of c.pages ?? []) if (e && e.title) addDocRecord(ix, makePageDoc(e));
}

function dedupeBy<T>(base: T[], extra: T[] | undefined, key: (x: T) => string): T[] {
  if (!extra || !extra.length) return base;
  const map = new Map<string, T>();
  for (const x of base) map.set(key(x), x);
  for (const x of extra) map.set(key(x), x);
  return [...map.values()];
}

export function buildIndex(catalog: Catalog, opts: BuildOptions = {}): Index {
  const ix = emptyIndex();
  getConcepts();
  const keywords = dedupeBy(catalog.keywords ?? [], opts.keywords, (k) => k.name);
  const pages = dedupeBy(catalog.pages ?? [], opts.pages, (p) => p.id);
  pushCatalog(ix, { functions: catalog.functions, constants: catalog.constants, keywords, pages });
  finalize(ix);
  return ix;
}

/** Add documents to an existing index. An entry whose id already exists replaces the old one. */
export function addDocs(ix: Index, docs: { functions?: CatalogFn[]; constants?: CatalogConst[]; keywords?: CatalogKeyword[]; pages?: CatalogPage[] }): number {
  const before = ix.docs.length;
  const tmp: Doc[] = [];
  for (const e of docs.functions ?? []) if (e && e.name) tmp.push(makeFnDoc(e));
  for (const e of docs.constants ?? []) if (e && e.name) tmp.push(makeConstDoc(e));
  for (const e of docs.keywords ?? []) if (e && e.name) tmp.push(makeKeywordDoc(e));
  for (const e of docs.pages ?? []) if (e && e.title) tmp.push(makePageDoc(e));
  for (const d of tmp) {
    // same kind+name (and same parameter types for functions) replaces the old record
    const probe = d.kind === 'const' ? `const:${d.name}` : d.kind === 'keyword' ? `kw:${d.name}` : d.kind === 'page' ? `page:${(d.entry as CatalogPage).id}` : `fn:${d.name}`;
    for (const id of [probe, `${probe}(${d.ptypes.join(',')})`]) {
      const old = ix.byId.get(id);
      if (old !== undefined && !ix.docs[old].dead) {
        const od = ix.docs[old];
        if (od.kind === 'const' || od.kind === 'keyword' || od.kind === 'page' || od.ptypes.join(',') === d.ptypes.join(',')) killDoc(ix, old);
      }
    }
    addDocRecord(ix, d);
  }
  finalize(ix);
  ix.streams.clear();
  return ix.docs.length - before;
}

function killDoc(ix: Index, di: number): void {
  const d = ix.docs[di];
  if (d.dead) return;
  d.dead = true;
  ix.nAlive--;
  for (const [k, arr] of ix.nameMap) {
    const i = arr.indexOf(di);
    if (i >= 0) { arr.splice(i, 1); if (!arr.length) ix.nameMap.delete(k); }
  }
  for (const [k, arr] of ix.byName) {
    const i = arr.indexOf(di);
    if (i >= 0) { arr.splice(i, 1); if (!arr.length) ix.byName.delete(k); }
  }
  ix.byId.delete(d.id);
  ix.sortedKeys = null;
  ix.phrases = null;
}

function finalize(ix: Index): void {
  if (!ix.normDirty) return;
  const n = ix.docs.length;
  for (let f = 0; f < NF; f++) {
    const avg = n ? ix.sumLen[f] / n : 0;
    const b = FIELD_B[f];
    const lens = ix.lens[f];
    const inv = ix.invNorm[f];
    if (avg <= 0) { for (let d = 0; d < n; d++) inv[d] = 1; continue; }
    for (let d = 0; d < n; d++) inv[d] = 1 / (1 - b + (b * lens[d]) / avg);
  }
  ix.normDirty = false;
}

// ---------------------------------------------------------------------------------------------
// Fuzzy vocabulary helpers
// ---------------------------------------------------------------------------------------------

function buildTrigrams(ix: Index): void {
  for (let i = ix.triBuilt; i < ix.sfWords.length; i++) {
    for (const g of trigrams(ix.sfWords[i])) {
      const arr = ix.tri.get(g);
      if (arr) arr.push(i); else ix.tri.set(g, [i]);
    }
  }
  ix.triBuilt = ix.sfWords.length;
}

interface FuzzyCand { word: string; dist: number; count: number }

function fuzzyCandidates(ix: Index, w: string, limit = 5): FuzzyCand[] {
  const k = maxEdits(w.length);
  if (k === 0) return [];
  if (ix.triBuilt < ix.sfWords.length) buildTrigrams(ix);
  const grams = trigrams(w);
  // One edit destroys at most 3 padded trigrams, an adjacent transposition (counted as one edit) up to 4.
  const need = Math.max(1, grams.length - 4 * k);
  const counts = new Map<number, number>();
  for (const g of grams) {
    const arr = ix.tri.get(g);
    if (!arr) continue;
    for (const id of arr) counts.set(id, (counts.get(id) ?? 0) + 1);
  }
  const out: FuzzyCand[] = [];
  for (const [id, c] of counts) {
    if (c < need) continue;
    const cand = ix.sfWords[id];
    if (cand === w) continue;
    if (Math.abs(cand.length - w.length) > k) continue;
    const dist = osaDistance(w, cand, k);
    if (dist <= k) out.push({ word: cand, dist, count: ix.sfCount[id] });
  }
  out.sort((a, b) => a.dist - b.dist || b.count - a.count || a.word.localeCompare(b.word));
  return out.slice(0, limit);
}

function sortedSurface(ix: Index): string[] {
  if (!ix.sfSorted) ix.sfSorted = [...ix.sfWords].sort();
  return ix.sfSorted;
}

function lowerBound(arr: string[], x: string): number {
  let lo = 0, hi = arr.length;
  while (lo < hi) {
    const mid = (lo + hi) >> 1;
    if (arr[mid] < x) lo = mid + 1; else hi = mid;
  }
  return lo;
}

function prefixWords(ix: Index, prefix: string, limit: number): string[] {
  const arr = sortedSurface(ix);
  const out: string[] = [];
  for (let i = lowerBound(arr, prefix); i < arr.length && arr[i].startsWith(prefix); i++) out.push(arr[i]);
  if (out.length > limit) {
    out.sort((a, b) => (ix.sfCount[ix.sfMap.get(b)!] - ix.sfCount[ix.sfMap.get(a)!]) || a.length - b.length);
    out.length = limit;
  }
  return out;
}

// ---------------------------------------------------------------------------------------------
// Units: query terms with alternatives
// ---------------------------------------------------------------------------------------------

interface Alt { terms: string[]; w: number; via: MatchVia; total: number }
interface Unit { alts: Alt[]; weight: number; text: string; literal: string[] }

function idf(ix: Index, df: number): number {
  const n = Math.max(1, ix.nAlive);
  return Math.log(1 + (n - df + 0.5) / (df + 0.5));
}

function makeAlt(ix: Index, words: string[], w: number, via: MatchVia): Alt | null {
  const terms: string[] = [];
  const seen = new Set<string>();
  let total = 0;
  for (const word of words) {
    if (word.length < 2 && !/\d/.test(word)) continue;
    if (isStopWord(word) && words.length > 1) continue;
    total++;
    const st = stem(word);
    if (seen.has(st)) continue;
    seen.add(st);
    if (ix.terms.has(st)) terms.push(st);
  }
  if (!terms.length) return null;
  return { terms, w: total > terms.length ? w * (terms.length / total) : w, via, total: Math.max(terms.length, total) };
}

function unitWeight(ix: Index, alts: Alt[]): number {
  let best = 0;
  for (const a of alts) {
    let m = 0;
    for (const t of a.terms) m = Math.max(m, idf(ix, ix.terms.get(t)!.df));
    best = Math.max(best, m * a.w);
  }
  return best;
}

interface BuiltQuery {
  units: Unit[];
  hl: Map<string, MatchVia>;
  corrected: string[] | null;
  seq: string[];
  phraseAlts: { terms: string[]; w: number }[];
}

function buildUnits(ix: Index, words: string[], opts: { strict?: boolean; formula?: boolean; lastIsPartial?: boolean }): BuiltQuery {
  const cn = getConcepts();
  const units: Unit[] = [];
  const hl = new Map<string, MatchVia>();
  const seq: string[] = [];
  const phraseAlts: { terms: string[]; w: number }[] = [];
  const fixed = words.slice();
  let anyCorrected = false;
  const contentCount = words.filter((w) => !isQueryStopWord(w)).length;
  const keepAll = contentCount === 0;

  const mark = (alt: Alt) => { for (const t of alt.terms) if (!hl.has(t) || alt.via === 'term') hl.set(t, alt.via); };

  let i = 0;
  while (i < words.length) {
    const w = words[i];
    const isLast = i === words.length - 1;
    // concept n-gram lookup, longest first
    let found: { n: number; groups: number[] } | null = null;
    if (!opts.strict) {
      for (let n = Math.min(cn.maxLen, words.length - i); n >= 1; n--) {
        if (n === 1 && !keepAll && isQueryStopWord(w)) break;
        const key = words.slice(i, i + n).map(stem).join(' ');
        const g = cn.byKey.get(key);
        if (g) { found = { n, groups: g }; break; }
      }
    }
    if (!found && !keepAll && isQueryStopWord(w)) { i++; continue; }
    if (opts.formula && w.length === 1 && contentCount > 1) { i++; continue; }

    const alts: Alt[] = [];
    const span = found ? found.n : 1;
    const literalWords = words.slice(i, i + span);
    const lit = makeAlt(ix, literalWords, 1, 'term');
    if (lit) {
      alts.push(lit);
      mark(lit);
      for (const t of lit.terms) seq.push(t);
    }
    if (found) {
      const seen = new Set<string>([alts.length ? alts[0].terms.join(' ') : '']);
      const litKey = literalWords.map(stem).join(' ');
      for (const gi of found.groups) {
        for (const ph of cn.groups[gi]) {
          if (ph.stems.join(' ') === litKey) continue;
          const alt = makeAlt(ix, ph.words, ph.weak ? 0.45 : 0.72, 'synonym');
          if (!alt) continue;
          const k = alt.terms.join(' ');
          if (seen.has(k)) {
            const prev = alts.find((a) => a.terms.join(' ') === k);
            if (prev && prev.w < alt.w) prev.w = alt.w;
            continue;
          }
          seen.add(k);
          alts.push(alt);
          if (alt.terms.length > 1) phraseAlts.push({ terms: alt.terms, w: alt.w });
        }
      }
      if (alts.length > 60) alts.length = 60;
      for (const a of alts) if (a.via === 'synonym') mark(a);
    } else if (span === 1) {
      const isPartialLast = isLast && opts.lastIsPartial !== false;
      const known = ix.terms.has(stem(w));
      if (isPartialLast && w.length >= 2) {
        for (const cand of prefixWords(ix, w, 10)) {
          if (cand === w) continue;
          const a = makeAlt(ix, [cand], 0.45, 'prefix');
          if (a && !alts.some((x) => x.terms[0] === a.terms[0])) { alts.push(a); mark(a); }
        }
      }
      if (!known && !opts.strict && w.length >= 4 && !/^\d+$/.test(w)) {
        const cands = fuzzyCandidates(ix, w);
        if (cands.length) {
          anyCorrected = true;
          fixed[i] = cands[0].word;
          for (const c of cands) {
            const a = makeAlt(ix, [c.word], 0.86 - 0.14 * c.dist, 'fuzzy');
            if (a && !alts.some((x) => x.terms[0] === a.terms[0])) { alts.push(a); mark(a); }
          }
        }
      }
    }
    if (alts.length) {
      units.push({ alts, weight: unitWeight(ix, alts), text: literalWords.join(' '), literal: lit ? lit.terms : [] });
    }
    i += span;
  }
  return { units, hl, corrected: anyCorrected ? fixed : null, seq, phraseAlts };
}

// ---------------------------------------------------------------------------------------------
// Scoring
// ---------------------------------------------------------------------------------------------

function scoreUnits(ix: Index, units: Unit[], sc: Scratch): number {
  const { total, cover, tflag, ub, us, uflag, aa, ac } = sc;
  const invNorm = ix.invNorm;
  const docs = ix.docs;
  let totalWeight = 0;
  for (const unit of units) {
    totalWeight += unit.weight;
    for (const alt of unit.alts) {
      const k = alt.terms.length;
      for (const term of alt.terms) {
        const te = ix.terms.get(term)!;
        const wi = idf(ix, te.df);
        const post = te.post;
        for (let p = 0; p < post.length; p += 2) {
          const d = post[p];
          if (docs[d].dead) continue;
          const packed = post[p + 1];
          let wtf = 0;
          for (let f = 0; f < NF; f++) {
            const tf = (packed >>> (4 * f)) & 15;
            if (tf) wtf += FIELD_W[f] * tf * invNorm[f][d];
          }
          if (ac[d] === 0) sc.alist.push(d);
          aa[d] += (wi * wtf * (K1 + 1)) / (K1 + wtf);
          ac[d]++;
        }
      }
      const al = sc.alist;
      for (let i = 0; i < al.length; i++) {
        const d = al[i];
        let s = aa[d] * alt.w;
        if (k > 1) { const r = ac[d] / k; s *= r * r; }
        if (!uflag[d]) { uflag[d] = 1; sc.ulist.push(d); }
        if (s > ub[d]) { us[d] += ub[d]; ub[d] = s; } else us[d] += s;
        aa[d] = 0;
        ac[d] = 0;
      }
      al.length = 0;
    }
    const ul = sc.ulist;
    for (let i = 0; i < ul.length; i++) {
      const d = ul[i];
      if (!tflag[d]) { tflag[d] = 1; sc.tlist.push(d); }
      total[d] += ub[d] + 0.25 * us[d];
      cover[d] += unit.weight;
      ub[d] = 0; us[d] = 0; uflag[d] = 0;
    }
    ul.length = 0;
  }
  return totalWeight;
}

function clearScratch(sc: Scratch): void {
  for (const d of sc.tlist) { sc.total[d] = 0; sc.cover[d] = 0; sc.tflag[d] = 0; }
  sc.tlist.length = 0;
}

function streamsOf(ix: Index, di: number): Streams {
  let s = ix.streams.get(di);
  if (s) return s;
  const d = ix.docs[di];
  const stm = (text: string) => tokenize(text).filter((t) => !isStopWord(t.w)).map((t) => stem(t.w));
  s = {
    names: [d.name, ...d.aliases].map((n) => nameWords(n).filter((w) => !isStopWord(w)).map(stem)),
    kws: d.keywords.map(stm),
    sum: stm(d.summary),
    desc: stm(d.description.slice(0, 800)),
  };
  if (ix.streams.size > 4000) ix.streams.clear();
  ix.streams.set(di, s);
  return s;
}

function adjacent(stream: string[], a: string, b: string): boolean {
  for (let i = 0; i + 1 < stream.length; i++) if (stream[i] === a && stream[i + 1] === b) return true;
  return false;
}
function containsSeq(stream: string[], seq: string[]): boolean {
  outer: for (let i = 0; i + seq.length <= stream.length; i++) {
    for (let j = 0; j < seq.length; j++) if (stream[i + j] !== seq[j]) continue outer;
    return true;
  }
  return false;
}

function proximityBoost(ix: Index, di: number, seq: string[], phraseAlts: { terms: string[]; w: number }[]): number {
  const s = streamsOf(ix, di);
  let boost = 0;
  for (let i = 0; i + 1 < seq.length; i++) {
    const a = seq[i], b = seq[i + 1];
    if (a === b) continue;
    let best = 0;
    for (const n of s.names) if (adjacent(n, a, b)) { best = Math.max(best, 6); break; }
    if (best < 5) for (const k of s.kws) if (adjacent(k, a, b)) { best = Math.max(best, 5); break; }
    if (best < 4 && adjacent(s.sum, a, b)) best = 4;
    if (best < 1.5 && adjacent(s.desc, a, b)) best = 1.5;
    boost += best;
  }
  for (const pa of phraseAlts) {
    let best = 0;
    for (const n of s.names) if (containsSeq(n, pa.terms)) { best = 6; break; }
    if (best < 5) for (const k of s.kws) if (containsSeq(k, pa.terms)) { best = 5; break; }
    if (best < 4 && containsSeq(s.sum, pa.terms)) best = 4;
    boost += best * pa.w;
  }
  return Math.min(boost, 16);
}

// ---------------------------------------------------------------------------------------------
// Signature search
// ---------------------------------------------------------------------------------------------

function sigScore(d: Doc, q: SigQuery): number {
  if (d.kind !== 'pure' && d.kind !== 'series' && d.kind !== 'stream') return 0;
  let score = 0;
  const pt = d.ptypes;
  const qp = q.params;
  if (q.parens || qp.length) {
    const req = pt.length - d.ndefaults;
    if (qp.length === pt.length && qp.every((t, i) => pt[i] === t)) score = 100;
    else if (qp.length >= req && qp.length < pt.length && qp.every((t, i) => pt[i] === t)) score = 94;
    else if (qp.length < pt.length && qp.length > 0 && qp.every((t, i) => pt[i] === t)) score = 70;
    else if (qp.length === pt.length && qp.length > 0 && [...qp].sort().join() === [...pt].sort().join()) score = 60;
    else if (qp.length > 0 && qp.every((t) => pt.includes(t))) score = 35 - Math.min(20, (pt.length - qp.length) * 3);
    if (!qp.length && q.parens) score = pt.length === 0 ? 100 : 0;
  } else score = 50;
  if (score === 0) return 0;
  if (q.ret) {
    if (d.ret === q.ret || d.ret.replace(/[()]/g, '').split(/\s*,\s*/).some((r) => r.split(':').pop()!.trim() === q.ret)) score += 15;
    else score *= 0.35;
  }
  return score;
}

// ---------------------------------------------------------------------------------------------
// Search
// ---------------------------------------------------------------------------------------------

function matchesCategory(cat: string, filters: string[]): boolean {
  if (!filters.length) return true;
  const c = cat.toLowerCase();
  for (const f of filters) {
    if (c === f || c.startsWith(f + '/') || c.startsWith(f)) return true;
    if (c.includes('/' + f)) return true;
  }
  return false;
}

function normalizeKinds(k: Kind | Kind[] | undefined): Kind[] | null {
  if (!k) return null;
  return Array.isArray(k) ? (k.length ? k : null) : [k];
}

interface Run {
  parsed: ParsedQuery;
  order: number[];
  scores: Map<number, number>;
  exact: Set<number>;
  hl: Map<string, MatchVia>;
  corrected: string[] | null;
  formulaMode: boolean;
  sigMode: boolean;
  coreWords: string[];
  facets: { kinds: FacetCount[]; categories: FacetCount[] };
  total: number;
}

function topCategory(c: string): string {
  const i = c.indexOf('/');
  return i < 0 ? c : c.slice(0, i);
}

function sortedNameKeys(ix: Index): { key: string; d: number }[] {
  if (!ix.sortedKeys) {
    const arr: { key: string; d: number }[] = [];
    for (const [key, ds] of ix.nameMap) for (const d of ds) arr.push({ key, d });
    arr.sort((a, b) => (a.key < b.key ? -1 : a.key > b.key ? 1 : 0));
    ix.sortedKeys = arr;
  }
  return ix.sortedKeys;
}

function run(ix: Index, query: string, opts: SearchOptions): Run {
  finalize(ix);
  const parsed = parseQuery(query);
  const kindFilter = normalizeKinds(opts.kind) ?? parsed.kinds;
  const catFilter = [...(opts.category ? (Array.isArray(opts.category) ? opts.category : [opts.category]) : []).map((c) => c.toLowerCase()), ...parsed.categories];
  const docs = ix.docs;
  const sc = getScratch(ix);

  // exclusion set
  let excluded: Set<number> | null = null;
  if (parsed.excludes.length || parsed.excludePhrases.length) {
    excluded = new Set<number>();
    for (const w of parsed.excludes) {
      const te = ix.terms.get(stem(w));
      if (te) for (let p = 0; p < te.post.length; p += 2) excluded.add(te.post[p]);
    }
    for (const ph of parsed.excludePhrases) {
      const st = tokenize(ph).filter((t) => !isStopWord(t.w)).map((t) => stem(t.w));
      if (!st.length) continue;
      let cand: Set<number> = new Set<number>();
      let first = true;
      for (const s of st) {
        const te = ix.terms.get(s);
        const set = new Set<number>();
        if (te) for (let p = 0; p < te.post.length; p += 2) set.add(te.post[p]);
        cand = first ? set : new Set([...cand].filter((x) => set.has(x)));
        first = false;
      }
      for (const d of cand) {
        const s = streamsOf(ix, d);
        const all = [...s.names, ...s.kws, s.sum, s.desc];
        if (st.length === 1 || all.some((x) => containsSeq(x, st))) excluded.add(d);
      }
    }
  }

  const finish = (order: number[], scoreOf: (d: number) => number, exact: Set<number>, hl: Map<string, MatchVia>, corrected: string[] | null, extra: { formulaMode: boolean; sigMode: boolean; coreWords: string[] }): Run => {
    // phrase requirement
    let ord = order;
    if (parsed.phrases.length) {
      const req = parsed.phrases.map((p) => tokenize(p).filter((t) => !isStopWord(t.w)).map((t) => stem(t.w))).filter((s) => s.length);
      ord = ord.filter((d) => {
        const s = streamsOf(ix, d);
        const all = [...s.names, ...s.kws, s.sum, s.desc];
        return req.every((r) => all.some((x) => containsSeq(x, r)));
      });
    }
    if (excluded) ord = ord.filter((d) => !excluded!.has(d));
    // facets ignore the kind and category filters
    const kc = new Map<string, number>();
    const cc = new Map<string, number>();
    for (const d of ord) {
      kc.set(docs[d].kind, (kc.get(docs[d].kind) ?? 0) + 1);
      const tc = topCategory(docs[d].category);
      if (tc) cc.set(tc, (cc.get(tc) ?? 0) + 1);
    }
    const toFacet = (m: Map<string, number>): FacetCount[] => [...m].map(([key, count]) => ({ key, count })).sort((a, b) => b.count - a.count || a.key.localeCompare(b.key));
    const facets = { kinds: toFacet(kc), categories: toFacet(cc) };
    const final = ord.filter((d) => (!kindFilter || kindFilter.includes(docs[d].kind)) && matchesCategory(docs[d].category, catFilter));
    return {
      parsed, order: final, scores: new Map(final.map((d) => [d, scoreOf(d)])), exact, hl, corrected,
      formulaMode: extra.formulaMode, sigMode: extra.sigMode, coreWords: extra.coreWords, facets, total: final.length,
    };
  };

  // ---- signature queries
  if (parsed.sig && (parsed.sig.params.length || parsed.sig.ret || parsed.sig.parens)) {
    const sq = parsed.sig;
    const scored: { d: number; s: number }[] = [];
    for (let d = 0; d < docs.length; d++) {
      if (docs[d].dead) continue;
      let s = sigScore(docs[d], sq);
      if (s > 0 && sq.name) {
        const nm = sq.name.toLowerCase();
        const dn = docs[d].name.toLowerCase();
        if (dn === nm) s += 50; else if (dn.includes(nm) || docs[d].aliases.some((a) => a.toLowerCase().includes(nm))) s += 20; else s = 0;
      }
      if (s > 0) scored.push({ d, s });
    }
    if (scored.length) {
      scored.sort((a, b) => b.s - a.s || docs[a.d].name.length - docs[b.d].name.length || docs[a.d].name.localeCompare(docs[b.d].name));
      const map = new Map(scored.map((x) => [x.d, x.s]));
      return finish(scored.map((x) => x.d), (d) => map.get(d)!, new Set(), new Map(), null, { formulaMode: false, sigMode: true, coreWords: [] });
    }
  }

  // ---- text
  const core = parsed.core;
  const formulaMode = !parsed.phrases.length && looksLikeFormula(parsed.text);
  const toks: Tok[] = tokenize(core);
  const coreWords = toks.map((t) => t.w);
  const words = formulaMode ? formulaAtoms(parsed.core).filter((a) => /^[a-z]{2,}$/.test(a)) : coreWords;
  const built = buildUnits(ix, words, { formula: formulaMode, lastIsPartial: true });

  // phrase tokens count as strict extra units (their words are required through the filter in finish())
  if (parsed.phrases.length) {
    const have = new Set(built.units.flatMap((u) => u.literal));
    for (const ph of parsed.phrases) {
      const pw = tokenize(ph).map((t) => t.w);
      const sub = buildUnits(ix, pw, { strict: true, lastIsPartial: false });
      for (const u of sub.units) if (!u.literal.every((t) => have.has(t))) { built.units.push(u); for (const t of u.literal) have.add(t); }
      for (const [k, v] of sub.hl) built.hl.set(k, v);
      built.seq.push(...sub.seq);
    }
  }

  const units = built.units;
  const totalWeight = units.length ? scoreUnits(ix, units, sc) : 0;
  const boost = new Map<number, number>();
  const exactSet = new Set<number>();
  const addBoost = (d: number, v: number) => { if (docs[d].dead) return; boost.set(d, Math.max(boost.get(d) ?? 0, v)); };

  // exact and prefix name matches
  if (core.trim() || parsed.text.trim()) {
    const keys = new Set<string>();
    keys.add(nameKey(core));
    keys.add(nameKey(parsed.text));
    keys.add(nameKey(coreWords.filter((w) => !isQueryStopWord(w)).join('')));
    keys.delete('');
    for (const k of keys) {
      const ds = ix.nameMap.get(k);
      if (ds) for (const d of ds) {
        const isName = nameKey(docs[d].name) === k;
        addBoost(d, isName ? 70 : 60);
        exactSet.add(d);
      }
    }
    // a typo that is one edit away from a whole name ("stdv" -> "stdev")
    if (built.corrected && coreWords.length <= 3) {
      const ck = nameKey(built.corrected.filter((w) => !isQueryStopWord(w)).join(''));
      const ds = ck ? ix.nameMap.get(ck) : undefined;
      if (ds) for (const d of ds) addBoost(d, 38);
    }
    const pk = nameKey(core);
    if (pk.length >= 2 && coreWords.length <= 3) {
      const arr = sortedNameKeys(ix);
      let lo = 0, hi = arr.length;
      while (lo < hi) { const mid = (lo + hi) >> 1; if (arr[mid].key < pk) lo = mid + 1; else hi = mid; }
      let cnt = 0;
      for (let i = lo; i < arr.length && arr[i].key.startsWith(pk) && cnt < 80; i++, cnt++) {
        if (arr[i].key === pk) continue;
        addBoost(arr[i].d, 4 + 10 * (pk.length / arr[i].key.length));
      }
    }
  }

  // formula matching
  const fscore = new Map<number, number>();
  if (formulaMode) {
    const atoms = formulaAtoms(parsed.core, { query: true });
    const grams = formulaGrams(atoms);
    let sumW = 0;
    const acc = new Map<number, number>();
    for (const [k, w] of grams) {
      sumW += w;
      const arr = ix.fidx.get(k);
      if (!arr || arr.length > ix.nAlive * 0.5) continue;
      for (const d of arr) acc.set(d, (acc.get(d) ?? 0) + w);
    }
    if (sumW > 0) {
      for (const [d, v] of acc) {
        if (docs[d].dead) continue;
        let sim = v / sumW;
        const dl = docs[d].fatoms.length;
        sim *= 0.8 + 0.2 * Math.min(1, atoms.length / Math.max(1, dl));
        if (sim >= 0.3) fscore.set(d, sim);
      }
    }
    for (const a of atoms) if (/^[a-z]{2,}$/.test(a) && ix.terms.has(stem(a))) built.hl.set(stem(a), 'formula');
  }

  // combine
  const cand = new Set<number>(sc.tlist);
  for (const d of boost.keys()) cand.add(d);
  for (const d of fscore.keys()) cand.add(d);
  const scoreMap = new Map<number, number>();
  for (const d of cand) {
    if (docs[d].dead) continue;
    const base = sc.total[d];
    const coord = totalWeight > 0 ? 0.2 + 0.8 * Math.min(1, sc.cover[d] / totalWeight) : 1;
    let s = base * coord + (boost.get(d) ?? 0);
    const fs = fscore.get(d);
    if (fs) s += 55 * fs * fs + 8 * fs;
    if (s > 0) scoreMap.set(d, s);
  }
  clearScratch(sc);

  let order = [...scoreMap.keys()];
  const cmp = (a: number, b: number) => scoreMap.get(b)! - scoreMap.get(a)! || KIND_ORDER[docs[a].kind] - KIND_ORDER[docs[b].kind] || docs[a].name.length - docs[b].name.length || docs[a].name.localeCompare(docs[b].name);
  order.sort(cmp);

  // proximity on the head of the list
  if ((built.seq.length > 1 || built.phraseAlts.length) && order.length) {
    const head = order.slice(0, 100);
    for (const d of head) {
      const pb = proximityBoost(ix, d, built.seq, built.phraseAlts.slice(0, 24));
      if (pb) scoreMap.set(d, scoreMap.get(d)! + pb);
    }
    order = order.slice(0, 100).sort(cmp).concat(order.slice(100));
  }

  if (!order.length && !core.trim() && !parsed.phrases.length) {
    // browse mode: only filters were given
    if (kindFilter || catFilter.length || excluded) {
      const all: number[] = [];
      for (let d = 0; d < docs.length; d++) if (!docs[d].dead) all.push(d);
      all.sort((a, b) => KIND_ORDER[docs[a].kind] - KIND_ORDER[docs[b].kind] || docs[a].category.localeCompare(docs[b].category) || docs[a].name.localeCompare(docs[b].name));
      return finish(all, () => 0, new Set(), new Map(), null, { formulaMode: false, sigMode: false, coreWords: [] });
    }
  }
  const r = finish(order, (d) => scoreMap.get(d)!, exactSet, built.hl, built.corrected, { formulaMode, sigMode: false, coreWords });
  return r;
}

// ---------------------------------------------------------------------------------------------
// Result decoration: highlights and snippets
// ---------------------------------------------------------------------------------------------

function rangesFor(text: string, hl: Map<string, MatchVia>): { ranges: Range[]; via: MatchVia } | null {
  if (!text || !hl.size) return null;
  const ranges: Range[] = [];
  let via: MatchVia = 'synonym';
  let rank = 9;
  const order: Record<string, number> = { term: 0, formula: 1, prefix: 2, fuzzy: 3, synonym: 4 };
  for (const t of tokenize(text)) {
    if (isStopWord(t.w) && t.w.length < 4) { /* stop words can still be highlighted when queried */ }
    const v = hl.get(stem(t.w));
    if (!v) continue;
    const last = ranges[ranges.length - 1];
    if (last && last[1] >= t.s) last[1] = Math.max(last[1], t.e); else ranges.push([t.s, t.e]);
    if (order[v] < rank) { rank = order[v]; via = v; }
  }
  return ranges.length ? { ranges, via } : null;
}

function snippetFrom(text: string, ranges: Range[], width = 150): { text: string; ranges: Range[] } {
  if (text.length <= width) return { text, ranges };
  const first = ranges[0]?.[0] ?? 0;
  let start = Math.max(0, first - 40);
  let end = Math.min(text.length, start + width);
  start = Math.max(0, end - width);
  // snap to word boundaries
  if (start > 0) { const sp = text.indexOf(' ', start); if (sp >= 0 && sp < first) start = sp + 1; }
  if (end < text.length) { const sp = text.lastIndexOf(' ', end); if (sp > first) end = sp; }
  const prefix = start > 0 ? '…' : '';
  const suffix = end < text.length ? '…' : '';
  const out: Range[] = [];
  for (const [s, e] of ranges) {
    if (e <= start || s >= end) continue;
    out.push([Math.max(s, start) - start + prefix.length, Math.min(e, end) - start + prefix.length]);
  }
  return { text: prefix + text.slice(start, end) + suffix, ranges: out };
}

function decorate(ix: Index, di: number, score: number, exact: boolean, hl: Map<string, MatchVia>, noHighlight: boolean): Result {
  const d = ix.docs[di];
  const matches: FieldMatch[] = [];
  let snippet: Snippet | null = null;
  if (!noHighlight && hl.size) {
    const nm = rangesFor(d.name, hl);
    if (nm) matches.push({ field: 'name', text: d.name, ranges: nm.ranges, via: nm.via });
    for (const a of d.aliases) {
      const r = rangesFor(a, hl);
      if (r) matches.push({ field: 'alias', text: a, ranges: r.ranges, via: r.via });
    }
    for (const k of d.keywords) {
      const r = rangesFor(k, hl);
      if (r && matches.filter((m) => m.field === 'keyword').length < 4) matches.push({ field: 'keyword', text: k, ranges: r.ranges, via: r.via });
    }
    const sm = rangesFor(d.summary, hl);
    if (sm) matches.push({ field: 'summary', text: d.summary, ranges: sm.ranges, via: sm.via });
    const cm = rangesFor(d.category, hl);
    if (cm) matches.push({ field: 'category', text: d.category, ranges: cm.ranges, via: cm.via });
    if (sm) snippet = { field: 'summary', text: d.summary, ranges: sm.ranges };
    else {
      const kwm = matches.find((m) => m.field === 'keyword');
      const dm = d.description ? rangesFor(d.description, hl) : null;
      if (dm) {
        matches.push({ field: 'description', text: d.description, ranges: dm.ranges, via: dm.via });
        const sn = snippetFrom(d.description, dm.ranges);
        snippet = { field: 'description', text: sn.text, ranges: sn.ranges };
      } else if (kwm) snippet = { field: 'keyword', text: kwm.text, ranges: kwm.ranges };
    }
  }
  const res: Result = {
    id: d.id, kind: d.kind, name: d.name, score: Math.round(score * 1000) / 1000, summary: d.summary, category: d.category,
    matches, snippet, entry: d.entry,
  };
  if (d.kind === 'pure' || d.kind === 'series' || d.kind === 'stream') res.signature = fullSignature(d.entry as CatalogFn);
  if (exact) res.exact = true;
  return res;
}

// ---------------------------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------------------------

export function searchFull(ix: Index, query: string, opts: SearchOptions = {}): SearchResponse {
  const t0 = typeof performance !== 'undefined' ? performance.now() : Date.now();
  const r = run(ix, query, opts);
  const offset = Math.max(0, opts.offset ?? 0);
  const limit = opts.limit ?? 20;
  const slice = r.order.slice(offset, offset + limit);
  const results = slice.map((d) => decorate(ix, d, r.scores.get(d) ?? 0, r.exact.has(d), r.hl, !!opts.noHighlight));
  let correction: string | null = null;
  if (r.corrected) {
    correction = r.corrected.join(' ');
  }
  const t1 = typeof performance !== 'undefined' ? performance.now() : Date.now();
  return {
    results, total: r.total, facets: r.facets, correction, core: r.parsed.core, formulaMode: r.formulaMode, sigMode: r.sigMode,
    ms: Math.round((t1 - t0) * 100) / 100,
  };
}

export function search(ix: Index, query: string, opts: SearchOptions = {}): Result[] {
  return searchFull(ix, query, opts).results;
}

/** Spell-corrected version of the query, or null when every word is known. */
export function didYouMean(ix: Index, query: string): string | null {
  const parsed = parseQuery(query);
  const words = tokenize(parsed.core).map((t) => t.w);
  let changed = false;
  const out = words.map((w) => {
    if (w.length < 4 || /^\d+$/.test(w) || ix.sfMap.has(w) || ix.terms.has(stem(w)) || isQueryStopWord(w) || getConcepts().byKey.has(stem(w))) return w;
    const c = fuzzyCandidates(ix, w, 1)[0];
    if (c) { changed = true; return c.word; }
    return w;
  });
  return changed ? out.join(' ') : null;
}

function buildPhrases(ix: Index): Map<string, number> {
  if (ix.phrases) return ix.phrases;
  const m = new Map<string, number>();
  for (const d of ix.docs) {
    if (d.dead) continue;
    for (const k of d.keywords) {
      const p = k.toLowerCase().trim();
      if (p.length >= 3 && p.length <= 40) m.set(p, (m.get(p) ?? 0) + 1);
    }
  }
  ix.phrases = m;
  return m;
}

/** Completions for a partially typed query. */
export function suggest(ix: Index, prefix: string, limit = 8): Suggestion[] {
  const raw = prefix.replace(/^\s+/, '');
  const q = raw.toLowerCase();
  if (!q.trim()) return [];
  const out: Suggestion[] = [];
  const seen = new Set<string>();
  const push = (s: Suggestion) => { if (!seen.has(s.text.toLowerCase()) && out.length < limit) { seen.add(s.text.toLowerCase()); out.push(s); } };
  const key = nameKey(q);
  if (!/\s/.test(q.trim())) {
    const arr = sortedNameKeys(ix);
    let lo = 0, hi = arr.length;
    while (lo < hi) { const mid = (lo + hi) >> 1; if (arr[mid].key < key) lo = mid + 1; else hi = mid; }
    const hits: { text: string; type: Suggestion['type']; kind: Kind; len: number }[] = [];
    for (let i = lo; i < arr.length && arr[i].key.startsWith(key) && hits.length < 60; i++) {
      const d = ix.docs[arr[i].d];
      const isName = nameKey(d.name) === arr[i].key;
      const text = isName ? d.name : d.aliases.find((a) => nameKey(a) === arr[i].key) ?? d.name;
      hits.push({ text, type: isName ? 'name' : 'alias', kind: d.kind, len: arr[i].key.length });
    }
    hits.sort((a, b) => a.len - b.len || KIND_ORDER[a.kind] - KIND_ORDER[b.kind] || a.text.localeCompare(b.text));
    for (const h of hits) push({ text: h.text, type: h.type, kind: h.kind });
  }
  // keyword phrases
  const phrases = buildPhrases(ix);
  const ph: { text: string; n: number }[] = [];
  for (const [p, n] of phrases) {
    if (p.startsWith(q.trim()) || (q.trim().length >= 3 && p.split(/\s+/).some((w) => w.startsWith(q.trim())))) ph.push({ text: p, n });
  }
  ph.sort((a, b) => Number(b.text.startsWith(q.trim())) - Number(a.text.startsWith(q.trim())) || b.n - a.n || a.text.length - b.text.length);
  for (const p of ph.slice(0, 12)) push({ text: p.text, type: 'phrase' });
  // categories
  for (const d of ix.docs) {
    if (out.length >= limit) break;
    if (d.dead) continue;
    const c = d.category.toLowerCase();
    if (c.startsWith(q.trim()) && !seen.has(c)) push({ text: d.category, type: 'category' });
  }
  // last-word completion
  if (out.length < limit) {
    const m = /^(.*\s)(\S+)$/.exec(raw);
    const head = m ? m[1] : '';
    const last = (m ? m[2] : raw).toLowerCase();
    if (last.length >= 2) {
      for (const w of prefixWords(ix, last, 6)) if (w !== last) push({ text: head + w, type: 'term' });
    }
  }
  return out.slice(0, limit);
}

export function lookup(ix: Index, nameOrId: string): Doc | null {
  const byId = ix.byId.get(nameOrId);
  if (byId !== undefined) return ix.docs[byId];
  const arr = ix.byName.get(nameOrId.toLowerCase());
  if (arr && arr.length) {
    const live = arr.filter((d) => !ix.docs[d].dead);
    if (live.length) {
      live.sort((a, b) => KIND_ORDER[ix.docs[a].kind] - KIND_ORDER[ix.docs[b].kind]);
      return ix.docs[live[0]];
    }
  }
  return null;
}

/** Documents related to the named entry: explicit see_also, back-links, similar content, same category. */
export function related(ix: Index, nameOrId: string, limit = 8): RelatedItem[] {
  const base = lookup(ix, nameOrId);
  if (!base) return [];
  const bi = ix.byId.get(base.id)!;
  const items = new Map<number, { score: number; reason: RelatedItem['reason'] }>();
  const put = (d: number, score: number, reason: RelatedItem['reason']) => {
    if (d === bi || ix.docs[d].dead) return;
    const cur = items.get(d);
    if (!cur || cur.score < score) items.set(d, { score, reason });
  };
  base.seeAlso.forEach((n, i) => {
    const t = lookup(ix, n);
    if (t) put(ix.byId.get(t.id)!, 100 - i, 'see_also');
  });
  const bn = base.name.toLowerCase();
  for (let d = 0; d < ix.docs.length; d++) {
    const dd = ix.docs[d];
    if (dd.dead || d === bi) continue;
    if (dd.seeAlso.some((s) => s.toLowerCase() === bn)) put(d, 60, 'linked_from');
  }
  // similar: top idf stems of keywords, name and summary
  const stems = new Map<string, number>();
  const addStems = (text: string, w: number) => { for (const t of tokenize(text)) if (!isStopWord(t.w) && t.w.length > 1) { const s = stem(t.w); if (ix.terms.has(s)) stems.set(s, (stems.get(s) ?? 0) + w); } };
  for (const w of nameWords(base.name)) addStems(w, 2);
  for (const k of base.keywords) addStems(k, 1.5);
  addStems(base.summary, 1);
  addStems(base.category.replace(/\//g, ' '), 1.5);
  const ranked = [...stems].map(([s, w]) => ({ s, v: w * idf(ix, ix.terms.get(s)!.df) })).sort((a, b) => b.v - a.v).slice(0, 12);
  if (ranked.length) {
    const sc = getScratch(ix);
    const units: Unit[] = ranked.map((r) => ({ alts: [{ terms: [r.s], w: 1, via: 'term' as MatchVia, total: 1 }], weight: idf(ix, ix.terms.get(r.s)!.df), text: r.s, literal: [r.s] }));
    const tw = scoreUnits(ix, units, sc);
    const sims: { d: number; s: number }[] = [];
    let max = 0;
    for (const d of sc.tlist) {
      if (d === bi || ix.docs[d].dead) continue;
      const s = sc.total[d] * (0.2 + 0.8 * Math.min(1, sc.cover[d] / tw));
      sims.push({ d, s });
      if (s > max) max = s;
    }
    clearScratch(sc);
    sims.sort((a, b) => b.s - a.s);
    for (const x of sims.slice(0, 30)) put(x.d, 5 + (45 * x.s) / (max || 1), 'similar');
  }
  let n = 0;
  for (let d = 0; d < ix.docs.length && n < 40; d++) {
    const dd = ix.docs[d];
    if (!dd.dead && d !== bi && dd.category === base.category && dd.kind !== 'keyword' && dd.kind !== 'page') { put(d, 3, 'category'); n++; }
  }
  const out = [...items].sort((a, b) => b[1].score - a[1].score || ix.docs[a[0]].name.localeCompare(ix.docs[b[0]].name)).slice(0, limit);
  return out.map(([d, v]) => ({ id: ix.docs[d].id, name: ix.docs[d].name, kind: ix.docs[d].kind, reason: v.reason, score: Math.round(v.score * 100) / 100, summary: ix.docs[d].summary }));
}

/** Category tree with counts, for browsing. */
export function categories(ix: Index): CategoryNode[] {
  const root: CategoryNode = { path: '', label: '', count: 0, children: [] };
  const find = (node: CategoryNode, path: string, label: string): CategoryNode => {
    let c = node.children.find((x) => x.path === path);
    if (!c) { c = { path, label, count: 0, children: [] }; node.children.push(c); }
    return c;
  };
  for (const d of ix.docs) {
    if (d.dead || !d.category) continue;
    const parts = d.category.split('/');
    let node = root;
    let path = '';
    for (const p of parts) {
      path = path ? `${path}/${p}` : p;
      node = find(node, path, p);
      node.count++;
    }
  }
  const sortRec = (n: CategoryNode) => { n.children.sort((a, b) => b.count - a.count || a.label.localeCompare(b.label)); n.children.forEach(sortRec); };
  sortRec(root);
  return root.children;
}

export function indexStats(ix: Index): { docs: number; terms: number; surface: number; formulaGrams: number } {
  return { docs: ix.nAlive, terms: ix.terms.size, surface: ix.sfWords.length, formulaGrams: ix.fidx.size };
}

// ---------------------------------------------------------------------------------------------
// Serialization
// ---------------------------------------------------------------------------------------------

interface Serialized {
  v: number;
  docs: { k: Kind; e: Entry; fa?: string; id: string; x?: 1 }[];
  tk: string[];
  tp: number[][];
  lens: number[][];
  sw: string[];
  ss: number[];
  sc: number[];
}

/** JSON string that `deserialize` turns back into an index without re-tokenizing anything. */
export function serialize(ix: Index): string {
  const tk: string[] = [];
  const tp: number[][] = [];
  const tix = new Map<string, number>();
  for (const [k, te] of ix.terms) { tix.set(k, tk.length); tk.push(k); tp.push(te.post); }
  const n = ix.docs.length;
  const s: Serialized = {
    v: 1,
    docs: ix.docs.map((d) => ({ k: d.kind, e: d.entry, id: d.id, ...(d.fatoms.length ? { fa: d.fatoms.join('\u0001') } : {}), ...(d.dead ? { x: 1 as const } : {}) })),
    tk, tp,
    lens: ix.lens.map((a) => Array.from(a.subarray(0, n))),
    sw: ix.sfWords, ss: ix.sfStem.map((st) => tix.get(st) ?? -1), sc: ix.sfCount,
  };
  return JSON.stringify(s);
}

export function deserialize(data: string | object): Index {
  const s = (typeof data === 'string' ? JSON.parse(data) : data) as Serialized;
  if (!s || s.v !== 1) throw new Error('unsupported search index version');
  const ix = emptyIndex();
  getConcepts();
  const n = s.docs.length;
  grow(ix, n + 1);
  for (let i = 0; i < n; i++) {
    const rec = s.docs[i];
    let d: Doc;
    if (rec.k === 'const') d = makeConstDoc(rec.e as CatalogConst);
    else if (rec.k === 'keyword') d = makeKeywordDoc(rec.e as CatalogKeyword);
    else if (rec.k === 'page') d = makePageDoc(rec.e as CatalogPage);
    else { d = makeFnDoc(rec.e as CatalogFn, true); d.kind = rec.k; }
    d.id = rec.id;
    d.fatoms = rec.fa ? rec.fa.split('\u0001') : [];
    d.dead = !!rec.x;
    ix.docs.push(d);
    ix.byId.set(d.id, i);
    if (!d.dead) {
      ix.nAlive++;
      registerLookups(ix, i, d);
    }
  }
  for (let f = 0; f < NF; f++) {
    ix.lens[f].set(s.lens[f]);
    let sum = 0;
    for (let i = 0; i < n; i++) sum += s.lens[f][i];
    ix.sumLen[f] = sum;
  }
  for (let i = 0; i < s.tk.length; i++) {
    const post = s.tp[i];
    ix.terms.set(s.tk[i], { df: post.length >> 1, post });
  }
  for (let i = 0; i < s.sw.length; i++) {
    ix.sfMap.set(s.sw[i], i);
    ix.sfWords.push(s.sw[i]);
    ix.sfStem.push(s.ss[i] >= 0 ? s.tk[s.ss[i]] : stem(s.sw[i]));
    ix.sfCount.push(s.sc[i]);
  }
  ix.normDirty = true;
  finalize(ix);
  return ix;
}

export { parseSignature };
