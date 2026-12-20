# Contract rollover

Futures trade as separate contracts (NQH6, NQM6, ...). Each one expires, so a long history is a pile of files. Rollover
stitches them into one continuous table, switching from each contract to the next by rules you write in a config file.

```scrub nocheck
load "data/NQ*.parquet" as nq roll "nq";

over nq
    say "{time_}  {contract}  {close}";
end
```

`roll "nq"` turns rollover on for that `load`. Without it nothing changes. The path is a folder (every `.csv` and
`.parquet` file in it) or a pattern such as `data/NQ*.parquet` in the last part of the path. The file name without its
extension is the contract name, so name the files after the contracts: `NQH6.parquet`, `NQM6.parquet`.

The result has the same columns as the files plus a text column `contract` that names the contract each row came from.
Every contract file needs the same columns, so use one `.scrubmap` (`load ... using "nq.scrubmap" roll "nq"`).

## rollover.toml

Scrub reads `rollover.toml` from the project folder, then from the config folder. Each section is a named rule set, and
`roll "nq"` uses `[nq]`.

```toml
[nq]
rule = "volume"            # volume | date | schedule
confirm_days = 2           # volume: the next contract must lead this many days in a row
volume = "volume"          # volume: the volume column (default "volume"; without one, rows per day are counted)
adjust = "difference"      # none | difference | ratio
adjust_on = "close"        # the price compared at each join (default close, price or last)
price = ["open", "high", "low", "close"]   # columns that get adjusted (default: the usual price columns)
order = "first_time"       # first_time | name | expiry: the order of the contracts

[es]
rule = "date"
days_before_expiry = 8     # date: roll this many days before expiry
adjust = "ratio"

[es.expiry]                # optional: contract name = expiry date (otherwise read from the name)
ESH6 = "2026-03-20"

[cl]
rule = "schedule"          # one roll date per join, oldest first
schedule = ["2026-02-13", "2026-03-13"]
```

### Rules

| `rule` | The roll happens |
|---|---|
| `volume` | on the first day the next contract's volume is higher than the current one's, for `confirm_days` days in a row. If it never is, the current contract is used until its data ends. |
| `date` | `days_before_expiry` days before the contract expires. Expiry comes from `[name.expiry]`, or is read from the contract name: `NQH6`, `NQH26`, `NQ_H2026`, `NQ_202603` and `NQ-2026-03` all mean the third Friday of March 2026. |
| `schedule` | on the dates you list, one per join. |

Rolls happen at the start of a UTC day. Each contract supplies the rows between its two rolls, and time must be sorted in each file.

### Price adjustment

`adjust = "none"` leaves prices as they traded, so there is a gap at every join. `difference` adds the join's gap to every
earlier row (the series stays in points and ends on the real prices of the latest contract). `ratio` multiplies by the
price ratio instead, which keeps percentage moves right. The gap at a join is the first price of the new contract minus the
last price of the old one, both read from `adjust_on`. Adjusted columns must be floats.

## Notes

- The stitched series is cached like any dataset; it is rebuilt when a contract file or the rules change.
- Errors name the problem: a missing `rollover.toml`, an unknown rule set, files with different columns, or a
  contract whose expiry cannot be read from its name.
- `roll` is a clause of `load`, so it combines with `tz` and `using`.
