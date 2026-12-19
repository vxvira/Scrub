#!/usr/bin/env node
// Mock `scrub serve` sidecar for developing the Electron UI without the Rust engine.
// Speaks docs/PROTOCOL.md: NDJSON on stdin/stdout, stderr is free-form. Pure Node, no dependencies.
// State lives in $SCRUB_MOCK_DIR (default <tmpdir>/scrub-mock): config/ and cache/.

import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import crypto from "node:crypto";
import readline from "node:readline";
import { spawn, spawnSync } from "node:child_process";
import { StringDecoder } from "node:string_decoder";
import { fileURLToPath } from "node:url";

import {
  RESERVED, COLUMNS, EXTRA_KNOWN, FUNCTIONS, CONSTANTS, KEYWORDS, PAGES,
} from "./fixtures/catalog-data.mjs";

// ---------------------------------------------------------------------------------------------
// Paths and basic helpers
// ---------------------------------------------------------------------------------------------

const HERE = path.dirname(fileURLToPath(import.meta.url));
const FIXTURES = path.join(HERE, "fixtures");
const REPO = path.resolve(HERE, "..", "..");
const STATE_DIR = path.resolve(process.env.SCRUB_MOCK_DIR || path.join(os.tmpdir(), "scrub-mock"));
const CONFIG_DIR = path.join(STATE_DIR, "config");
const CACHE_DIR = path.join(STATE_DIR, "cache");
const GLOBAL_TOML = path.join(CONFIG_DIR, "scrub.toml");
const THEMES_TOML = path.join(CONFIG_DIR, "themes.toml");
const SETTINGS_JSON = path.join(CONFIG_DIR, "settings.json");
const KEYBINDINGS_TOML = path.join(CONFIG_DIR, "keybindings.toml");
const MOCK_TOOLCHAIN = { kind: "mock", path: "<zig mock>", version: "0.17.1" };

class RpcError extends Error {
  constructor(code, message) {
    super(message);
    this.code = code;
  }
}

const ensureDir = (d) => { fs.mkdirSync(d, { recursive: true }); return d; };
const sleepMs = (ms) => new Promise((r) => setTimeout(r, ms));
const isPlainObject = (v) => v !== null && typeof v === "object" && !Array.isArray(v);
const baseName = (p) => String(p).split(/[\\/]/).pop();

function writeAtomic(file, text) {
  ensureDir(path.dirname(file));
  const tmp = `${file}.${process.pid}.tmp`;
  fs.writeFileSync(tmp, text);
  fs.renameSync(tmp, file);
}

function readJson(file) {
  return JSON.parse(fs.readFileSync(file, "utf8"));
}

function str(p, key) {
  if (typeof p[key] !== "string" || p[key] === "") throw new RpcError("E_PARAMS", `missing or invalid param '${key}'`);
  return p[key];
}

// ---------------------------------------------------------------------------------------------
// Wire output
// ---------------------------------------------------------------------------------------------

function send(obj) {
  process.stdout.write(JSON.stringify(obj) + "\n");
}
const emit = (event, params = {}) => send({ event, params });
function log(level, message) {
  process.stderr.write(`[mock-sidecar] ${level}: ${message}\n`);
  emit("log", { level, message });
}

// ---------------------------------------------------------------------------------------------
// TOML-lite: comments, [table] / [a.b] / [[array]] headers, key = value with strings, numbers,
// booleans, arrays and inline tables. Several key = value pairs may share a line (the docs show that).
// ---------------------------------------------------------------------------------------------

export function parseToml(text) {
  const root = {};
  let cur = root;
  let i = 0;
  const n = text.length;
  const lineAt = (pos) => text.slice(0, pos).split("\n").length;
  const fail = (msg) => { throw new Error(`line ${lineAt(i)}: ${msg}`); };

  const skipSpaces = () => { while (i < n && (text[i] === " " || text[i] === "\t")) i++; };
  const skipBlank = () => {
    for (;;) {
      while (i < n && /\s/.test(text[i])) i++;
      if (text[i] === "#") { while (i < n && text[i] !== "\n") i++; } else break;
    }
  };

  function parseString() {
    const q = text[i++];
    if (q === "'") {
      const end = text.indexOf("'", i);
      if (end < 0 || text.slice(i, end).includes("\n")) fail("unterminated string");
      const s = text.slice(i, end);
      i = end + 1;
      return s;
    }
    let out = "";
    for (;;) {
      if (i >= n || text[i] === "\n") fail("unterminated string");
      const ch = text[i++];
      if (ch === '"') return out;
      if (ch !== "\\") { out += ch; continue; }
      const e = text[i++];
      const simple = { n: "\n", t: "\t", r: "\r", b: "\b", f: "\f", '"': '"', "\\": "\\" };
      if (e in simple) out += simple[e];
      else if (e === "u" || e === "U") {
        const len = e === "u" ? 4 : 8;
        const hex = text.slice(i, i + len);
        if (!/^[0-9a-fA-F]+$/.test(hex) || hex.length !== len) fail("bad unicode escape");
        out += String.fromCodePoint(parseInt(hex, 16));
        i += len;
      } else fail(`bad escape \\${e}`);
    }
  }

  function parseKeyPath() {
    const keys = [];
    for (;;) {
      skipSpaces();
      if (text[i] === '"' || text[i] === "'") keys.push(parseString());
      else {
        const m = /^[A-Za-z0-9_-]+/.exec(text.slice(i, i + 200));
        if (!m) fail("expected a key");
        keys.push(m[0]);
        i += m[0].length;
      }
      skipSpaces();
      if (text[i] === ".") i++; else return keys;
    }
  }

  function parseValue() {
    skipSpaces();
    const c = text[i];
    if (c === '"' || c === "'") return parseString();
    if (c === "[") {
      i++;
      const arr = [];
      for (;;) {
        skipBlank();
        if (text[i] === "]") { i++; return arr; }
        arr.push(parseValue());
        skipBlank();
        if (text[i] === ",") i++;
        else if (text[i] !== "]") fail("expected , or ] in array");
      }
    }
    if (c === "{") {
      i++;
      const obj = {};
      for (;;) {
        skipSpaces();
        if (text[i] === "}") { i++; return obj; }
        const keys = parseKeyPath();
        skipSpaces();
        if (text[i++] !== "=") fail("expected = in inline table");
        setPath(obj, keys, parseValue());
        skipSpaces();
        if (text[i] === ",") i++;
        else if (text[i] !== "}") fail("expected , or } in inline table");
      }
    }
    const m = /^[^\s,\]}#]+/.exec(text.slice(i, i + 100));
    if (!m) fail("expected a value");
    const tok = m[0];
    i += tok.length;
    if (tok === "true") return true;
    if (tok === "false") return false;
    if (/^[+-]?inf$/.test(tok)) return tok.startsWith("-") ? -Infinity : Infinity;
    if (/^[+-]?nan$/.test(tok)) return NaN;
    if (/^0x[0-9a-fA-F_]+$/.test(tok)) return parseInt(tok.slice(2).replace(/_/g, ""), 16);
    if (/^[+-]?\d[\d_]*(\.\d[\d_]*)?([eE][+-]?\d+)?$/.test(tok)) return Number(tok.replace(/_/g, ""));
    return fail(`unsupported value '${tok}'`);
  }

  function setPath(obj, keys, value) {
    let o = obj;
    for (let k = 0; k < keys.length - 1; k++) {
      if (!isPlainObject(o[keys[k]])) o[keys[k]] = {};
      o = o[keys[k]];
    }
    o[keys[keys.length - 1]] = value;
  }

  function openTable(keys, isArray) {
    let o = root;
    for (let k = 0; k < keys.length; k++) {
      const key = keys[k];
      const last = k === keys.length - 1;
      if (last && isArray) {
        if (!Array.isArray(o[key])) o[key] = [];
        const item = {};
        o[key].push(item);
        return item;
      }
      let next = o[key];
      if (Array.isArray(next)) next = next[next.length - 1];
      if (!isPlainObject(next)) { next = {}; o[key] = next; }
      o = next;
    }
    return o;
  }

  for (;;) {
    skipBlank();
    if (i >= n) break;
    if (text[i] === "[") {
      const isArray = text[i + 1] === "[";
      i += isArray ? 2 : 1;
      const keys = parseKeyPath();
      skipSpaces();
      if (text[i++] !== "]") fail("expected ]");
      if (isArray && text[i++] !== "]") fail("expected ]]");
      cur = openTable(keys, isArray);
    } else {
      const keys = parseKeyPath();
      skipSpaces();
      if (text[i++] !== "=") fail("expected =");
      setPath(cur, keys, parseValue());
    }
  }
  return root;
}

const tomlKey = (k) => (/^[A-Za-z0-9_-]+$/.test(k) ? k : JSON.stringify(k));

