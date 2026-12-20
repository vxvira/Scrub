# Data and column maps

## Loading

```scrub nocheck
load "prices.csv" as px;
load "ticks.parquet" as ticks;
load "nq_1m.csv" as nq tz "America/New_York";
load "odd.csv" as odd using "odd.scrubmap";
```

`load` picks the reader from the file extension (`.csv` or `.parquet`). Paths are relative to the script (or to the
project folder, see `[run] cwd` in [Configuration](configuration.md)). The alias after `as` is the table's name.

A path can also be absolute and point anywhere on the machine. In text, `\` starts an escape, so write Windows paths
with forward slashes (`"C:/Users/me/Data/nq.csv"`) or double every backslash (`"C:\\Users\\me\\Data\\nq.csv"`).

## Adding datasets by path

The **Datasets** view lists the data files of the open folder and the tables a notebook has loaded. To see a file
that lives somewhere else, use **Add a dataset by path...** (the `+` in the view's title bar) and type or paste its
path, or **Browse for datasets...** to pick files. The files appear under *Added by path*, and the list is
remembered (per host, when you work on a synced host). Click a file to open it in the data viewer. The copy button
puts a ready `load "..." as name;` statement on the clipboard, and the `x` removes the file from the list (it never
touches the file). A file that has moved or been deleted stays in the list marked *missing*.

The first time a file is loaded, Scrub converts it into a column cache next to its other caches. Later runs
memory-map that cache, so a 5 GB file opens in milliseconds and never has to fit in RAM. The cache is keyed on the
file's path, size, modification time and its column map, so changing any of them rebuilds it automatically.

CSV files are read in one streaming pass with bounded memory. For Parquet only the columns your program uses are read.

## Column names

Every column gets a name you can use in code. Unless you map it yourself (below), Scrub normalizes the header:

1. trim spaces and lower-case it,
2. replace runs of anything other than letters and digits with `_`, and trim `_` from the ends,
3. add `c_` in front if the result is empty or starts with a digit,
4. add `_2`, `_3` ... if two columns end up with the same name,
5. add a trailing `_` if the name is a reserved word of the language.

So `Last Px` becomes `last_px`, `2nd bid` becomes `c_2nd_bid`, and `time` becomes `time_`. A file without a header
names its columns `c0`, `c1`, `c2`, ...

## Types

Types are inferred from the data: `int` if every value is a whole number, `float` for other numbers, `bool` for
`true`/`false`, `time` for ISO-8601 dates and timestamps (`2024-03-15`, `2024-03-15 09:30:00`,
`2024-03-15T09:30:00.123456789Z`, with or without an offset), and `text` otherwise. Times are stored as
nanoseconds since the Unix epoch in UTC. Timestamps without an offset are read in the zone you give with `tz` (default UTC).

Missing values (`""`, `NA`, `N/A`, `null`, `NaN`, `-` by default) become `nan` for numbers and empty text for text.

## Column maps (`.scrubmap`)

A column map tells Scrub how to read one file: which header becomes which name, what type to use, how to parse
dates, which rows to skip. It is a small TOML file. Scrub finds it in this order:

1. the file named in `load ... using "x.scrubmap"`,
2. `<datafile>.scrubmap` next to the data file (for `nq_1m.csv` that is `nq_1m.csv.scrubmap`),
3. `<project>/mappings/<datafile>.scrubmap`.

```toml
version = 1

[file]
header = "auto"            # true, false or "auto"
delimiter = "auto"         # "," ";" "\t" "|" or "auto"
skip_rows = 0
comment = ""               # lines starting with this are ignored, for example "#"
null_values = ["", "NA", "N/A", "null", "NaN", "-"]
decimal = "."              # "," for European number formats
tz = "UTC"                 # zone for timestamps that carry no offset

[columns]                  # <source header or 0-based index> = <name to use in code>
"Last Px" = "close"
"ts_event" = "clock"
5 = "volume"               # by index, for files with no header

[columns.when]             # the long form for one column
source = "Trade Date"
type = "time"              # int, float, bool, text or time
format = "%m/%d/%Y %H:%M"

[options]
keep_unmapped = true       # unmapped columns stay, with normalized names
primary_time = "when"      # which column `.hour`, `.weekday` ... come from
```

A custom name must be a valid identifier. If it is one of the reserved words (`time`, `clock`, `end` ...), Scrub
registers it with a trailing underscore, exactly as it does for a header with that name: `"ts_event" = "clock"` is
written `clock_` in code, and the map editor shows the final name.

Date formats use `%Y %m %d %H %M %S %f %z %b %B %y %p %j`, plus `%s` (epoch seconds) and `%Q` (epoch milliseconds).

### Seeing what you are mapping

Open a `.scrubmap` in the app and the data file's first rows appear beside it, twice: the **raw** text exactly as it is in
the file, and the **mapped** table with your names, types and parsed values. The preview updates as you type, before you
save. Use **Create column map** on a data file to start from a draft with every header already normalized.

From a terminal:

```text
scrub data excerpt prices.csv
scrub data draft prices.csv
```

## Saving

```scrub nocheck
save big "big_rows.csv";
save big "big_rows.parquet";
```

The extension chooses the format.

## Tables that do not come from files

Tables are not only market data. A survey, a log, the result of `record`, a table returned from Python are all
tables and work with `over`, `where`, `summarize` and the rest. See [Tables](tables.md).
