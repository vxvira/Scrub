// Tokenizer for `.chart` files. Statements end at a newline unless the line is obviously unfinished
// (open bracket, trailing operator or comma, next line starting with `and` / `or`).

import type { ParseError } from './types.ts';

export type TokKind = 'num' | 'str' | 'id' | 'op' | 'nl' | 'eof';

export interface Token {
  kind: TokKind;
  text: string; // identifier / operator text, raw string value for 'str'
  num: number; // numeric value for 'num'
  line: number;
  col: number;
  endCol: number;
}

const CONTINUE_AFTER = new Set([
  '+', '-', '*', '/', '%', '^', '<', '>', '<=', '>=', '==', '!=', '=', ',', '(', '[', '.',
]);
const CONTINUE_AFTER_WORDS = new Set(['and', 'or', 'not', 'then', 'otherwise', 'div', 'mod', 'is', 'between']);
const CONTINUE_BEFORE_WORDS = new Set(['and', 'or', 'then', 'otherwise', 'div', 'mod']);

export function isIdentStart(c: string): boolean {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c === '_';
}
export function isIdentPart(c: string): boolean {
  return isIdentStart(c) || (c >= '0' && c <= '9');
}

export function tokenize(src: string, errors: ParseError[]): Token[] {
  const toks: Token[] = [];
  const lines = src.split(/\r\n|\r|\n/);
  let depth = 0;

  const push = (kind: TokKind, text: string, num: number, line: number, col: number, endCol: number) => {
    toks.push({ kind, text, num, line, col, endCol });
  };

  for (let ln = 0; ln < lines.length; ln++) {
    const s = lines[ln];
    const line = ln + 1;
    let i = 0;
    const n = s.length;
    while (i < n) {
      const c = s[i];
      if (c === ' ' || c === '\t') { i++; continue; }
      if (c === '#') break;
      const col = i + 1;
      // number
      if ((c >= '0' && c <= '9') || (c === '.' && i + 1 < n && s[i + 1] >= '0' && s[i + 1] <= '9')) {
        let j = i;
        let v: number;
        if (c === '0' && (s[i + 1] === 'x' || s[i + 1] === 'X')) {
          j = i + 2;
          while (j < n && /[0-9a-fA-F_]/.test(s[j])) j++;
          v = parseInt(s.slice(i + 2, j).replace(/_/g, ''), 16);
        } else {
          while (j < n && ((s[j] >= '0' && s[j] <= '9') || s[j] === '_')) j++;
          if (s[j] === '.' && s[j + 1] >= '0' && s[j + 1] <= '9') {
            j++;
            while (j < n && ((s[j] >= '0' && s[j] <= '9') || s[j] === '_')) j++;
          } else if (s[j] === '.' && !(isIdentStart(s[j + 1] ?? ' '))) {
            j++; // "5." style
          }
          if ((s[j] === 'e' || s[j] === 'E') && /[0-9+-]/.test(s[j + 1] ?? '')) {
            let k = j + 1;
            if (s[k] === '+' || s[k] === '-') k++;
            if (s[k] >= '0' && s[k] <= '9') {
              while (k < n && s[k] >= '0' && s[k] <= '9') k++;
              j = k;
            }
          }
          v = Number(s.slice(i, j).replace(/_/g, ''));
        }
        if (j < n && isIdentStart(s[j])) {
          // 5px style suffix: let the identifier become its own token (parser decides)
        }
        push('num', s.slice(i, j), v, line, col, j + 1);
        i = j;
        continue;
      }
      if (isIdentStart(c)) {
        let j = i + 1;
        while (j < n && isIdentPart(s[j])) j++;
        push('id', s.slice(i, j), 0, line, col, j + 1);
        i = j;
        continue;
      }
      if (c === '"' || c === "'") {
        let j = i + 1;
        let out = '';
        let closed = false;
        while (j < n) {
          const d = s[j];
          if (d === '\\' && j + 1 < n) {
            const e = s[j + 1];
            out += e === 'n' ? '\n' : e === 't' ? '\t' : e;
            j += 2;
            continue;
          }
          if (d === c) { closed = true; j++; break; }
          out += d;
          j++;
        }
        if (!closed) {
          errors.push({ message: 'unterminated string', line, col, endCol: n + 1, hint: `add a closing ${c}` });
        }
        push('str', out, 0, line, col, j + 1);
        i = j;
        continue;
      }
      // operators
      const two = s.slice(i, i + 2);
      if (two === '<=' || two === '>=' || two === '==' || two === '!=') {
        push('op', two, 0, line, col, col + 2);
        i += 2;
        continue;
      }
      if ('+-*/%^<>=(),[].'.includes(c)) {
        if (c === '(' || c === '[') depth++;
        if (c === ')' || c === ']') depth = Math.max(0, depth - 1);
        push('op', c, 0, line, col, col + 1);
        i++;
        continue;
      }
      errors.push({ message: `unexpected character \`${c}\``, line, col, endCol: col + 1 });
      i++;
    }
    // end of physical line: decide whether it ends the statement
    const last = toks[toks.length - 1];
    const sameLine = last && last.line === line;
    if (depth > 0) continue;
    if (sameLine && last.kind === 'op' && CONTINUE_AFTER.has(last.text)) continue;
    if (sameLine && last.kind === 'id' && CONTINUE_AFTER_WORDS.has(last.text)) continue;
    if (!sameLine && (!last || last.kind === 'nl')) continue; // blank/comment line
    if (!last) continue;
    // next significant line starting with and/or/then/otherwise continues this statement
    let k = ln + 1;
    let nextWord = '';
    while (k < lines.length) {
      const t = lines[k].trim();
      if (t === '' || t.startsWith('#')) { k++; continue; }
      const m = /^[A-Za-z_]\w*/.exec(t);
      nextWord = m ? m[0] : '';
      break;
    }
    if (CONTINUE_BEFORE_WORDS.has(nextWord)) continue;
    push('nl', '\n', 0, line, s.length + 1, s.length + 2);
  }
  const lastTok = toks[toks.length - 1];
  const endLine = lines.length;
  if (lastTok && lastTok.kind !== 'nl') push('nl', '\n', 0, lastTok.line, lastTok.endCol, lastTok.endCol + 1);
  push('eof', '', 0, endLine, 1, 1);
  return toks;
}