function tomlValue(v) {
  if (typeof v === "string") return JSON.stringify(v);
  if (typeof v === "number") return Number.isFinite(v) ? String(v) : Number.isNaN(v) ? "nan" : v > 0 ? "inf" : "-inf";
  if (typeof v === "boolean") return String(v);
  if (Array.isArray(v)) return `[${v.filter((x) => x != null).map(tomlValue).join(", ")}]`;
  if (isPlainObject(v)) {
    const parts = Object.entries(v).filter(([, x]) => x != null).map(([k, x]) => `${tomlKey(k)} = ${tomlValue(x)}`);
    return parts.length ? `{ ${parts.join(", ")} }` : "{}";
  }
  return '""';
}

// Top-level scalars first, then [table] / [table.sub] sections. null/undefined values are omitted.
export function serializeToml(obj) {
  const out = [];
  const walk = (o, prefix) => {
    const entries = Object.entries(o).filter(([, v]) => v != null);
    const scalars = entries.filter(([, v]) => !isPlainObject(v));
    const tables = entries.filter(([, v]) => isPlainObject(v) && Object.keys(v).length > 0);
    if (prefix.length && scalars.length) {
      if (out.length) out.push("");
      out.push(`[${prefix.map(tomlKey).join(".")}]`);
    }
    for (const [k, v] of scalars) out.push(`${tomlKey(k)} = ${tomlValue(v)}`);
    for (const [k, v] of tables) walk(v, [...prefix, k]);
  };
  walk(obj, []);
  return out.join("\n") + (out.length ? "\n" : "");
}

function deepMerge(base, patch, { nullDeletes = false } = {}) {
  if (!isPlainObject(base) || !isPlainObject(patch)) return structuredClone(patch);
  const out = structuredClone(base);
  for (const [k, v] of Object.entries(patch)) {
    if (v === null && nullDeletes) delete out[k];
    else if (isPlainObject(v) && isPlainObject(out[k])) out[k] = deepMerge(out[k], v, { nullDeletes });
    else out[k] = structuredClone(v);
  }
  return out;
}

// ---------------------------------------------------------------------------------------------
// config.*
// ---------------------------------------------------------------------------------------------

const GLOBAL_TOML_HEADER = "# Scrub settings (mock sidecar). Edits here are picked up by config.load.\n";
const THEMES_TOML_HEADER = "# Scrub themes (mock sidecar). One top-level table per theme, e.g. [midnight] + [midnight.ui].\n";

function ensureConfigFiles() {
  ensureDir(CONFIG_DIR);
  if (!fs.existsSync(GLOBAL_TOML)) writeAtomic(GLOBAL_TOML, GLOBAL_TOML_HEADER);
  if (!fs.existsSync(THEMES_TOML)) writeAtomic(THEMES_TOML, THEMES_TOML_HEADER);
}

// settings.json is the store; scrub.toml mirrors it but a hand edit of the TOML wins on load.
function readGlobalSaved(errors) {
  let saved = {};
  if (fs.existsSync(SETTINGS_JSON)) {
    try { saved = readJson(SETTINGS_JSON); } catch (e) { errors?.push({ file: SETTINGS_JSON, message: e.message }); }
  }
  if (fs.existsSync(GLOBAL_TOML)) {
    try { saved = deepMerge(saved, parseToml(fs.readFileSync(GLOBAL_TOML, "utf8"))); } catch (e) { errors?.push({ file: GLOBAL_TOML, message: e.message }); }
  }
  return saved;
}

// Accepts the three layouts described in FORMATS.md section 6 (+ themes.toml with many themes).
function extractThemes(parsed, stem) {
  const mk = (t, fallbackBase) => ({
    base: typeof t.base === "string" ? t.base : fallbackBase ?? "dark",
    ui: isPlainObject(t.ui) ? t.ui : {},
    syntax: isPlainObject(t.syntax) ? t.syntax : {},
    chart: isPlainObject(t.chart) ? t.chart : {},
  });
  const looksLikeTheme = (t) => isPlainObject(t) && ["ui", "syntax", "chart", "base"].some((k) => k in t);
  const out = [];
  if (stem !== null && (isPlainObject(parsed.ui) || isPlainObject(parsed.syntax) || isPlainObject(parsed.chart))) {
    out.push([typeof parsed.name === "string" ? parsed.name : stem, mk(parsed)]);
    return out;
  }
  const topBase = typeof parsed.base === "string" ? parsed.base : undefined;
  const topName = stem !== null && typeof parsed.name === "string" ? parsed.name : undefined;
  for (const [k, v] of Object.entries(parsed)) {
    if (!looksLikeTheme(v)) continue;
    out.push([typeof v.name === "string" ? v.name : topName ?? k, mk(v, topBase)]);
  }
  return out;
}

function loadThemesFrom(file, stem, themes, errors) {
  if (!fs.existsSync(file)) return;
  try {
    for (const [name, t] of extractThemes(parseToml(fs.readFileSync(file, "utf8")), stem)) themes[name] = { ...t, source: file };
  } catch (e) {
    errors.push({ file, message: e.message });
  }
}

function loadThemeDir(dir, themes, errors) {
  if (!fs.existsSync(dir)) return;
  for (const f of fs.readdirSync(dir).filter((x) => x.endsWith(".theme")).sort()) {
    loadThemesFrom(path.join(dir, f), path.basename(f, ".theme"), themes, errors);
  }
}

function configLoad(p) {
  const errors = [];
  ensureConfigFiles();
  const projectDir = typeof p.projectDir === "string" && p.projectDir ? p.projectDir : null;

  let config = deepMerge(readJson(path.join(FIXTURES, "config.json")), readGlobalSaved(errors));
  if (projectDir) {
    const f = path.join(projectDir, "scrub.toml");
    if (fs.existsSync(f)) {
      try { config = deepMerge(config, parseToml(fs.readFileSync(f, "utf8"))); } catch (e) { errors.push({ file: f, message: e.message }); }
    }
  }

  const themes = {};
  const fixtureThemes = path.join(FIXTURES, "themes.json");
  for (const [name, t] of Object.entries(readJson(fixtureThemes))) themes[name] = { ...t, source: fixtureThemes };
  // Built-in themes (stdlib/themes/*.theme) sit above the fixture entries and below user and project themes, like the real sidecar.
  const stdlibThemes = path.join(REPO, "stdlib", "themes");
  loadThemeDir(stdlibThemes, themes, errors);
  loadThemesFrom(THEMES_TOML, null, themes, errors);
  const themesDirs = [stdlibThemes, path.join(CONFIG_DIR, "themes")];
  const chartsDirs = [path.join(CONFIG_DIR, "charts")];
  if (projectDir) {
    themesDirs.push(path.join(projectDir, "themes"));
    chartsDirs.push(path.join(projectDir, "charts"));
  }
  for (const d of themesDirs) loadThemeDir(d, themes, errors);

  const keybindings = readJson(path.join(FIXTURES, "keybindings.json"));
  if (fs.existsSync(KEYBINDINGS_TOML)) {
    try {
      const kb = parseToml(fs.readFileSync(KEYBINDINGS_TOML, "utf8"));
      for (const b of [...(kb.keybinding ?? []), ...(kb.keybindings ?? [])]) if (isPlainObject(b)) keybindings.push(b);
    } catch (e) { errors.push({ file: KEYBINDINGS_TOML, message: e.message }); }
  }

  return {
    config, themes, keybindings, snippets: {},
    files: { globalToml: GLOBAL_TOML, themesToml: THEMES_TOML, keybindings: KEYBINDINGS_TOML, chartsDirs, themesDirs },
    errors,
  };
}

function configSave(p) {
  if (p.scope !== "global" && p.scope !== "project") throw new RpcError("E_PARAMS", "scope must be 'global' or 'project'");
  if (!isPlainObject(p.patch)) throw new RpcError("E_PARAMS", "patch must be an object");
  ensureDir(CONFIG_DIR);
  if (p.scope === "project") {
    const dir = str(p, "projectDir");
    const file = path.join(dir, "scrub.toml");
    let existing = {};
    if (fs.existsSync(file)) {
      try { existing = parseToml(fs.readFileSync(file, "utf8")); } catch (e) { throw new RpcError("E_CONFIG", `cannot parse ${file}: ${e.message}`); }
    }
    writeAtomic(file, serializeToml(deepMerge(existing, p.patch, { nullDeletes: true })));
    return {};
  }
  const merged = deepMerge(readGlobalSaved(null), p.patch, { nullDeletes: true });
  writeAtomic(SETTINGS_JSON, JSON.stringify(merged, null, 2) + "\n");
  writeAtomic(GLOBAL_TOML, GLOBAL_TOML_HEADER + serializeToml(merged));
  return {};
}

// ---------------------------------------------------------------------------------------------
// diagnose / format
// ---------------------------------------------------------------------------------------------

