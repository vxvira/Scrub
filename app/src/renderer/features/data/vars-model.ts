// Session variables and datasets as shown in the sidebar (`session.vars`). Pure.

export interface VarInfo {
  name: string;
  type: string;
  summary: string;
}

export interface DatasetInfo {
  name: string;
  path: string;
  rows: number | null;
  cols: number | null;
}

export interface SessionVars {
  vars: VarInfo[];
  datasets: DatasetInfo[];
}

export function normalizeSessionVars(raw: unknown): SessionVars {
  const o = (raw ?? {}) as { vars?: unknown; datasets?: unknown };
  const vars: VarInfo[] = Array.isArray(o.vars)
    ? o.vars.filter((v) => v && typeof (v as VarInfo).name === 'string').map((v) => {
      const x = v as Partial<VarInfo>;
      return { name: x.name!, type: typeof x.type === 'string' ? x.type : '', summary: typeof x.summary === 'string' ? x.summary : '' };
    })
    : [];
  const datasets: DatasetInfo[] = Array.isArray(o.datasets)
    ? o.datasets.filter((d) => d && typeof (d as DatasetInfo).name === 'string').map((d) => {
      const x = d as Partial<DatasetInfo>;
      return { name: x.name!, path: typeof x.path === 'string' ? x.path : '', rows: typeof x.rows === 'number' ? x.rows : null, cols: typeof x.cols === 'number' ? x.cols : null };
    })
    : [];
  return { vars, datasets };
}

export function isTableVar(v: VarInfo): boolean {
  return /^table\b/i.test(v.type.trim());
}

/** Variables whose name, type or summary contains every word of `query`, sorted by name. */
export function filterVars(vars: readonly VarInfo[], query: string): VarInfo[] {
  const terms = query.toLowerCase().split(/\s+/).filter(Boolean);
  const hit = vars.filter((v) => {
    const hay = `${v.name} ${v.type} ${v.summary}`.toLowerCase();
    return terms.every((t) => hay.includes(t));
  });
  return hit.sort((a, b) => (a.name < b.name ? -1 : a.name > b.name ? 1 : 0));
}

export function describeDataset(d: DatasetInfo): string {
  const parts: string[] = [];
  if (d.rows !== null) parts.push(`${d.rows.toLocaleString('en-US')} rows`);
  if (d.cols !== null) parts.push(`${d.cols} columns`);
  return parts.join(', ');
}

/** What running `show <name>` in the session needs to read: a cell program that renders the variable as a table. */
export function showProgram(name: string): string {
  return `show ${name}\n`;
}
