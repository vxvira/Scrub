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
/** What the user typed or pasted as the path of a dataset: no quotes or surrounding blanks, `file:` and `~` not supported. */
export function cleanDatasetPath(raw: string): string {
  let p = raw.trim();
  if ((p.startsWith('"') && p.endsWith('"')) || (p.startsWith("'") && p.endsWith("'"))) p = p.slice(1, -1).trim();
  return p;
}

export function isAbsolutePath(p: string): boolean {
  return /^[A-Za-z]:[\\/]/.test(p) || p.startsWith('\\\\') || p.startsWith('/');
}

/** A table name for a file: `glbx-mdp3-2021.ohlcv-1m.csv` -> `glbx_mdp3_2021_ohlcv_1m`, never starting with a digit. */
export function datasetAlias(path: string): string {
  const base = path.replace(/^.*[\\/]/, '').replace(/\.(csv|tsv|parquet)$/i, '');
  const a = base.toLowerCase().replace(/[^a-z0-9]+/g, '_').replace(/^_+|_+$/g, '');
  return !a ? 'data' : /^[0-9]/.test(a) ? `d_${a}` : a;
}

/** The statement that loads a dataset. Text uses `\` as an escape, so the path is written with forward slashes. */
export function loadLine(path: string, alias = datasetAlias(path)): string {
  return `load "${path.replace(/\\/g, '/').replace(/"/g, '\\"')}" as ${alias};`;
}

export function showProgram(name: string): string {
  return `show ${name};\n`;
}
