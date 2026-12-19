// Query parsing: operators (kind:, cat:, "phrases", -exclude), natural-language intent stripping and
// signature queries such as "(series, int) -> float".

import type { Kind } from './types.ts';
import { looksLikeFormula } from './text.ts';

export interface SigQuery {
  name: string | null;
  params: string[];
  ret: string | null;
  /** True when the query had parentheses, i.e. the parameter list is meant to be complete. */
  parens: boolean;
}

export interface ParsedQuery {
  raw: string;
  /** Free text with operators removed. */
  text: string;
  /** Free text with filler/intent phrases removed ("how do I calculate X of a series" -> "x"). */
  core: string;
  kinds: Kind[] | null;
  categories: string[];
  excludes: string[];
  excludePhrases: string[];
  phrases: string[];
  sig: SigQuery | null;
}

const KIND_ALIASES: Record<string, Kind[]> = {
  function: ['pure', 'series', 'stream'], functions: ['pure', 'series', 'stream'], fn: ['pure', 'series', 'stream'], func: ['pure', 'series', 'stream'],
  pure: ['pure'], scalar: ['pure'],
  series: ['series'],
  stream: ['stream'], streams: ['stream'], rolling: ['stream'], indicator: ['stream'], indicators: ['stream'],
  const: ['const'], constant: ['const'], constants: ['const'],
  keyword: ['keyword'], keywords: ['keyword'], kw: ['keyword'], language: ['keyword'], lang: ['keyword'], syntax: ['keyword'],
  page: ['page'], pages: ['page'], doc: ['page'], docs: ['page'], guide: ['page'], guides: ['page'],
};

const SIG_TYPES = '(?:float|int|bool|text|time|clock|series|ints|texts|matrix|any)';

