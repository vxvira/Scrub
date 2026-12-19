// Glob matching for the search view's include/exclude fields (same conventions as VS Code):
//   *  any run of characters except /      **  any number of folders      ?  one character except /
//   {a,b}  alternatives                    [abc] / [!abc]  character classes
// A pattern without a slash matches at any depth ("*.ts" == "**/*.ts"). A pattern that matches a folder also matches
// everything inside it ("node_modules" excludes node_modules/x/y.js). Erasable TypeScript only.

function escapeRe(c: string): string {
  return /[.+^$()|\\]/.test(c) ? '\\' + c : c;
}

/** Translates one glob to a regex source (without anchors). */
export function globToRegexSource(glob: string): string {
  let out = '';
  let i = 0;
  let braceDepth = 0;
  while (i < glob.length) {
    const c = glob[i]!;
    if (c === '*') {
      if (glob[i + 1] === '*') {
        // "**/" -> optional folders; "**" at the end or inside a segment -> anything
        if (glob[i + 2] === '/') { out += '(?:.*/)?'; i += 3; continue; }
        out += '.*';
        i += 2;
        continue;
      }
      out += '[^/]*';
      i++;
    } else if (c === '?') {
      out += '[^/]';
      i++;
    } else if (c === '{') {
      braceDepth++;
      out += '(?:';
      i++;
    } else if (c === '}' && braceDepth > 0) {
      braceDepth--;
      out += ')';
      i++;
    } else if (c === ',' && braceDepth > 0) {
      out += '|';
      i++;
    } else if (c === '[') {
      const end = glob.indexOf(']', i + 2);
      if (end < 0) { out += '\\['; i++; continue; }
      let body = glob.slice(i + 1, end);
      if (body.startsWith('!')) body = '^' + body.slice(1);
      out += '[' + body.replace(/\\/g, '\\\\') + ']';
      i = end + 1;
    } else {
      out += escapeRe(c);
      i++;
    }
  }
  while (braceDepth-- > 0) out += ')';
  return out;
}

export function normalizePattern(p: string): string {
  let g = p.trim().replace(/\\/g, '/');
  if (g.startsWith('./')) g = g.slice(2);
  g = g.replace(/\/+$/, '');
  if (!g) return '';
  if (!g.includes('/')) g = '**/' + g;
  else if (g.startsWith('/')) g = g.slice(1);
  return g;
}

/** Splits "a, b, {c,d}" on commas that are not inside braces. */
export function parseGlobList(input: string): string[] {
  const out: string[] = [];
  let depth = 0;
  let cur = '';
  for (const ch of input) {
    if (ch === '{') depth++;
    if (ch === '}') depth = Math.max(0, depth - 1);
    if (ch === ',' && depth === 0) { out.push(cur); cur = ''; continue; }
    cur += ch;
  }
  out.push(cur);
  return out.map((s) => s.trim()).filter(Boolean);
}

export type Matcher = (relPath: string) => boolean;

/** Compiles patterns; the result matches when any pattern matches the path or one of its parent folders. */
export function compileGlobs(patterns: readonly string[]): Matcher {
  const res: RegExp[] = [];
  for (const p of patterns) {
    const g = normalizePattern(p);
    if (!g) continue;
    try {
      res.push(new RegExp('^(?:' + globToRegexSource(g) + ')(?:/.*)?$', 'i'));
    } catch {
      /* an invalid pattern matches nothing */
    }
  }
  if (res.length === 0) return () => false;
  return (rel) => {
    const path = rel.replace(/\\/g, '/');
    return res.some((r) => r.test(path));
  };
}