const KNOWN_ORDER = [
  ...COLUMNS,
  ...FUNCTIONS.flatMap((f) => [f.name, ...f.aliases]),
  ...CONSTANTS.flatMap((c) => [c.name, ...c.aliases]),
  ...RESERVED,
  ...EXTRA_KNOWN,
];
const KNOWN = new Set(KNOWN_ORDER);

// Optimal-string-alignment distance: an adjacent transposition ("clsoe") costs 1.
function editDistance(a, b) {
  const la = a.length;
  const lb = b.length;
  if (Math.abs(la - lb) > 2) return 3;
  const d = Array.from({ length: la + 1 }, () => new Array(lb + 1).fill(0));
  for (let i = 0; i <= la; i++) d[i][0] = i;
  for (let j = 0; j <= lb; j++) d[0][j] = j;
  for (let i = 1; i <= la; i++) {
    for (let j = 1; j <= lb; j++) {
      const cost = a[i - 1] === b[j - 1] ? 0 : 1;
      d[i][j] = Math.min(d[i - 1][j] + 1, d[i][j - 1] + 1, d[i - 1][j - 1] + cost);
      if (i > 1 && j > 1 && a[i - 1] === b[j - 2] && a[i - 2] === b[j - 1]) d[i][j] = Math.min(d[i][j], d[i - 2][j - 2] + 1);
    }
  }
  return d[la][lb];
}

// Blank out string literals (keeping columns) and cut the comment off.
function splitCode(line) {
  let out = "";
  let inStr = false;
  for (let i = 0; i < line.length; i++) {
    const ch = line[i];
    if (inStr) {
      if (ch === "\\") { out += i + 1 < line.length ? "  " : " "; i++; continue; }
      if (ch === '"') inStr = false;
      out += " ";
      continue;
    }
    if (ch === '"') { inStr = true; out += " "; continue; }
    if (ch === "#") return { code: out, comment: line.slice(i + 1), commentIdx: i };
    out += ch;
  }
  return { code: out, comment: null, commentIdx: -1 };
}

const ID = "[A-Za-z_]\\w*";

function collectDefs(code, defined) {
  let m;
  if ((m = new RegExp(`^\\s*define\\s+(${ID})\\s*\\(([^)]*)\\)`).exec(code))) {
    defined.add(m[1]);
    for (const part of m[2].split(",")) {
      const w = part.trim().split(/\s+/).pop();
      if (w && new RegExp(`^${ID}$`).test(w)) defined.add(w);
    }
  }
  if ((m = new RegExp(`^\\s*(?:load|use)\\b.*\\bas\\s+(${ID})`).exec(code))) defined.add(m[1]);
  if ((m = new RegExp(`\\bfor\\s+each\\s+(${ID})\\s+in\\b`).exec(code))) defined.add(m[1]);
  if ((m = new RegExp(`^\\s*record\\s+(${ID})\\s*:`).exec(code))) defined.add(m[1]);
  if ((m = new RegExp(`^\\s*((?:${ID}\\s*,\\s*)*${ID})\\s*[-+*/]?=(?!=)`).exec(code))) {
    for (const w of m[1].split(",")) defined.add(w.trim());
  } else if ((m = new RegExp(`^\\s*(?:!?${ID}|list\\s+of\\s+${ID})\\s+(${ID})\\s*=(?!=)`).exec(code))) {
    defined.add(m[1]);
  }
}

// Which block does this line open (or close)? Used only for the `jmp` placement rule.
function blockEffect(code, stack) {
  const t = code.trim();
  if (!t) return;
  if (/^end\b/.test(t)) stack.pop();
  else if (/^over\b/.test(t)) stack.push("over");
  else if (/^walk\b/.test(t)) stack.push("walk");
  else if (new RegExp(`^(?:${ID}\\s*(?:,\\s*${ID}\\s*)*=\\s*)?branch\\b`).test(t)) stack.push("branch");
  else if (/^when\b/.test(t) && !/\bthen\b/.test(t)) stack.push("when");
  else if (/^(?:repeat|while|for|define|chart)\b/.test(t)) stack.push("block");
}

export function diagnoseText(text) {
  const diags = [];
  const defined = new Set();
  const stack = [];
  const lines = String(text).split(/\r?\n/);
  const push = (line, col, len, severity, code, message, hint) => {
    const d = { line, col, endLine: line, endCol: col + len, severity, code, message };
    if (hint) d.hint = hint;
    diags.push(d);
  };

  lines.forEach((raw, li) => {
    const lineNo = li + 1;
    const mm = /\bERROR\b/.exec(raw);
    if (mm) push(lineNo, mm.index + 1, 5, "error", "E_MOCK", "mock error marker");

    const { code, comment, commentIdx } = splitCode(raw);
    collectDefs(code, defined);

    for (const m of code.matchAll(/(?<![\w.])jmp\b/g)) {
      if (!stack.some((k) => k === "over" || k === "walk" || k === "branch")) {
        push(lineNo, m.index + 1, 3, "error", "E_JMP", "`jmp` can only be used inside an `over` block or a `branch`");
      }
    }

    const isRecord = /^\s*record\b/.test(code);
    for (const m of code.matchAll(new RegExp(`(?<![\\w.])${ID}`, "g"))) {
      const w = m[0];
      if (KNOWN.has(w) || defined.has(w) || w === "ERROR") continue;
      const after = code.slice(m.index + w.length);
      if (/^\s*:/.test(after)) continue; // option and record names
      if (isRecord && /^\s*=(?!=)/.test(after)) continue; // record field names
      const maxDist = w.length >= 5 ? 2 : w.length >= 3 ? 1 : 0;
      if (!maxDist) continue;
      let best = null;
      let bestD = maxDist + 1;
      for (const k of KNOWN_ORDER) {
        if (k.length < 3) continue; // "has" is not a typo of "as"
        const dist = editDistance(w, k);
        if (dist < bestD) { best = k; bestD = dist; }
      }
      if (best) push(lineNo, m.index + 1, w.length, "error", "E_NAME", `unknown name \`${w}\``, `did you mean \`${best}\`?`);
    }

    blockEffect(code, stack);

    if (comment !== null) {
      const t = /\bTODO\b/.exec(comment);
      if (t) {
        const rest = comment.slice(t.index + 4).replace(/^[:\s]+/, "").trim();
        push(lineNo, commentIdx + 1 + t.index + 1, 4, "info", "I_TODO", rest ? `TODO: ${rest}` : "TODO comment");
      }
    }
  });

  diags.sort((a, b) => a.line - b.line || a.col - b.col);
  return diags;
}

export function formatText(text) {
  const lines = String(text).split(/\r?\n/).map((l) => l.replace(/[ \t]+$/, ""));
  const out = [];
  let blanks = 0;
  for (const l of lines) {
    if (l === "") { blanks++; if (blanks <= 2) out.push(l); } else { blanks = 0; out.push(l); }
  }
  while (out.length && out[out.length - 1] === "") out.pop();
  return out.length ? out.join("\n") + "\n" : "";
}

// ---------------------------------------------------------------------------------------------
// run / run.stop
// ---------------------------------------------------------------------------------------------

const runs = new Map();
const compileCache = new Set();

