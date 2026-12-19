// Pure helpers for rendering markdown with math and for keeping the result safe. No DOM, unit tested.
//
// Pipeline (see markdown.ts): extractMath() swaps every `$..$` / `$$..$$` for a private-use token, marked renders the
// rest, the HTML is sanitized with the allow-list below, and only then are the tokens replaced by KaTeX output. KaTeX
// markup therefore never goes through the sanitizer (it needs style attributes) and untrusted HTML never gets
// to run: a notebook is a file from anywhere, and the renderer has file system access through the preload bridge.

export interface MathItem {
  tex: string;
  display: boolean;
}

const OPEN = '\uE000';
const CLOSE = '\uE001';

export const MATH_TOKEN_RE = /\uE000(\d+)\uE001/g;

export function mathToken(i: number): string {
  return `${OPEN}${i}${CLOSE}`;
}

function isDigit(c: string | undefined): boolean {
  return c !== undefined && c >= '0' && c <= '9';
}

/**
 * Replaces math with tokens. Code (fenced blocks, inline code spans) is left alone, `\$` is a literal dollar sign,
 * and `$` only opens math when the next character is not a space, and only closes it when the previous is not a space
 * and the next is not a digit (so "costs $5 and $10" stays text).
 */
export function extractMath(src: string): { text: string; items: MathItem[] } {
  const items: MathItem[] = [];
  let out = '';
  const lines = src.split('\n');
  let fence: string | null = null;
  const body: string[] = [];
  // 1. split into code and non-code segments by fences, process non-code with a char scanner
  let buf: string[] = [];
  const flush = () => {
    if (buf.length) body.push(scanMath(buf.join('\n'), items));
    buf = [];
  };
  for (const line of lines) {
    const m = /^ {0,3}(`{3,}|~{3,})/.exec(line);
    if (fence === null && m) {
      flush();
      fence = m[1]![0]!.repeat(m[1]!.length);
      body.push(line);
      continue;
    }
    if (fence !== null) {
      body.push(line);
      if (m && m[1]![0] === fence[0] && m[1]!.length >= fence.length && /^ {0,3}[`~]+\s*$/.test(line)) fence = null;
      continue;
    }
    buf.push(line);
  }
  flush();
  out = body.join('\n');
  return { text: out, items };
}

function scanMath(s: string, items: MathItem[]): string {
  let out = '';
  let i = 0;
  const n = s.length;
  while (i < n) {
    const c = s[i]!;
    if (c === '\\' && i + 1 < n) {
      // keep escapes as they are (marked turns `\$` into `$`)
      out += c + s[i + 1];
      i += 2;
      continue;
    }
    if (c === '`') {
      let j = i;
      while (j < n && s[j] === '`') j++;
      const ticks = s.slice(i, j);
      const end = s.indexOf(ticks, j);
      if (end < 0) { out += s.slice(i, j); i = j; continue; }
      out += s.slice(i, end + ticks.length);
      i = end + ticks.length;
      continue;
    }
    if (c === '$') {
      if (s[i + 1] === '$') {
        const end = s.indexOf('$$', i + 2);
        if (end > i + 2) {
          const tex = s.slice(i + 2, end).trim();
          if (tex) {
            items.push({ tex, display: true });
            out += mathToken(items.length - 1);
            i = end + 2;
            continue;
          }
        }
      } else if (i + 1 < n && !/\s/.test(s[i + 1]!)) {
        let j = i + 1;
        let found = -1;
        while (j < n && s[j] !== '\n') {
          if (s[j] === '\\') { j += 2; continue; }
          if (s[j] === '$') {
            if (!/\s/.test(s[j - 1]!) && !isDigit(s[j + 1])) found = j;
            break;
          }
          j++;
        }
        if (found > i + 1) {
          items.push({ tex: s.slice(i + 1, found), display: false });
          out += mathToken(items.length - 1);
          i = found + 1;
          continue;
        }
      }
    }
    out += c;
    i++;
  }
  return out;
}

// ---- sanitizer policy ----------------------------------------------------------------------------------------------

export const ALLOWED_TAGS = new Set([
  'a', 'abbr', 'b', 'blockquote', 'br', 'caption', 'code', 'col', 'colgroup', 'dd', 'del', 'details', 'div', 'dl', 'dt', 'em',
  'figcaption', 'figure', 'h1', 'h2', 'h3', 'h4', 'h5', 'h6', 'hr', 'i', 'img', 'ins', 'kbd', 'li', 'mark', 'ol', 'p', 'pre',
  'q', 's', 'samp', 'small', 'span', 'strike', 'strong', 'sub', 'summary', 'sup', 'table', 'tbody', 'td', 'tfoot', 'th',
  'thead', 'tr', 'tt', 'u', 'ul', 'input',
]);

// no `id` / `name`: author ids could shadow elements of the app (DOM clobbering); headings get their ids afterwards
const GLOBAL_ATTRS = new Set(['class', 'title', 'lang', 'dir', 'align']);
const TAG_ATTRS: Record<string, Set<string>> = {
  a: new Set(['href']),
  img: new Set(['src', 'alt', 'width', 'height']),
  td: new Set(['colspan', 'rowspan']),
  th: new Set(['colspan', 'rowspan']),
  ol: new Set(['start', 'type']),
  input: new Set(['type', 'checked', 'disabled']),
  details: new Set(['open']),
};

/** Elements that are removed together with their content. */
export const DROP_WITH_CONTENT = new Set(['script', 'style', 'iframe', 'object', 'embed', 'link', 'meta', 'base', 'form', 'template', 'noscript', 'svg', 'math', 'audio', 'video']);

export function isAllowedTag(tag: string): boolean {
  return ALLOWED_TAGS.has(tag.toLowerCase());
}

/** http, https, mailto, relative links and in-page anchors. `data:` only for images (and never SVG). */
export function safeUrl(url: string, forImage = false): boolean {
  const u = url.replace(/[\u0000-\u0020\u007f-\u009f]+/g, '').toLowerCase();
  if (u === '') return true;
  if (u.startsWith('#') || u.startsWith('./') || u.startsWith('../') || u.startsWith('/')) return !u.startsWith('//');
  const m = /^([a-z][a-z0-9+.-]*):/.exec(u);
  if (!m) return true; // relative
  const scheme = m[1];
  if (scheme === 'http' || scheme === 'https') return true;
  if (scheme === 'mailto') return !forImage;
  if (scheme === 'file') return forImage; // local images next to a notebook
  if (scheme === 'data') return forImage && /^data:image\/(png|jpeg|jpg|gif|webp);base64,/.test(u);
  return false;
}

export function isAllowedAttr(tag: string, name: string, value: string): boolean {
  const t = tag.toLowerCase();
  const a = name.toLowerCase();
  if (a.startsWith('on') || a === 'style' || a === 'srcdoc' || a === 'formaction') return false;
  if (a.startsWith('aria-') || a === 'role') return a === 'role' ? /^[a-z]+$/.test(value) : true;
  if (!GLOBAL_ATTRS.has(a) && !TAG_ATTRS[t]?.has(a)) return false;
  if (a === 'href') return safeUrl(value, false);
  if (a === 'src') return safeUrl(value, true);
  if (a === 'type' && t === 'input') return value === 'checkbox';
  return true;
}
