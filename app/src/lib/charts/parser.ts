// `.chart` parser: text -> ChartDef, with precise errors (line:col, "did you mean").

import { tokenize } from './lexer.ts';
import type { Token } from './lexer.ts';
import { BUILTIN_NAMES, FUNCS, IMPLICIT_OPTIONS, THEME_KEYS } from './funcs.ts';
import { STAT_SPECS } from './stats.ts';
import type {
  AxisDecl, BinOp, ChartDef, DrawBlock, Expr, MarkAttrs, MarkKind, MarkNode, ParseError, Pos,
} from './types.ts';

// ---------------------------------------------------------------- helpers

export function editDistance(a: string, b: string): number {
  if (a === b) return 0;
  const m = a.length, n = b.length;
  if (!m) return n;
  if (!n) return m;
  let prev = Array.from({ length: n + 1 }, (_, j) => j);
  for (let i = 1; i <= m; i++) {
    const cur = [i];
    for (let j = 1; j <= n; j++) {
      const cost = a[i - 1] === b[j - 1] ? 0 : 1;
      cur[j] = Math.min(prev[j] + 1, cur[j - 1] + 1, prev[j - 1] + cost);
    }
    prev = cur;
  }
  return prev[n];
}

export function suggest(name: string, candidates: Iterable<string>): string | undefined {
  let best: string | undefined;
  let bestD = Infinity;
  const limit = Math.max(1, Math.floor(name.length / 3));
  for (const c of candidates) {
    if (c === name) continue;
    const d = editDistance(name.toLowerCase(), c.toLowerCase());
    if (d < bestD) { bestD = d; best = c; }
  }
  return best !== undefined && bestD <= limit ? best : undefined;
}

const DIRECTIVES = ['title', 'takes', 'optional', 'option', 'axis', 'layout', 'derive', 'stat', 'draw'];

export const MARK_NAMES: Record<string, MarkKind> = {
  line: 'line', step: 'step', area: 'area', band: 'band', bar: 'bar', box: 'box', dot: 'dot',
  rule: 'rule', hrule: 'rule', vrule: 'vrule', text: 'text', arrow: 'arrow', vband: 'vband',
  hband: 'hband', cell: 'cell',
};

const ATTR_NAMES = [
  'at', 'from', 'to', 'color', 'width', 'size', 'opacity', 'label', 'dash', 'fill', 'stroke',
  'by', 'where', 'value', 'align',
];
const ATTR_SET = new Set([...ATTR_NAMES, 'sideways']);

interface MarkSpec { attrs: string[]; sideways: boolean }
const BAR_ATTRS = ['at', 'from', 'to', 'color', 'fill', 'stroke', 'width', 'opacity', 'label', 'by', 'where'];
export const MARK_SPEC: Record<MarkKind, MarkSpec> = {
  line: { attrs: ['at', 'from', 'to', 'color', 'width', 'opacity', 'label', 'dash', 'by', 'where'], sideways: true },
  step: { attrs: ['at', 'to', 'color', 'width', 'opacity', 'label', 'dash', 'by', 'where'], sideways: true },
  area: { attrs: ['at', 'from', 'to', 'color', 'fill', 'opacity', 'label', 'by', 'where'], sideways: true },
  band: { attrs: ['at', 'from', 'to', 'color', 'fill', 'opacity', 'label', 'by', 'where'], sideways: true },
  bar: { attrs: BAR_ATTRS, sideways: true },
  box: { attrs: BAR_ATTRS, sideways: true },
  dot: { attrs: ['at', 'to', 'color', 'fill', 'stroke', 'size', 'opacity', 'label', 'by', 'where'], sideways: false },
  rule: { attrs: ['at', 'color', 'width', 'opacity', 'label', 'dash', 'where'], sideways: false },
  vrule: { attrs: ['at', 'color', 'width', 'opacity', 'label', 'dash', 'where'], sideways: false },
  text: { attrs: ['at', 'label', 'color', 'size', 'opacity', 'align', 'where'], sideways: false },
  arrow: { attrs: ['at', 'from', 'to', 'color', 'width', 'size', 'opacity', 'label', 'where'], sideways: false },
  vband: { attrs: ['from', 'to', 'color', 'fill', 'opacity', 'label', 'where'], sideways: false },
  hband: { attrs: ['from', 'to', 'color', 'fill', 'opacity', 'label', 'where'], sideways: false },
  cell: { attrs: ['at', 'value', 'from', 'to', 'color', 'opacity', 'where'], sideways: false },
};

