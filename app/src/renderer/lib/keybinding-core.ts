// Keybinding parsing, merging and resolution (pure). Supports chords (two strokes, "ctrl+k ctrl+s") and `when` clauses.
// Key syntax: "ctrl+shift+p", "alt+left", "f5", "ctrlcmd+s" (Ctrl on Windows/Linux, Cmd on macOS), "meta" = Win/Cmd key.
// Erasable TypeScript only (node strips types in tests).

export interface Stroke {
  ctrl: boolean;
  shift: boolean;
  alt: boolean;
  meta: boolean;
  /** Lowercase key name: "a", "5", "enter", "f5", "left", "`", "space", "numpad0"... */
  key: string;
}

export interface BindingDef {
  key: string;
  command: string;
  when?: string;
  args?: unknown;
  native?: boolean;
}

export interface Binding {
  strokes: Stroke[];
  command: string;
  when?: string;
  args?: unknown;
  native: boolean;
  source: 'default' | 'user';
  /** Original text, for display and diagnostics. */
  spec: string;
}

const ALIASES: Record<string, string> = {
  esc: 'escape', return: 'enter', del: 'delete', ins: 'insert', pgup: 'pageup', pgdn: 'pagedown', pgdown: 'pagedown',
  arrowup: 'up', arrowdown: 'down', arrowleft: 'left', arrowright: 'right', ' ': 'space', spacebar: 'space',
  plus: '+', minus: '-', backtick: '`', grave: '`', comma: ',', period: '.', dot: '.', slash: '/', backslash: '\\',
  win: 'meta', windows: 'meta', cmd: 'meta', command: 'meta', option: 'alt', control: 'ctrl',
};

/** Parses one stroke ("ctrl+shift+p"). Returns null for an invalid spec. */
export function parseStroke(spec: string, isMac: boolean): Stroke | null {
  const parts = spec.trim().toLowerCase().split('+');
  // A literal "+" key is written "ctrl++": split leaves an empty trailing segment.
  const tokens: string[] = [];
  for (let i = 0; i < parts.length; i++) {
    const p = parts[i]!;
    if (p === '' && i === parts.length - 1 && tokens.length > 0) tokens.push('+');
    else if (p !== '') tokens.push(p);
  }
  if (tokens.length === 0) return null;
  const s: Stroke = { ctrl: false, shift: false, alt: false, meta: false, key: '' };
  for (const raw of tokens.slice(0, -1)) {
    const t = ALIASES[raw] ?? raw;
    switch (t) {
      case 'ctrl': s.ctrl = true; break;
      case 'shift': s.shift = true; break;
      case 'alt': s.alt = true; break;
      case 'meta': s.meta = true; break;
      case 'ctrlcmd': if (isMac) s.meta = true; else s.ctrl = true; break;
      default: return null;
    }
  }
  const lastRaw = tokens[tokens.length - 1]!;
  const key = ALIASES[lastRaw] ?? lastRaw;
  if (['ctrl', 'shift', 'alt', 'meta', 'ctrlcmd'].includes(key)) return null;
  s.key = key;
  return s;
}

/** Parses a chord ("ctrl+k ctrl+s"): 1..2 strokes. */
export function parseKeySpec(spec: string, isMac: boolean): Stroke[] | null {
  const parts = spec.trim().split(/\s+/).filter(Boolean);
  if (parts.length === 0 || parts.length > 2) return null;
  const out: Stroke[] = [];
  for (const p of parts) {
    const s = parseStroke(p, isMac);
    if (!s) return null;
    out.push(s);
  }
  return out;
}

const CODE_KEYS: Record<string, string> = {
  Backquote: '`', Minus: '-', Equal: '=', BracketLeft: '[', BracketRight: ']', Backslash: '\\', Semicolon: ';',
  Quote: "'", Comma: ',', Period: '.', Slash: '/', IntlBackslash: '\\', Space: 'space',
};

const KEY_NAMES: Record<string, string> = {
  Enter: 'enter', Escape: 'escape', Tab: 'tab', Backspace: 'backspace', Delete: 'delete', Insert: 'insert',
  Home: 'home', End: 'end', PageUp: 'pageup', PageDown: 'pagedown', ArrowUp: 'up', ArrowDown: 'down',
  ArrowLeft: 'left', ArrowRight: 'right', ' ': 'space',
};

export interface KeyEventLike {
  key: string;
  code: string;
  ctrlKey: boolean;
  shiftKey: boolean;
  altKey: boolean;
  metaKey: boolean;
}

