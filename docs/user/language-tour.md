# Language tour

Scrub programs are plain text. Comments start with `#`. **Every statement that is not a block ends with `;`**:
assignments, `load`, `say`, `show`, `plot`, `jmp`, `give` and the rest. Lines that open or close a block (`over`,
`when`, `otherwise`, `repeat`, `while`, `for each`, `define`, `chart`, and every `end`) do not take one.

```scrub nocheck
load "prices.csv" as px;           # a statement: ends with ;
over px                            # a block: no ;
    say close;
end
```

A statement may run over several lines: a line carries on to the next if it ends with an operator, a comma or an
opening bracket, or if the next line starts with `and`, `or`, `where`, `by` or `on`. You can also put several
statements on one line (`a = 1; b = 2;`). Forgetting a `;` is reported as `missing ; at the end of this statement`
on the line where it should be.

## Variables and types

```scrub
count = 0;              # int
price = 99.5;           # float
ready = true;           # bool
name = "NQ";            # text
```

The first assignment fixes the type. Whole numbers are `int`, numbers with a decimal point are `float`, and
arithmetic widens on its own (`int` to `float`) but never narrows. You can state the type if you like:

```scrub
float size = 10;
list of float prices = [1.5, 2, 3.25];
```

| Type | Holds | Notes |
|---|---|---|
| `int` | whole numbers | 64-bit. Overflow is a runtime error that names the row |
| `float` | decimals | 64-bit. `7 / 2` is `3.5`. Use `div` and `mod` for integer division |
| `bool` | `true` / `false` | |
| `text` | strings | `"..."` with `{expr}` interpolation |
| `time` | a moment in time | has `.hour .minute .day .month .year .weekday .clock` |
| `clock` | a time of day | written `09:30` or `16:00:15` |
| `list of T` | a sequence | a column is a read-only list |
| `table` | named, typed columns | datasets, `record` results, Python DataFrames |
| `matrix` | a 2-D array of floats | results of linear algebra functions |
| `any` | a dynamic value | what Python returns when it cannot be typed |

Exact types, when you need them: `!int` (32-bit), `!long` (64-bit), `!float` (32-bit), `!double` (64-bit).

```scrub
!float small = 0.25;
!long huge = 3000000000;
```

A running total that starts as a whole number cannot take a decimal later, so start accumulators with a decimal point:
`total = 0.0`, or declare `float total = 0`.

Converting: `x as int`, `x as float`, `x as text`, or the functions `round(x)`, `floor(x)`, `ceil(x)`. Scrub never
narrows silently, so assigning a `float` to an `int` variable is an error with that advice.

Dates and times are literals: `2024-03-15`, `2024-03-15 09:30`, `09:30`.

## Arithmetic and comparison

`+ - * /` as usual. `div` and `mod` are the integer versions (`-7 div 2` is `-4`, `-7 mod 3` is `2`), `^` is
power. Compound forms: `+= -= *= /=`.

Comparisons: `< <= > >= == !=`. Words work too: `x is 5`, `x is not 5`, `x is between 1 and 10` (inclusive),
`t is before 09:30`, `t is after 16:00`, `x in [1, 2, 3]`, `a crosses above b`, `a crosses below b`. Combine with
`and`, `or`, `not`.

`nan` and `inf` are constants. Comparisons with `nan` are false. Test it with `x is nan`.

## Saying things

```scrub
x = 0.123456;
say "plain {x}";
say "percent {x as percent}";          # 12.35%
say "places {x to 2 places}";          # 0.12
say "money {1234567.891 as money}";    # $1,234,567.89
say "whole {1234567.891 as int}";      # 1234568
say "science {1234567.891 as sci}";    # 1.23457e6
```

Times format as `{t as date}`, `{t as time}` or `{t as clock}`. `show` prints a value or table with its name, and in the
app tables appear as sortable grids. `debug "..."` prints to the error stream only when you run with debug on.

## Conditions

```scrub
for each x in [-5, 0, 5, 50]
    when x < 0
        say "{x} negative";
    otherwise when x == 0
        say "{x} zero";
    otherwise when x is between 1 and 10
        say "{x} small";
    otherwise
        say "{x} big";
    end
end

when 2 > 1 then say "one-line form";
```

`when` is "if", `otherwise when` is "else if", `otherwise` is "else".

## Loops

```scrub
repeat 3 times
    say "again";
end

n = 0;
while n < 100
    n += 7;
    when n > 30
        stop;            # leaves the innermost loop
    end
end

for each word in ["a", "b", "c"]
    say word;
end
```

`for each` also walks a column (`for each c in px.close`) or the rows of a table (`for each r in first 3 of px`, with fields as
`r.close`). Looping over a whole dataset row by row is what `over` is for: see [over, jmp and branch](over-jmp-branch.md).

## Functions

```scrub
define clamp(v, lo, hi) gives float
    when v < lo
        give lo;
    end
    when v > hi
        give hi;
    end
    give v;
end

say "{clamp(5, 0, 3)}";
```

Parameter types are worked out at each call, so `clamp` works on ints and floats alike. You can annotate them
(`define greet(text who)`). A function can give several values: `give mean(xs), max(xs)` and
`m, hi = stats(xs)`. Functions see their parameters and global variables, not the columns of a table unless you
pass them in.

## Lists

```scrub
xs = [3, 1, 2];
say "{xs} has {count(xs)} items, sum {sum(xs)}";
say "second item: {xs at 1}";
list of float empty = [];
```

Reading outside a list or column never crashes. You get `nan` for floats and `0`, `""` or `false` for the rest.

## Names

Names are letters, digits and `_`, not starting with a digit. These words are reserved and cannot be used as
names:

```text
load use python module as over from to step when then otherwise end walk limit branch at in give
jmp skip stop repeat times while for each record define gives show say debug plot chart using with
save where sort by desc asc summarize join on left first last of select drop rename stack describe
add and or not is between before after crosses above below ago true false none outer idx
int float bool text time clock list table any matrix tz
```

A variable may not have the same name as a column of the table being looped over (`close = 5` inside
`over px` is an error), so you never overwrite data by accident.
