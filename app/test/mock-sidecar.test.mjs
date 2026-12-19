// Tests for app/dev/mock-sidecar.mjs. Run: node --test app/test/mock-sidecar.test.mjs
import { test, before, after } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import crypto from "node:crypto";
import readline from "node:readline";
import { spawn } from "node:child_process";
import { fileURLToPath } from "node:url";

import { parseToml, serializeToml } from "../dev/mock-sidecar.mjs";

const REPO = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const MOCK = path.join(REPO, "app", "dev", "mock-sidecar.mjs");
const SCRATCH = path.join(REPO, "target", "scratch", "mock");
const STATE = path.join(SCRATCH, `state-${crypto.randomBytes(4).toString("hex")}`);
const WORK = path.join(STATE, "work"); // test input files live here, outside the sidecar's config/cache dirs

class Client {
  constructor(stateDir) {
    this.events = [];
    this.waiters = [];
    this.pending = new Map();
    this.nextId = 1;
    this.stderr = "";
    this.child = spawn(process.execPath, [MOCK], {
      env: { ...process.env, SCRUB_MOCK_DIR: stateDir },
      stdio: ["pipe", "pipe", "pipe"],
      windowsHide: true,
    });
    this.child.stderr.on("data", (b) => { this.stderr += b; });
    this.exited = new Promise((res) => this.child.once("exit", (code) => res(code)));
    readline.createInterface({ input: this.child.stdout }).on("line", (line) => this.onLine(line));
  }

  onLine(line) {
    const msg = JSON.parse(line); // the sidecar must only ever print valid JSON on stdout
    if (msg.id !== undefined) {
      const p = this.pending.get(msg.id);
      this.pending.delete(msg.id);
      if (!p) return;
      clearTimeout(p.t);
      if (msg.error) p.reject(Object.assign(new Error(msg.error.message), { code: msg.error.code }));
      else p.resolve(msg.result);
    } else {
      this.events.push(msg);
      for (const w of [...this.waiters]) {
        if (w.pred(msg)) { this.waiters.splice(this.waiters.indexOf(w), 1); clearTimeout(w.t); w.resolve(msg); }
      }
    }
  }

  request(method, params = {}, ms = 10000) {
    const id = this.nextId++;
    return new Promise((resolve, reject) => {
      const t = setTimeout(() => { this.pending.delete(id); reject(new Error(`timeout: ${method}`)); }, ms);
      this.pending.set(id, { resolve, reject, t });
      this.child.stdin.write(JSON.stringify({ id, method, params }) + "\n");
    });
  }

  raw(text) { this.child.stdin.write(text); }

  waitFor(pred, ms = 10000) {
    const found = this.events.find(pred);
    if (found) return Promise.resolve(found);
    return new Promise((resolve, reject) => {
      const w = { pred, resolve, t: setTimeout(() => { this.waiters.splice(this.waiters.indexOf(w), 1); reject(new Error("timeout waiting for event")); }, ms) };
      this.waiters.push(w);
    });
  }

  runEvents(runId) { return this.events.filter((e) => e.params?.runId === runId); }

  async close() {
    this.child.stdin.end();
    return Promise.race([this.exited, new Promise((r) => setTimeout(() => { this.child.kill(); r("killed"); }, 5000))]);
  }
}

let c;
before(async () => {
  fs.mkdirSync(WORK, { recursive: true });
  c = new Client(STATE);
});
after(async () => {
  await c.close();
  fs.rmSync(STATE, { recursive: true, force: true });
});

const same = (a, b) => (process.platform === "win32" ? a.toLowerCase() === b.toLowerCase() : a === b);

test("startup emits a ready log event and hello has the documented shape", async () => {
  const hello = await c.request("hello");
  assert.equal(hello.version, "0.0.0-mock");
  assert.equal(hello.platform, process.platform);
  assert.equal(hello.configDir, path.join(STATE, "config"));
  assert.equal(hello.cacheDir, path.join(STATE, "cache"));
  assert.deepEqual(hello.toolchain, { kind: "mock", path: "<zig mock>", version: "0.17.1" });
  const ready = await c.waitFor((e) => e.event === "log" && e.params.message === "mock sidecar ready");
  assert.equal(ready.params.level, "info");
});

test("unknown method returns E_METHOD, invalid JSON is ignored, params errors are E_PARAMS", async () => {
  await assert.rejects(c.request("no.such.method"), { code: "E_METHOD" });
  c.raw("this is not json\n{broken\n\n");
  const hello = await c.request("hello");
  assert.equal(hello.version, "0.0.0-mock");
  await assert.rejects(c.request("diagnose", {}), { code: "E_PARAMS" });
  assert.match(c.stderr, /invalid JSON line ignored/);
});

test("requests are answered concurrently", async () => {
  // toolchain.install takes ~600 ms; a hello sent after it must not wait for it.
  const slow = c.request("toolchain.install");
  const t0 = Date.now();
  await c.request("hello");
  assert.ok(Date.now() - t0 < 400, "hello was blocked behind toolchain.install");
  const done = await slow;
  assert.equal(done.path, "<zig mock>");
  const phases = new Set(c.events.filter((e) => e.event === "toolchain.progress").map((e) => e.params.phase));
  assert.deepEqual([...phases], ["download", "extract", "verify"]);
  const last = c.events.filter((e) => e.event === "toolchain.progress" && e.params.phase === "verify").at(-1);
  assert.deepEqual([last.params.done, last.params.total], [1, 1]);
});

