// Finds the function call the cursor is inside of, for signature help. Pure so it can be unit-tested.

export interface CallContext {
  name: string;
  /** Index of the argument the cursor is in (0-based). */
  argIndex: number;
}

/**
 * Scans backwards from `offset` for the innermost unclosed `(` and the identifier before it. Skips strings and `#`
 * comments on each line by pre-masking them, so a `(` or `,` inside text does not count. Gives up after 4000 chars.
 */
export function findCallContext(text: string, offset: number): CallContext | null {
  const start = Math.max(0, offset - 4000);
  const slice = maskStringsAndComments(text.slice(start, offset));
  let depth = 0;
  let commas = 0;
  for (let i = slice.length - 1; i >= 0; i--) {
    const ch = slice[i]!;
    if (ch === ')' || ch === ']' || ch === '}') depth++;
    else if (ch === '(' || ch === '[' || ch === '{') {
      if (depth === 0) {
        if (ch !== '(') return null;
        const m = /([A-Za-z_]\w*)\s*$/.exec(slice.slice(0, i));
        return m ? { name: m[1]!, argIndex: commas } : null;
      }
      depth--;
    } else if (ch === ',' && depth === 0) commas++;
  }
  return null;
}

/** Replaces string bodies and comments with spaces of the same length (newlines kept). */
export function maskStringsAndComments(s: string): string {
  const out: string[] = [];
  let i = 0;
  let inString = false;
  let interp = 0;
  while (i < s.length) {
    const c = s[i]!;
    if (inString) {
      if (c === '\\') { out.push(' ', s[i + 1] === '\n' ? '\n' : ' '); i += 2; continue; }
      if (c === '{') { interp++; inString = false; out.push('('); i++; continue; }
      if (c === '"') { inString = false; out.push('"'); i++; continue; }
      out.push(c === '\n' ? '\n' : ' ');
      i++;
      continue;
    }
    if (interp > 0 && c === '}') { interp--; inString = true; out.push(')'); i++; continue; }
    if (c === '"') { inString = true; out.push('"'); i++; continue; }
    if (c === '#') {
      while (i < s.length && s[i] !== '\n') { out.push(' '); i++; }
      continue;
    }
    out.push(c);
    i++;
  }
  return out.join('');
}