const RESERVED = new Set([
  'then', 'otherwise', 'and', 'or', 'not', 'is', 'between', 'div', 'mod', 'true', 'false',
]);

class Fail {
  err: ParseError;
  constructor(err: ParseError) { this.err = err; }
}

function posOf(t: Token): Pos {
  return { line: t.line, col: t.col, endCol: t.endCol };
}
function span(a: Pos, b: Pos): Pos {
  return { line: a.line, col: a.col, endCol: b.line === a.line ? b.endCol : a.endCol };
}

// ---------------------------------------------------------------- parser

class Parser {
  toks: Token[];
  p = 0;
  errors: ParseError[];
  def: ChartDef;

  constructor(toks: Token[], errors: ParseError[], name: string) {
    this.toks = toks;
    this.errors = errors;
    this.def = {
      name, takes: [], optional: [], options: [], axes: [], layout: [], derives: [], stats: [], blocks: [],
    };
  }

  peek(o = 0): Token { return this.toks[Math.min(this.p + o, this.toks.length - 1)]; }
  next(): Token { const t = this.toks[this.p]; if (this.p < this.toks.length - 1) this.p++; return t; }
  isOp(s: string, o = 0): boolean { const t = this.peek(o); return t.kind === 'op' && t.text === s; }
  isId(s: string, o = 0): boolean { const t = this.peek(o); return t.kind === 'id' && t.text === s; }

  fail(message: string, t: Token, hint?: string): never {
    throw new Fail({ message, line: t.line, col: t.col, endCol: t.endCol, hint });
  }
  failAt(message: string, pos: Pos, hint?: string): never {
    throw new Fail({ message, line: pos.line, col: pos.col, endCol: pos.endCol, hint });
  }

  describe(t: Token): string {
    if (t.kind === 'nl') return 'the end of the line';
    if (t.kind === 'eof') return 'the end of the file';
    if (t.kind === 'str') return `"${t.text}"`;
    return `\`${t.text}\``;
  }

  expectOp(s: string, what?: string): Token {
    const t = this.peek();
    if (t.kind === 'op' && t.text === s) return this.next();
    this.fail(`expected \`${s}\`${what ? ' ' + what : ''}, found ${this.describe(t)}`, t);
  }
  expectId(s: string, what?: string): Token {
    const t = this.peek();
    if (t.kind === 'id' && t.text === s) return this.next();
    this.fail(`expected \`${s}\`${what ? ' ' + what : ''}, found ${this.describe(t)}`, t);
  }
  expectName(what: string): Token {
    const t = this.peek();
    if (t.kind !== 'id') this.fail(`expected ${what}, found ${this.describe(t)}`, t);
    if (RESERVED.has(t.text)) this.fail(`\`${t.text}\` is a reserved word and cannot be used as ${what}`, t);
    return this.next();
  }
  expectEol(): void {
    const t = this.peek();
    if (t.kind === 'nl') { this.next(); return; }
    if (t.kind === 'eof') return;
    this.fail(`unexpected ${this.describe(t)}; the statement already ended`, t);
  }
  skipLine(): void {
    while (this.peek().kind !== 'nl' && this.peek().kind !== 'eof') this.next();
    if (this.peek().kind === 'nl') this.next();
  }

  // ------------------------------------------------------------ statements

  parseFile(): void {
    for (;;) {
      while (this.peek().kind === 'nl') this.next();
      if (this.peek().kind === 'eof') break;
      try {
        this.parseStatement();
      } catch (e) {
        if (e instanceof Fail) { this.errors.push(e.err); this.skipLine(); } else throw e;
      }
    }
  }

