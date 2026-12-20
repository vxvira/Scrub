# over, jmp and branch

This is the heart of Scrub. The flow is: **loop over the rows, run your logic, and when you need to look
somewhere else, branch there, take the answer and come back.**

## over: the logic block

```scrub
load "prices.csv" as px;

total = 0.0;
over px
    total += close;
    when first
        say "first row: idx {idx}, close {close}, {rows} rows in total";
    end
end
say "sum of closes: {total}";
```

`over px` runs its body once per row. Inside the body:

| Name | Meaning |
|---|---|
| each column (`close`, `volume` ...) | the value on the current row |
| `idx` | the current row number, starting at 0 |
| `rows` | how many rows the table has |
| `first`, `last` | `true` on the first / last row |
| `row` | the whole current row, for `record kept: row` |

Variables you create inside the body are new on every row. Variables you create before it live for the whole run and
keep their value from row to row.

Limit and direction:

```scrub nocheck
over px from 4 to 8          # rows 4, 5, 6, 7
over px step 5               # rows 0, 5, 10 ...
over px from 10 step -3      # rows 10, 7, 4, 1 (walking backwards)
```

### Reading other rows

```scrub
over px from 3
    say "{close}  {close 3 ago}  {close at idx + 3}  {px.close at 0}";
end
```

`close 3 ago` is the value three rows back. `close at idx + 3` is three rows ahead (reading ahead is allowed because it
is only a read). `px.close at 0` is element 0 of the column. Reading outside the table gives `nan` (or `0`, `""`,
`false`), never an error.

### Indicators in a loop

```scrub
over px
    ma = sma(close, 5);
    when close crosses above ma
        say "{idx}: crossed the average";
    end
end
```

Functions like `sma`, `ema`, `rsi` and `atr` follow the data, not the loop. `sma(close, 5)` on row 100 is always the
mean of rows 96 to 100, even if you got there with a `jmp`. Their value is `nan` until they have enough rows.

A variable like `ma` above is worked out again for the other row when you write `close crosses above ma` or
`ma 2 ago`, so these read naturally. That only works for a variable you assign once per row. Assign it twice and you
get an error asking you to give each value its own name.

## jmp: move the cursor

`jmp` ends the current iteration, and the next iteration runs at the target.

| Form | Target |
|---|---|
| `jmp 500` or `jmp some_expression` | that row |
| `jmp +20` / `jmp -5` | relative to the current row |
| `jmp to next <condition>` | the first row after this one where the condition holds |
| `jmp to prev <condition>` | the last row before this one where the condition holds |

```scrub
over px
    when idx == 1
        jmp 5;                              # visit 0, 1, then 5, 6, ...
    end
    when close crosses above sma(close, 5)
        jmp +20;                            # a cooldown of 20 rows
    end
end
```

Rules:

- A target past the end finishes the block. A negative target is an error.
- `jmp to next` with no match ends the block. `jmp to prev` with no match is an error.
- `skip` is "go to the next row" and `stop` ends the block.
- Jumping backwards forever is caught: after `max_jumps` (default 100 million) backward or zero-progress jumps the
  program stops and prints the last few jumps, for example `3->1, 3->1, 3->1`.

## branch: look somewhere else and come back

```scrub
over px from 0 to 4
    future = branch at idx + 3
        give close;
    otherwise
        give nan;
    end
    say "{idx}: close {close}, three rows later {future}";
end
```

A branch gets **its own cursor**, starting at the row you name. Inside it, `close` means the branch's row, and the row
you came from is `outer.close`. `give` ends the branch and hands values back. `otherwise` runs when the body ended
without giving (the data ran out, `walk limit` was hit, or `stop`), and it must `give` values of the same types.

A branch never moves the outer cursor. The outer code decides what to do with the answer.

### walk: scan forward until something happens

```scrub
over px from 0 to 3
    hit, steps_taken = branch at idx
        walk
            when close >= outer.close + 4
                give idx, steps;
            end
        end
    otherwise
        give -1, 0;
    end
    say "{idx}: target at {hit} after {steps_taken} steps";
end
```

`walk` loops the branch cursor forward one row at a time. `steps` counts rows walked, starting at 1. Limit it with
`walk limit 300`, or move faster with `walk step 2`. This is how you answer "which came first, the target or the stop?"
without writing any index arithmetic:

```scrub
over px from 50
    when close crosses above sma(close, 50)
        entry = close;
        outcome, held = branch at idx + 1
            walk limit 300
                when high >= entry + 10 then give "win", steps;
                when low  <= entry - 5  then give "loss", steps;
            end
        otherwise
            give "timeout", 300;
        end
        record trades: time_, entry, outcome, held;
        jmp +held;
    end
end
```

### Changing things from inside a branch

A branch can read any outer variable. To change one it must say so with `outer.`:

```scrub
hits = 0;
over px
    branch at idx + 1
        when close > outer.close
            outer.hits += 1;
        end
    end
end
say "up moves: {hits}";
```

A plain `hits += 1` in the branch would change a branch-local copy, so Scrub tells you to write `outer.hits += 1`.
Everything that leaves a branch is visible in the code.

### More about branches

- Branches nest, up to `max_branch_depth` (default 8).
- `jmp` inside a branch moves the branch's cursor.
- `branch at 12 in other_table` targets a different table.
- `close at idx + 60` is shorthand for a one-row branch that gives `close`.
- Indicators inside a branch start fresh at the branch row and are caught up from the data.