function mulberry32(seed) {
  let a = seed >>> 0;
  return () => {
    a = (a + 0x6d2b79f5) >>> 0;
    let t = a;
    t = Math.imul(t ^ (t >>> 15), t | 1);
    t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}

function runSleep(run, ms) {
  return new Promise((resolve) => {
    run.wake = resolve;
    run.timer = setTimeout(resolve, ms);
  });
}

function finishRun(run, done) {
  if (run.finished) return;
  run.finished = true;
  runs.delete(run.id);
  emit("run.done", { runId: run.id, ...done });
}

// Lines produced by `say "..."` statements; {expr} stays as written.
function sayLines(text) {
  const out = [];
  for (const raw of String(text).split(/\r?\n/)) {
    let line = raw;
    let inStr = false;
    for (let i = 0; i < raw.length; i++) {
      if (raw[i] === "\\" && inStr) { i++; continue; }
      if (raw[i] === '"') inStr = !inStr;
      else if (raw[i] === "#" && !inStr) { line = raw.slice(0, i); break; }
    }
    const m = /(?:^|[\s;(])say\s+("(?:[^"\\]|\\.)*")/.exec(line);
    if (m) out.push(m[1].slice(1, -1).replace(/\\(.)/g, (_, c) => (c === "n" ? "\n" : c === "t" ? "\t" : c)));
  }
  return out;
}

const iso = (ms) => new Date(ms).toISOString();

function writeRunOutputs(runId) {
  const dir = path.join(CACHE_DIR, "run", runId.replace(/[^\w.-]/g, "_"));
  fs.rmSync(dir, { recursive: true, force: true });
  ensureDir(dir);
  const rnd = mulberry32(42);

  // table
  const t0 = Date.UTC(2024, 2, 15, 9, 30);
  const columns = [
    { name: "time", dtype: "time" }, { name: "side", dtype: "text" }, { name: "qty", dtype: "int" },
    { name: "entry", dtype: "float" }, { name: "exit", dtype: "float" }, { name: "pnl", dtype: "float" }, { name: "win", dtype: "bool" },
  ];
  const rows = [];
  let px = 18000;
  for (let i = 0; i < 50; i++) {
    px += (rnd() - 0.5) * 40;
    const side = rnd() < 0.5 ? "long" : "short";
    const entry = Math.round(px * 4) / 4;
    const exit = Math.round((entry + (rnd() - 0.45) * 30) * 4) / 4;
    const qty = 1 + Math.floor(rnd() * 3);
    const pnl = Math.round((side === "long" ? exit - entry : entry - exit) * qty * 20 * 100) / 100;
    rows.push([iso(t0 + i * 5 * 60000), side, qty, entry, exit, pnl, pnl > 0]);
  }
  const tableFile = path.join(dir, "1.table.json");
  fs.writeFileSync(tableFile, JSON.stringify({ title: "trades", rows_total: rows.length, columns, rows }));

  // plot: candles of a random-walk equity curve; columns are raw little-endian arrays
  const plotDir = ensureDir(path.join(dir, "2.plot"));
  const N = 60;
  const cols = { time: new BigInt64Array(N), open: new Float64Array(N), high: new Float64Array(N), low: new Float64Array(N), close: new Float64Array(N) };
  let eq = 100000;
  for (let i = 0; i < N; i++) {
    const o = eq;
    const c = o + (rnd() - 0.48) * 400;
    cols.time[i] = BigInt(t0 + i * 86400000) * 1000000n;
    cols.open[i] = o;
    cols.close[i] = c;
    cols.high[i] = Math.max(o, c) + rnd() * 150;
    cols.low[i] = Math.min(o, c) - rnd() * 150;
    eq = c;
  }
  const colMeta = {};
  for (const [name, arr] of Object.entries(cols)) {
    fs.writeFileSync(path.join(plotDir, `${name}.col`), Buffer.from(arr.buffer));
    colMeta[name] = { dtype: name === "time" ? "time" : "f64", file: `${name}.col` };
  }
  const plotFile = path.join(plotDir, "plot.json");
  fs.writeFileSync(plotFile, JSON.stringify({
    type: "candles", title: "Equity", options: {}, layers: [{ type: "candles", columns: colMeta, options: {} }], rows: N,
  }));

  return [
    { kind: "table", title: "trades", file: tableFile, rows: rows.length, cols: columns.length },
    { kind: "plot", title: "Equity", file: plotFile },
    { kind: "value", name: "total", text: "42.5" },
  ];
}

async function runJob(run, p) {
  const text = String(p.text ?? "");
  const ev = (event, params) => emit(event, { runId: run.id, ...params });
  const wait = async (ms) => { await runSleep(run, ms); return !run.aborted; };

  ev("run.progress", { phase: "compiling", message: "compiling (mock)" });
  if (!(await wait(25))) return;

  const diags = diagnoseText(text);
  if (diags.length) ev("run.diagnostic", { diagnostics: diags });
  if (diags.some((d) => d.severity === "error")) {
    finishRun(run, { ok: false, exitCode: 1, ms: { compile: 12, run: 0, total: 12 }, cache: { compile: "none", data: "none" }, error: "compile failed" });
    return;
  }
  const hash = crypto.createHash("sha1").update(text).digest("hex");
  const compile = compileCache.has(hash) ? "hit" : "miss";
  compileCache.add(hash);

  ev("run.progress", { phase: "loading", message: "loading data (mock)" });
  if (!(await wait(30))) return;
  ev("run.progress", { phase: "running" });

  const chunks = [`[mock] running ${p.path ? baseName(p.path) : p.mode === "cell" ? "cell" : "untitled"}\n`, ...sayLines(text).map((l) => l + "\n")];
  for (const c of chunks) {
    if (!(await wait(60))) return;
    ev("run.stdout", { text: c });
  }
  if (/\bwarn/.test(text)) {
    if (!(await wait(60))) return;
    ev("run.stderr", { text: "[mock] warning: something looks suspicious\n" });
  }
  if (/\b(?:show|plot|record)\b/.test(text)) {
    const outputs = writeRunOutputs(run.id);
    for (const output of outputs) {
      if (!(await wait(60))) return;
      ev("run.output", { output });
    }
  }
  if (!(await wait(20))) return;
  finishRun(run, { ok: true, exitCode: 0, ms: { compile: 12, run: 34, total: 46 }, cache: { compile, data: "none" } });
}

function startRun(p) {
  const runId = str(p, "runId");
  if (runs.has(runId)) throw new RpcError("E_RUN", `run ${runId} is already active`);
  const run = { id: runId, aborted: false, finished: false, timer: null, wake: null, startedAt: Date.now() };
  runs.set(runId, run);
  // Timer, not microtask: the {accepted:true} response must be on the wire before the first event.
  setTimeout(() => {
    runJob(run, p).catch((e) => {
      emit("run.stderr", { runId, text: `[mock] internal error: ${e.message}\n` });
      finishRun(run, { ok: false, exitCode: 1, ms: { compile: 0, run: 0, total: 0 }, cache: { compile: "none", data: "none" }, error: e.message });
    });
  }, 5);
  return { accepted: true };
}

function stopRun(p) {
  const run = runs.get(str(p, "runId"));
  if (!run || run.finished) return {};
  run.aborted = true;
  clearTimeout(run.timer);
  run.wake?.();
  const elapsed = Date.now() - run.startedAt;
  finishRun(run, {
    ok: false, exitCode: 130, ms: { compile: 0, run: elapsed, total: elapsed }, cache: { compile: "none", data: "none" }, error: "stopped",
  });
  return {};
}

// ---------------------------------------------------------------------------------------------
// data.* (CSV excerpt, mapping, schema)
// ---------------------------------------------------------------------------------------------

const SAMPLE_BYTES = 1 << 20;
const COUNT_EXACT_LIMIT = 5 * 1024 * 1024; // excerpt.rowsTotal is null above this
const COUNT_ESTIMATE_LIMIT = 64 * 1024 * 1024; // schema.rows is estimated above this
const INFER_MAX_ROWS = 2000;
const DELIMS = [",", ";", "\t", "|"];

const INT_RE = /^[+-]?\d+$/;
const FLOAT_RE = /^[+-]?(?:\d+\.?\d*|\.\d+)(?:[eE][+-]?\d+)?$/;
const BOOL_RE = /^(?:true|false)$/i;
const TIME_RE = /^(\d{4})-(\d{2})-(\d{2})(?:[T ](\d{2}):(\d{2})(?::(\d{2})(?:\.(\d{1,9}))?)?)?\s*(Z|[+-]\d{2}(?::?\d{2})?)?$/;
const DEFAULT_NULLS = ["", "NA", "N/A", "null", "NaN", "-"];
const IDENT_RE = /^[A-Za-z_][A-Za-z0-9_]*$/;
const RESERVED_SET = new Set(RESERVED);

function readSample(file) {
  let fd;
  try { fd = fs.openSync(file, "r"); } catch (e) { throw new RpcError("E_IO", `cannot open ${file}: ${e.code || e.message}`); }
  try {
    const st = fs.fstatSync(fd);
    if (!st.isFile()) throw new RpcError("E_IO", `not a file: ${file}`);
    const len = Math.min(st.size, SAMPLE_BYTES);
    const buf = Buffer.alloc(len);
    const got = fs.readSync(fd, buf, 0, len, 0);
    let text = buf.toString("utf8", 0, got);
    const truncated = st.size > SAMPLE_BYTES;
    if (truncated) {
      const cut = text.lastIndexOf("\n");
      if (cut > 0) text = text.slice(0, cut + 1);
    }
    if (text.charCodeAt(0) === 0xfeff) text = text.slice(1);
    return { text, size: st.size, truncated };
  } finally {
    fs.closeSync(fd);
  }
}

function countNewlines(file, size) {
  const fd = fs.openSync(file, "r");
  const buf = Buffer.alloc(1 << 20);
  let n = 0;
  let last = 10;
  let pos = 0;
  try {
    for (;;) {
      const got = fs.readSync(fd, buf, 0, buf.length, pos);
      if (!got) break;
      for (let i = 0; i < got; i++) if (buf[i] === 10) n++;
      last = buf[got - 1];
      pos += got;
    }
  } finally {
    fs.closeSync(fd);
  }
  return size > 0 && last !== 10 ? n + 1 : n;
}

function countOutsideQuotes(line, ch, quote) {
  let inQ = false;
  let n = 0;
  for (const c of line) {
    if (c === quote) inQ = !inQ;
    else if (!inQ && c === ch) n++;
  }
  return n;
}

function sniffDelimiter(text, quote) {
  const lines = text.split(/\r?\n/).filter((l) => l.trim() && !l.startsWith("#")).slice(0, 10);
  let best = ",";
  let bestScore = -1;
  for (const d of DELIMS) {
    const counts = lines.map((l) => countOutsideQuotes(l, d, quote));
    if (!counts.length) continue;
    const consistent = counts.every((c) => c === counts[0] && c > 0);
    const score = (consistent ? 1000 : 0) + Math.min(...counts) * 10 + counts.reduce((a, b) => a + b, 0) / counts.length;
    if (score > bestScore && counts.some((c) => c > 0)) { best = d; bestScore = score; }
  }
  return best;
}

function parseCsvRecords(text, delim, quote, maxRecords, commentPrefix) {
  const out = [];
  let field = "";
  let row = [];
  let inQ = false;
  let lineStart = true;
  const n = text.length;
  for (let i = 0; i < n && out.length < maxRecords; i++) {
    const ch = text[i];
    if (lineStart && !inQ && commentPrefix && text.startsWith(commentPrefix, i)) {
      const nl = text.indexOf("\n", i);
      i = nl < 0 ? n : nl;
      continue;
    }
    lineStart = false;
    if (inQ) {
      if (ch === quote) {
        if (text[i + 1] === quote) { field += quote; i++; } else inQ = false;
      } else field += ch;
    } else if (ch === quote && field === "") inQ = true;
    else if (ch === delim) { row.push(field); field = ""; }
    else if (ch === "\n" || ch === "\r") {
      if (ch === "\r" && text[i + 1] === "\n") i++;
      row.push(field);
      field = "";
      if (!(row.length === 1 && row[0] === "")) out.push(row);
      row = [];
      lineStart = true;
    } else field += ch;
  }
  if (out.length < maxRecords && (field !== "" || row.length)) { row.push(field); out.push(row); }
  return out;
}

const isNumeric = (s) => FLOAT_RE.test(s.trim());

function normalizeName(label) {
  const s = label.trim().toLowerCase().replace(/[^a-z0-9]+/g, "_").replace(/^_+|_+$/g, "");
  return s === "" || /^\d/.test(s) ? `c_${s}` : s;
}

function loadMap(p) {
  const warnings = [];
  let text = null;
  if (typeof p.mapText === "string") text = p.mapText;
  else if (typeof p.mapPath === "string" && p.mapPath) {
    try { text = fs.readFileSync(p.mapPath, "utf8"); } catch (e) { warnings.push(`cannot read mapping ${p.mapPath}: ${e.code || e.message}`); }
  }
  if (text === null) return { map: null, warnings };
  try {
    return { map: parseToml(text), warnings };
  } catch (e) {
    warnings.push(`mapping not applied: ${e.message}`);
    return { map: null, warnings };
  }
}

const parquetSource = () => {
  const labels = ["ts_event", "price", "size"];
  const rnd = mulberry32(7);
  const t0 = Date.UTC(2024, 2, 15, 13, 30);
  const rawRows = [];
  for (let i = 0; i < 100; i++) {
    const ms = new Date(t0 + i * 250).toISOString().replace("T", " ").replace("Z", "");
    rawRows.push([`${ms}000000`, (18000 + Math.round(rnd() * 400) / 4).toFixed(2), String(1 + Math.floor(rnd() * 20))]);
  }
  return { kind: "parquet", header: true, delimiter: ",", labels, rawRows, rowsTotal: 1000000, rowsCount: 1000000, size: 0 };
};

function csvSource(file, map, wantCount) {
  const { text, size } = readSample(file);
  const f = isPlainObject(map?.file) ? map.file : {};
  const quote = typeof f.quote === "string" && f.quote.length === 1 ? f.quote : '"';
  let delimiter = ",";
  if (typeof f.delimiter === "string" && f.delimiter !== "auto" && f.delimiter.length) delimiter = f.delimiter === "\\t" ? "\t" : f.delimiter[0];
  else delimiter = sniffDelimiter(text, quote);
  const comment = typeof f.comment === "string" ? f.comment : "";
  const skip = Number.isInteger(f.skip_rows) && f.skip_rows > 0 ? f.skip_rows : 0;
  const recs = parseCsvRecords(text, delimiter, quote, INFER_MAX_ROWS + 2 + skip, comment).slice(skip);
  let header;
  if (f.header === true || f.header === false) header = f.header;
  else header = recs.length > 0 && recs[0].every((c) => !isNumeric(c) && !TIME_RE.test(c.trim()));
  const dataRecs = recs.slice(header ? 1 : 0);
  let ncols = header && recs.length ? recs[0].length : 0;
  for (const r of recs.slice(0, 200)) ncols = Math.max(ncols, r.length);
  const labels = header && recs.length ? Array.from({ length: ncols }, (_, i) => recs[0][i] ?? "") : Array.from({ length: ncols }, () => "");

  let rowsTotal = null;
  let rowsCount = null;
  const overhead = (header ? 1 : 0) + skip;
  if (size < COUNT_EXACT_LIMIT) rowsTotal = Math.max(0, countNewlines(file, size) - overhead);
  if (rowsTotal !== null) rowsCount = rowsTotal;
  else if (wantCount) {
    if (size <= COUNT_ESTIMATE_LIMIT) rowsCount = Math.max(0, countNewlines(file, size) - overhead);
    else {
      const avg = Math.max(1, Buffer.byteLength(text) / Math.max(1, recs.length));
      rowsCount = Math.round(size / avg);
    }
  }
  return { kind: "csv", header, delimiter, labels, rawRows: dataRecs, rowsTotal, rowsCount, size, nulls: Array.isArray(f.null_values) ? f.null_values.map(String) : DEFAULT_NULLS, decimal: f.decimal === "," ? "," : "." };
}

// strptime-style parser for the few tokens the docs list; returns epoch ms (+ ns fraction) or null.
function parseWithFormat(value, format) {
  const names = ["jan", "feb", "mar", "apr", "may", "jun", "jul", "aug", "sep", "oct", "nov", "dec"];
  const full = ["january", "february", "march", "april", "may", "june", "july", "august", "september", "october", "november", "december"];
  const order = [];
  const re = format.replace(/[.*+?^${}()|[\]\\]/g, "\\$&").replace(/%([YmdHMSfybBpszQ%])/g, (_, t) => {
    order.push(t);
    return { Y: "(\\d{4})", m: "(\\d{1,2})", d: "(\\d{1,2})", H: "(\\d{1,2})", M: "(\\d{1,2})", S: "(\\d{1,2})", f: "(\\d{1,9})", y: "(\\d{2})", b: "([A-Za-z]{3})", B: "([A-Za-z]+)", p: "([AaPp][Mm])", s: "(\\d+)", z: "([+-]\\d{2}:?\\d{2}|Z)", Q: "(\\d+)", "%": "()" }[t];
  });
  const m = new RegExp(`^\\s*${re}\\s*$`).exec(value);
  if (!m) return null;
  const f = { Y: 1970, m: 1, d: 1, H: 0, M: 0, S: 0, frac: "", off: 0 };
  let pm = null;
  for (let k = 0; k < order.length; k++) {
    const v = m[k + 1];
    switch (order[k]) {
      case "Y": f.Y = +v; break;
      case "y": f.Y = 2000 + +v; break;
      case "m": f.m = +v; break;
      case "d": f.d = +v; break;
      case "H": f.H = +v; break;
      case "M": f.M = +v; break;
      case "S": f.S = +v; break;
      case "f": f.frac = v; break;
      case "b": f.m = names.indexOf(v.toLowerCase()) + 1; break;
      case "B": f.m = full.indexOf(v.toLowerCase()) + 1; break;
      case "p": pm = v.toLowerCase() === "pm"; break;
      case "s": return { ms: +v * 1000, frac: "" };
      case "Q": return { ms: +v, frac: "" };
      case "z": f.off = v === "Z" ? 0 : (v[0] === "-" ? -1 : 1) * (+v.slice(1, 3) * 60 + +v.slice(-2)); break;
      default: break;
    }
  }
  if (pm !== null) f.H = (f.H % 12) + (pm ? 12 : 0);
  if (f.m < 1) return null;
  return { ms: Date.UTC(f.Y, f.m - 1, f.d, f.H, f.M, f.S) - f.off * 60000, frac: f.frac };
}

function toIsoTime(value, format) {
  let parsed = null;
  const v = value.trim();
  if (format) parsed = parseWithFormat(v, format);
  else {
    const m = TIME_RE.exec(v);
    if (m) {
      const off = !m[8] || m[8] === "Z" ? 0 : (m[8][0] === "-" ? -1 : 1) * (+m[8].slice(1, 3) * 60 + +(m[8].replace(":", "").slice(3, 5) || 0));
      parsed = { ms: Date.UTC(+m[1], +m[2] - 1, +m[3], +(m[4] || 0), +(m[5] || 0), +(m[6] || 0)) - off * 60000, frac: m[7] || "" };
    } else if (INT_RE.test(v)) {
      const x = Number(v);
      const ax = Math.abs(x);
      parsed = { ms: ax < 1e11 ? x * 1000 : ax < 1e14 ? x : ax < 1e17 ? x / 1000 : x / 1e6, frac: "" };
    }
  }
  if (!parsed || Number.isNaN(parsed.ms)) return null;
  const base = new Date(Math.floor(parsed.ms));
  if (Number.isNaN(base.getTime())) return null;
  const s = base.toISOString();
  return parsed.frac.length > 3 ? `${s.slice(0, 19)}.${parsed.frac.padEnd(9, "0")}Z` : s;
}

function inferDtype(values, nulls, decimal) {
  let ints = true, floats = true, bools = true, times = true, any = false;
  for (const raw of values) {
    if (nulls.has(raw)) continue;
    any = true;
    let v = raw.trim();
    if (decimal === ",") v = v.replace(",", ".");
    if (!INT_RE.test(v)) ints = false;
    if (!FLOAT_RE.test(v)) floats = false;
    if (!BOOL_RE.test(v)) bools = false;
    if (!TIME_RE.test(v)) times = false;
    if (!ints && !floats && !bools && !times) return "text";
  }
  if (!any) return "text";
  if (ints) return "int";
  if (floats) return "float";
  if (bools) return "bool";
  if (times) return "time";
  return "text";
}

function convertCell(raw, dtype, nulls, decimal, format) {
  if (raw === undefined || nulls.has(raw)) return null;
  switch (dtype) {
    case "int": { const n = Number(raw.trim()); return Number.isNaN(n) ? null : n; }
    case "float": { const n = Number((decimal === "," ? raw.replace(",", ".") : raw).trim()); return Number.isNaN(n) ? null : n; }
    case "bool": return /^true$/i.test(raw.trim()) ? true : /^false$/i.test(raw.trim()) ? false : null;
    case "time": return toIsoTime(raw, format);
    default: return raw;
  }
}

// FORMATS.md section 3: custom names from [columns], auto names via normalization, dtype inference.
function buildMapped(src, map, nRows, warnings) {
  const ncols = src.labels.length;
  const hasMap = isPlainObject(map?.columns) && Object.keys(map.columns).length > 0;
  const entries = [];
  if (hasMap) {
    for (const [k, v] of Object.entries(map.columns)) {
      if (typeof v === "string") entries.push({ source: k, name: v, used: false });
      else if (isPlainObject(v)) {
        if (v.source === undefined) warnings.push(`mapping '${k}' has no source`);
        else entries.push({ source: v.source, name: k, type: v.type, format: v.format, used: false });
      }
    }
  }
  const matchEntry = (i, label) => {
    const byName = src.header ? entries.find((e) => typeof e.source === "string" && e.source === label) : undefined;
    return byName ?? entries.find((e) => (typeof e.source === "number" ? e.source === i : /^\d+$/.test(String(e.source)) && Number(e.source) === i));
  };

  const cols = Array.from({ length: ncols }, (_, i) => ({ index: i, label: src.labels[i], entry: matchEntry(i, src.labels[i]) }));
  const taken = new Set();
  for (const c of cols) {
    if (!c.entry) continue;
    c.entry.used = true;
    const nm = c.entry.name;
    if (!IDENT_RE.test(nm)) {
      warnings.push(`custom name '${nm}' for column ${c.index} is not a valid identifier; using the auto name`);
      c.entry = undefined;
    } else if (taken.has(nm)) {
      warnings.push(`custom name '${nm}' is used twice; column ${c.index} gets an auto name`);
      c.entry = undefined;
    } else {
      // FORMATS.md forbids reserved custom names yet its own examples use `clock` and `when`: warn, still apply.
      if (RESERVED_SET.has(nm) && nm !== "clock") warnings.push(`custom name '${nm}' for column ${c.index} is a reserved word`);
      c.name = nm;
      taken.add(nm);
    }
  }
  for (const c of cols) {
    if (c.name) continue;
    let nm;
    if (!src.header) nm = `c${c.index}`;
    else {
      const base = normalizeName(c.label);
      nm = base;
      for (let k = 2; taken.has(nm); k++) nm = `${base}_${k}`;
      if (RESERVED_SET.has(nm)) nm += "_";
    }
    taken.add(nm);
    c.name = nm;
    if (hasMap) warnings.push(`column ${c.index} '${c.label}' unmapped, auto-named '${nm}'`);
  }
  for (const e of entries) if (!e.used) warnings.push(`mapping for '${e.source}' matches no column`);

  const keep = map?.options?.keep_unmapped === false ? cols.filter((c) => c.entry) : cols;
  const nulls = new Set(src.nulls ?? DEFAULT_NULLS);
  const decimal = src.decimal ?? ".";
  const sample = src.rawRows.slice(0, INFER_MAX_ROWS);
  const columns = keep.map((c) => {
    const forced = c.entry?.type;
    const dtype = ["int", "float", "bool", "text", "time"].includes(forced) ? forced : inferDtype(sample.map((r) => r[c.index] ?? ""), nulls, decimal);
    c.dtype = dtype;
    return { index: c.index, source: src.header ? c.label : String(c.index), name: c.name, dtype, mappedBy: c.entry ? "map" : "auto" };
  });
  const rows = src.rawRows.slice(0, nRows).map((r) => keep.map((c) => convertCell(r[c.index], c.dtype, nulls, decimal, c.entry?.format)));
  return { columns, rows };
}

function buildExcerpt(p, wantCount) {
  const file = str(p, "path");
  const nRows = Number.isInteger(p.rows) ? Math.min(1000, Math.max(1, p.rows)) : 40;
  const { map, warnings } = loadMap(p);
  const src = /\.parquet$/i.test(file) ? parquetSource() : csvSource(file, map, wantCount);
  if (src.labels.length === 0) warnings.push("file has no columns");
  const mapped = buildMapped(src, map, nRows, warnings);
  return { src, mapped, warnings, nRows };
}

function dataExcerpt(p) {
  const { src, mapped, warnings, nRows } = buildExcerpt(p, false);
  return {
    kind: src.kind,
    rowsTotal: src.rowsTotal,
    raw: {
      header: src.header,
      delimiter: src.delimiter,
      columns: src.labels.map((label, index) => ({ index, label: src.header ? label : "" })),
      rows: src.rawRows.slice(0, nRows).map((r) => src.labels.map((_, i) => r[i] ?? "")),
    },
    mapped,
    warnings,
  };
}

function dataSchema(p) {
  const { src, mapped } = buildExcerpt(p, true);
  return { rows: src.rowsCount ?? 0, columns: mapped.columns.map((c) => ({ name: c.name, dtype: c.dtype, source: c.source })) };
}

function dataMapDraft(p) {
  const file = str(p, "path");
  const { src, mapped } = buildExcerpt({ path: file, rows: 1 }, false);
  const lines = [
    `# Column mapping for ${baseName(file)}. Uncomment a line to rename that column.`,
    "version = 1",
    "",
    "[file]",
    'header = "auto"',
    'delimiter = "auto"',
    'tz = "UTC"',
    "",
    "[columns]",
  ];
  for (const c of mapped.columns) {
    const key = src.header ? JSON.stringify(c.source) : String(c.index);
    lines.push(`# ${key} = ${JSON.stringify(c.name)}    # ${c.dtype}`);
  }
  lines.push("", "[options]", "keep_unmapped = true", "");
  return { text: lines.join("\n") };
}

// ---------------------------------------------------------------------------------------------
// catalog.export / chart.types
// ---------------------------------------------------------------------------------------------

function catalogExport() {
  const catalog = {
    version: 1,
    functions: FUNCTIONS,
    constants: CONSTANTS,
    keywords: KEYWORDS,
    pages: PAGES.map((pg) => ({ id: pg.id, title: pg.title, path: path.join(REPO, "docs", "user", pg.file), headings: pg.headings })),
  };
  ensureDir(CACHE_DIR);
  const file = path.join(CACHE_DIR, "catalog.json");
  writeAtomic(file, JSON.stringify(catalog, null, 2));
  return { path: file, functions: catalog.functions.length, constants: catalog.constants.length };
}

const BUILTIN_CHARTS = [
  ["candles", "Candles", ["time", "open", "high", "low", "close"]],
  ["line", "Line", ["x", "y"]],
  ["bars", "Bars", ["x", "y"]],
  ["scatter", "Scatter", ["x", "y"]],
  ["area", "Area", ["x", "y"]],
  ["histogram", "Histogram", ["values"]],
  ["heatmap", "Heatmap", ["x", "y", "z"]],
];

function scanChartDir(dir, into) {
  if (!fs.existsSync(dir)) return;
  for (const f of fs.readdirSync(dir).filter((x) => x.endsWith(".chart")).sort()) {
    const file = path.join(dir, f);
    let title;
    let takes = [];
    for (const rawLine of fs.readFileSync(file, "utf8").split(/\r?\n/)) {
      const { code } = splitCode(rawLine);
      const t = /^\s*takes\s+(.+)$/.exec(code);
      if (t) takes = t[1].split(",").map((s) => s.trim()).filter(Boolean);
      const ti = /^\s*title\s+"([^"]*)"/.exec(rawLine);
      if (ti) title = ti[1];
    }
    const name = path.basename(f, ".chart");
    into.set(name, { name, path: file, takes, builtin: false, ...(title ? { title } : {}) });
  }
}