  parseStatement(): void {
    const t = this.next();
    if (t.kind !== 'id') this.fail(`expected a statement (like \`takes\` or \`draw\`), found ${this.describe(t)}`, t);
    const def = this.def;
    switch (t.text) {
      case 'title': {
        const s = this.peek();
        if (s.kind !== 'str') this.fail(`expected a quoted title, found ${this.describe(s)}`, s, 'title "Candles"');
        this.next();
        def.title = s.text;
        this.expectEol();
        return;
      }
      case 'takes':
      case 'optional': {
        const names: string[] = [];
        for (;;) {
          const n = this.expectName('a column name');
          names.push(n.text);
          if (this.isOp(',')) { this.next(); continue; }
          break;
        }
        (t.text === 'takes' ? def.takes : def.optional).push(...names);
        this.expectEol();
        return;
      }
      case 'option': {
        const n = this.expectName('an option name');
        this.expectOp('=', `after the option name \`${n.text}\``);
        const expr = this.parseExpr();
        def.options.push({ name: n.text, expr, pos: posOf(n) });
        this.expectEol();
        return;
      }
      case 'axis': return this.parseAxis(t);
      case 'layout': {
        for (;;) {
          const k = this.expectName('a layout key');
          this.expectOp('=', `after \`${k.text}\``);
          const expr = this.parseExpr();
          def.layout.push({ key: k.text, expr, pos: posOf(k) });
          if (this.isOp(',')) { this.next(); continue; }
          break;
        }
        this.expectEol();
        return;
      }
      case 'derive': {
        const n = this.expectName('a name for the derived column');
        this.expectOp('=', `after \`${n.text}\``);
        const expr = this.parseExpr();
        def.derives.push({ name: n.text, expr, pos: posOf(n) });
        this.expectEol();
        return;
      }
      case 'stat': return this.parseStat(t);
      case 'draw': return this.parseDraw(t);
      case 'end':
        this.fail('`end` without a matching `draw`', t);
        return;
      default: {
        const s = suggest(t.text, DIRECTIVES);
        this.fail(`unknown statement \`${t.text}\``, t, s ? `did you mean \`${s}\`?` : `statements are: ${DIRECTIVES.join(', ')}`);
      }
    }
  }

  parseAxis(kw: Token): void {
    const a = this.peek();
    if (a.kind !== 'id' || !['x', 'y', 'y2'].includes(a.text)) {
      this.fail(`expected \`x\`, \`y\` or \`y2\` after \`axis\`, found ${this.describe(a)}`, a, 'axis x is time');
    }
    this.next();
    this.expectId('is', `after \`axis ${a.text}\``);
    const decl: AxisDecl = { axis: a.text as 'x' | 'y' | 'y2', label: '', log: false, pos: posOf(kw) };
    const words: string[] = [];
    for (;;) {
      const t = this.peek();
      if (t.kind === 'str') { words.push(t.text); this.next(); continue; }
      if (t.kind === 'id' && !['log', 'from', 'ticks'].includes(t.text)) { words.push(t.text); this.next(); continue; }
      break;
    }
    if (words.length === 0) this.fail('expected an axis label after `is`', this.peek(), 'axis y is price');
    decl.label = words.join(' ');
    for (;;) {
      const t = this.peek();
      if (t.kind === 'id' && t.text === 'log') { this.next(); decl.log = true; continue; }
      if (t.kind === 'id' && t.text === 'from') {
        this.next();
        decl.from = this.parseExpr();
        this.expectId('to', 'after the `from` value of an axis range');
        decl.to = this.parseExpr();
        continue;
      }
      if (t.kind === 'id' && t.text === 'ticks') {
        this.next();
        decl.ticks = this.parseExpr();
        this.expectId('labels', 'after the tick positions');
        decl.labels = this.parseExpr();
        continue;
      }
      break;
    }
    this.def.axes.push(decl);
    this.expectEol();
  }

  parseStat(kw: Token): void {
    const names: Token[] = [];
    for (;;) {
      names.push(this.expectName('a table name'));
      if (this.isOp(',')) { this.next(); continue; }
      break;
    }
    this.expectOp('=', 'after the table name(s)');
    const f = this.peek();
    if (f.kind !== 'id') this.fail(`expected a statistic (${Object.keys(STAT_SPECS).join(', ')}), found ${this.describe(f)}`, f);
    this.next();
    const spec = STAT_SPECS[f.text];
    if (!spec) {
      const s = suggest(f.text, Object.keys(STAT_SPECS));
      this.fail(`unknown statistic \`${f.text}\``, f, s ? `did you mean \`${s}\`?` : `available: ${Object.keys(STAT_SPECS).join(', ')}`);
    }
    this.expectOp('(', `after \`${f.text}\``);
    const args: Expr[] = [];
    if (!this.isOp(')')) {
      for (;;) {
        args.push(this.parseExpr());
        if (this.isOp(',')) { this.next(); continue; }
        break;
      }
    }
    this.expectOp(')');
    if (args.length < spec.min || args.length > spec.max) {
      this.fail(`\`${f.text}\` takes ${spec.min === spec.max ? spec.min : `${spec.min} to ${spec.max}`} argument(s), got ${args.length}`, f, spec.doc);
    }
    if (names.length > spec.outputs.length) {
      this.fail(`\`${f.text}\` returns ${spec.outputs.length} table(s), but ${names.length} names were given`, names[spec.outputs.length]);
    }
    this.def.stats.push({ names: names.map((n) => n.text), fn: f.text, args, pos: posOf(kw) });
    this.expectEol();
  }

