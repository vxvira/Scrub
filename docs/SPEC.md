# Scrub language spec (v1)

Audience: compiler, runtime, docs, editor tooling. Everything here is normative unless marked *later*.
All examples are valid Scrub. The user-facing docs in `docs/user/` are derived from this file.

## 1. Lexical rules

- UTF-8 source. `#` starts a comment that runs to end of line.
- A statement that is not a block ends with `;` (`x = 1;`, `say x;`, `load "a.csv" as px;`, `jmp 5;`, `give a, b;`).
  Lines that open or close a block (`over`, `when`, `otherwise`, `repeat`, `while`, `for each`, `walk`, `define`,
  `chart`, `branch ... end`, and every `end`) end at the end of the line and take no `;`. Several statements may
  share a line (`a = 1; b = 2;`). A statement may span lines: a line continues onto the next if it ends with an
  operator, `,`, `(`, `[` or `:`; or if the next line starts with `and`, `or`, `where`, `by`, `on`. A missing `;` is
  error `E_PARSE_SEMI`; a `;` after a block line is `E_PARSE_SEMI_BLOCK`. `x = branch at ... end` is closed by its
  own `end` and needs no `;` (one is allowed).
- Identifiers: `[A-Za-z_][A-Za-z0-9_]*`, case-sensitive. Keywords are lowercase.
- Numbers: `12`, `1_000_000`, `3.14`, `.5`, `1e-5`, `0xFF`. Literals `true`, `false`.
- Strings: `"..."`, escapes `\n \t \" \\ \{`; `{expr}` interpolates; `{expr as percent}` formats (see 6.3).
- Clock-of-day literals: `09:30`, `16:00:15`. Date literals: `2024-03-15`. Date-time: `2024-03-15 09:30`.
- Constants available everywhere (catalog `[[const]]`): `pi`, `e`, `tau`, `nan`, `inf`, plus physical constants.
- Lists: `[1, 2, 3]`, `["a", "b"]`. Empty list `[]` needs a type context (`list of float xs = []`).

### Reserved words (cannot be variable names)

```
load use python module as over from to step when then otherwise end walk limit branch at in give
jmp skip stop repeat times while for each record define gives show say debug plot chart using with
save where sort by desc asc summarize join on left first last of select drop rename stack describe
add and or not is between before after crosses above below ago true false none outer idx
int float bool text time clock list table any matrix tz
```

## 2. Types

| Type | C++ | Notes |
|---|---|---|
| `int` | `int64_t` | whole numbers. Overflow is a runtime error naming the row |
| `float` | `double` | `7 / 2` is `3.5`; `div` and `mod` are the integer operators |
| `bool` | `bool` | |
| `text` | `std::string` | |
| `time` | `int64_t` ns since epoch (UTC) | compare with `<`, `>`, `is before`, `is after`; has `.clock .day .hour .minute .weekday .month .year` |
| `clock` | `int64_t` ns since midnight | literal `09:30`; compare with `<`, `>`, `is between` |
| `list of T` | `std::vector<T>` / `Vec` | `T` is `int`, `float`, `text`, `bool`. A column (`nq.close`) is a read-only `list of float`/`int`/... view |
| `table` | `scrub::Table` | named typed columns. Datasets, `record` results and python DataFrames are tables |
| `matrix` | `scrub::Matrix` | built with `matrix of a, b, c` (columns) or returned by catalog functions |
| `any` | `scrub::Value` | dynamic value (python results without annotations). Converts where a typed value is demanded |

Pinned types `!int` (int32), `!long` (int64), `!float` (float32), `!double` (float64) map to the exact C++
type. Plain `int`/`float` are the compiler's choice (currently int64/double). Arithmetic widens
automatically (int→float, float32→double) and never narrows implicitly; narrowing requires `int(x)`,
`float(x)`, `round(x)`, `floor(x)` etc. or a pinned declaration with an explicit cast.

Declarations: `x = 5` (inferred, type fixed), `float x = 5`, `!float x = 0.25`, `list of float xs = []`.
Re-assigning with a wider-compatible type is fine; an incompatible one is a compile error.

## 3. Program structure and scoping

- Top-level statements run once, in order. Variables declared at top level are **global**; they persist
  across rows of an `over` block and across notebook cells.
- Variables first assigned **inside** an `over` or `walk` body are fresh every iteration.
- `define` functions see their parameters and globals (read-only; use `outer.` is not needed). They
  cannot see dataset columns unless passed.
- Name resolution inside a block, first match wins: local → loop/branch variables (`idx`, `steps`) →
  columns of the active table → globals → catalog constants/functions.
- A variable that shadows a column is a compile error (so `close = 5` inside `over nq` is rejected).

## 4. Statements

