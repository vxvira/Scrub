// Small color helpers (hex only). Erasable TypeScript only (node strips types in tests).

export type RGBA = [number, number, number, number]; // r,g,b 0..255, a 0..1

const HEX = /^#(?:[0-9a-fA-F]{3}|[0-9a-fA-F]{4}|[0-9a-fA-F]{6}|[0-9a-fA-F]{8})$/;

export function isHexColor(s: unknown): s is string {
  return typeof s === 'string' && HEX.test(s.trim());
}

export function parseHex(s: string): RGBA {
  let h = s.trim().slice(1);
  if (h.length === 3 || h.length === 4) h = [...h].map((c) => c + c).join('');
  const r = parseInt(h.slice(0, 2), 16);
  const g = parseInt(h.slice(2, 4), 16);
  const b = parseInt(h.slice(4, 6), 16);
  const a = h.length === 8 ? parseInt(h.slice(6, 8), 16) / 255 : 1;
  return [r, g, b, a];
}

const hex2 = (n: number) => Math.max(0, Math.min(255, Math.round(n))).toString(16).padStart(2, '0');

export function toHex(c: RGBA, withAlpha = true): string {
  const base = `#${hex2(c[0])}${hex2(c[1])}${hex2(c[2])}`;
  return withAlpha && c[3] < 0.999 ? base + hex2(c[3] * 255) : base;
}

/** Mixes `a` toward `b` by `t` (0 = a, 1 = b), ignoring alpha of the inputs (result is opaque unless a has alpha). */
export function mix(a: string, b: string, t: number): string {
  const x = parseHex(a);
  const y = parseHex(b);
  return toHex([x[0] + (y[0] - x[0]) * t, x[1] + (y[1] - x[1]) * t, x[2] + (y[2] - x[2]) * t, 1]);
}

/** Composites `fg` (with its alpha) over opaque `bg`. */
export function over(fg: string, bg: string): string {
  const f = parseHex(fg);
  const b = parseHex(bg);
  const a = f[3];
  return toHex([f[0] * a + b[0] * (1 - a), f[1] * a + b[1] * (1 - a), f[2] * a + b[2] * (1 - a), 1]);
}

export function withAlpha(c: string, alpha: number): string {
  const p = parseHex(c);
  return toHex([p[0], p[1], p[2], alpha]);
}

function lin(v: number): number {
  const s = v / 255;
  return s <= 0.03928 ? s / 12.92 : ((s + 0.055) / 1.055) ** 2.4;
}

export function luminance(c: string): number {
  const [r, g, b] = parseHex(c);
  return 0.2126 * lin(r) + 0.7152 * lin(g) + 0.0722 * lin(b);
}

/** WCAG contrast ratio (1..21). */
export function contrast(a: string, b: string): number {
  const la = luminance(a);
  const lb = luminance(b);
  const hi = Math.max(la, lb);
  const lo = Math.min(la, lb);
  return (hi + 0.05) / (lo + 0.05);
}

/** Black or white, whichever reads better on `bg`. */
export function readableOn(bg: string): string {
  return contrast(bg, '#ffffff') >= contrast(bg, '#000000') ? '#ffffff' : '#000000';
}

/** Monaco wants `RRGGBB` (no #) in token rules. */
export function bare(c: string): string {
  const p = parseHex(c);
  return toHex(p).slice(1).toUpperCase();
}

/** Expands #rgb/#rgba to the 6/8 digit form. */
export function normalizeHex(c: string): string {
  return toHex(parseHex(c));
}