function chartTypes(p) {
  const types = new Map(BUILTIN_CHARTS.map(([name, title, takes]) => [name, { name, path: path.join(REPO, "stdlib", "charts", `${name}.chart`), takes, builtin: true, title }]));
  scanChartDir(path.join(CONFIG_DIR, "charts"), types);
  if (typeof p.projectDir === "string" && p.projectDir) scanChartDir(path.join(p.projectDir, "charts"), types);
  return { types: [...types.values()] };
}

// ---------------------------------------------------------------------------------------------
// pty.*  (no real pty: pipes plus a tiny line discipline)
// ---------------------------------------------------------------------------------------------

const ptys = new Map();

function defaultShell() {
  if (process.platform === "win32") {
    for (const pf of [process.env.ProgramFiles, process.env["ProgramFiles(x86)"], "C:\\Program Files"].filter(Boolean)) {
      const bash = path.join(pf, "Git", "bin", "bash.exe");
      if (fs.existsSync(bash)) return bash;
    }
    const ps = path.join(process.env.SystemRoot || "C:\\Windows", "System32", "WindowsPowerShell", "v1.0", "powershell.exe");
    if (fs.existsSync(ps)) return ps;
    return process.env.ComSpec || "cmd.exe";
  }
  return process.env.SHELL || "/bin/sh";
}