  parseDraw(kw: Token): void {
    const m = this.peek();
    if (m.kind !== 'id' || (m.text !== 'each' && m.text !== 'all')) {
      this.fail(`expected \`each\` or \`all\` after \`draw\`, found ${this.describe(m)}`, m, 'draw each row');
    }
    this.next();
    let table: string | null = null;
    if (m.text === 'each') {
      const t = this.expectName('`row` or a table name');
      table = t.text === 'row' ? null : t.text;
    } else if (this.peek().kind === 'id') {
      const t = this.next();
      table = t.text === 'row' ? null : t.text;
    }
    this.expectEol();
    const block: DrawBlock = { mode: m.text as 'each' | 'all', table, marks: [], pos: posOf(kw) };
    for (;;) {
      while (this.peek().kind === 'nl') this.next();
      const t = this.peek();
      if (t.kind === 'eof') {
        this.errors.push({ message: 'this `draw` block is never closed', line: kw.line, col: kw.col, endCol: kw.endCol, hint: 'add `end` after the last mark' });
        break;
      }
      if (t.kind === 'id' && t.text === 'end') { this.next(); this.expectEol(); break; }
      try {
        block.marks.push(this.parseMark());
      } catch (e) {
        if (e instanceof Fail) { this.errors.push(e.err); this.skipLine(); } else throw e;
      }
    }
    this.def.blocks.push(block);
  }

  parseMark(): MarkNode {
    const t = this.next();
    if (t.kind !== 'id') this.fail(`expected a mark (line, box, dot, ...), found ${this.describe(t)}`, t);
    const kind = MARK_NAMES[t.text];
    if (!kind) {
      const s = suggest(t.text, [...Object.keys(MARK_NAMES), 'end']);
      this.fail(`unknown mark \`${t.text}\``, t, s ? `did you mean \`${s}\`?` : `marks are: ${Object.keys(MARK_NAMES).join(', ')}`);
    }
    const attrs: MarkAttrs = {};
    let sideways = false;
    const seen = new Set<string>();
    for (;;) {
      // a following line that starts with an attribute keyword continues this mark
      while (this.peek().kind === 'nl' && this.peek(1).kind === 'id' && ATTR_SET.has(this.peek(1).text)) this.next();
      const a = this.peek();
      if (a.kind === 'nl' || a.kind === 'eof') break;
      if (a.kind !== 'id') this.fail(`expected an attribute (${ATTR_NAMES.slice(0, 6).join(', ')}, ...), found ${this.describe(a)}`, a);
      if (!ATTR_SET.has(a.text)) {
        const s = suggest(a.text, [...ATTR_SET]);
        this.fail(`unknown attribute \`${a.text}\` for \`${t.text}\``, a, s ? `did you mean \`${s}\`?` : `attributes: ${MARK_SPEC[kind].attrs.join(', ')}`);
      }
      this.next();
      if (a.text === 'sideways') {
        if (!MARK_SPEC[kind].sideways) this.fail(`\`${t.text}\` cannot be \`sideways\``, a);
        sideways = true;
        continue;
      }
      if (!MARK_SPEC[kind].attrs.includes(a.text)) {
        this.fail(`\`${t.text}\` does not take \`${a.text}\``, a, `it takes: ${MARK_SPEC[kind].attrs.join(', ')}`);
      }
      if (seen.has(a.text)) this.fail(`duplicate attribute \`${a.text}\``, a);
      seen.add(a.text);
      switch (a.text) {
        case 'at':
        case 'from':
        case 'to': {
          const list: Expr[] = [this.parseExpr()];
          while (this.isOp(',')) { this.next(); list.push(this.parseExpr()); }
          if (list.length > 2) this.failAt(`\`${a.text}\` takes one or two values`, list[2].pos);
          attrs[a.text] = list;
          break;
        }
        case 'width': {
          attrs.width = this.parseExpr();
          const u = this.peek();
          if (u.kind === 'id' && (u.text === 'px' || u.text === 'data' || u.text === 'slot')) {
            this.next();
            attrs.widthUnit = u.text;
          }
          break;
        }
        default:
          (attrs as Record<string, Expr>)[a.text] = this.parseExpr();
      }
    }
    this.expectEol();
    return { kind, sideways, attrs, pos: posOf(t) };
  }

  // ------------------------------------------------------------ expressions

  parseExpr(): Expr { return this.parseOr(); }

