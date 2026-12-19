// Path helpers that work on Windows (C:\a\b, \\server\share) and POSIX paths in the renderer, which has no `path` module.
// Erasable TypeScript only.

export function sepOf(p: string): '\\' | '/' {
  return /^[A-Za-z]:|^\\\\/.test(p) || (p.includes('\\') && !p.includes('/')) ? '\\' : '/';
}

export function splitPath(p: string): string[] {
  return p.split(/[\\/]+/).filter((s, i) => s.length > 0 || i === 0);
}

export function basename(p: string): string {
  const t = p.replace(/[\\/]+$/, '');
  const i = Math.max(t.lastIndexOf('/'), t.lastIndexOf('\\'));
  return i < 0 ? t : t.slice(i + 1);
}

export function dirname(p: string): string {
  const t = p.replace(/[\\/]+$/, '');
  const i = Math.max(t.lastIndexOf('/'), t.lastIndexOf('\\'));
  if (i < 0) return '';
  if (i === 0) return t[0]!;
  const d = t.slice(0, i);
  return /^[A-Za-z]:$/.test(d) ? d + sepOf(p) : d;
}

export function extname(p: string): string {
  const b = basename(p);
  const i = b.lastIndexOf('.');
  return i <= 0 ? '' : b.slice(i).toLowerCase();
}

export function join(base: string, ...parts: string[]): string {
  const sep = sepOf(base);
  let out = base.replace(/[\\/]+$/, '');
  for (const part of parts) {
    const clean = part.replace(/^[\\/]+|[\\/]+$/g, '');
    if (clean) out += sep + clean;
  }
  return sep === '\\' ? out.replace(/\//g, '\\') : out;
}

function norm(p: string): string {
  return p.replace(/\\/g, '/').replace(/\/+$/, '');
}

const ci = (p: string) => (/^[A-Za-z]:|^\\\\/.test(p) ? p.toLowerCase() : p);

export function isUnder(child: string, parent: string): boolean {
  const c = ci(norm(child));
  const p = ci(norm(parent));
  return c === p || c.startsWith(p + '/');
}

/** Path of `child` relative to `parent` with forward slashes, or null when not inside. */
export function relative(parent: string, child: string): string | null {
  const c = norm(child);
  const p = norm(parent);
  if (ci(c) === ci(p)) return '';
  if (!ci(c).startsWith(ci(p) + '/')) return null;
  return c.slice(p.length + 1);
}

export function samePath(a: string, b: string): boolean {
  return ci(norm(a)) === ci(norm(b));
}

/** A key that is equal for paths that differ only in case/separators on Windows. */
export function pathKey(p: string): string {
  return ci(norm(p));
}

export function isUntitled(p: string): boolean {
  return p.startsWith('untitled:');
}

export function fileUri(p: string): string {
  const n = p.replace(/\\/g, '/');
  return 'file://' + (n.startsWith('/') ? '' : '/') + n.split('/').map(encodeURIComponent).join('/').replace(/^%2F/, '/');
}

export function validFileName(name: string): string | null {
  if (!name.trim()) return 'A name must be provided.';
  if (/[\\/:*?"<>|]/.test(name)) return 'The name contains characters that are not allowed: \\ / : * ? " < > |';
  if (/^\.+$/.test(name)) return 'The name is not valid.';
  if (/[. ]$/.test(name)) return 'Names cannot end with a dot or a space.';
  if (/^(con|prn|aux|nul|com\d|lpt\d)(\..*)?$/i.test(name)) return 'This name is reserved by Windows.';
  return null;
}
