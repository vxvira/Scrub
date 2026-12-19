// Virtual document paths of the feature editors. The workbench treats every path starting with `scrub:` as "not a
// file" (no breadcrumbs, no session restore), exactly like `scrub:welcome`.

export type ViewKind = 'docs' | 'plot' | 'grid';

export function viewPath(kind: ViewKind, arg?: string): string {
  return arg === undefined || arg === '' ? `scrub:${kind}` : `scrub:${kind}:${encodeURIComponent(arg)}`;
}

export function parseViewPath(path: string): { kind: ViewKind; arg: string } | null {
  const m = /^scrub:(docs|plot|grid)(?::(.*))?$/.exec(path);
  if (!m) return null;
  let arg = m[2] ?? '';
  try { arg = decodeURIComponent(arg); } catch { /* keep the raw text */ }
  return { kind: m[1] as ViewKind, arg };
}

export function isViewPath(path: string, kind: ViewKind): boolean {
  return parseViewPath(path)?.kind === kind;
}
