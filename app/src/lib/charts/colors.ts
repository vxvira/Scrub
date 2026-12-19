// Color parsing and palettes (no DOM needed).

import type { ChartTheme } from './types.ts';

export type RGBA = [number, number, number, number]; // r,g,b 0..255, a 0..1

const NAMED: Record<string, string> = {
  black: '#000000', white: '#ffffff', red: '#e53935', green: '#43a047', blue: '#1e88e5',
  yellow: '#fdd835', orange: '#fb8c00', purple: '#8e24aa', cyan: '#00acc1', magenta: '#d81b60',
  pink: '#ec407a', teal: '#00897b', gray: '#9e9e9e', grey: '#9e9e9e', brown: '#6d4c41',
  lime: '#c0ca33', navy: '#1a237e', silver: '#bdbdbd', gold: '#ffc107', transparent: '#00000000',
};

export function parseColor(input: string): RGBA | null {
  let s = input.trim().toLowerCase();
  if (NAMED[s]) s = NAMED[s];
  let m = /^#([0-9a-f]{3,8})$/.exec(s);
  if (m) {
    let h = m[1];
    if (h.length === 3 || h.length === 4) h = h.split('').map((c) => c + c).join('');
    if (h.length === 6) return [parseInt(h.slice(0, 2), 16), parseInt(h.slice(2, 4), 16), parseInt(h.slice(4, 6), 16), 1];
    if (h.length === 8) return [parseInt(h.slice(0, 2), 16), parseInt(h.slice(2, 4), 16), parseInt(h.slice(4, 6), 16), parseInt(h.slice(6, 8), 16) / 255];
    return null;
  }
  m = /^rgba?\(\s*([\d.]+)\s*[, ]\s*([\d.]+)\s*[, ]\s*([\d.]+)\s*(?:[,/]\s*([\d.]+%?)\s*)?\)$/.exec(s);
  if (m) {
    let a = 1;
    if (m[4] !== undefined) a = m[4].endsWith('%') ? parseFloat(m[4]) / 100 : parseFloat(m[4]);
    return [Math.round(+m[1]), Math.round(+m[2]), Math.round(+m[3]), a];
  }
  m = /^hsla?\(\s*([\d.]+)\s*[, ]\s*([\d.]+)%\s*[, ]\s*([\d.]+)%\s*(?:[,/]\s*([\d.]+%?)\s*)?\)$/.exec(s);
  if (m) {
    const h = ((+m[1] % 360) + 360) % 360 / 360, sat = +m[2] / 100, l = +m[3] / 100;
    const q = l < 0.5 ? l * (1 + sat) : l + sat - l * sat, p = 2 * l - q;
    const f = (t: number) => {
      if (t < 0) t += 1; if (t > 1) t -= 1;
      return t < 1 / 6 ? p + (q - p) * 6 * t : t < 1 / 2 ? q : t < 2 / 3 ? p + (q - p) * (2 / 3 - t) * 6 : p;
    };
    let a = 1;
    if (m[4] !== undefined) a = m[4].endsWith('%') ? parseFloat(m[4]) / 100 : parseFloat(m[4]);
    return [Math.round(f(h + 1 / 3) * 255), Math.round(f(h) * 255), Math.round(f(h - 1 / 3) * 255), a];
  }
  return null;
}

export function toHex(r: number, g: number, b: number): string {
  const h = (v: number) => Math.max(0, Math.min(255, Math.round(v))).toString(16).padStart(2, '0');
  return `#${h(r)}${h(g)}${h(b)}`;
}

export function mixColors(a: string, b: string, t: number): string {
  const ca = parseColor(a) ?? [128, 128, 128, 1];
  const cb = parseColor(b) ?? [128, 128, 128, 1];
  return toHex(ca[0] + (cb[0] - ca[0]) * t, ca[1] + (cb[1] - ca[1]) * t, ca[2] + (cb[2] - ca[2]) * t);
}

const STOPS: Record<string, string[]> = {
  viridis: ['#440154', '#482878', '#3e4989', '#31688e', '#26828e', '#1f9e89', '#35b779', '#6ece58', '#b5de2b', '#fde725'],
  magma: ['#000004', '#180f3e', '#451077', '#721f81', '#9f2f7f', '#cd4071', '#f1605d', '#fd9567', '#feca8d', '#fcfdbf'],
  plasma: ['#0d0887', '#5302a3', '#8b0aa5', '#b83289', '#db5c68', '#f48849', '#febd2a', '#f0f921'],
  inferno: ['#000004', '#1b0c41', '#4a0c6b', '#781c6d', '#a52c60', '#cf4446', '#ed6925', '#fb9b06', '#f7d13d', '#fcffa4'],
  coolwarm: ['#3b4cc0', '#7b9ff9', '#c0d4f5', '#f2cbb7', '#ee8468', '#b40426'],
  blues: ['#f7fbff', '#c6dbef', '#6baed6', '#2171b5', '#08306b'],
  greens: ['#f7fcf5', '#c7e9c0', '#74c476', '#238b45', '#00441b'],
  reds: ['#fff5f0', '#fcbba1', '#fb6a4a', '#cb181d', '#67000d'],
  gray: ['#101010', '#f0f0f0'],
};

export interface Palette {
  name: string;
  css: string[]; // 256 entries
  rgba: Uint8ClampedArray; // 256*4
}

const lutCache = new Map<string, Palette>();

export function paletteStops(name: string, theme: ChartTheme): string[] {
  if (name === 'theme') return [mixColors(theme.bg, theme.accent, 0.12), theme.accent];
  if (STOPS[name]) return STOPS[name];
  // a single color name/hex means "ramp from background to that color"
  if (parseColor(name)) return [mixColors(theme.bg, name, 0.1), name];
  return STOPS.viridis;
}

export function getPalette(name: string, theme: ChartTheme): Palette {
  const key = name === 'theme' || !STOPS[name] ? `${name}|${theme.bg}|${theme.accent}` : name;
  const hit = lutCache.get(key);
  if (hit) return hit;
  const stops = paletteStops(name, theme).map((c) => parseColor(c) ?? [0, 0, 0, 1]);
  const n = 256;
  const css: string[] = [];
  const rgba = new Uint8ClampedArray(n * 4);
  for (let i = 0; i < n; i++) {
    const t = (i / (n - 1)) * (stops.length - 1);
    const k = Math.min(stops.length - 2, Math.floor(t));
    const f = t - k;
    const a = stops[k], b = stops[k + 1];
    const r = a[0] + (b[0] - a[0]) * f, g = a[1] + (b[1] - a[1]) * f, bl = a[2] + (b[2] - a[2]) * f;
    rgba[i * 4] = r; rgba[i * 4 + 1] = g; rgba[i * 4 + 2] = bl; rgba[i * 4 + 3] = 255;
    css.push(toHex(r, g, bl));
  }
  const pal = { name, css, rgba };
  if (lutCache.size > 64) lutCache.clear();
  lutCache.set(key, pal);
  return pal;
}