test("toolchain.status and session methods", async () => {
  const st = await c.request("toolchain.status");
  assert.equal(st.kind, "mock");
  assert.equal(st.installed, true);
  assert.ok(Array.isArray(st.candidates) && st.candidates.length >= 1);
  assert.deepEqual(await c.request("session.reset", { session: "s" }), {});
  assert.deepEqual(await c.request("session.close", { session: "s" }), {});
  const v = await c.request("session.vars", { session: "s" });
  assert.ok(v.vars.length >= 3 && v.vars.every((x) => x.name && x.type && "summary" in x));
  assert.ok(v.datasets.length >= 1 && v.datasets[0].rows > 0);
});

test("config.paths, config.save then config.load reflects it, scrub.toml is a real file", async () => {
  const paths = await c.request("config.paths");
  assert.equal(paths.configDir, path.join(STATE, "config"));
  assert.equal(paths.globalToml, path.join(STATE, "config", "scrub.toml"));
  assert.ok(fs.existsSync(paths.globalToml), "scrub.toml exists after config.paths");

  const before = await c.request("config.load");
  assert.equal(before.config.ui.font_size, 14);
  assert.equal(before.config.run.max_jumps, 100000000);
  assert.ok(before.themes["Scrub Dark"] && before.themes["Mock Sunset"]);
  for (const k of ["base", "ui", "syntax", "chart", "source"]) assert.ok(k in before.themes["Mock Sunset"], `theme has ${k}`);
  assert.deepEqual(before.keybindings, [{ key: "ctrl+alt+r", command: "scrub.run.file" }]);
  assert.deepEqual(before.snippets, {});
  assert.deepEqual(before.errors, []);
  assert.deepEqual(Object.keys(before.files).sort(), ["chartsDirs", "globalToml", "keybindings", "themesDirs", "themesToml"]);

  assert.deepEqual(await c.request("config.save", { scope: "global", patch: { ui: { font_size: 18, theme: "Mock Sunset" }, terminal: { args: ["-l"] } } }), {});
  assert.deepEqual(await c.request("config.save", { scope: "global", patch: { ui: { word_wrap: true } } }), {});
  const after = await c.request("config.load");
  assert.equal(after.config.ui.font_size, 18);
  assert.equal(after.config.ui.theme, "Mock Sunset");
  assert.equal(after.config.ui.word_wrap, true);
  assert.equal(after.config.ui.font, "Cascadia Code", "unpatched defaults survive");
  assert.deepEqual(after.config.terminal.args, ["-l"]);

  const toml = fs.readFileSync(paths.globalToml, "utf8");
  assert.match(toml, /^\[ui\]$/m);
  assert.match(toml, /^font_size = 18$/m);
  assert.match(toml, /^theme = "Mock Sunset"$/m);
  assert.match(toml, /^args = \["-l"\]$/m);
  assert.deepEqual(parseToml(toml).ui, { font_size: 18, theme: "Mock Sunset", word_wrap: true });

  // a hand edit of the TOML file is picked up by the next load
  fs.writeFileSync(paths.globalToml, toml.replace("font_size = 18", "font_size = 20"));
  assert.equal((await c.request("config.load")).config.ui.font_size, 20);
});

test("project scrub.toml is merged over the global config and config.save project writes it", async () => {
  const proj = path.join(WORK, "proj");
  fs.mkdirSync(proj, { recursive: true });
  fs.writeFileSync(path.join(proj, "scrub.toml"), '# project\n[run]\noptimize = "max"\nmax_jumps = 5_000\n');
  let l = await c.request("config.load", { projectDir: proj });
  assert.equal(l.config.run.optimize, "max");
  assert.equal(l.config.run.max_jumps, 5000);
  assert.equal(l.config.run.debug, false);
  assert.ok(l.files.chartsDirs.includes(path.join(proj, "charts")));

  await c.request("config.save", { scope: "project", projectDir: proj, patch: { run: { debug: true }, python: { paths: ["lib", "more"] } } });
  const written = parseToml(fs.readFileSync(path.join(proj, "scrub.toml"), "utf8"));
  assert.deepEqual(written, { run: { optimize: "max", max_jumps: 5000, debug: true }, python: { paths: ["lib", "more"] } });
  l = await c.request("config.load", { projectDir: proj });
  assert.equal(l.config.run.debug, true);
  assert.deepEqual(l.config.python.paths, ["lib", "more"]);
  await assert.rejects(c.request("config.save", { scope: "project", patch: {} }), { code: "E_PARAMS" });
});