  parseOr(): Expr {
    let a = this.parseAnd();
    while (this.isId('or')) {
      this.next();
      const b = this.parseAnd();
      a = { t: 'bin', op: 'or', a, b, pos: span(a.pos, b.pos) };
    }
    return a;
  }
  parseAnd(): Expr {
    let a = this.parseNot();
    while (this.isId('and')) {
      this.next();
      const b = this.parseNot();
      a = { t: 'bin', op: 'and', a, b, pos: span(a.pos, b.pos) };
    }
    return a;
  }
  parseNot(): Expr {
    if (this.isId('not')) {
      const t = this.next();
      const a = this.parseNot();
      return { t: 'un', op: 'not', a, pos: span(posOf(t), a.pos) };
    }
    return this.parseCmp();
  }
  parseCmp(): Expr {
    const a = this.parseAdd();
    const t = this.peek();
    if (t.kind === 'op' && ['<', '<=', '>', '>=', '==', '!='].includes(t.text)) {
      this.next();
      const b = this.parseAdd();
      return { t: 'bin', op: t.text as BinOp, a, b, pos: span(a.pos, b.pos) };
    }
    if (t.kind === 'op' && t.text === '=') {
      this.fail('`=` is assignment; use `==` to compare', t, 'write `a == b`');
    }
    if (t.kind === 'id' && t.text === 'is') {
      this.next();
      let neg = false;
      if (this.isId('not')) { this.next(); neg = true; }
      let res: Expr;
      if (this.isId('between')) {
        this.next();
        const lo = this.parseAdd();
        this.expectId('and', 'in `is between a and b`');
        const hi = this.parseAdd();
        res = { t: 'between', x: a, lo, hi, pos: span(a.pos, hi.pos) };
      } else if (this.isId('nan')) {
        const n = this.next();
        res = { t: 'call', fn: 'isnan', args: [a], pos: span(a.pos, posOf(n)) };
      } else {
        const b = this.parseAdd();
        res = { t: 'bin', op: '==', a, b, pos: span(a.pos, b.pos) };
      }
      return neg ? { t: 'un', op: 'not', a: res, pos: res.pos } : res;
    }
    return a;
  }
  parseAdd(): Expr {
    let a = this.parseMul();
    for (;;) {
      const t = this.peek();
      if (t.kind === 'op' && (t.text === '+' || t.text === '-')) {
        this.next();
        const b = this.parseMul();
        a = { t: 'bin', op: t.text as BinOp, a, b, pos: span(a.pos, b.pos) };
      } else return a;
    }
  }
  parseMul(): Expr {
    let a = this.parseUnary();
    for (;;) {
      const t = this.peek();
      let op: BinOp | null = null;
      if (t.kind === 'op' && (t.text === '*' || t.text === '/' || t.text === '%')) op = (t.text === '%' ? 'mod' : t.text) as BinOp;
      else if (t.kind === 'id' && (t.text === 'div' || t.text === 'mod')) op = t.text as BinOp;
      if (!op) return a;
      this.next();
      const b = this.parseUnary();
      a = { t: 'bin', op, a, b, pos: span(a.pos, b.pos) };
    }
  }
  parseUnary(): Expr {
    if (this.isOp('-')) {
      const t = this.next();
      const a = this.parseUnary();
      return { t: 'un', op: '-', a, pos: span(posOf(t), a.pos) };
    }
    if (this.isOp('+')) { this.next(); return this.parseUnary(); }
    return this.parsePow();
  }
  parsePow(): Expr {
    const a = this.parsePostfix();
    if (this.isOp('^')) {
      this.next();
      const b = this.parseUnary();
      return { t: 'bin', op: '^', a, b, pos: span(a.pos, b.pos) };
    }
    return a;
  }
  parsePostfix(): Expr {
    const t = this.peek();
    if (t.kind === 'num') { this.next(); return { t: 'num', v: t.num, pos: posOf(t) }; }
    if (t.kind === 'str') { this.next(); return { t: 'str', v: t.text, pos: posOf(t) }; }
    if (t.kind === 'op' && t.text === '(') return this.parseParen();
    if (t.kind === 'id') {
      if (t.text === 'true' || t.text === 'false') { this.next(); return { t: 'bool', v: t.text === 'true', pos: posOf(t) }; }
      if (RESERVED.has(t.text)) this.fail(`expected a value, found the keyword \`${t.text}\``, t);
      this.next();
      if (this.isOp('(')) {
        this.next();
        const args: Expr[] = [];
        if (!this.isOp(')')) {
          for (;;) {
            args.push(this.parseExpr());
            if (this.isOp(',')) { this.next(); continue; }
            break;
          }
        }
        const close = this.expectOp(')', `to close the call to \`${t.text}\``);
        return { t: 'call', fn: t.text, args, pos: span(posOf(t), posOf(close)) };
      }
      let e: Expr;
      if (this.isOp('.') && this.peek(1).kind === 'id') {
        this.next();
        const f = this.next();
        e = { t: 'dot', base: t.text, field: f.text, pos: span(posOf(t), posOf(f)) };
        if (this.isOp('[')) {
          this.next();
          const idx = this.parseExpr();
          const close = this.expectOp(']');
          e = { t: 'index', base: e, index: idx, pos: span(posOf(t), posOf(close)) };
        }
        return e;
      }
      return { t: 'ref', name: t.text, pos: posOf(t) };
    }
    this.fail(`expected a value, found ${this.describe(t)}`, t);
  }
  parseParen(): Expr {
    const open = this.next();
    const first = this.parseExpr();
    let res: Expr;
    if (this.isId('then')) res = this.parseCondRest(first);
    else res = first;
    const close = this.expectOp(')', 'to close the parenthesis');
    if (res === first) return first;
    res.pos = span(posOf(open), posOf(close));
    return res;
  }
  parseCondRest(c: Expr): Expr {
    this.expectId('then');
    const a = this.parseExpr();
    if (!this.isId('otherwise')) {
      this.fail(`a conditional needs \`otherwise\`: (cond then a otherwise b), found ${this.describe(this.peek())}`, this.peek());
    }
    this.next();
    const e = this.parseExpr();
    const b = this.isId('then') ? this.parseCondRest(e) : e;
    return { t: 'cond', c, a, b, pos: span(c.pos, b.pos) };
  }
}