```
load "path.csv" as nq [tz "Zone/Name"] [using "path.scrubmap"];
use python "helpers.py" as helpers;         # file;  use python module "scipy.stats" as st;   # installed module
name = expr;           type name = expr;        !type name = expr;       name += expr;  -= *= /=
over <table> [from e] [to e] [step e] ... end
when cond ... [otherwise when cond ...] [otherwise ...] end         when cond then stmt;
repeat n times ... end          while cond ... end          for each x in <list or column> ... end
jmp <form>;         skip;         stop;         give [v1[, v2...]];
record name: field[, field = expr, ...];
define f(params) [gives type] ... end
say <text-expr>;    show <expr>;    debug <text-expr>;
save <table> "file.csv|file.parquet";
plot <type> <table> [using c1, c2] [from a to b] [with opt: value, ...];
chart "title" ... plot lines; ... end
```

### 4.1 `over` (the logic block)

`over T` runs its body once per row of table `T` (any table: a market dataset, a survey, a `record` result).
Inside, every column of `T` is a variable holding the **current row's** value, plus:

| Name | Meaning |
|---|---|
| `idx` | current row index, 0-based |
| `rows` | total rows in `T` |
| `first` / `last` | `bool`: is this the first / last row |
| `row` | the whole current row as a record (for `record row`) |

`from e` starts at row `e` (default 0), `to e` stops before row `e` (default rows), `step e` is the default
advance (default 1; may be negative with `from` set high). Reading other rows: `close at 500`,
`close 3 ago` (= `close at idx - 3`), `close at idx + 3` (reading ahead is allowed; it is only a read).
Out-of-range reads give `nan` (floats), `0`/`""`/false otherwise, never an error. `nq.close` is the whole
column; `T.close at 5` is element 5.

### 4.2 `jmp`

`jmp` ends the current iteration; the next iteration runs at the target.

| Form | Target |
|---|---|
| `jmp 500` / `jmp expr` | absolute row |
| `jmp +20` / `jmp -5` | relative to `idx` |
| `jmp to next <cond>` | first row after `idx` where `cond` holds |
| `jmp to prev <cond>` | last row before `idx` where `cond` holds |

No match for `to next` ends the block; `to prev` with no match is a runtime error. Target ≥ rows ends the
block; target < 0 is an error. Each block has a jump budget (`max_jumps`, default 100,000,000 backward
or zero-progress jumps) that aborts with the jump chain. `skip` = `jmp +step` (next row). `stop` ends the
block (or the enclosing `walk`/loop).

### 4.3 `branch`

```
[a, b = ] branch at <index-expr> [in <table>]
    <body>
[otherwise
    <body that must give>]
end
```

- Own cursor starting at the target row; columns inside mean the **branch's** row; the parent's current
  row is `outer.<column>`; `outer.idx` is the parent's index.
- `walk [limit N] [step e] ... end` loops the branch cursor forward (same body rules as `over`, plus `steps`
  = rows walked so far, starting at 1). Without `walk` the body runs once.
- `give v1[, v2]` ends the branch with those values. `otherwise` runs only if the body ended without
  giving (end of data, `walk limit`, or `stop`) and must `give` the same types. A branch used as a
  statement may omit values. `jmp` inside a branch moves the *branch* cursor.
- Parent variables are readable. `outer.name = v` (and `+=` etc.) writes a parent variable; plain
  assignment to a parent name creates a new branch-local (a warning is shown if it shadows).
- A branch never moves the parent cursor. Depth ≤ `max_branch_depth` (default 8).
- Sugar: `expr at e` where `expr` is a column expression evaluates `expr` at row `e`.

### 4.4 Loops, conditions, functions

`when` is `if`; `otherwise when` is `else if`; `otherwise` is `else`. Conditions may use `and or not`, comparison
operators, `is`, `is not`, `is between a and b` (inclusive), `is before/after` (time/clock),
`a crosses above b`, `a crosses below b` (current row vs previous row, any numeric expressions),
`x in [a, b, c]` (membership).

`repeat n times`, `while cond`, `for each x in xs` (lists/columns), `for each r in T` (rows of a table; fields as `r.col`).
`stop` exits the innermost loop. `define f(a, b) gives float ... give expr ... end` — parameter types are
inferred per call site; optional annotations `define f(float a, text b)`.

### 4.5 `record`

`record trades: time, entry, outcome, held = n` appends a row to the global table `trades`, creating it on
the first execution site. A bare name takes the variable/column of that name. All `record` sites for the
same table must agree on field names and types (ints widen to floats). `record row` appends the entire
current row.

### 4.6 Output

`say "text {x}"` → stdout line. `show expr` prints `expr` with its name (tables as a grid; in the app, as a
sortable grid output). `debug "..."` is printed to stderr prefixed with `[idx]` only when debug is on.
`save t "out.parquet"`.