test("theme import: .theme files in configDir/themes appear in config.load (both layouts, bad file reported)", async () => {
  const dir = path.join(STATE, "config", "themes");
  fs.mkdirSync(dir, { recursive: true });
  fs.writeFileSync(path.join(dir, "midnight.theme"), [
    "# stem layout",
    'base = "dark"',
    "[midnight]",
    "[midnight.ui]",
    'background = "#0b0e14"  foreground = "#c8d3e6"',
    "[midnight.syntax]",
    'keyword = "#c792ea"',
    "[midnight.chart]",
    'up = "#26a69a"',
    'series = ["#7aa2f7", "#f78c6c"]',
    "",
  ].join("\n"));
  fs.writeFileSync(path.join(dir, "paper.theme"), [
    'name = "Paper Light"',
    'base = "light"',
    "[ui]",
    'background = "#fafafa"',
    "[syntax]",
    'string = "#2e7d32"',
    "[chart]",
    "series = []",
    "",
  ].join("\n"));
  fs.writeFileSync(path.join(dir, "plain.theme"), 'base = "light"\n[ui]\nbackground = "#ffffff"\n');
  fs.writeFileSync(path.join(dir, "broken.theme"), 'base = "dark\n');
  const l = await c.request("config.load");
  const mid = l.themes.midnight;
  assert.ok(mid, "midnight imported");
  assert.equal(mid.base, "dark");
  assert.equal(mid.ui.background, "#0b0e14");
  assert.equal(mid.ui.foreground, "#c8d3e6");
  assert.deepEqual(mid.chart.series, ["#7aa2f7", "#f78c6c"]);
  assert.equal(mid.source, path.join(dir, "midnight.theme"));
  assert.equal(l.themes["Paper Light"].base, "light");
  assert.equal(l.themes["Paper Light"].syntax.string, "#2e7d32");
  assert.equal(l.themes.plain.ui.background, "#ffffff", "name falls back to the file stem");
  assert.ok(l.errors.some((e) => e.file === path.join(dir, "broken.theme")), "parse error is reported, not thrown");
  assert.ok(l.themes["Mock Sunset"], "fixture themes are still there");
});

test("diagnose: unknown name with a hint, jmp placement, ERROR marker, TODO info", async () => {
  const text = [
    "load \"nq.csv\" as nq",
    "over nq",
    "    x = clsoe + 1",
    "    jmp +1",
    "end",
    "jmp 5",
    "say \"clsoe in a string is fine\"  # clsoe in a comment is fine",
    "when clsoe > 1 then say \"ok\"",
    "y = 1  # ERROR in a comment",
    "z = 2  # TODO later",
  ].join("\n");
  const { diagnostics: d } = await c.request("diagnose", { text });
  const byCode = (code) => d.filter((x) => x.code === code);

  const names = byCode("E_NAME");
  assert.equal(names.length, 2, JSON.stringify(names));
  assert.deepEqual(names[0], { line: 3, col: 9, endLine: 3, endCol: 14, severity: "error", code: "E_NAME", message: "unknown name `clsoe`", hint: "did you mean `close`?" });
  assert.equal(names[1].line, 8);

  const jmp = byCode("E_JMP");
  assert.equal(jmp.length, 1);
  assert.equal(jmp[0].line, 6);
  assert.equal(jmp[0].message, "`jmp` can only be used inside an `over` block or a `branch`");

  const mock = byCode("E_MOCK");
  assert.equal(mock.length, 1);
  assert.deepEqual([mock[0].line, mock[0].col, mock[0].endCol, mock[0].severity, mock[0].message], [9, 10, 15, "error", "mock error marker"]);

  const todo = d.filter((x) => x.severity === "info");
  assert.equal(todo.length, 1);
  assert.equal(todo[0].line, 10);

  for (const x of d) {
    for (const k of ["line", "col", "endLine", "endCol"]) assert.ok(Number.isInteger(x[k]) && x[k] >= 1);
  }
});

test("diagnose: definitions and builtins are not flagged; jmp is fine in branch and walk", async () => {
  const text = [
    "load \"x.csv\" as nq",
    "use python \"helpers.py\" as helpers",
    "define half(value) gives float",
    "    give value / 2",
    "end",
    "total = 0",
    "list of float samples = []",
    "for each item in samples",
    "    total += half(item)",
    "end",
    "record trades: time, entry, held = total",
    "over nq",
    "    h = highest(high, 10)",
    "    when close crosses above h then jmp +3",
    "    avg = nq.close at 0",
    "end",
    "lo = branch at 3 in nq",
    "    jmp 1",
    "    give low",
    "end",
    "plot candles nq with up: \"#00ff88\"",
  ].join("\n");
  const { diagnostics } = await c.request("diagnose", { text });
  assert.deepEqual(diagnostics.filter((d) => d.severity === "error"), []);
});

test("format trims trailing space, collapses blank runs, ends with one newline", async () => {
  const r = await c.request("format", { text: "a = 1   \n\n\n\n\nb = 2\t\n\n\n" });
  assert.deepEqual(r, { text: "a = 1\n\n\nb = 2\n" });
  assert.deepEqual(await c.request("format", { text: "x" }), { text: "x\n" });
  assert.deepEqual(await c.request("format", { text: "a\n\nb\n" }), { text: "a\n\nb\n" });
});