// ---------------------------------------------------------------- static validation

interface NameScope {
  names: Set<string>;
  optional: Set<string>;
  tables: Map<string, string[]>;
}

function checkExpr(e: Expr, sc: NameScope, errs: ParseError[]): void {
  const err = (message: string, pos: Pos, hint?: string) =>
    errs.push({ message, line: pos.line, col: pos.col, endCol: pos.endCol, hint });
  switch (e.t) {
    case 'num': case 'str': case 'bool': return;
    case 'ref': {
      if (!sc.names.has(e.name)) {
        const s = suggest(e.name, sc.names);
        err(`unknown name \`${e.name}\``, e.pos, s ? `did you mean \`${s}\`?` : undefined);
      }
      return;
    }
    case 'dot': {
      if (e.base === 'theme') {
        if (!THEME_KEYS.includes(e.field)) {
          const s = suggest(e.field, THEME_KEYS);
          err(`unknown theme color \`theme.${e.field}\``, e.pos, s ? `did you mean \`theme.${s}\`?` : `theme colors: ${THEME_KEYS.join(', ')}`);
        }
        return;
      }
      const cols = sc.tables.get(e.base);
      if (!cols) {
        const s = suggest(e.base, [...sc.tables.keys(), 'theme']);
        err(`unknown table \`${e.base}\``, e.pos, s ? `did you mean \`${s}\`?` : 'tables come from `stat` lines');
      } else if (!cols.includes(e.field)) {
        const s = suggest(e.field, cols);
        err(`table \`${e.base}\` has no column \`${e.field}\``, e.pos, s ? `did you mean \`${s}\`?` : `columns: ${cols.join(', ')}`);
      }
      return;
    }
    case 'index': {
      if (!(e.base.t === 'dot' && e.base.base === 'theme' && e.base.field === 'series')) {
        err('only `theme.series[i]` can be indexed', e.pos);
      }
      checkExpr(e.index, sc, errs);
      return;
    }
    case 'un': checkExpr(e.a, sc, errs); return;
    case 'bin': checkExpr(e.a, sc, errs); checkExpr(e.b, sc, errs); return;
    case 'between': checkExpr(e.x, sc, errs); checkExpr(e.lo, sc, errs); checkExpr(e.hi, sc, errs); return;
    case 'cond': checkExpr(e.c, sc, errs); checkExpr(e.a, sc, errs); checkExpr(e.b, sc, errs); return;
    case 'call': {
      const f = FUNCS[e.fn];
      if (!f) {
        const s = suggest(e.fn, Object.keys(FUNCS));
        err(`unknown function \`${e.fn}\``, e.pos, s ? `did you mean \`${s}\`?` : undefined);
        for (const a of e.args) checkExpr(a, sc, errs);
        return;
      }
      if (e.args.length < f.min || e.args.length > f.max) {
        const want = f.min === f.max ? `${f.min}` : f.max === Infinity ? `at least ${f.min}` : `${f.min} to ${f.max}`;
        err(`\`${e.fn}\` takes ${want} argument(s), got ${e.args.length}`, e.pos, f.doc);
      }
      if (e.fn === 'given') {
        const a = e.args[0];
        if (a && !(a.t === 'ref' && sc.optional.has(a.name))) {
          err('`given` needs the name of an optional column', a.pos, 'declare it with `optional <name>`');
        }
        return;
      }
      for (const a of e.args) checkExpr(a, sc, errs);
      return;
    }
  }
}