function shellArgs(cmd) {
  const b = path.basename(cmd).toLowerCase().replace(/\.exe$/, "");
  if (b === "bash") return ["--noprofile", "--norc", "-i"];
  if (b === "powershell" || b === "pwsh") return ["-NoLogo", "-NoProfile", "-Command", "-"];
  if (b === "cmd") return [];
  if (b === "zsh") return ["-f", "-i"];
  return ["-i"];
}

function killTree(child) {
  if (!child || child.exitCode !== null || child.signalCode !== null) return;
  if (process.platform === "win32") {
    try { spawnSync("taskkill", ["/pid", String(child.pid), "/T", "/F"], { stdio: "ignore", windowsHide: true }); } catch { /* already gone */ }
  } else {
    // The shell leads its own process group (detached spawn), so this reaches its jobs too.
    try { process.kill(-child.pid, "SIGKILL"); } catch { try { child.kill("SIGKILL"); } catch { /* already gone */ } }
  }
}

// Git Bash (MSYS) jobs are not reachable through taskkill /T: the exec'd child is reparented to a dead process.
// Ask MSYS itself to SIGINT the process group of each direct child of the shell instead.
function interruptMsysJob(entry) {
  return new Promise((resolve) => {
    const script = `ps -W | awk -v w=${entry.child.pid} '$4==w {s=$1} {pp[NR]=$2; pg[NR]=$3} END {for (i in pp) if (s != "" && pp[i]==s && pg[i]!=0) print pg[i]}' | sort -u | { n=0; while read g; do kill -INT -- -$g 2>/dev/null && n=$((n+1)); done; echo $n; }`;
    let out = "";
    let helper;
    try { helper = spawn(entry.cmd, ["--noprofile", "--norc", "-c", script], { stdio: ["ignore", "pipe", "ignore"], windowsHide: true }); } catch { resolve(false); return; }
    const timer = setTimeout(() => { helper.kill(); resolve(false); }, 3000);
    helper.stdout.on("data", (b) => { out += b; });
    helper.on("error", () => { clearTimeout(timer); resolve(false); });
    helper.on("close", () => { clearTimeout(timer); resolve(Number(out.trim()) > 0); });
  });
}