## 5. Expressions

Precedence, lowest to highest: `or` · `and` · `not` · comparisons (`< <= > >= == != is is not is between
is before is after crosses in`) · `+ -` · `* / div mod` · unary `-` · `^` (right assoc) · postfix
(`.field`, `(args)`, `at e`, `n ago`, `as type`).

- `as` converts: `x as int`, `x as float`, `x as text`, `x as list of float`, `x as table`, `x as percent` (formatting only inside `{}`).
- `table where cond` (filter; `cond` sees the table's columns).
- `sort t by a [desc], b`  ·  `first n of t` / `last n of t`  ·  `t with c = expr, d = expr` (add/replace columns)
- `select t: a, b = expr`  ·  `drop t: a, b`  ·  `rename t: old to new, ...`
- `summarize t [by k1, k2]: n = count(), total = sum(pnl), avg = mean(pnl)` → table
- `join a with b on key [left]`  ·  `stack a and b` (row concat)  ·  `describe t` → table of statistics
- `unique(t.col)` → list. `count(t)` rows. `count(t where cond)`.
- Series arithmetic: `a * 2`, `a - b` on columns/lists are element-wise (lengths must match).
- Calling a catalog function: `mean(trades.pnl)`, `avg(close, 20)`, `normcdf(1.96)`, `m, s, h = macd(close, 12, 26, 9)`.
- Python: `helpers.score(close, 20)` where `helpers` is a `use python ... as helpers` alias.

### 5.1 Function call forms resolved by the catalog

Catalog kinds decide semantics (see `docs/CATALOG.md`):

| Kind | Call shape | Meaning |
|---|---|---|
| `pure` | `sqrt(x)`, `normcdf(z)` | scalar function |
| `series` | `mean(xs)`, `corr(a, b)`, `sort_values(xs)` | whole-column/list function; accepts columns, lists, table columns, series expressions |
| `stream` | `sma(close, 20)`, `rsi(close, 14)`, `atr(high, low, close, 14)` | per-row function with a window/recurrence. First `inputs` arguments are **per-row expressions** evaluated at the cursor; the rest are constants. Result is `nan` until warmed up |

Stream semantics are defined on the **data, not the loop path**: `sma(close, 20)` at row 100 is the
mean of rows 81..100 whether or not you jumped there. The compiler gives every call site its own state
and catches it up (or replays) when the cursor jumps. Inside a branch, calls use a fresh state replayed at
the branch start. Recursive indicators (`ema`, `rsi`, `atr`) are computed from row 0 (or from `over ... from`)
forward.

Overloads: when the same name exists as `series` and `stream` (e.g. `mean(xs)` vs the rolling mean),
the shape decides: a column/list argument means `series`; a per-row expression plus a window means
`stream`. Rolling versions have explicit names too (`sma`, `rolling_mean`, ...).

## 6. Strings and formatting

### 6.3 Format specifiers inside `{}`

`{x}` default · `{x as percent}` (0.123 → 12.3%) · `{x to 2 places}` · `{x as money}` ($1,234.50) ·
`{x as int}` · `{x as sci}` · `{t as date}` / `{t as time}` / `{t as clock}` · `{x as text}`.

## 7. Plot and chart

`plot <type> <table> [using c1, c2, ...] [from a to b] [with option: value, ...]`. `<type>` is the stem of a
`.chart` file (see `docs/FORMATS.md` §7) or a built-in. `from a to b` slices rows. Options are passed
verbatim to the chart. `chart "title" ... end` groups plots as layers in one panel (all `plot` statements inside).

## 8. Errors

Compile errors carry `line:col`, the offending span, a message in plain words and often a hint
("did you mean `close`?"). Examples that must be reproduced exactly in tests:

```
error: unknown name `clsoe`  (line 4, col 20)  hint: did you mean `close`?
error: `jmp` can only be used inside an `over` block or a `branch`
error: `give` in a branch must return (text, int), found (text) at line 12
error: cannot assign float to `count` (int). Use `round(x)` or declare `float count`.
```

Runtime errors name the row: `runtime error at row 4821 in over nq (line 9): integer overflow`.

## 9. Semantics checklist (tests derive from this)

1. Columns resolve to the current row; `outer.` reaches the parent in branches.
2. `jmp` forms behave as 4.2; budget error prints chain.
3. A branch result never moves the parent cursor.
4. Stream functions give the same value regardless of jumping.
5. `record` tables persist after the block; their types are fixed at first site.
6. `x / y` is float division even for ints; `div`/`mod` for integers; `^` is power.
7. NaN: comparisons with NaN are false; `x is nan` is true for NaN; series aggregates skip NaN.
8. `list`/column reads out of range give `nan`/`0`/`""`; never crash.
