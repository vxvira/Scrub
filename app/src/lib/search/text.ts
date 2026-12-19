// Tokenization, stemming glue, stop words and LaTeX/plain-math atom extraction for the search engine.

import { porterStem } from './porter.ts';

export interface Tok {
  /** Lowercase word after symbol mapping (greek letters become names). */
  w: string;
  /** Offsets into the original text. */
  s: number;
  e: number;
}

const GREEK: Record<string, string> = {
  'α': 'alpha', 'β': 'beta', 'γ': 'gamma', 'δ': 'delta', 'ε': 'epsilon', 'ϵ': 'epsilon', 'ζ': 'zeta', 'η': 'eta',
  'θ': 'theta', 'ϑ': 'theta', 'ι': 'iota', 'κ': 'kappa', 'λ': 'lambda', 'μ': 'mu', 'ν': 'nu', 'ξ': 'xi', 'ο': 'omicron',
  'π': 'pi', 'ρ': 'rho', 'σ': 'sigma', 'ς': 'sigma', 'τ': 'tau', 'υ': 'upsilon', 'φ': 'phi', 'ϕ': 'phi', 'χ': 'chi',
  'ψ': 'psi', 'ω': 'omega', 'Γ': 'gamma', 'Δ': 'delta', 'Θ': 'theta', 'Λ': 'lambda', 'Ξ': 'xi', 'Π': 'pi',
  'Σ': 'sigma', 'Φ': 'phi', 'Ψ': 'psi', 'Ω': 'omega', '∆': 'delta',
};

/** Single-character math symbols that behave like words. */
const SYMBOL_WORDS: Record<string, string> = {
  '√': 'sqrt', '∛': 'cbrt', '∑': 'sum', '∏': 'prod', '∫': 'integral', '∞': 'infinity', '∂': 'partial', '∇': 'gradient',
  '≈': 'approx', '∝': 'proportional', '‖': 'norm', '∈': 'in', '∪': 'union', '∩': 'intersection', '∅': 'empty',
  '°': 'degree', '%': 'percent', '‰': 'permille', '€': 'euro', '$': 'dollar', '£': 'pound',
};

const COMBINING_BAR = '̄';

const WORD_RE = /[\p{L}\p{N}\p{M}]+|[√∛∑∏∫∞∂∇≈∝‖∈∪∩∅°%‰]/gu;
const CAMEL_SPLIT = /(?<=[a-z])(?=[A-Z])|(?<=[A-Z])(?=[A-Z][a-z])/;

const STOP = new Set(('a an and are as at be but by for if in into is it its of on or such that the their then there these ' +
  'they this to was will with s t re d ll ve m so than too very can just not no nor do does did has have had been being ' +
  'am were i me my we our you your he she him her his hers them us who whom whose which what when where why how also ' +
  'about above after again against all any both each few more most other some own same only out over under until up ' +
  'down off once here through during before below between from further while').split(/\s+/));

/** Extra words ignored in user queries only (intent / filler), kept in documents. */
const QUERY_STOP = new Set(('calculate calculating calculation calculated compute computing computed calc find finding get getting give ' +
  'show make use using used want need needed formula formulas function functions equation equations please help tell ' +
  'explain looking look search lookup way ways thing things something anything good best easy simple quick ' +
  'method methods routine routines tool tools implementation implementing implement code snippet command ' +
  'is there any a an some').split(/\s+/));

export function isStopWord(w: string): boolean {
  return STOP.has(w);
}
export function isQueryStopWord(w: string): boolean {
  return STOP.has(w) || QUERY_STOP.has(w);
}

const stemCache = new Map<string, string>();
export function stem(w: string): string {
  let r = stemCache.get(w);
  if (r === undefined) {
    r = porterStem(w);
    if (stemCache.size > 200000) stemCache.clear();
    stemCache.set(w, r);
  }
  return r;
}