/** Normalizes a keydown to a stroke; null for bare modifier presses. */
export function strokeFromEvent(e: KeyEventLike): Stroke | null {
  const k = e.key;
  if (k === 'Control' || k === 'Shift' || k === 'Alt' || k === 'Meta' || k === 'AltGraph' || k === 'Dead' || k === 'Process') return null;
  let key: string;
  if (KEY_NAMES[k]) key = KEY_NAMES[k]!;
  else if (/^F\d{1,2}$/.test(k)) key = k.toLowerCase();
  else if (e.code.startsWith('Numpad') && /^Numpad\d$/.test(e.code)) key = 'numpad' + e.code.slice(6);
  else if (CODE_KEYS[e.code]) key = CODE_KEYS[e.code]!;
  else if (k.length === 1) key = k.toLowerCase();
  else if (e.code.startsWith('Key')) key = e.code.slice(3).toLowerCase();
  else if (e.code.startsWith('Digit')) key = e.code.slice(5);
  else key = k.toLowerCase();
  return { ctrl: e.ctrlKey, shift: e.shiftKey, alt: e.altKey, meta: e.metaKey, key };
}

export function strokeEquals(a: Stroke, b: Stroke): boolean {
  return a.ctrl === b.ctrl && a.shift === b.shift && a.alt === b.alt && a.meta === b.meta && a.key === b.key;
}

const KEY_LABELS: Record<string, string> = {
  escape: 'Esc', enter: 'Enter', tab: 'Tab', backspace: 'Backspace', delete: 'Delete', insert: 'Insert', home: 'Home',
  end: 'End', pageup: 'PageUp', pagedown: 'PageDown', up: 'UpArrow', down: 'DownArrow', left: 'LeftArrow',
  right: 'RightArrow', space: 'Space',
};

const MAC_KEY_LABELS: Record<string, string> = {
  escape: 'Esc', enter: 'Return', tab: 'Tab', backspace: 'Delete', delete: 'Fn+Delete', up: '\u2191', down: '\u2193',
  left: '\u2190', right: '\u2192', space: 'Space',
};

export function formatStroke(s: Stroke, isMac: boolean): string {
  const key = (isMac ? MAC_KEY_LABELS[s.key] : KEY_LABELS[s.key]) ?? (s.key.length === 1 ? s.key.toUpperCase() : s.key.replace(/^numpad/, 'Num ').replace(/^f(\d+)$/, 'F$1'));
  if (isMac) {
    return (s.ctrl ? '\u2303' : '') + (s.alt ? '\u2325' : '') + (s.shift ? '\u21E7' : '') + (s.meta ? '\u2318' : '') + key;
  }
  return [s.ctrl && 'Ctrl', s.shift && 'Shift', s.alt && 'Alt', s.meta && 'Win', key].filter(Boolean).join('+');
}

export function formatStrokes(strokes: Stroke[], isMac: boolean): string {
  return strokes.map((s) => formatStroke(s, isMac)).join(' ');
}

// -------------------------------------------------------------------------------------------------
// when clauses: `a && b`, `a || b`, `!a`, `a == 'x'`, `a != 'x'`, `(a || b) && c`. Unknown keys are false/undefined.

export type ContextLookup = (key: string) => unknown;

type Tok = { t: 'id' | 'str' | 'op' | 'lp' | 'rp'; v: string };

function lexWhen(src: string): Tok[] | null {
  const toks: Tok[] = [];
  let i = 0;
  while (i < src.length) {
    const c = src[i]!;
    if (/\s/.test(c)) { i++; continue; }
    if (c === '(') { toks.push({ t: 'lp', v: c }); i++; continue; }
    if (c === ')') { toks.push({ t: 'rp', v: c }); i++; continue; }
    if (c === "'" || c === '"') {
      const end = src.indexOf(c, i + 1);
      if (end < 0) return null;
      toks.push({ t: 'str', v: src.slice(i + 1, end) });
      i = end + 1;
      continue;
    }
    const two = src.slice(i, i + 2);
    if (two === '&&' || two === '||' || two === '==' || two === '!=') { toks.push({ t: 'op', v: two }); i += 2; continue; }
    if (c === '!') { toks.push({ t: 'op', v: '!' }); i++; continue; }
    const m = /^[A-Za-z_][\w.\-]*/.exec(src.slice(i));
    if (!m) return null;
    toks.push({ t: 'id', v: m[0] });
    i += m[0].length;
  }
  return toks;
}