function ptyEmit(entry, data) {
  if (!data) return;
  if (!entry.ready) entry.queue.push(data);
  else emit("pty.data", { id: entry.id, data });
}

function spawnPtyChild(entry) {
  return new Promise((resolve, reject) => {
    let child;
    try {
      child = spawn(entry.cmd, entry.args, {
        cwd: entry.cwd,
        env: { ...process.env, TERM: "xterm-256color", COLUMNS: String(entry.cols), LINES: String(entry.rows) },
        stdio: ["pipe", "pipe", "pipe"],
        windowsHide: true,
        detached: process.platform !== "win32", // own process group: lets Ctrl+C and kill reach the shell's jobs
      });
    } catch (e) { reject(e); return; }
    child.once("error", reject);
    child.once("spawn", () => {
      child.removeListener("error", reject);
      child.on("error", (e) => log("warn", `pty ${entry.id}: ${e.message}`));
      child.stdin.on("error", () => { /* shell went away */ });
      for (const stream of [child.stdout, child.stderr]) {
        const dec = new StringDecoder("utf8");
        stream.on("data", (b) => {
          entry.lastOutputAt = Date.now();
          // bash -i on a pipe complains about job control on every start; hide that noise.
          const text = dec.write(b).replace(/^bash: (?:cannot set terminal process group[^\n]*|no job control in this shell)\r?\n/gm, "");
          ptyEmit(entry, text.replace(/\r?\n/g, "\r\n"));
        });
      }
      child.once("close", (code, signal) => {
        if (entry.child !== child) return; // replaced by a respawn
        ptys.delete(entry.id);
        emit("pty.exit", { id: entry.id, code: code ?? (signal ? -1 : 0) });
      });
      resolve(child);
    });
  });
}

async function ptyOpen(p) {
  const id = str(p, "id");
  if (ptys.has(id)) throw new RpcError("E_PTY", `pty ${id} is already open`);
  const want = typeof p.shell === "string" && p.shell && p.shell !== "auto" ? p.shell : null;
  const cmd = want ?? defaultShell();
  if (want && /[\\/]/.test(want) && !fs.existsSync(want)) throw new RpcError("E_PTY", `shell not found: ${want}`);
  const cwd = typeof p.cwd === "string" && fs.existsSync(p.cwd) && fs.statSync(p.cwd).isDirectory() ? p.cwd : os.homedir();
  const entry = {
    id, cmd, args: shellArgs(cmd), cwd, cols: p.cols | 0 || 80, rows: p.rows | 0 || 24,
    child: null, pending: [], ready: false, queue: [], lastEnterAt: 0, lastOutputAt: 0,
  };
  try {
    entry.child = await spawnPtyChild(entry);
  } catch (e) {
    throw new RpcError("E_PTY", `cannot start shell ${cmd}: ${e.message}`);
  }
  ptys.set(id, entry);
  // Hold output until the response has gone out so the UI never sees data for an unopened pty.
  setImmediate(() => {
    entry.ready = true;
    emit("pty.data", { id, data: `[mock pty] ${cmd}\r\n` });
    for (const chunk of entry.queue.splice(0)) emit("pty.data", { id, data: chunk });
  });
  return { pid: entry.child.pid, shell: cmd };
}

async function ptyRestart(entry) {
  const old = entry.child;
  try {
    entry.child = await spawnPtyChild(entry);
  } catch (e) {
    log("error", `pty ${entry.id}: respawn failed: ${e.message}`);
    ptys.delete(entry.id);
    emit("pty.exit", { id: entry.id, code: 1 });
    return;
  }
  killTree(old);
  entry.pending = [];
}

function ptyEnter(entry) {
  ptyEmit(entry, "\r\n");
  const line = entry.pending.join("");
  entry.pending = [];
  entry.lastEnterAt = Date.now();
  ptySend(entry, line + "\n");
}

function ptyCtrlC(entry) {
  ptyEmit(entry, "^C\r\n");
  const hadText = entry.pending.length > 0;
  entry.pending = [];
  if (hadText) { entry.child.stdin.write("\n"); return; } // just a fresh prompt
  if (process.platform !== "win32") {
    // Interactive shells survive SIGINT; the group signal also interrupts the foreground job.
    try { process.kill(-entry.child.pid, "SIGINT"); } catch { /* already gone */ }
    return;
  }
  // Windows has no pty to signal through. If a command was started recently and has not gone quiet, interrupt it
  // (Git Bash) or replace the whole shell (others); an idle shell only gets a newline for a fresh prompt.
  const busy = entry.lastEnterAt > 0 && (entry.lastEnterAt > entry.lastOutputAt || Date.now() - entry.lastOutputAt < 1000);
  if (!busy) { entry.child.stdin.write("\n"); return; }
  const child = entry.child;
  const isBash = /^bash(\.exe)?$/i.test(path.basename(entry.cmd));
  // Input typed while the job is being interrupted (or the shell replaced) is held back, not lost to the old shell.
  const job = (isBash ? interruptMsysJob(entry) : Promise.resolve(false)).then(async (ok) => {
    if (!ok && entry.child === child && ptys.get(entry.id) === entry) await ptyRestart(entry);
  });
  entry.hold = job;
  job.then(() => { if (entry.hold === job) entry.hold = null; });
}