function mapWord(raw: string): string {
  let w = raw;
  if (w.includes(COMBINING_BAR)) {
    const base = w.replace(/\p{M}/gu, '').toLowerCase();
    return base + 'bar';
  }
  w = w.toLowerCase();
  const g = GREEK[raw] ?? GREEK[w];
  if (g) return g;
  const sw = SYMBOL_WORDS[w];
  if (sw) return sw;
  if (/\p{M}/u.test(w)) w = w.normalize('NFD').replace(/\p{M}/gu, '');
  return w;
}

/**
 * Split text into word tokens with offsets. camelCase and digits are handled; underscores, hyphens
 * and other punctuation separate words. Greek letters and math symbols become words ("σ" -> "sigma").
 */
export function tokenize(text: string): Tok[] {
  const out: Tok[] = [];
  WORD_RE.lastIndex = 0;
  let m: RegExpExecArray | null;
  while ((m = WORD_RE.exec(text))) {
    const run = m[0];
    const start = m.index;
    if (run.length > 1 && /[Ͱ-Ͽ]/.test(run) && !run.includes(COMBINING_BAR)) {
      // greek letters glued to latin text ("σx"): each greek letter is its own word
      for (const part of run.match(/[Ͱ-Ͽ]|[^Ͱ-Ͽ]+/g) ?? []) {
        const pos = start + run.indexOf(part);
        out.push({ w: mapWord(part), s: pos, e: pos + part.length });
      }
    } else if (run.length > 1 && /[a-z][A-Z]|[A-Z][A-Z][a-z]/.test(run) && /^[A-Za-z0-9]+$/.test(run)) {
      let off = 0;
      for (const part of run.split(CAMEL_SPLIT)) {
        out.push({ w: part.toLowerCase(), s: start + off, e: start + off + part.length });
        off += part.length;
      }
    } else {
      const w = mapWord(run);
      if (w) out.push({ w, s: start, e: start + run.length });
    }
  }
  return out;
}

/** Tokens used for a name: also splits letter/digit boundaries so "log10" is found by "log" and "10". */
export function nameWords(name: string): string[] {
  const out: string[] = [];
  for (const t of tokenize(name)) {
    out.push(t.w);
    const m = /^([a-z]{2,})(\d+)$/.exec(t.w);
    if (m) out.push(m[1], m[2]);
  }
  return out;
}

/** Name key used for exact lookups: lowercase, separators removed ("Rolling_Mean" -> "rollingmean"). */
export function nameKey(s: string): string {
  return s.toLowerCase().replace(/[\s_\-.]+/g, '');
}

// ---------------------------------------------------------------------------------------------
// Formula atoms
// ---------------------------------------------------------------------------------------------

type LTok = { t: 'cmd' | 'lb' | 'rb' | 'sup' | 'sub' | 'id' | 'num' | 'op' | 'lbr' | 'rbr' | 'amp' | 'nl'; v: string };

const FN_WORDS = new Set(['sin', 'cos', 'tan', 'cot', 'sec', 'csc', 'sinh', 'cosh', 'tanh', 'arcsin', 'arccos', 'arctan', 'log', 'ln', 'exp', 'max', 'min',
  'lim', 'det', 'dim', 'gcd', 'lcm', 'sup', 'inf', 'arg', 'mod', 'sgn', 'cov', 'var', 'corr', 'deg']);

