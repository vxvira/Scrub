// xterm color theme derived from a Scrub theme. Pure: tested without a DOM.

import { mix } from '../lib/color.ts';
import type { ResolvedTheme } from '../theme/resolve.ts';

export interface XtermTheme {
  background: string;
  foreground: string;
  cursor: string;
  cursorAccent: string;
  selectionBackground: string;
  black: string; red: string; green: string; yellow: string; blue: string; magenta: string; cyan: string; white: string;
  brightBlack: string; brightRed: string; brightGreen: string; brightYellow: string; brightBlue: string; brightMagenta: string; brightCyan: string; brightWhite: string;
}

export function xtermTheme(t: ResolvedTheme): XtermTheme {
  const u = t.ui;
  const s = t.syntax;
  const bg = u.panel!;
  const fg = u.foreground!;
  const dark = t.base === 'dark';
  const bright = (c: string) => mix(c, dark ? '#ffffff' : '#000000', 0.2);
  const red = u.error!;
  const green = u.success!;
  const yellow = u.warning!;
  const blue = u.info!;
  const magenta = s.keyword!;
  const cyan = s.type!;
  return {
    background: bg,
    foreground: fg,
    cursor: u.cursor!,
    cursorAccent: bg,
    selectionBackground: u.selection!,
    black: dark ? mix(bg, fg, 0.12) : fg,
    red, green, yellow, blue, magenta, cyan,
    white: dark ? mix(fg, bg, 0.2) : mix(bg, fg, 0.2),
    brightBlack: u.muted!,
    brightRed: bright(red), brightGreen: bright(green), brightYellow: bright(yellow),
    brightBlue: bright(blue), brightMagenta: bright(magenta), brightCyan: bright(cyan),
    brightWhite: dark ? fg : bg,
  };
}
