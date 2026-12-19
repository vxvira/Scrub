// The function / constant / keyword catalog (catalog.export -> catalog.json), shared by hover, completion, signature
// help, the tokenizer and the docs view.

import { bus, services } from '../api.ts';
import { Emitter } from '../lib/disposable.ts';
import { fnParams, fullSignature } from '../../lib/search/sig.ts';
import type { Catalog, CatalogConst, CatalogFn, CatalogKeyword } from '../../lib/search/types.ts';
import { updateScrubTokenizer } from './scrub-language.ts';

export class CatalogService {
  catalog: Catalog | null = null;
  readonly onDidLoad = new Emitter<Catalog>();
  private fnByName = new Map<string, CatalogFn>();
  private constByName = new Map<string, CatalogConst>();
  private kwByName = new Map<string, CatalogKeyword>();
  private loading: Promise<void> | null = null;

  /** Loads (once) and re-loads after a sidecar restart. Failures are shown by the rpc layer. */
  load(): Promise<void> {
    if (this.loading) return this.loading;
    this.loading = (async () => {
      try {
        const r = await services.rpc.call<{ path: string }>('catalog.export', {});
        const text = await window.scrub.fs.readFile(r.path, 'utf8');
        this.set(JSON.parse(text) as Catalog);
      } catch (e) {
        console.error('[scrub] catalog load failed', e);
      } finally {
        this.loading = null;
      }
    })();
    return this.loading;
  }

  private set(c: Catalog): void {
    this.catalog = c;
    this.fnByName.clear();
    this.constByName.clear();
    this.kwByName.clear();
    for (const f of c.functions) {
      this.fnByName.set(f.name, f);
      for (const a of f.aliases ?? []) if (!this.fnByName.has(a)) this.fnByName.set(a, f);
    }
    for (const k of c.constants) {
      this.constByName.set(k.name, k);
      for (const a of k.aliases ?? []) if (!this.constByName.has(a)) this.constByName.set(a, k);
    }
    for (const k of c.keywords ?? []) this.kwByName.set(k.name, k);
    updateScrubTokenizer({
      functions: [...this.fnByName.keys()],
      constants: [...this.constByName.keys()],
    });
    this.onDidLoad.fire(c);
    bus.emit('catalog.loaded', { catalog: c });
  }

  fn(name: string): CatalogFn | undefined { return this.fnByName.get(name); }
  constant(name: string): CatalogConst | undefined { return this.constByName.get(name); }
  keyword(name: string): CatalogKeyword | undefined { return this.kwByName.get(name); }

  functions(): CatalogFn[] { return this.catalog?.functions ?? []; }
  constants(): CatalogConst[] { return this.catalog?.constants ?? []; }
  keywords(): CatalogKeyword[] { return this.catalog?.keywords ?? []; }
}

/** Markdown for a hover card of a function. */
export function fnMarkdown(f: CatalogFn): string {
  const parts = [`\`\`\`scrub\n${fullSignature(f)}\n\`\`\``, f.summary];
  const ps = fnParams(f);
  if (ps.length) parts.push(ps.map((p) => `- \`${p.name}\`: ${p.type}${p.default ? ` = ${p.default}` : ''}`).join('\n'));
  if (f.formula) parts.push(`Formula: \`${f.formula}\``);
  if (f.example) parts.push(`\`\`\`scrub\n${f.example}\n\`\`\`${f.result ? `\n${f.result}` : ''}`);
  return parts.join('\n\n');
}