function ptySend(entry, text) {
  const hold = entry.hold;
  if (!hold) { entry.child.stdin.write(text); return; }
  hold.then(() => { if (ptys.get(entry.id) === entry) entry.child.stdin.write(text); });
}

function ptyInput(entry, data) {
  const chars = Array.from(String(data));
  for (let k = 0; k < chars.length; k++) {
    const ch = chars[k];
    if (ch === "\r") { if (chars[k + 1] === "\n") k++; ptyEnter(entry); }
    else if (ch === "\n") ptyEnter(entry);
    else if (ch === "\x7f" || ch === "\b") {
      if (entry.pending.length) { entry.pending.pop(); ptyEmit(entry, "\b \b"); }
    } else if (ch === "\x03") ptyCtrlC(entry);
    else if (ch === "\x04") { if (!entry.pending.length) entry.child.stdin.end(); }
    else if (ch === "\x1b") {
      if (chars[k + 1] === "[") {
        k += 2;
        while (k < chars.length && !(chars[k] >= "@" && chars[k] <= "~")) k++;
      } else if (chars[k + 1] === "O") k += 2;
    } else if (ch >= " ") { entry.pending.push(ch); ptyEmit(entry, ch); }
  }
}

function ptyClose(p) {
  const entry = ptys.get(p.id);
  if (!entry) return {};
  killTree(entry.child); // the child's close handler emits pty.exit and removes the entry
  return {};
}

// ---------------------------------------------------------------------------------------------
// toolchain.*, session.*, file.watch
// ---------------------------------------------------------------------------------------------

async function toolchainInstall() {
  const phases = [["download", 6, 80_000_000], ["extract", 3, 1200], ["verify", 1, 1]];
  for (const [phase, steps, total] of phases) {
    for (let s = 1; s <= steps; s++) {
      await sleepMs(phase === "download" ? 60 : phase === "extract" ? 40 : 60);
      emit("toolchain.progress", { phase, done: Math.round((total * s) / steps), total });
    }
  }
  return { path: MOCK_TOOLCHAIN.path };
}

const watchers = new Map();
const watchTimers = new Map();

function watchPaths(p) {
  if (!Array.isArray(p.paths)) throw new RpcError("E_PARAMS", "paths must be an array");
  for (const raw of p.paths) {
    if (typeof raw !== "string" || watchers.has(raw)) continue;
    let isDir;
    try { isDir = fs.statSync(raw).isDirectory(); } catch { log("warn", `file.watch: cannot watch ${raw}`); continue; }
    const onEvent = (_type, filename) => {
      const abs = isDir && filename ? path.join(raw, filename.toString()) : raw;
      if (isDir && /(^|[\\/])(node_modules|\.git)([\\/]|$)/.test(path.relative(raw, abs))) return;
      clearTimeout(watchTimers.get(abs));
      watchTimers.set(abs, setTimeout(() => { watchTimers.delete(abs); emit("file.changed", { path: abs }); }, 150));
    };
    let w;
    try { w = fs.watch(raw, { recursive: isDir }, onEvent); } catch { try { w = fs.watch(raw, onEvent); } catch (e) { log("warn", `file.watch: ${raw}: ${e.message}`); continue; } }
    w.on("error", (e) => { log("warn", `file.watch: ${raw}: ${e.message}`); w.close(); watchers.delete(raw); });
    watchers.set(raw, w);
  }
  return {};
}

// ---------------------------------------------------------------------------------------------
// Method table
// ---------------------------------------------------------------------------------------------

export const handlers = {
  hello() {
    ensureDir(CONFIG_DIR);
    ensureDir(CACHE_DIR);
    return { version: "0.0.0-mock", platform: process.platform, configDir: CONFIG_DIR, cacheDir: CACHE_DIR, toolchain: { ...MOCK_TOOLCHAIN } };
  },
  "config.load": configLoad,
  "config.save": configSave,
  "config.paths"() {
    ensureConfigFiles();
    ensureDir(CACHE_DIR);
    return { configDir: CONFIG_DIR, cacheDir: CACHE_DIR, globalToml: GLOBAL_TOML, themesToml: THEMES_TOML };
  },
  diagnose(p) {
    if (typeof p.text !== "string") throw new RpcError("E_PARAMS", "missing or invalid param 'text'");
    return { diagnostics: diagnoseText(p.text) };
  },
  format(p) {
    if (typeof p.text !== "string") throw new RpcError("E_PARAMS", "missing or invalid param 'text'");
    return { text: formatText(p.text) };
  },
  run: startRun,
  "run.stop": stopRun,
  "session.reset": () => ({}),
  "session.close": () => ({}),
  "session.vars"() {
    return {
      vars: [
        { name: "x", type: "float", summary: "3.14" },
        { name: "count", type: "int", summary: "42" },
        { name: "label", type: "text", summary: '"hello"' },
        { name: "nq", type: "table", summary: "1000 rows x 6 cols" },
      ],
      datasets: [{ name: "nq", path: path.join(STATE_DIR, "data", "nq_1m.csv"), rows: 1000, cols: 6 }],
    };
  },
  "data.excerpt": dataExcerpt,
  "data.mapDraft": dataMapDraft,
  "data.schema": dataSchema,
  "catalog.export": catalogExport,
  "chart.types": chartTypes,
  "pty.open": ptyOpen,
  "pty.write"(p) {
    const entry = ptys.get(p.id);
    if (entry) ptyInput(entry, p.data ?? "");
    return {};
  },
  "pty.resize"(p) {
    const entry = ptys.get(p.id);
    if (entry) { entry.cols = p.cols | 0 || entry.cols; entry.rows = p.rows | 0 || entry.rows; }
    return {};
  },
  "pty.close": ptyClose,
  "toolchain.status"() {
    return {
      ...MOCK_TOOLCHAIN,
      installed: true,
      candidates: [
        { ...MOCK_TOOLCHAIN, selected: true },
        { kind: "clang", path: process.platform === "win32" ? "C:\\Program Files\\LLVM\\bin\\clang++.exe" : "/usr/bin/clang++", version: "19.1.0", selected: false },
      ],
    };
  },
  "toolchain.install": toolchainInstall,
  "file.watch": watchPaths,
};

// ---------------------------------------------------------------------------------------------
// Dispatcher and main loop
// ---------------------------------------------------------------------------------------------

async function handleRequest(msg) {
  const { id, method } = msg;
  const fn = typeof method === "string" && Object.prototype.hasOwnProperty.call(handlers, method) ? handlers[method] : null;
  if (!fn) { send({ id, error: { code: "E_METHOD", message: `unknown method: ${String(method)}` } }); return; }
  try {
    const result = await fn(isPlainObject(msg.params) ? msg.params : {});
    send({ id, result: result ?? {} });
  } catch (e) {
    const code = e instanceof RpcError ? e.code : "E_INTERNAL";
    if (code === "E_INTERNAL") process.stderr.write(`[mock-sidecar] handler ${method} threw: ${e?.stack || e}\n`);
    send({ id, error: { code, message: e?.message ?? String(e) } });
  }
}

function shutdown() {
  for (const t of watchTimers.values()) clearTimeout(t);
  for (const w of watchers.values()) { try { w.close(); } catch { /* ignore */ } }
  for (const run of runs.values()) { clearTimeout(run.timer); run.wake?.(); }
  for (const entry of ptys.values()) killTree(entry.child);
  process.stdout.write("", () => process.exit(0));
}

function main() {
  log("info", "mock sidecar ready");
  const rl = readline.createInterface({ input: process.stdin, crlfDelay: Infinity });
  rl.on("line", (line) => {
    if (!line.trim()) return;
    let msg;
    try { msg = JSON.parse(line); } catch (e) {
      process.stderr.write(`[mock-sidecar] invalid JSON line ignored: ${e.message}\n`);
      return;
    }
    if (!isPlainObject(msg) || msg.id === undefined) {
      process.stderr.write("[mock-sidecar] ignoring message without an id\n");
      return;
    }
    handleRequest(msg);
  });
  rl.on("close", shutdown);
  process.on("uncaughtException", (e) => process.stderr.write(`[mock-sidecar] uncaught: ${e?.stack || e}\n`));
  process.on("unhandledRejection", (e) => process.stderr.write(`[mock-sidecar] unhandled rejection: ${e?.stack || e}\n`));
}

const isMain = process.argv[1] && path.resolve(process.argv[1]).toLowerCase() === fileURLToPath(import.meta.url).toLowerCase();
if (isMain) main();