/** Evaluates a when expression. An empty/undefined clause is true. A malformed clause is false. */
export function evalWhen(expr: string | undefined, ctx: ContextLookup): boolean {
  if (!expr || !expr.trim()) return true;
  const toks = lexWhen(expr);
  if (!toks) return false;
  let p = 0;
  const peek = () => toks[p];

  function value(): unknown {
    const t = toks![p++];
    if (!t) throw new Error('unexpected end');
    if (t.t === 'lp') {
      const v = or();
      if (toks![p++]?.t !== 'rp') throw new Error('missing )');
      return v;
    }
    if (t.t === 'op' && t.v === '!') return !truthy(value());
    if (t.t === 'str') return t.v;
    if (t.t === 'id') {
      if (t.v === 'true') return true;
      if (t.v === 'false') return false;
      return ctx(t.v);
    }
    throw new Error('unexpected token');
  }
  const truthy = (v: unknown) => !!v && v !== 'false';
  function cmp(): unknown {
    const left = value();
    const t = peek();
    if (t && t.t === 'op' && (t.v === '==' || t.v === '!=')) {
      p++;
      const right = value();
      const eq = String(left ?? '') === String(right ?? '');
      return t.v === '==' ? eq : !eq;
    }
    return left;
  }
  function and(): unknown {
    let v = cmp();
    while (peek()?.t === 'op' && peek()!.v === '&&') { p++; const r = cmp(); v = truthy(v) && truthy(r); }
    return v;
  }
  function or(): unknown {
    let v = and();
    while (peek()?.t === 'op' && peek()!.v === '||') { p++; const r = and(); v = truthy(v) || truthy(r); }
    return v;
  }
  try {
    const v = or();
    if (p !== toks.length) return false;
    return truthy(v);
  } catch {
    return false;
  }
}

// -------------------------------------------------------------------------------------------------

export interface MergeResult {
  bindings: Binding[];
  errors: string[];
}

/**
 * Merges defaults and user bindings. Later entries win at resolution time (user bindings come last). A user entry whose
 * command starts with "-" removes the default bindings of that command (for the same key when a key is given).
 */
export function mergeBindings(defaults: readonly BindingDef[], user: readonly BindingDef[], isMac: boolean): MergeResult {
  const errors: string[] = [];
  const out: Binding[] = [];
  const push = (d: BindingDef, source: 'default' | 'user') => {
    const strokes = parseKeySpec(d.key, isMac);
    if (!strokes) { errors.push(`invalid key "${d.key}" for ${d.command}`); return; }
    const b: Binding = { strokes, command: d.command, native: !!d.native, source, spec: d.key };
    if (d.when) b.when = d.when;
    if (d.args !== undefined) b.args = d.args;
    out.push(b);
  };
  for (const d of defaults) push(d, 'default');
  for (const d of user) {
    if (!d || typeof d.key !== 'string' || typeof d.command !== 'string') { errors.push('keybinding entry needs key and command'); continue; }
    if (d.command.startsWith('-')) {
      const target = d.command.slice(1);
      const strokes = parseKeySpec(d.key, isMac);
      for (let i = out.length - 1; i >= 0; i--) {
        const b = out[i]!;
        if (b.command !== target) continue;
        if (strokes && !(b.strokes.length === strokes.length && b.strokes.every((s, k) => strokeEquals(s, strokes[k]!)))) continue;
        out.splice(i, 1);
      }
      continue;
    }
    push(d, 'user');
  }
  return { bindings: out, errors };
}

export type ResolveResult =
  | { kind: 'match'; binding: Binding }
  | { kind: 'pending' }
  | { kind: 'none' };

/**
 * Resolves the next stroke given the strokes already typed (a chord in progress).
 * `native` bindings never match: the browser or Monaco handles those keys.
 */
export function resolveStroke(bindings: readonly Binding[], pending: readonly Stroke[], stroke: Stroke, ctx: ContextLookup): ResolveResult {
  const typed = [...pending, stroke];
  let partial = false;
  // Later bindings override earlier ones, so scan from the end.
  for (let i = bindings.length - 1; i >= 0; i--) {
    const b = bindings[i]!;
    if (b.native || b.strokes.length < typed.length) continue;
    if (!typed.every((s, k) => strokeEquals(s, b.strokes[k]!))) continue;
    if (!evalWhen(b.when, ctx)) continue;
    if (b.strokes.length === typed.length) return { kind: 'match', binding: b };
    partial = true;
  }
  return partial ? { kind: 'pending' } : { kind: 'none' };
}

/** All bindings for a command (for menu accelerators and the shortcuts list), user bindings first. */
export function bindingsFor(bindings: readonly Binding[], command: string): Binding[] {
  return bindings.filter((b) => b.command === command).reverse();
}
