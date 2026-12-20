# Python

Scrub can call functions from your own Python files, or from any installed Python module, and use whatever they
return: a number, text, a list, a table, a tuple.

```scrub
load "prices.csv" as px;
use python "helpers.py" as helpers;
use python module "scipy.stats" as st;

say "score {helpers.score(px.close, 3)}";
z = helpers.zscores(px.close);
lo, hi = helpers.spread(px.close);
say "z of the first row {z at 0}, spread {lo} to {hi}";
say "skew {st.skew(px.close)}";
```

`helpers.py`:

```python
import numpy as np

def score(xs: list[float], n: int) -> float:
    xs = np.asarray(xs, dtype=float)
    return float(xs[-n:].mean() - xs.mean())

def zscores(xs: list[float]) -> list[float]:
    a = np.asarray(xs, dtype=float)
    return list((a - a.mean()) / a.std())

def spread(xs: list[float]) -> tuple[float, float]:
    return float(min(xs)), float(max(xs))
```

## How it works

- `use python "file.py" as name` imports a file (relative to your script). `use python module "pkg.mod" as name`
  imports an installed module.
- Python runs in a separate worker process, so a crash or a heavy import never takes Scrub down, and your
  compiled program stays fast. The worker starts the first time you call into Python and, in a notebook, stays alive
  between cells, so imports and module-level state persist.
- Results are converted for you. Numbers, text and booleans are what they look like. A list or a NumPy array of
  numbers is a `list of float` (or `int`). A tuple becomes several values: `lo, hi = helpers.spread(xs)`. A pandas
  DataFrame becomes a `table`. A dictionary becomes a record whose fields you read with a dot.
- **Type annotations make the result typed.** `-> float` gives a `float`, `-> list[float]` a `list of float`,
  `-> tuple[float, float]` two floats. Without annotations the result has type `any`: it works wherever a value is
  needed (arithmetic, `say`, passing on to another call), and is checked when it is used.
- Arguments go the other way the same way. A column or list becomes a Python list (or a NumPy array if you annotate
  `np.ndarray`), a table becomes a dictionary of columns, or a DataFrame if the project's `[python] tables_as` is
  `"pandas"`.

## Errors

An exception in Python stops the program with the message and the traceback, shown against the Scrub line that made
the call:

```text
runtime error: bad input from python
```

## Settings

In `scrub.toml`:

```toml
[python]
exe = "auto"          # path to python, or "auto" (the py launcher, then python on PATH)
paths = []            # extra folders added to sys.path
tables_as = "dict"    # dict | pandas | numpy
```

Python 3.9 or later is needed. NumPy and pandas are only required if your own functions use them.
