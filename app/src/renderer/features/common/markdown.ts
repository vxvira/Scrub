// Markdown -> sanitized DOM with KaTeX math. See markdown-core.ts for the pipeline and the safety rules.

import { Marked } from 'marked';
import katex from 'katex';
import 'katex/dist/katex.min.css';
import '../styles/markdown.css';
import { colorizeHtml } from './monaco.ts';
import { DROP_WITH_CONTENT, MATH_TOKEN_RE, extractMath, isAllowedAttr, isAllowedTag, type MathItem } from './markdown-core.ts';

export interface RenderOptions {
  /** Called for every fenced code block after it was highlighted, with its language and plain text. */
  onCodeBlock?: (pre: HTMLPreElement, lang: string, code: string) => void;
  /** Called for every link (so docs can navigate in-app). Return true when handled. */
  onLink?: (href: string, ev: MouseEvent) => boolean;
  /** Rewrites relative image sources (notebook-relative paths become file:// URLs). */
  resolveImage?: (src: string) => string;
}

const marked = new Marked({ gfm: true, breaks: false, async: false });

function sanitize(root: Node): void {
  const kids = [...root.childNodes];
  for (const node of kids) {
    if (node.nodeType === Node.TEXT_NODE) continue;
    if (node.nodeType !== Node.ELEMENT_NODE) { root.removeChild(node); continue; }
    const el = node as HTMLElement;
    const tag = el.tagName.toLowerCase();
    if (DROP_WITH_CONTENT.has(tag)) { root.removeChild(el); continue; }
    if (!isAllowedTag(tag)) {
      sanitize(el);
      while (el.firstChild) root.insertBefore(el.firstChild, el);
      root.removeChild(el);
      continue;
    }
    for (const attr of [...el.attributes]) {
      if (!isAllowedAttr(tag, attr.name, attr.value)) el.removeAttribute(attr.name);
    }
    if (tag === 'a') {
      el.setAttribute('rel', 'noopener noreferrer');
      el.removeAttribute('target');
    }
    if (tag === 'input' && el.getAttribute('type') !== 'checkbox') { root.removeChild(el); continue; }
    sanitize(el);
  }
}

function renderMath(item: MathItem): Node {
  const holder = document.createElement(item.display ? 'div' : 'span');
  holder.className = item.display ? 'fx-math-display' : 'fx-math';
  try {
    holder.innerHTML = katex.renderToString(item.tex, { displayMode: item.display, throwOnError: false, output: 'htmlAndMathml', strict: 'ignore', trust: false });
  } catch {
    holder.textContent = item.display ? `$$${item.tex}$$` : `$${item.tex}$`;
  }
  return holder;
}

function substituteMath(root: Node, items: MathItem[]): void {
  if (items.length === 0) return;
  const walker = document.createTreeWalker(root, NodeFilter.SHOW_TEXT);
  const targets: Text[] = [];
  for (let n = walker.nextNode(); n; n = walker.nextNode()) {
    if (n.nodeValue && n.nodeValue.includes('\uE000')) targets.push(n as Text);
  }
  for (const t of targets) {
    const text = t.nodeValue ?? '';
    const frag = document.createDocumentFragment();
    let last = 0;
    MATH_TOKEN_RE.lastIndex = 0;
    for (let m = MATH_TOKEN_RE.exec(text); m; m = MATH_TOKEN_RE.exec(text)) {
      if (m.index > last) frag.append(text.slice(last, m.index));
      const item = items[Number(m[1])];
      if (item) frag.append(renderMath(item));
      last = m.index + m[0].length;
    }
    if (last < text.length) frag.append(text.slice(last));
    t.parentNode?.replaceChild(frag, t);
  }
}

/** Renders markdown into a new element with class `fx-md`. */
export function renderMarkdown(src: string, opts: RenderOptions = {}): HTMLElement {
  const { text, items } = extractMath(src);
  const html = marked.parse(text, { async: false }) as string;
  const doc = new DOMParser().parseFromString(`<body>${html}</body>`, 'text/html');
  const body = doc.body;
  sanitize(body);
  const out = document.createElement('div');
  out.className = 'fx-md';
  // importNode copies and leaves the original in place, so iterate a snapshot instead of draining `body`.
  for (const node of [...body.childNodes]) out.appendChild(document.importNode(node, true));
  substituteMath(out, items);

  for (const img of out.querySelectorAll('img')) {
    const s = img.getAttribute('src') ?? '';
    if (opts.resolveImage && s) img.setAttribute('src', opts.resolveImage(s));
    img.setAttribute('loading', 'lazy');
  }
  for (const pre of out.querySelectorAll('pre')) {
    const code = pre.querySelector('code');
    if (!code) continue;
    const lang = /language-([\w-]+)/.exec(code.className)?.[1] ?? '';
    const plain = code.textContent ?? '';
    pre.classList.add('fx-code');
    void colorizeHtml(plain, lang || 'plaintext').then((html) => { code.innerHTML = html; });
    opts.onCodeBlock?.(pre as HTMLPreElement, lang, plain);
  }
  out.addEventListener('click', (ev) => {
    const a = (ev.target as HTMLElement).closest?.('a');
    if (!a) return;
    const href = a.getAttribute('href') ?? '';
    ev.preventDefault();
    if (opts.onLink?.(href, ev)) return;
    if (/^https?:/i.test(href)) void window.scrub.shell.openExternal(href);
  });
  return out;
}
