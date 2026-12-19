// Link handling inside the documentation pages: which links stay in the app and where they lead. Pure.

export interface PageRef {
  id: string;
  title: string;
  /** Path as the catalog gives it (absolute, or relative to the docs folder). */
  path: string;
}

export type LinkTarget =
  | { kind: 'external'; url: string }
  | { kind: 'anchor'; anchor: string }
  | { kind: 'page'; id: string; anchor: string }
  | { kind: 'none' };

/** GitHub style heading id: lowercase, punctuation dropped, spaces to hyphens. */
export function slugify(text: string): string {
  return text.trim().toLowerCase().replace(/[^\p{L}\p{N}\s_-]/gu, '').replace(/\s+/g, '-');
}

function baseName(p: string): string {
  const s = p.replace(/\\/g, '/');
  return s.slice(s.lastIndexOf('/') + 1).toLowerCase();
}

/** Finds the page a `.md` link points to (the docs folder is flat, so the file name identifies the page). */
export function findPage(pages: readonly PageRef[], file: string): PageRef | null {
  const name = baseName(file);
  const stem = name.replace(/\.md$/, '');
  return pages.find((p) => baseName(p.path) === name) ?? pages.find((p) => p.id.toLowerCase() === stem) ?? null;
}

export function resolveDocLink(href: string, pages: readonly PageRef[]): LinkTarget {
  const h = href.trim();
  if (h === '') return { kind: 'none' };
  if (/^(https?:|mailto:)/i.test(h)) return { kind: 'external', url: h };
  if (/^[a-z][a-z0-9+.-]*:/i.test(h)) return { kind: 'none' }; // file:, javascript:, data: ... never followed
  if (h.startsWith('#')) return { kind: 'anchor', anchor: decodeAnchor(h.slice(1)) };
  const hash = h.indexOf('#');
  const file = hash >= 0 ? h.slice(0, hash) : h;
  const anchor = hash >= 0 ? decodeAnchor(h.slice(hash + 1)) : '';
  const q = file.indexOf('?');
  const clean = q >= 0 ? file.slice(0, q) : file;
  if (!/\.md$/i.test(clean)) return { kind: 'none' };
  const page = findPage(pages, clean);
  return page ? { kind: 'page', id: page.id, anchor } : { kind: 'none' };
}

function decodeAnchor(a: string): string {
  try { return decodeURIComponent(a); } catch { return a; }
}

/** Fence info string of a code block: `scrub nocheck` -> `{ lang: 'scrub', flags: ['nocheck'] }`. */
export function parseFence(info: string): { lang: string; flags: string[] } {
  const parts = info.trim().split(/\s+/).filter(Boolean);
  return { lang: parts[0] ?? '', flags: parts.slice(1) };
}

/** True for code blocks the page offers a Run button for. */
export function isRunnable(lang: string): boolean {
  return lang.toLowerCase() === 'scrub';
}