test("run: stdout stream, outputs, run.done ok, compile cache miss then hit", async () => {
  const text = ['say "hello {x}"', "x = 3", "show x", "# warn me", 'say "second"'].join("\n");
  const res = await c.request("run", { runId: "r1", text, path: path.join(WORK, "demo.scrub"), mode: "script" });
  assert.deepEqual(res, { accepted: true });
  const done = await c.waitFor((e) => e.event === "run.done" && e.params.runId === "r1");
  assert.equal(done.params.ok, true);
  assert.equal(done.params.exitCode, 0);
  assert.deepEqual(done.params.ms, { compile: 12, run: 34, total: 46 });
  assert.deepEqual(done.params.cache, { compile: "miss", data: "none" });

  const ev = c.runEvents("r1");
  const names = ev.map((e) => e.event);
  assert.deepEqual(names.filter((n) => n === "run.progress").length, 3);
  assert.deepEqual(ev.filter((e) => e.event === "run.progress").map((e) => e.params.phase), ["compiling", "loading", "running"]);
  assert.equal(names.at(-1), "run.done");
  assert.ok(names.indexOf("run.progress") < names.indexOf("run.stdout"));

  const out = ev.filter((e) => e.event === "run.stdout").map((e) => e.params.text);
  assert.deepEqual(out, ["[mock] running demo.scrub\n", "hello {x}\n", "second\n"]);
  assert.ok(ev.filter((e) => e.event === "run.stderr").some((e) => /warning/.test(e.params.text)));

  const outputs = ev.filter((e) => e.event === "run.output").map((e) => e.params.output);
  assert.deepEqual(outputs.map((o) => o.kind), ["table", "plot", "value"]);
  assert.ok(names.lastIndexOf("run.stdout") < names.indexOf("run.output"));

  const [table, plot, value] = outputs;
  assert.deepEqual(value, { kind: "value", name: "total", text: "42.5" });
  assert.ok(path.isAbsolute(table.file) && table.file.startsWith(path.join(STATE, "cache", "run", "r1")));
  const tj = JSON.parse(fs.readFileSync(table.file, "utf8"));
  assert.equal(tj.title, "trades");
  assert.equal(table.rows, tj.rows.length);
  assert.equal(table.cols, tj.columns.length);
  assert.ok(tj.rows.length >= 40 && tj.rows.length <= 60);
  assert.equal(tj.rows_total, tj.rows.length);
  assert.ok(tj.rows.every((r) => r.length === tj.columns.length));
  assert.match(tj.rows[0][0], /^\d{4}-\d{2}-\d{2}T[\d:.]+Z$/);

  assert.equal(plot.title, "Equity");
  assert.ok(path.isAbsolute(plot.file));
  const pj = JSON.parse(fs.readFileSync(plot.file, "utf8"));
  assert.equal(pj.type, "candles");
  assert.equal(pj.title, "Equity");
  assert.ok(pj.rows > 0 && Array.isArray(pj.layers) && pj.layers[0].columns.close);
  for (const col of Object.values(pj.layers[0].columns)) {
    const f = path.join(path.dirname(plot.file), col.file);
    assert.equal(fs.statSync(f).size, pj.rows * 8, `${col.file} holds ${pj.rows} 8-byte values`);
  }

  await c.request("run", { runId: "r1b", text, path: path.join(WORK, "demo.scrub"), mode: "script" });
  const done2 = await c.waitFor((e) => e.event === "run.done" && e.params.runId === "r1b");
  assert.equal(done2.params.cache.compile, "hit");
});

test("run: a compile error produces run.diagnostic then run.done ok:false", async () => {
  const res = await c.request("run", { runId: "r2", text: 'say "hi"\nthis ERROR breaks\n', mode: "cell" });
  assert.deepEqual(res, { accepted: true });
  const done = await c.waitFor((e) => e.event === "run.done" && e.params.runId === "r2");
  assert.equal(done.params.ok, false);
  assert.equal(done.params.exitCode, 1);
  assert.equal(done.params.error, "compile failed");
  assert.deepEqual(done.params.cache, { compile: "none", data: "none" });
  const ev = c.runEvents("r2");
  const diag = ev.find((e) => e.event === "run.diagnostic");
  assert.ok(diag, "run.diagnostic emitted");
  assert.equal(diag.params.diagnostics[0].code, "E_MOCK");
  assert.ok(ev.indexOf(diag) < ev.indexOf(done));
  assert.equal(ev.some((e) => e.event === "run.stdout"), false, "nothing ran");
});

test("run.stop aborts a running run with exitCode 130", async () => {
  const text = Array.from({ length: 60 }, (_, i) => `say "line ${i}"`).join("\n");
  await c.request("run", { runId: "r3", text, mode: "script" });
  await c.waitFor((e) => e.event === "run.stdout" && e.params.runId === "r3");
  assert.deepEqual(await c.request("run.stop", { runId: "r3" }), {});
  const done = await c.waitFor((e) => e.event === "run.done" && e.params.runId === "r3");
  assert.equal(done.params.ok, false);
  assert.equal(done.params.exitCode, 130);
  assert.equal(done.params.error, "stopped");
  const count = c.runEvents("r3").length;
  await new Promise((r) => setTimeout(r, 300));
  assert.equal(c.runEvents("r3").length, count, "no events after run.done");
  assert.equal(c.runEvents("r3").filter((e) => e.event === "run.done").length, 1);
  assert.deepEqual(await c.request("run.stop", { runId: "never-existed" }), {});
});