function checkMark(m: MarkNode, errs: ParseError[]): void {
  const a = m.attrs;
  const err = (message: string, hint?: string) =>
    errs.push({ message, line: m.pos.line, col: m.pos.col, endCol: m.pos.endCol, hint });
  const need = (name: keyof MarkAttrs, count?: number) => {
    const v = a[name] as Expr[] | Expr | undefined;
    if (v === undefined) { err(`\`${m.kind}\` needs \`${name}\``); return; }
    if (count && Array.isArray(v) && v.length !== count) err(`\`${name}\` of \`${m.kind}\` takes ${count} value(s), got ${v.length}`);
  };
  const count = (name: 'at' | 'from' | 'to', n: number) => {
    const v = a[name];
    if (v && v.length !== n) err(`\`${name}\` of \`${m.kind}\` takes ${n} value(s), got ${v.length}`);
  };
  switch (m.kind) {
    case 'line': need('at', 1); need('to', 1); count('from', 1); break;
    case 'step': need('at', 1); need('to', 1); break;
    case 'area': need('at', 1); need('to', 1); count('from', 1); break;
    case 'band': need('at', 1); need('from', 1); need('to', 1); break;
    case 'bar': case 'box': need('at', 1); need('to', 1); count('from', 1); break;
    case 'dot':
      need('at');
      if (a.at && a.at.length === 1 && !a.to) err('`dot` needs a y position: `dot at x, y` or `dot at x to y`');
      if (a.at && a.at.length === 2 && a.to) err('`dot at x, y` already has a y; remove `to`');
      break;
    case 'rule': case 'vrule': need('at', 1); break;
    case 'text': need('at', 2); need('label'); break;
    case 'arrow':
      if (a.at) { need('at', 1); need('from', 1); need('to', 1); } else { need('from', 2); need('to', 2); }
      break;
    case 'vband': case 'hband': need('from', 1); need('to', 1); break;
    case 'cell': need('at', 2); need('value'); break;
  }
}

