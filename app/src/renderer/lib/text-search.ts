// Pure line-based text search used by find-in-files. No DOM, no Monaco: unit-testable.

export interface SearchOptions {
  regex: boolean;
  caseSensitive: boolean;
  wholeWord: boolean;
}

export interface LineMatch {
  /** 1-based. */
  line: number;
  /** 1-based column of the match start. */
  col: number;
  length: number;
}

export function escapeRegex(s: string): string {
  return s.replace(/[.*+?^${}()|[\]\\]/g, '\\$&');
}

/** A global RegExp for the query, or an error message. Empty queries give an error-free null regex. */
export function buildSearchRegex(query: string, o: SearchOptions): { re: RegExp | null; error: string | null } {
  if (query === '') return { re: null, error: null };
  let src = o.regex ? query : escapeRegex(query);
  if (o.wholeWord) {
    // \b fails next to non-word characters (e.g. searching for "#tag"), so use look-arounds.
    src = `(?<![\\p{L}\\p{N}_])(?:${src})(?![\\p{L}\\p{N}_])`;
  }
  try {
    const re = new RegExp(src, `g${o.caseSensitive ? '' : 'i'}${o.wholeWord ? 'u' : ''}`);
    return { re, error: null };
  } catch (e) {
    return { re: null, error: (e as Error).message.replace(/^Invalid regular expression: /, '') };
  }
}

const MAX_LINE = 20_000;

/** Matches per line (a match never spans lines). Stops after `max` matches. */
export function findInText(text: string, re: RegExp, max = Infinity): LineMatch[] {
  const out: LineMatch[] = [];
  let lineNo = 0;
  let pos = 0;
  while (pos <= text.length && out.length < max) {
    let end = text.indexOf('\n', pos);
    if (end < 0) end = text.length;
    lineNo++;
    let line = text.slice(pos, end);
    if (line.endsWith('\r')) line = line.slice(0, -1);
    if (line.length <= MAX_LINE) {
      re.lastIndex = 0;
      for (let m = re.exec(line); m && out.length < max; m = re.exec(line)) {
        if (m[0].length === 0) { re.lastIndex++; continue; }
        out.push({ line: lineNo, col: m.index + 1, length: m[0].length });
      }
    }
    pos = end + 1;
  }
  return out;
}

/** Expands $$, $&, $1..$99 and $<name> like String.prototype.replace does. */
function expandTemplate(tpl: string, match: string, groups: Array<string | undefined>, named: Record<string, string> | undefined): string {
  return tpl.replace(/\$(\$|&|\d{1,2}|<([^>]+)>)/g, (whole, k: string, name?: string) => {
    if (k === '$') return '$';
    if (k === '&') return match;
    if (name !== undefined) return named?.[name] ?? '';
    const n = Number(k);
    return n >= 1 && n <= groups.length ? (groups[n - 1] ?? '') : whole;
  });
}

/** Applies the replacement to every match; line endings are preserved. Returns the new text and the count. */
export function replaceInText(text: string, re: RegExp, replacement: string, regexMode: boolean): { text: string; count: number } {
  let count = 0;
  const parts = text.split(/(\r?\n)/);
  for (let i = 0; i < parts.length; i += 2) {
    const line = parts[i]!;
    if (line.length > MAX_LINE) continue;
    re.lastIndex = 0;
    parts[i] = line.replace(re, (...args: unknown[]) => {
      const whole = args[0] as string;
      if (whole.length === 0) return whole;
      count++;
      if (!regexMode) return replacement;
      const offsetAt = args.findIndex((a, idx) => idx > 0 && typeof a === 'number');
      const groups = args.slice(1, offsetAt) as Array<string | undefined>;
      const last = args[args.length - 1];
      const named = typeof last === 'object' && last !== null ? (last as Record<string, string>) : undefined;
      return expandTemplate(replacement, whole, groups, named);
    });
  }
  return { text: parts.join(''), count };
}

/** A short preview of `line` around the match: [before, match, after]. */
export function previewParts(line: string, col: number, length: number, context = 40): [string, string, string] {
  const start = col - 1;
  const from = Math.max(0, start - context);
  const before = (from > 0 ? '\u2026' : '') + line.slice(from, start).replace(/^\s+/, from === 0 ? '' : ' ');
  const match = line.slice(start, start + Math.min(length, 200));
  const after = line.slice(start + length, start + length + 120);
  return [before.trimStart(), match, after];
}