test("catalog.export writes catalog.json with >= 45 functions", async () => {
  const r = await c.request("catalog.export");
  assert.equal(r.path, path.join(STATE, "cache", "catalog.json"));
  assert.ok(r.functions >= 45, `functions=${r.functions}`);
  assert.ok(r.constants >= 5);
  const cat = JSON.parse(fs.readFileSync(r.path, "utf8"));
  assert.equal(cat.version, 1);
  assert.equal(cat.functions.length, r.functions);
  assert.equal(cat.constants.length, r.constants);
  const names = new Set(cat.functions.map((f) => f.name));
  assert.equal(names.size, cat.functions.length, "function names are unique");
  for (const n of ["sma", "ema", "rsi", "atr", "macd", "bollinger", "mean", "median", "stdev", "variance", "corr", "cov", "sum", "min", "max", "abs", "sqrt", "exp", "log", "pow", "round", "floor", "ceil", "sin", "cos", "tan", "normcdf", "normpdf", "norminv", "zscore", "percentile", "cumsum", "diff", "shift", "rolling_mean", "rolling_std", "highest", "lowest", "linreg", "slope", "count", "unique", "sort_values", "first_n"]) {
    assert.ok(names.has(n), `catalog has ${n}`);
  }
  assert.deepEqual(new Set(cat.functions.map((f) => f.kind)), new Set(["pure", "series", "stream"]));
  for (const f of cat.functions) {
    for (const k of ["name", "aliases", "category", "kind", "sig", "summary", "formula", "description", "keywords", "example", "result", "see_also", "params", "returns"]) {
      assert.ok(k in f, `${f.name} has ${k}`);
    }
    assert.ok(Array.isArray(f.params) && f.params.every((p) => "name" in p && "type" in p && "default" in p));
  }
  const bol = cat.functions.find((f) => f.name === "bollinger");
  assert.deepEqual(bol.params.map((p) => [p.name, p.type, p.default]), [["x", "float", null], ["n", "int", "20"], ["k", "float", "2.0"]]);
  assert.match(bol.returns, /^\(mid: float/);
  for (const n of ["pi", "e", "tau", "nan", "inf", "speed_of_light"]) assert.ok(cat.constants.some((k) => k.name === n && "value" in k && "unit" in k && "summary" in k), n);
  const reserved = "load use python module as over from to step when then otherwise end walk limit branch at in give jmp skip stop repeat times while for each record define gives show say debug plot chart using with save where sort by desc asc summarize join on left first last of select drop rename stack describe add and or not is between before after crosses above below ago true false none outer idx int float bool text time clock list table any matrix tz".split(" ");
  const kw = new Set(cat.keywords.map((k) => k.name));
  for (const w of reserved) assert.ok(kw.has(w), `keyword ${w}`);
  assert.ok(cat.keywords.every((k) => k.summary && k.syntax && k.example));
  assert.equal(cat.pages.length, 3);
  assert.ok(cat.pages.every((p) => p.id && p.title && path.isAbsolute(p.path) && p.headings.length));
});

test("data.excerpt on a small CSV: raw rows, auto names, dtype inference, rowsTotal, warnings", async () => {
  const file = path.join(WORK, "ticks.csv");
  fs.writeFileSync(file, [
    "Trade Date,Last Px,Volume,Side,Note,Time",
    '2024-03-15 09:30:00,4500.25,10,buy,"hello, world",open',
    '2024-03-15 09:30:01,4500.50,20,sell,"say ""hi""",open',
    "2024-03-15 09:30:02,4500.75,,buy,,open",
    "",
  ].join("\r\n"));
  const ex = await c.request("data.excerpt", { path: file });
  assert.equal(ex.kind, "csv");
  assert.equal(ex.rowsTotal, 3);
  assert.equal(ex.raw.header, true);
  assert.equal(ex.raw.delimiter, ",");
  assert.deepEqual(ex.raw.columns.map((x) => x.label), ["Trade Date", "Last Px", "Volume", "Side", "Note", "Time"]);
  assert.deepEqual(ex.raw.columns[0], { index: 0, label: "Trade Date" });
  assert.equal(ex.raw.rows.length, 3);
  assert.deepEqual(ex.raw.rows[0], ["2024-03-15 09:30:00", "4500.25", "10", "buy", "hello, world", "open"]);
  assert.equal(ex.raw.rows[1][4], 'say "hi"');
  assert.deepEqual(ex.mapped.columns.map((x) => x.name), ["trade_date", "last_px", "volume", "side", "note", "time_"]);
  assert.deepEqual(ex.mapped.columns.map((x) => x.dtype), ["time", "float", "int", "text", "text", "text"]);
  assert.ok(ex.mapped.columns.every((x) => x.mappedBy === "auto"));
  assert.deepEqual(ex.mapped.columns[1], { index: 1, source: "Last Px", name: "last_px", dtype: "float", mappedBy: "auto" });
  assert.deepEqual(ex.mapped.rows[0], ["2024-03-15T09:30:00.000Z", 4500.25, 10, "buy", "hello, world", "open"]);
  assert.equal(ex.mapped.rows[2][2], null, "empty cell is null");
  assert.deepEqual(ex.warnings, []);

  const limited = await c.request("data.excerpt", { path: file, rows: 2 });
  assert.equal(limited.raw.rows.length, 2);
  assert.equal(limited.mapped.rows.length, 2);
  assert.equal(limited.rowsTotal, 3);
});

test("data.excerpt applies a [columns] map from mapText or mapPath (mappedBy map)", async () => {
  const file = path.join(WORK, "ticks.csv");
  const mapText = [
    "version = 1",
    "[columns]",
    '"Last Px" = "close"',
    '"Trade Date" = "clock"',
    '5 = "venue"',
    "[columns.when]",
    'source = "Side"',
    'type = "text"',
    "",
  ].join("\n");
  const ex = await c.request("data.excerpt", { path: file, mapText });
  const byName = Object.fromEntries(ex.mapped.columns.map((x) => [x.name, x]));
  assert.equal(byName.close.mappedBy, "map");
  assert.equal(byName.close.source, "Last Px");
  assert.equal(byName.clock.mappedBy, "map");
  assert.equal(byName.venue.source, "Time");
  assert.equal(byName.when.source, "Side");
  assert.equal(byName.volume.mappedBy, "auto");
  assert.equal(byName.note.mappedBy, "auto");
  assert.ok(ex.warnings.some((w) => /Volume.*unmapped.*'volume'/.test(w)), JSON.stringify(ex.warnings));
  assert.ok(ex.warnings.some((w) => /'when'.*reserved/.test(w)), "reserved custom names are applied with a warning");

  const mapFile = path.join(WORK, "ticks.csv.scrubmap");
  fs.writeFileSync(mapFile, '[columns]\n"Volume" = "qty"\n"No Such" = "zzz"\n');
  const viaFile = await c.request("data.excerpt", { path: file, mapPath: mapFile });
  assert.equal(viaFile.mapped.columns[2].name, "qty");
  assert.equal(viaFile.mapped.columns[2].mappedBy, "map");
  assert.ok(viaFile.warnings.some((w) => /No Such/.test(w)));

  // mapText wins over mapPath
  const both = await c.request("data.excerpt", { path: file, mapPath: mapFile, mapText: '[columns]\n"Volume" = "size"\n' });
  assert.equal(both.mapped.columns[2].name, "size");

  const bad = await c.request("data.excerpt", { path: file, mapText: "[columns\nbroken" });
  assert.ok(bad.warnings.some((w) => /mapping not applied/.test(w)));
  assert.ok(bad.mapped.columns.every((x) => x.mappedBy === "auto"));
});

test("data.excerpt: delimiter sniffing, headerless files, parquet, missing file", async () => {
  const semi = path.join(WORK, "semi.csv");
  fs.writeFileSync(semi, "a;b;c\n1;2.5;x\n3;4.5;y\n");
  const s = await c.request("data.excerpt", { path: semi });
  assert.equal(s.raw.delimiter, ";");
  assert.deepEqual(s.mapped.columns.map((x) => x.dtype), ["int", "float", "text"]);

  const nohdr = path.join(WORK, "nohdr.csv");
  fs.writeFileSync(nohdr, "1,2.5,2024-03-15\n3,4.5,2024-03-16\n");
  const n = await c.request("data.excerpt", { path: nohdr });
  assert.equal(n.raw.header, false);
  assert.deepEqual(n.raw.columns.map((x) => x.label), ["", "", ""]);
  assert.deepEqual(n.mapped.columns.map((x) => x.name), ["c0", "c1", "c2"]);
  assert.equal(n.rowsTotal, 2);
  assert.equal(n.mapped.columns[2].dtype, "time");
  const idxMap = await c.request("data.excerpt", { path: nohdr, mapText: '[columns]\n0 = "id"\n2 = "day"\n' });
  assert.deepEqual(idxMap.mapped.columns.map((x) => x.name), ["id", "c1", "day"]);

  const pq = await c.request("data.excerpt", { path: path.join(WORK, "does-not-need-to-exist.parquet") });
  assert.equal(pq.kind, "parquet");
  assert.equal(pq.rowsTotal, 1000000);
  assert.deepEqual(pq.raw.columns.map((x) => x.label), ["ts_event", "price", "size"]);
  assert.deepEqual(pq.mapped.columns.map((x) => x.dtype), ["time", "float", "int"]);
  assert.equal(pq.raw.rows.length, 40);

  await assert.rejects(c.request("data.excerpt", { path: path.join(WORK, "missing.csv") }), { code: "E_IO" });
});

test("data.excerpt on a file over 5 MB: rowsTotal is null, schema still counts rows", async () => {
  const file = path.join(WORK, "big.csv");
  const rows = 110000;
  const parts = ["id,value,label\n"];
  for (let i = 0; i < rows; i++) parts.push(`${i},${(i * 0.37).toFixed(3)},"row, number ${i} with some padding text"\n`);
  fs.writeFileSync(file, parts.join(""));
  assert.ok(fs.statSync(file).size > 5 * 1024 * 1024);
  const ex = await c.request("data.excerpt", { path: file, rows: 5 });
  assert.equal(ex.rowsTotal, null);
  assert.equal(ex.raw.rows.length, 5);
  assert.deepEqual(ex.mapped.columns.map((x) => x.dtype), ["int", "float", "text"]);
  assert.equal(ex.raw.rows[4][2], "row, number 4 with some padding text");
  const schema = await c.request("data.schema", { path: file });
  assert.equal(schema.rows, rows);
});

test("themes.toml holds many themes as top-level tables", async () => {
  fs.writeFileSync(path.join(STATE, "config", "themes.toml"), [
    "[ocean]", 'base = "dark"', "[ocean.ui]", 'background = "#001122"', "[ocean.chart]", 'up = "#00ff88"',
    "[dune]", 'base = "light"', "[dune.syntax]", 'keyword = "#aa5500"', "",
  ].join("\n"));
  const l = await c.request("config.load");
  assert.equal(l.themes.ocean.ui.background, "#001122");
  assert.equal(l.themes.ocean.chart.up, "#00ff88");
  assert.equal(l.themes.dune.base, "light");
  assert.equal(l.themes.dune.source, path.join(STATE, "config", "themes.toml"));
});

test("data.schema and data.mapDraft", async () => {
  const file = path.join(WORK, "ticks.csv");
  const schema = await c.request("data.schema", { path: file });
  assert.equal(schema.rows, 3);
  assert.deepEqual(schema.columns[0], { name: "trade_date", dtype: "time", source: "Trade Date" });
  assert.equal(schema.columns.length, 6);

  const draft = await c.request("data.mapDraft", { path: file });
  assert.match(draft.text, /^version = 1$/m);
  assert.match(draft.text, /^\[file\]$/m);
  assert.match(draft.text, /^\[columns\]$/m);
  assert.match(draft.text, /^\[options\]$/m);
  assert.match(draft.text, /^# "Last Px" = "last_px"/m);
  const parsed = parseToml(draft.text);
  assert.equal(parsed.version, 1);
  assert.deepEqual(parsed.columns, {}, "column lines are commented out");
  assert.equal(parsed.options.keep_unmapped, true);
});

test("chart.types lists built-ins and project *.chart files", async () => {
  const bare = await c.request("chart.types");
  assert.deepEqual(bare.types.map((t) => t.name), ["candles", "line", "bars", "scatter", "area", "histogram", "heatmap"]);
  assert.ok(bare.types.every((t) => t.builtin === true && path.isAbsolute(t.path) && Array.isArray(t.takes) && t.title));
  assert.deepEqual(bare.types[0].takes, ["time", "open", "high", "low", "close"]);

  const proj = path.join(WORK, "chartproj");
  fs.mkdirSync(path.join(proj, "charts"), { recursive: true });
  fs.writeFileSync(path.join(proj, "charts", "ohlc.chart"), 'title "OHLC Bars"\ntakes time, open, high, low, close   # columns\ndraw each row\n    line at time from low to high\nend\n');
  fs.writeFileSync(path.join(proj, "charts", "line.chart"), "takes t, v\n");
  const r = await c.request("chart.types", { projectDir: proj });
  const ohlc = r.types.find((t) => t.name === "ohlc");
  assert.deepEqual(ohlc, { name: "ohlc", path: path.join(proj, "charts", "ohlc.chart"), takes: ["time", "open", "high", "low", "close"], builtin: false, title: "OHLC Bars" });
  const line = r.types.find((t) => t.name === "line");
  assert.equal(line.builtin, false, "project overrides the built-in");
  assert.deepEqual(line.takes, ["t", "v"]);
  assert.equal(r.types.filter((t) => t.name === "line").length, 1);
});

test("pty: open, echo, line editing, run a command, close", async (t) => {
  let opened;
  try {
    opened = await c.request("pty.open", { id: "t1", cwd: WORK, cols: 80, rows: 24 }, 20000);
  } catch (e) {
    t.skip(`no shell could be spawned: ${e.message}`);
    return;
  }
  assert.ok(opened.pid > 0 && typeof opened.shell === "string");
  let data = "";
  const collect = () => c.events.filter((e) => e.event === "pty.data" && e.params.id === "t1").map((e) => e.params.data).join("");
  const until = async (re, ms = 15000) => {
    const end = Date.now() + ms;
    for (;;) {
      data = collect();
      if (re.test(data)) return data;
      if (Date.now() > end) throw new Error(`timeout waiting for ${re}; got ${JSON.stringify(data)}`);
      await new Promise((r) => setTimeout(r, 25));
    }
  };

  await until(/^\[mock pty\] /);
  assert.ok(collect().startsWith(`[mock pty] ${opened.shell}\r\n`));

  const base = path.basename(opened.shell).toLowerCase().replace(/\.exe$/, "");
  // Written so the shell's output ("hello") differs from the characters typed, proving the command ran.
  const cmd = base === "powershell" || base === "pwsh" ? "Write-Output ('he'+'llo')" : base === "cmd" ? "echo he^llo" : "echo he''llo";
  assert.deepEqual(await c.request("pty.resize", { id: "t1", cols: 100, rows: 30 }), {});
  await c.request("pty.write", { id: "t1", data: `${cmd}x` });
  await until(/llox/); // typed characters are echoed back
  await c.request("pty.write", { id: "t1", data: "\x7f" });
  await until(/\b \b/); // backspace erases the echo
  const mark = collect().length;
  await c.request("pty.write", { id: "t1", data: "\r" });
  await until(/hello/);
  const after = collect().slice(mark);
  assert.ok(after.startsWith("\r\n"), "Enter is echoed as CRLF");
  assert.match(after, /\r\nhello\r\n/, "shell output has CRLF line endings");
  assert.ok(!/(^|[^\r])\n/.test(collect().replace(/\r\n/g, "")), "no lone LF reaches xterm");

  if (base === "bash" || base === "sh" || base === "zsh") {
    // Ctrl+C with a command running: the mock replaces the shell, so the terminal stays usable.
    await c.request("pty.write", { id: "t1", data: "sleep 4\r" });
    await new Promise((r) => setTimeout(r, 200));
    await c.request("pty.write", { id: "t1", data: "\x03" });
    await until(/\^C\r\n/);
    await c.request("pty.write", { id: "t1", data: "echo ag''ain\r" });
    await until(/\r\nagain\r\n/);
  }

  await c.request("pty.close", { id: "t1" });
  const exit = await c.waitFor((e) => e.event === "pty.exit" && e.params.id === "t1", 15000);
  assert.ok("code" in exit.params);
  assert.deepEqual(await c.request("pty.write", { id: "t1", data: "x" }), {}, "writes to a closed pty are ignored");
  assert.throws(() => process.kill(opened.pid, 0), { code: "ESRCH" }, "the shell process is gone");
});

test("pty.open with a bad shell returns E_PTY", async () => {
  const bad = process.platform === "win32" ? "C:\\no\\such\\shell.exe" : "/no/such/shell";
  await assert.rejects(c.request("pty.open", { id: "bad1", shell: bad, cols: 80, rows: 24 }), { code: "E_PTY" });
  await assert.rejects(c.request("pty.open", { id: "bad2", shell: "definitely-not-a-shell-xyz", cols: 80, rows: 24 }), { code: "E_PTY" });
});

test("file.watch emits debounced file.changed with absolute paths and ignores node_modules", async () => {
  const dir = path.join(WORK, "watched");
  fs.mkdirSync(path.join(dir, "node_modules", "pkg"), { recursive: true });
  const f = path.join(dir, "a.scrub");
  fs.writeFileSync(f, "x");
  assert.deepEqual(await c.request("file.watch", { paths: [dir] }), {});
  await new Promise((r) => setTimeout(r, 100));
  fs.writeFileSync(path.join(dir, "node_modules", "pkg", "ignored.js"), "1");
  for (let i = 0; i < 5; i++) fs.writeFileSync(f, `x${i}`); // burst collapses into one event
  const ev = await c.waitFor((e) => e.event === "file.changed" && same(e.params.path, f), 5000);
  assert.ok(path.isAbsolute(ev.params.path));
  await new Promise((r) => setTimeout(r, 400));
  const changed = c.events.filter((e) => e.event === "file.changed" && same(e.params.path, f));
  assert.ok(changed.length <= 2, `burst should be debounced, got ${changed.length}`);
  assert.equal(c.events.some((e) => e.event === "file.changed" && /node_modules/.test(e.params.path)), false);
});

test("TOML-lite parser and serializer round trip", () => {
  const src = [
    "# comment",
    "name = \"x\"   # trailing",
    "n = 100_000_000",
    "f = 1.5e3",
    "yes = true",
    "list = [\"a\", 'b',",
    "        \"c\"]",
    "[a.b]",
    "k = 1",
    "\"quoted key\" = \"v\\n\\u00e9\"",
    "inline = { p = 1, q = [1, 2] }",
    "[a.b.c]",
    "z = false",
    "[[items]]",
    "id = 1",
    "[[items]]",
    "id = 2",
    "",
  ].join("\n");
  const o = parseToml(src);
  assert.deepEqual(o, {
    name: "x", n: 100000000, f: 1500, yes: true, list: ["a", "b", "c"],
    a: { b: { k: 1, "quoted key": "v\n\u00e9", inline: { p: 1, q: [1, 2] }, c: { z: false } } },
    items: [{ id: 1 }, { id: 2 }],
  });
  assert.deepEqual(parseToml(serializeToml(o)), o);
  assert.equal(serializeToml({ b: { x: 1 }, a: 2, s: "q\"" }), 'a = 2\ns = "q\\""\n\n[b]\nx = 1\n');
  assert.throws(() => parseToml("a = "), /line 1/);
  assert.throws(() => parseToml('a = "x'), /unterminated/);
});

test("closing stdin makes the sidecar exit 0 and leaves no shell behind", async () => {
  const dir = path.join(STATE, "second");
  const c2 = new Client(dir);
  await c2.request("hello");
  const code = await c2.close();
  assert.equal(code, 0);
});
