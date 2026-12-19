// Evaluation harness: runs the cases in search-eval-cases.ts against a catalog and reports hit@1 / hit@3.

import { buildIndex, search } from '../src/lib/search/engine.ts';
import { fnParams, fnReturns } from '../src/lib/search/sig.ts';
import type { Catalog, CatalogFn, Result } from '../src/lib/search/types.ts';
import { CASES } from './search-eval-cases.ts';
import type { EvalCase } from './search-eval-cases.ts';

export interface Failure {
  q: string;
  group: string;
  want: string;
  got: string[];
  rank: number;
}

export interface EvalReport {
  total: number;
  skipped: number;
  hit1: number;
  hit3: number;
  nameCases: number;
  failures: Failure[];
  byGroup: Record<string, { n: number; hit3: number; hit1: number }>;
  holdout: { n: number; hit3: number };
}

function namesOf(r: Result): string[] {
  const e = r.entry as { aliases?: string[]; id?: string; title?: string };
  const out = [r.name, ...(e.aliases ?? [])];
  if (e.id) out.push(e.id);
  if (e.title) out.push(e.title);
  return out.map((s) => s.toLowerCase());
}

function catalogNames(c: Catalog): Set<string> {
  const s = new Set<string>();
  for (const f of c.functions) { s.add(f.name.toLowerCase()); for (const a of f.aliases ?? []) s.add(a.toLowerCase()); }
  for (const f of c.constants) { s.add(f.name.toLowerCase()); for (const a of f.aliases ?? []) s.add(a.toLowerCase()); }
  for (const k of c.keywords ?? []) s.add(k.name.toLowerCase());
  for (const p of c.pages ?? []) { s.add(p.id.toLowerCase()); s.add(p.title.toLowerCase()); }
  return s;
}

function sigOf(r: Result): { types: string[]; ret: string } | null {
  if (r.kind !== 'pure' && r.kind !== 'series' && r.kind !== 'stream') return null;
  const e = r.entry as CatalogFn;
  return { types: fnParams(e).map((p) => p.type.toLowerCase()), ret: fnReturns(e).toLowerCase() };
}

export function runEval(catalog: Catalog, opts: { cases?: EvalCase[]; verbose?: boolean } = {}): EvalReport {
  const ix = buildIndex(catalog);
  const have = catalogNames(catalog);
  const rep: EvalReport = { total: 0, skipped: 0, hit1: 0, hit3: 0, nameCases: 0, failures: [], byGroup: {}, holdout: { n: 0, hit3: 0 } };
  for (const c of opts.cases ?? CASES) {
    if (c.expect && !c.expect.some((n) => have.has(n.toLowerCase()))) { rep.skipped++; continue; }
    const topN = c.topN ?? (c.top1 ? 1 : 3);
    const res = search(ix, c.q, { limit: Math.max(20, topN) });
    let ok = true;
    let rank = -1;
    if (c.expect) {
      const want = new Set(c.expect.map((s) => s.toLowerCase()));
      rank = res.findIndex((r) => namesOf(r).some((n) => want.has(n)));
      const limit = c.top1 ? 1 : c.topN ?? 3;
      ok = rank >= 0 && rank < limit;
    }
    const top = res.slice(0, topN);
    if (ok && c.allKind) ok = top.length > 0 && top.every((r) => r.kind === c.allKind);
    if (ok && c.allSig) ok = top.length > 0 && top.every((r) => { const s = sigOf(r); return !!s && c.allSig!.every((t, i) => s.types[i] === t); });
    if (ok && c.allRet) ok = top.length > 0 && top.every((r) => { const s = sigOf(r); return !!s && s.ret.includes(c.allRet!); });
    if (ok && c.noneNamed) ok = res.slice(0, 10).every((r) => !c.noneNamed!.test(r.name));
    rep.total++;
    const g = (rep.byGroup[c.group] ??= { n: 0, hit3: 0, hit1: 0 });
    g.n++;
    if (c.holdout) rep.holdout.n++;
    const at1 = c.expect ? rank === 0 : ok;
    if (ok) {
      rep.hit3++;
      g.hit3++;
      if (c.holdout) rep.holdout.hit3++;
    } else {
      rep.failures.push({ q: c.q, group: c.group, want: (c.expect ?? [c.allKind ?? (c.allSig ?? []).join(',') ?? c.allRet ?? '']).join(' | '), got: res.slice(0, 5).map((r) => r.name), rank });
    }
    if (at1 && ok) { rep.hit1++; g.hit1++; }
    if (c.expect) rep.nameCases++;
  }
  return rep;
}

export function formatReport(rep: EvalReport): string {
  const pct = (a: number, b: number) => (b ? ((100 * a) / b).toFixed(1) : '0.0') + '%';
  const lines: string[] = [];
  lines.push(`cases ${rep.total} (skipped ${rep.skipped}): hit@1 ${rep.hit1}/${rep.total} = ${pct(rep.hit1, rep.total)}, hit@3 ${rep.hit3}/${rep.total} = ${pct(rep.hit3, rep.total)}`);
  lines.push(`holdout: hit@3 ${rep.holdout.hit3}/${rep.holdout.n} = ${pct(rep.holdout.hit3, rep.holdout.n)}`);
  for (const [g, v] of Object.entries(rep.byGroup)) lines.push(`  ${g.padEnd(10)} n=${String(v.n).padStart(3)}  hit@1 ${pct(v.hit1, v.n).padStart(6)}  hit@3 ${pct(v.hit3, v.n).padStart(6)}`);
  if (rep.failures.length) {
    lines.push('failures:');
    for (const f of rep.failures) lines.push(`  [${f.group}] "${f.q}"  want: ${f.want}  rank: ${f.rank}  got: ${f.got.join(', ')}`);
  }
  return lines.join('\n');
}