const CMD_ATOM: Record<string, string> = {
  cdot: '*', times: '*', ast: '*', div: '/', pm: '+-', mp: '-+', leq: '<=', le: '<=', geq: '>=', ge: '>=', neq: '!=', ne: '!=',
  approx: 'approx', infty: 'infinity', to: '->', rightarrow: '->', sum: 'sum', prod: 'prod', int: 'integral', oint: 'integral',
  partial: 'partial', nabla: 'gradient', mid: '|', vert: '|', lvert: '|', rvert: '|', Vert: '||', lVert: '||', rVert: '||', in: 'in', cup: 'union',
  cap: 'intersection', propto: 'proportional', ldots: '', cdots: '', dots: '', ell: 'l', hbar: 'hbar', angle: 'angle', cos: 'cos',
  sin: 'sin', tan: 'tan', circ: 'degree', degree: 'degree', prime: "'", langle: '<', rangle: '>', equiv: '==', sim: '~', forall: 'forall',
  exists: 'exists', neg: 'not', land: 'and', lor: 'or', oplus: 'xor', bmod: 'mod', pmod: 'mod', Pr: 'p', mathbb: '', mathcal: '',
};
const CMD_DROP = new Set(['left', 'right', 'big', 'Big', 'bigg', 'Bigg', 'displaystyle', 'textstyle', 'scriptstyle', 'quad', 'qquad', ',', ';', ':', '!', ' ',
  'limits', 'nolimits', 'begin', 'end', 'hline', 'label', 'tag', 'nonumber', 'phantom', 'mathstrut', 'strut']);
const CMD_WRAP_INNER = new Set(['text', 'mathrm', 'operatorname', 'mathit', 'mathbf', 'textbf', 'textit', 'boldsymbol', 'mathsf', 'mathtt', 'mbox', 'vec', 'mathbb', 'mathcal', 'mathscr', 'bm']);
const CMD_ACCENT = new Set(['bar', 'hat', 'tilde', 'dot', 'ddot', 'overline', 'widehat', 'widetilde', 'underline']);

function lexLatex(src: string): LTok[] {
  const out: LTok[] = [];
  let i = 0;
  const n = src.length;
  while (i < n) {
    const c = src[i];
    if (c === '\\') {
      const m = /^\\([A-Za-z]+|.)/s.exec(src.slice(i, i + 40));
      if (!m) { i++; continue; }
      const name = m[1];
      if (name === '\\') out.push({ t: 'nl', v: '\\\\' });
      else if (name === '{' || name === '}') out.push({ t: 'op', v: name === '{' ? '(' : ')' });
      else out.push({ t: 'cmd', v: name });
      i += m[0].length;
    } else if (c === '{') { out.push({ t: 'lb', v: c }); i++; }
    else if (c === '}') { out.push({ t: 'rb', v: c }); i++; }
    else if (c === '[') { out.push({ t: 'lbr', v: c }); i++; }
    else if (c === ']') { out.push({ t: 'rbr', v: c }); i++; }
    else if (c === '^') { out.push({ t: 'sup', v: c }); i++; }
    else if (c === '_') { out.push({ t: 'sub', v: c }); i++; }
    else if (c === '&') { out.push({ t: 'amp', v: c }); i++; }
    else if (/\s/.test(c)) i++;
    else if (/[0-9]/.test(c)) {
      const m2 = /^\d+(?:\.\d+)?(?:e[+-]?\d+)?/i.exec(src.slice(i, i + 40))!;
      out.push({ t: 'num', v: m2[0].toLowerCase() });
      i += m2[0].length;
    } else if (/[A-Za-z]/.test(c)) {
      const m2 = /^[A-Za-z]+/.exec(src.slice(i, i + 80))!;
      out.push({ t: 'id', v: m2[0].toLowerCase() });
      i += m2[0].length;
    } else {
      // unicode symbols and operators
      const mapped = GREEK[c] ?? SYMBOL_WORDS[c];
      if (mapped) out.push({ t: 'id', v: mapped });
      else if (c === '·' || c === '×' || c === '⋅') out.push({ t: 'op', v: '*' });
      else if (c === '÷') out.push({ t: 'op', v: '/' });
      else if (c === '−' || c === '–') out.push({ t: 'op', v: '-' });
      else if (c === '≤') out.push({ t: 'op', v: '<=' });
      else if (c === '≥') out.push({ t: 'op', v: '>=' });
      else if (c === '≠') out.push({ t: 'op', v: '!=' });
      else if (c === '±') out.push({ t: 'op', v: '+-' });
      else if (c === '²') { out.push({ t: 'sup', v: '^' }); out.push({ t: 'num', v: '2' }); }
      else if (c === '³') { out.push({ t: 'sup', v: '^' }); out.push({ t: 'num', v: '3' }); }
      else if (c === '*' && src[i + 1] === '*') { out.push({ t: 'sup', v: '^' }); i++; }
      else if (c === '$') { /* math delimiters */ }
      else if (c === '=' && src[i + 1] === '=') { out.push({ t: 'op', v: '==' }); i++; }
      else if (c === '<' && src[i + 1] === '=') { out.push({ t: 'op', v: '<=' }); i++; }
      else if (c === '>' && src[i + 1] === '=') { out.push({ t: 'op', v: '>=' }); i++; }
      else if (c === '!' && src[i + 1] === '=') { out.push({ t: 'op', v: '!=' }); i++; }
      else if ('+-*/=<>(),|!.:;\'~'.includes(c)) out.push({ t: 'op', v: c });
      i++;
    }
  }
  return out;
}