const LEAD_PATTERNS: RegExp[] = [
  /^(?:hey|hi|hello|ok|okay|so|please|pls|plz)\b[\s,]*/,
  /^(?:can|could|would|will) you (?:please )?(?:help me |tell me |show me )?/,
  /^(?:i|we) (?:need|want|would like|'d like|wanna|am trying|'m trying|have|gotta|got) (?:to |a |an |the )?/,
  /^i'?d like (?:to )?/,
  /^(?:let me|help me|show me how to|show me|tell me how to|tell me|teach me)\b\s*/,
  /^how (?:do|can|could|would|should|does|did|to) (?:i|you|we|one|someone|people)\b\s*/,
  /^how to\b\s*/,
  /^how (?:is|are|do) (?:the |a |an )?/,
  /^what(?:'s| is| are| does| do|s)\b\s*/,
  /^(?:which|where)\b (?:is |are |can i |do i |function |formula )?(?:find |get |the )?/,
  /^(?:is|are) there (?:a |an |any |some )?/,
  /^(?:looking for|search(?:ing)? for|searching|find me|get me|give me|i'?m looking for|define|explain|describe|lookup|look up)\b\s*/,
  /^(?:the|a|an|some|any|my|your|our)\b\s*/,
  /^(?:function|formula|equation|way|method|command|operator|calculation|routine|expression)s?\s+(?:for|to|of|that|which|about|called|named)\b\s*/,
  /^(?:calculate|compute|calc|work out|determine|get|find|measure|estimate|evaluate|do|make|use|apply|run|perform|implement|obtain|derive|take|generate|build|create|write|plot)\b\s*/,
  /^(?:meaning of|definition of|formula for|formula of|equation for|equation of)\b\s*/,
];

const TRAIL_PATTERNS: RegExp[] = [
  /\s+(?:of|for|in|on|from|over|across|within|using|with)\s+(?:a|an|the|my|some|our|this|that|these|those|each|every)?\s*(?:series|list|array|column|vector|dataset|data ?set|table|data|values|numbers|numeric data|time ?series|sequence|my data|the data|data points|prices|numbers in a list)\s*$/,
  /\s+(?:in|with|using|for|from)\s+(?:scrub|python|excel|pandas|numpy|sql|r|matlab|code|spreadsheet|google sheets|javascript)\s*$/,
  /\s+(?:please|pls|thanks|thank you|thx)\s*$/,
  /\s+(?:function|formula|equation|calculation|method)s?\s*$/,
  /[?!.]+\s*$/,
];

export function stripIntent(text: string): string {
  let s = text.toLowerCase().replace(/[’`]/g, "'").trim();
  const original = s;
  for (let round = 0; round < 8; round++) {
    let changed = false;
    for (const re of LEAD_PATTERNS) {
      const t = s.replace(re, '');
      if (t !== s && t.trim()) { s = t.trim(); changed = true; }
    }
    if (!changed) break;
  }
  for (let round = 0; round < 4; round++) {
    let changed = false;
    for (const re of TRAIL_PATTERNS) {
      const t = s.replace(re, '');
      if (t !== s && t.trim()) { s = t.trim(); changed = true; }
    }
    if (!changed) break;
  }
  return s || original;
}

/** Formula queries keep their symbols; only an explicit "formula for" prefix is removed. */
function stripFormulaIntent(text: string): string {
  const t = text.trim().replace(/^(?:what(?:'s| is) )?(?:the )?(?:formula|equation|expression|function) (?:for|of|that has|like|matching|containing)\s+/i, '');
  return t.replace(/[?!]+\s*$/, '').trim() || text.trim();
}

function parseSig(text: string): SigQuery | null {
  const s = text.trim();
  if (!s) return null;
  const typeRe = new RegExp(`^${SIG_TYPES}$`, 'i');
  let name: string | null = null;
  let body = s;
  let ret: string | null = null;
  const arrow = /\s*(?:->|=>|returns?)\s*([a-z]+)\s*$/i.exec(body);
  if (arrow && typeRe.test(arrow[1])) {
    ret = arrow[1].toLowerCase();
    body = body.slice(0, arrow.index).trim();
  }
  let parens = false;
  const pm = /^(?:([a-z_][a-z0-9_]*)\s*)?\((.*)\)$/i.exec(body);
  if (pm) {
    name = pm[1] ?? null;
    body = pm[2];
    parens = true;
  } else if (!body && ret) {
    return { name: null, params: [], ret, parens: false };
  } else if (!/,/.test(body)) {
    return null; // a lone word is ordinary text
  }
  const params: string[] = [];
  if (body.trim()) {
    for (const part of body.split(',')) {
      const p = part.trim().replace(/\s*=\s*.+$/, '').replace(/^[a-z_][a-z0-9_]*\s*:\s*/i, '');
      if (!typeRe.test(p)) return null;
      params.push(p.toLowerCase());
    }
  } else if (!parens && !ret) {
    return null;
  }
  if (name && /^(?:float|int|bool|text|time|clock|series|ints|texts|matrix|any)$/i.test(name)) {
    // "series (int)" is not a function call
    return null;
  }
  return { name, params, ret, parens };
}

function splitKinds(v: string): Kind[] {
  const out: Kind[] = [];
  for (const part of v.split(',')) {
    const k = KIND_ALIASES[part.trim().toLowerCase()];
    if (k) for (const x of k) if (!out.includes(x)) out.push(x);
  }
  return out;
}

export function parseQuery(raw: string): ParsedQuery {
  const q = raw.replace(/[“”„]/g, '"').replace(/[‘’]/g, "'");
  const kinds: Kind[] = [];
  let kindSet = false;
  const categories: string[] = [];
  const excludes: string[] = [];
  const excludePhrases: string[] = [];
  const phrases: string[] = [];
  const rest: string[] = [];
  // tokenizer: quoted phrases, operators, plain words (kept with original spacing for the free text)
  const re = /(-?)"([^"]*)"|(\S+)/g;
  let m: RegExpExecArray | null;
  while ((m = re.exec(q))) {
    if (m[2] !== undefined) {
      const body = m[2].trim();
      if (!body) continue;
      if (m[1] === '-') excludePhrases.push(body);
      else { phrases.push(body); rest.push(body); }
      continue;
    }
    const w = m[3];
    const op = /^(kind|type|cat|category|in):(.*)$/i.exec(w);
    if (op) {
      const key = op[1].toLowerCase();
      const val = op[2].replace(/^"|"$/g, '');
      if ((key === 'kind' || key === 'type') && val) {
        const ks = splitKinds(val);
        if (ks.length) { for (const k of ks) if (!kinds.includes(k)) kinds.push(k); kindSet = true; continue; }
      } else if ((key === 'cat' || key === 'category' || key === 'in') && val) {
        for (const c of val.split(',')) if (c.trim()) categories.push(c.trim().toLowerCase());
        continue;
      } else if (!val) {
        continue; // dangling "kind:" while typing
      }
    }
    if (w.length > 1 && w[0] === '-' && /^-[\p{L}\p{N}]/u.test(w)) {
      excludes.push(w.slice(1).toLowerCase());
      continue;
    }
    rest.push(w);
  }
  const text = rest.join(' ').trim();
  const sig = phrases.length ? null : parseSig(text);
  const core = sig ? text : looksLikeFormula(text) ? stripFormulaIntent(text) : stripIntent(text);
  return { raw, text, core, kinds: kindSet ? kinds : null, categories, excludes, excludePhrases, phrases, sig };
}
