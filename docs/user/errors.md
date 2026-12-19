# Errors

Scrub reports errors in terms of your own code: the line and column, the exact span that is wrong, a message in plain
words, and a hint when there is a likely fix. They appear as red squiggles in the editor, in the **Problems** panel, and in
the terminal when you run from the command line.

```text
loop.scrub:3:9: error[E_UNKNOWN_NAME]: unknown name `clsoe`
  hint: did you mean `close`?
```

C++ compiler messages never reach you in their raw form. If a bug in Scrub itself produces invalid C++, you get one
general message and the full compiler output in the **Output** panel.

## Mistakes caught before the program runs

| You wrote | Message |
|---|---|
| `x = clsoe + 1` | unknown name `clsoe`, hint: did you mean `close`? |
| `jmp 5` outside any loop | `jmp` can only be used inside an `over` block or a `branch` |
| `give "x", 1` in one branch path and `give "y"` in another | `give` in a branch must return (text, int), found (text) |
| `count = 0` then `count = 2.5` | cannot assign float to `count` (int), with the advice to use `round(x)` or declare a `float` |
| `close = 5` inside `over px` | `close` is a column of the current table; pick another variable name |
| `outer.x = 1` outside a branch | `outer.` can only be used inside a branch |
| `sqroot(4)` | unknown function `sqroot`, hint: did you mean `sqrt`? |
| a missing `end` | the block that is still open |
| a variable assigned twice and then used with `crosses`, `at` or `ago` | `x` is assigned more than once, so its value on another row is unknown; hint: give it a single assignment per row |
| `left = 1` | `left` is a reserved word and cannot be used as a name |

## Mistakes found while running

Runtime errors name the row they happened on:

```text
runtime error at row 4821 in over nq (line 9): integer overflow
runtime error at row 3 in over px (line 4): too many backward or zero-progress jumps in `px` (limit 100000000); last jumps: 3->1, 3->1, 3->1
runtime error at row 0 in over px (line 3): jmp target -5 is below row 0
runtime error at row 2 in over px (line 3): jmp to prev: no earlier row matches
```

Python errors keep their message and traceback. Reading outside a table or list is never an error; it gives `nan`, `0`,
`""` or `false`.

## Things that surprise people

- **`time` is `time_` in my data.** `time` is a type name, so a column called `time` is available as `time_`. You can
  choose any name in a [column map](data.md).
- **`nan` never equals anything, even itself.** Use `x is nan`.
- **`7 / 2` is `3.5`.** Use `7 div 2` for `3`.
- **A branch's `give` values must have the same types on every path**, including `otherwise`.
- **Indicators are `nan` at the start.** `sma(close, 20)` needs 20 rows before it has a value. Start the loop with
  `over px from 20` or test `is nan`.