class LParser {
  toks: LTok[];
  i = 0;
  constructor(toks: LTok[]) { this.toks = toks; }

  /** Parse until a closing brace/bracket token (not consumed) or end. */
  seq(stop: 'rb' | 'rbr' | null): string[] {
    const out: string[] = [];
    while (this.i < this.toks.length) {
      const t = this.toks[this.i];
      if (stop && t.t === stop) break;
      if (t.t === 'rb' || t.t === 'rbr') { this.i++; continue; }
      this.atom(out);
    }
    return out;
  }

  wrap(atoms: string[]): string[] {
    return atoms.length > 1 ? ['(', ...atoms, ')'] : atoms;
  }

  /** One argument: a {group}, or a single token. */
  arg(): string[] {
    const t = this.toks[this.i];
    if (!t) return [];
    if (t.t === 'lb') {
      this.i++;
      const inner = this.seq('rb');
      if (this.toks[this.i]?.t === 'rb') this.i++;
      return inner;
    }
    const out: string[] = [];
    this.atom(out);
    return out;
  }

  atom(out: string[]): void {
    const t = this.toks[this.i++];
    switch (t.t) {
      case 'id': {
        out.push(t.v);
        break;
      }
      case 'num': out.push(t.v); break;
      case 'op': out.push(t.v); break;
      case 'amp': break;
      case 'nl': out.push(','); break;
      case 'lb': {
        const inner = this.seq('rb');
        if (this.toks[this.i]?.t === 'rb') this.i++;
        out.push(...inner);
        break;
      }
      case 'lbr': out.push('['); break;
      case 'rbr': out.push(']'); break;
      case 'sup': { out.push('^', ...this.wrap(this.arg())); break; }
      case 'sub': { out.push('_', ...this.wrap(this.arg())); break; }
      case 'cmd': this.command(t.v, out); break;
      default: break;
    }
  }

  command(name: string, out: string[]): void {
    if (name === 'frac' || name === 'dfrac' || name === 'tfrac') {
      const a = this.arg(); const b = this.arg();
      out.push(...this.wrap(a), '/', ...this.wrap(b));
    } else if (name === 'sqrt') {
      let idx: string[] | null = null;
      if (this.toks[this.i]?.t === 'lbr') {
        this.i++;
        idx = this.seq('rbr');
        if (this.toks[this.i]?.t === 'rbr') this.i++;
      }
      const a = this.arg();
      if (idx && !(idx.length === 1 && idx[0] === '2')) out.push('root', '(', ...a, ',', ...idx, ')');
      else out.push('sqrt', '(', ...a, ')');
    } else if (name === 'binom' || name === 'dbinom' || name === 'tbinom' || name === 'choose') {
      const a = this.arg(); const b = this.arg();
      out.push('binom', '(', ...a, ',', ...b, ')');
    } else if (name === 'lfloor') { out.push('floor', '('); }
    else if (name === 'rfloor') { out.push(')'); }
    else if (name === 'lceil') { out.push('ceil', '('); }
    else if (name === 'rceil') { out.push(')'); }
    else if (CMD_ACCENT.has(name)) { out.push(name === 'overline' ? 'bar' : name.replace(/^wide/, ''), ...this.wrap(this.arg())); }
    else if (CMD_WRAP_INNER.has(name)) {
      const inner = this.arg();
      for (const a of inner) {
        if (/^[a-z]+$/.test(a) || !/^[a-z0-9]+$/.test(a)) out.push(a);
        else out.push(a);
      }
    } else if (name === 'begin' || name === 'end') {
      this.arg(); // environment name
    } else if (name in CMD_ATOM) {
      const a = CMD_ATOM[name];
      if (a) out.push(a);
    } else if (CMD_DROP.has(name)) {
      // spacing and size commands carry no meaning
    } else if (GREEK_NAMES.has(name.toLowerCase())) {
      out.push(name.toLowerCase());
    } else if (FN_WORDS.has(name)) {
      out.push(name);
    } else {
      out.push(name.toLowerCase());
    }
  }
}

