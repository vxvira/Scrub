// usage: node app/test/search-eval.mjs [catalog.json]
// Runs the search evaluation (search-eval-cases.ts) against a catalog and prints failures.
// Default catalog: app/test/fixtures/catalog_all.json. Exit code 1 when hit@3 is below 90%.
import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { dirname, join, resolve } from 'node:path';
import { runEval, formatReport } from './search-eval-lib.ts';

const here = dirname(fileURLToPath(import.meta.url));
const path = process.argv[2] ? resolve(process.argv[2]) : join(here, 'fixtures', 'catalog_all.json');
const catalog = JSON.parse(readFileSync(path, 'utf8'));
const rep = runEval(catalog);
console.log(`catalog: ${path} (${catalog.functions.length} functions, ${catalog.constants.length} constants, ${(catalog.keywords ?? []).length} keywords, ${(catalog.pages ?? []).length} pages)`);
console.log(formatReport(rep));
process.exit(rep.total && rep.hit3 / rep.total < 0.9 ? 1 : 0);