function validate(def: ChartDef, errs: ParseError[]): void {
  const at = (line: number): Pos => ({ line, col: 1, endCol: 2 });
  if (def.takes.length === 0) {
    errs.push({ message: 'this chart has no `takes` line', line: 1, col: 1, endCol: 2, hint: 'add e.g. `takes time, close`' });
  }
  if (def.blocks.length === 0) {
    errs.push({ message: 'this chart has no `draw` block, so nothing would be drawn', line: 1, col: 1, endCol: 2, hint: 'add `draw each row ... end`' });
  }

  const defined = new Map<string, number>();
  const define = (name: string, pos: Pos, what: string) => {
    const prev = defined.get(name);
    if (prev !== undefined) {
      errs.push({ message: `\`${name}\` is already defined (line ${prev})`, line: pos.line, col: pos.col, endCol: pos.endCol, hint: `rename this ${what}` });
    } else defined.set(name, pos.line);
  };
  // takes/optional positions are not tracked individually; use the first line for them
  for (const n of def.takes) define(n, at(1), 'column');
  for (const n of def.optional) define(n, at(1), 'column');

  const consts = new Set([...BUILTIN_NAMES]);
  const options = new Set(Object.keys(IMPLICIT_OPTIONS));
  const tables = new Map<string, string[]>();
  for (const s of def.stats) {
    const spec = STAT_SPECS[s.fn];
    s.names.forEach((n, i) => {
      define(n, s.pos, 'table');
      tables.set(n, spec.outputs[i]);
    });
  }

  const baseScope = (extra: Iterable<string>): NameScope => ({
    names: new Set([...def.takes, ...def.optional, ...options, ...consts, ...extra]),
    optional: new Set(def.optional),
    tables,
  });

  // options evaluate in order; each sees earlier options only
  const seenOpts = new Set(Object.keys(IMPLICIT_OPTIONS));
  const optScope = (): NameScope => ({ names: new Set([...seenOpts, ...consts]), optional: new Set(), tables: new Map() });
  for (const o of def.options) {
    checkExpr(o.expr, optScope(), errs);
    if (!IMPLICIT_OPTIONS[o.name]) define(o.name, o.pos, 'option');
    seenOpts.add(o.name);
    options.add(o.name);
  }
  for (const l of def.layout) {
    if (!IMPLICIT_OPTIONS[l.key]) {
      const s = suggest(l.key, Object.keys(IMPLICIT_OPTIONS));
      errs.push({ message: `unknown layout key \`${l.key}\``, line: l.pos.line, col: l.pos.col, endCol: l.pos.endCol, hint: s ? `did you mean \`${s}\`?` : `layout keys: legend, grid, padding, panel, height, yaxis, ...` });
    }
    checkExpr(l.expr, optScope(), errs);
  }

  const derived: string[] = [];
  for (const d of def.derives) {
    define(d.name, d.pos, 'derived column');
    checkExpr(d.expr, baseScope(derived), errs);
    derived.push(d.name);
  }
  for (const s of def.stats) {
    for (const a of s.args) checkExpr(a, baseScope(derived), errs);
  }
  for (const ax of def.axes) {
    const sc = baseScope(derived);
    for (const e of [ax.from, ax.to, ax.ticks, ax.labels]) if (e) checkExpr(e, sc, errs);
  }
  if (def.axes.filter((a) => a.axis === 'y2').length && def.axes.some((a) => a.axis === 'y')) {
    const a2 = def.axes.find((a) => a.axis === 'y2')!;
    errs.push({ message: 'a chart type uses one y axis', line: a2.pos.line, col: a2.pos.col, endCol: a2.pos.endCol, hint: 'use `axis y2` alone to put it on the right axis, or layer two plots' });
  }
  for (const b of def.blocks) {
    let sc: NameScope;
    if (b.table) {
      const cols = tables.get(b.table);
      if (!cols) {
        const s = suggest(b.table, [...tables.keys(), 'row']);
        errs.push({ message: `unknown table \`${b.table}\``, line: b.pos.line, col: b.pos.col, endCol: b.pos.endCol, hint: s ? `did you mean \`${s}\`?` : 'tables come from `stat` lines; use `row` for the data rows' });
        continue;
      }
      sc = { names: new Set([...cols, ...options, ...consts]), optional: new Set(), tables };
    } else {
      sc = baseScope(derived);
    }
    for (const m of b.marks) {
      checkMark(m, errs);
      for (const v of Object.values(m.attrs)) {
        if (Array.isArray(v)) for (const e of v) checkExpr(e, sc, errs);
        else if (v && typeof v === 'object') checkExpr(v as Expr, sc, errs);
      }
    }
  }
}

// ---------------------------------------------------------------- public API

export function parseChart(text: string, name: string): ChartDef | ParseError[] {
  const errors: ParseError[] = [];
  const toks = tokenize(text, errors);
  const parser = new Parser(toks, errors, name);
  parser.parseFile();
  if (errors.length === 0) validate(parser.def, errors);
  if (errors.length > 0) {
    errors.sort((a, b) => a.line - b.line || a.col - b.col);
    for (const e of errors) e.chart = name;
    return errors;
  }
  return parser.def;
}

function stripComment(line: string): string {
  let q = '';
  for (let i = 0; i < line.length; i++) {
    const c = line[i];
    if (q) { if (c === '\\') i++; else if (c === q) q = ''; continue; }
    if (c === '"' || c === "'") q = c;
    else if (c === '#') return line.slice(0, i);
  }
  return line;
}

function listAfter(text: string, kw: string): string[] {
  const out: string[] = [];
  const re = new RegExp(`^\\s*${kw}\\s+(.+)$`);
  for (const raw of text.split(/\r\n|\r|\n/)) {
    const m = re.exec(stripComment(raw));
    if (!m) continue;
    for (const part of m[1].split(',')) {
      const n = part.trim();
      if (/^[A-Za-z_]\w*$/.test(n)) out.push(n);
    }
  }
  return out;
}

/**
 * Required column names of a chart type, in order. Regex level on purpose: the Rust compiler mirrors this
 * exactly (one `takes a, b, c` per line, `#` comments ignored, multiple lines accumulate).
 */
export function chartTakes(text: string): string[] {
  return listAfter(text, 'takes');
}

/** Optional column names (`optional size, color`), picked up when supplied or present by name. */
export function chartOptional(text: string): string[] {
  return listAfter(text, 'optional');
}

/** Human title (`title "Candles"`) of a chart file, or undefined. */
export function chartTitle(text: string): string | undefined {
  for (const raw of text.split(/\r\n|\r|\n/)) {
    const m = /^\s*title\s+"((?:[^"\\]|\\.)*)"/.exec(raw);
    if (m) return m[1];
  }
  return undefined;
}
