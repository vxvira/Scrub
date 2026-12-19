// Finds and parses the chart type a plot layer asks for (`chart.types` lists the built-in and user charts).

import { parseChart } from '../../../lib/charts/parser.ts';
import type { ChartDef, ParseError } from '../../../lib/charts/types.ts';
import { readText } from '../common/files.ts';
import { rpc, svc } from '../host.ts';

interface TypeInfo {
  name: string;
  path: string;
  builtin: boolean;
}

let types: { at: number; list: TypeInfo[] } | null = null;
const defs = new Map<string, { path: string; def: ChartDef }>();

function projectDir(): string | undefined {
  try { return svc().workspace.root ?? undefined; } catch { return undefined; }
}

async function listTypes(): Promise<TypeInfo[]> {
  const now = Date.now();
  if (types && now - types.at < 5000) return types.list;
  const r = await rpc<{ types: TypeInfo[] }>('chart.types', projectDir() ? { projectDir: projectDir() } : {}, true);
  types = { at: now, list: r.types ?? [] };
  return types.list;
}

export function describeParseErrors(name: string, errs: ParseError[]): string {
  const e = errs[0]!;
  return `chart "${name}" does not parse: ${e.message}${e.line ? ` (line ${e.line})` : ''}${e.hint ? `. ${e.hint}` : ''}`;
}

/** The parsed chart type `name`; throws an Error with a readable message when it is unknown or broken. */
export async function chartDef(name: string): Promise<ChartDef> {
  const list = await listTypes();
  const info = list.find((t) => t.name === name);
  if (!info) throw new Error(`unknown chart type "${name}" (available: ${list.map((t) => t.name).join(', ') || 'none'})`);
  const cached = defs.get(name);
  if (cached && cached.path === info.path && info.builtin) return cached.def;
  const parsed = parseChart(await readText(info.path), name);
  if (Array.isArray(parsed)) throw new Error(describeParseErrors(name, parsed));
  defs.set(name, { path: info.path, def: parsed });
  return parsed;
}

/** Forget cached chart lists (user edited a chart file, or the sidecar restarted). */
export function resetChartDefs(): void {
  types = null;
  defs.clear();
}
