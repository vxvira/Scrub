//! `scrub-data`: command-line front end for the ingestion library. Every command prints JSON on stdout
//! (errors go to stderr with a non-zero exit code).

use std::io::{Read, Write};
use std::path::{Path, PathBuf};

use anyhow::{Context, Result, bail};
use clap::{Args, Parser, Subcommand};
use scrub_data::*;

#[derive(Parser)]
#[command(name = "scrub-data", version, about = "CSV/Parquet ingestion into the Scrub columnar cache")]
struct Cli {
    #[command(subcommand)]
    cmd: Cmd,
}

#[derive(Args, Clone)]
struct MapArgs {
    /// Mapping file (.scrubmap). Default lookup: <file>.scrubmap, then <project>/mappings/<file>.scrubmap.
    #[arg(long)]
    map: Option<PathBuf>,
    /// Mapping text from a file, or `-` for stdin (overrides --map; used for unsaved editor text).
    #[arg(long)]
    map_text: Option<String>,
    /// Project directory for the mappings/ lookup.
    #[arg(long)]
    project: Option<PathBuf>,
}

#[derive(Subcommand)]
enum Cmd {
    /// Cheap schema of a file
    Probe {
        file: PathBuf,
        #[command(flatten)]
        m: MapArgs,
    },
    /// Build or reuse the columnar cache
    Ingest {
        file: PathBuf,
        /// Cache root; entries go to <cache-dir>/data/<key>/
        #[arg(long)]
        cache_dir: PathBuf,
        /// Comma-separated mapped column names to keep
        #[arg(long, value_delimiter = ',')]
        columns: Option<Vec<String>>,
        #[arg(long, default_value_t = 0)]
        threads: usize,
        /// Zone for timestamps without an offset when the mapping has no tz
        #[arg(long)]
        tz: Option<String>,
        /// CSV read window in MiB (default 64)
        #[arg(long)]
        chunk_mb: Option<f64>,
        #[command(flatten)]
        m: MapArgs,
    },
    /// First rows raw and mapped, as the app shows them
    Excerpt {
        file: PathBuf,
        #[arg(long, default_value_t = 40)]
        rows: usize,
        #[command(flatten)]
        m: MapArgs,
    },
    /// Starter .scrubmap for a file
    Draft {
        file: PathBuf,
        /// Print the mapping text instead of JSON
        #[arg(long)]
        raw: bool,
    },
    /// Write a cache directory as CSV
    Tocsv { dir: PathBuf, out: PathBuf },
    /// Write a cache directory as Parquet (zstd)
    Toparquet { dir: PathBuf, out: PathBuf },
    /// Cache key of a file + mapping
    Key {
        file: PathBuf,
        #[command(flatten)]
        m: MapArgs,
    },
    /// Generate a synthetic CSV (timestamp + N numeric columns) for benchmarks
    #[command(hide = true)]
    GenCsv {
        out: PathBuf,
        #[arg(long)]
        mb: f64,
        #[arg(long, default_value_t = 10)]
        cols: usize,
    },
}

fn load_map(file: &Path, m: &MapArgs) -> Result<Mapping> {
    if let Some(t) = &m.map_text {
        let text = if t == "-" {
            let mut s = String::new();
            std::io::stdin().read_to_string(&mut s)?;
            s
        } else {
            std::fs::read_to_string(t).with_context(|| format!("reading {t}"))?
        };
        return Mapping::parse(text.strip_prefix('\u{feff}').unwrap_or(&text));
    }
    Ok(load_mapping_for(file, m.map.as_deref(), m.project.as_deref())?.0)
}

fn print(v: &impl serde::Serialize) -> Result<()> {
    let out = std::io::stdout();
    let mut o = out.lock();
    serde_json::to_writer(&mut o, v)?;
    writeln!(o)?;
    Ok(())
}

fn gen_csv(out: &Path, mb: f64, cols: usize) -> Result<()> {
    let target = (mb * 1048576.0) as u64;
    let mut w = std::io::BufWriter::with_capacity(1 << 20, std::fs::File::create(out)?);
    write!(w, "ts_event")?;
    for c in 0..cols {
        write!(w, ",f{c}")?;
    }
    writeln!(w)?;
    let mut x: u64 = 0x9E37_79B9_7F4A_7C15;
    let mut written = 0u64;
    let mut ts: i64 = 1_710_495_000_000_000_000;
    let mut line = String::new();
    while written < target {
        use std::fmt::Write as _;
        line.clear();
        ts += 1_000_000 + ((x >> 33) % 5_000_000) as i64;
        let secs = ts.div_euclid(1_000_000_000);
        let nanos = ts.rem_euclid(1_000_000_000);
        let (y, mo, d) = scrub_data::time::civil_from_days(secs.div_euclid(86_400));
        let tod = secs.rem_euclid(86_400);
        let _ = write!(line, "{y:04}-{mo:02}-{d:02}T{:02}:{:02}:{:02}.{nanos:09}Z", tod / 3600, tod % 3600 / 60, tod % 60);
        for c in 0..cols {
            x ^= x << 13;
            x ^= x >> 7;
            x ^= x << 17;
            if c % 3 == 2 {
                let _ = write!(line, ",{}", x % 100_000);
            } else {
                let _ = write!(line, ",{}.{:04}", (x >> 20) % 50_000, x % 10_000);
            }
        }
        line.push('\n');
        w.write_all(line.as_bytes())?;
        written += line.len() as u64;
    }
    w.flush()?;
    Ok(())
}

fn run() -> Result<()> {
    let cli = Cli::parse();
    match cli.cmd {
        Cmd::Probe { file, m } => {
            let map = load_map(&file, &m)?;
            print(&probe(&file, &map)?)
        }
        Cmd::Ingest { file, cache_dir, columns, threads, tz, chunk_mb, m } => {
            if let Some(mb) = chunk_mb {
                set_chunk_bytes((mb * 1048576.0) as usize);
            }
            let map = load_map(&file, &m)?;
            let opts = IngestOpts { cache_dir, columns, threads, tz_default: tz };
            print(&ingest(&file, &map, &opts)?)
        }
        Cmd::Excerpt { file, rows, m } => {
            let map = load_map(&file, &m)?;
            print(&excerpt(&file, Some(&map), rows)?)
        }
        Cmd::Draft { file, raw } => {
            let text = draft_mapping(&file)?;
            if raw { print!("{text}"); Ok(()) } else { print(&serde_json::json!({ "text": text })) }
        }
        Cmd::Tocsv { dir, out } => {
            scol_to_csv(&dir, &out)?;
            print(&serde_json::json!({ "ok": true, "out": out }))
        }
        Cmd::Toparquet { dir, out } => {
            scol_to_parquet(&dir, &out)?;
            print(&serde_json::json!({ "ok": true, "out": out }))
        }
        Cmd::Key { file, m } => {
            let map = load_map(&file, &m)?;
            let key = cache_key(&file, &map.to_text())?;
            print(&serde_json::json!({ "key": key }))
        }
        Cmd::GenCsv { out, mb, cols } => {
            if mb <= 0.0 {
                bail!("--mb must be positive");
            }
            gen_csv(&out, mb, cols)?;
            print(&serde_json::json!({ "ok": true, "out": out }))
        }
    }
}

fn main() {
    if let Err(e) = run() {
        eprintln!("error: {e:#}");
        std::process::exit(1);
    }
}