const GREEK_NAMES = new Set(['alpha', 'beta', 'gamma', 'delta', 'epsilon', 'varepsilon', 'zeta', 'eta', 'theta', 'vartheta', 'iota', 'kappa', 'lambda', 'mu', 'nu', 'xi',
  'pi', 'varpi', 'rho', 'varrho', 'sigma', 'varsigma', 'tau', 'upsilon', 'phi', 'varphi', 'chi', 'psi', 'omega']);

/** Words in plain-text formulas that stand for symbols. Only applied to user queries. */
const QUERY_ATOM_ALIAS: Record<string, string[]> = {
  mean: ['mu'], average: ['mu'], avg: ['mu'], expected: ['mu'], sd: ['sigma'], stdev: ['sigma'], std: ['sigma'], stddev: ['sigma'],
  variance: ['sigma', '^', '2'], sigma2: ['sigma', '^', '2'], squared: ['^', '2'], cubed: ['^', '3'], times: ['*'], over: ['/'], divided: ['/'],
  plus: ['+'], minus: ['-'], root: ['sqrt'], squareroot: ['sqrt'], infinity: ['infinity'], inf: ['infinity'], integral: ['integral'], summation: ['sum'],
  product: ['prod'], choose: ['binom'], ncr: ['binom'],
};

/** Atoms (identifiers, numbers, operators) of a LaTeX or plain-text formula, lowercase. */
export function formulaAtoms(src: string, opts?: { query?: boolean }): string[] {
  const toks = lexLatex(src);
  const p = new LParser(toks);
  let atoms = p.seq(null);
  if (opts?.query) {
    const out: string[] = [];
    for (const a of atoms) {
      const al = QUERY_ATOM_ALIAS[a];
      if (al) out.push(...al); else out.push(a);
    }
    atoms = out;
  }
  // drop leading "name =" noise is not done: both sides keep it and coverage is measured on the query.
  return atoms.filter((a) => a !== '');
}

/** True when the query looks like a formula or symbol query rather than words. */
export function looksLikeFormula(q: string): boolean {
  if (/\\[A-Za-z]+/.test(q)) return true;
  if (/[\^=*√∑∏∫∞±×÷≤≥≈²³]/.test(q)) return true;
  if (/[α-ωΑ-Ω]/.test(q)) return true;
  if (/_\{/.test(q)) return true;
  if (/\w\s+[-+/]\s+\w/.test(q)) return true;
  if (/\w[+/]\w/.test(q) && !/\w\/\w+\/\w/.test(q) && !/\b(?:and|or)\/(?:or)\b/.test(q)) return true;
  if (/\w\(.*\)/.test(q) && /[+\-/*^]/.test(q)) return true;
  if (/^\s*[a-z]\s*\(.*\)\s*$/.test(q)) return false;
  return false;
}

export function escapeHtml(s: string): string {
  return s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;').replace(/'/g, '&#39;');
}
