//! Search over the exported function catalog, for tools that have no UI (the MCP server): "what computes a moving
//! average?", "Black-Scholes price", "how do I spell the standard deviation function".
//!
//! Scoring is plain and predictable: query words are matched against the name, aliases, keywords, summary, category
//! and description of every entry, rarer words count more, exact names win, and an entry that matches every word beats
//! one that matches a few. The app's own search (`app/src/lib/search`) has a larger synonym table; this one is meant
//! to be good enough for a caller that can rephrase and try again.

use serde_json::{Value as Json, json};
use std::collections::HashMap;
use std::path::Path;

/// Letters and digits only, lower case: "Sharpe ratio", "sharpe_ratio" and "SharpeRatio" all become "sharperatio".
fn norm(s: &str) -> String {
    s.chars().filter(|c| c.is_alphanumeric()).flat_map(|c| c.to_lowercase()).collect()
}

pub struct Entry {
    pub kind: &'static str,
    pub name: String,
    name_lc: String,
    name_norm: String,
    aliases: Vec<String>,
    category: String,
    pub summary: String,
    keywords: Vec<String>,
    description: String,
    pub raw: Json,
    // word sets per field, for scoring
    w_name: Vec<String>,
    w_alias: Vec<String>,
    w_kw: Vec<String>,
    w_sum: Vec<String>,
    w_cat: Vec<String>,
    w_desc: Vec<String>,
}

pub struct Catalog {
    entries: Vec<Entry>,
    df: HashMap<String, u32>,
    pub pages: Vec<Json>,
}

const STOP: &[&str] = &["a", "an", "the", "of", "to", "for", "in", "on", "and", "or", "is", "are", "with", "by", "from", "how", "do", "i", "what", "which", "that", "this", "it", "as", "at", "be", "can", "get", "function", "calculate", "compute", "find"];

fn stem(w: &str) -> String {
    let w = w.to_lowercase();
    for (suf, min) in [("ies", 5), ("ing", 6), ("ed", 5), ("es", 5), ("s", 4)] {
        if w.len() >= min && w.ends_with(suf) && !w.ends_with("ss") {
            return if suf == "ies" { format!("{}y", &w[..w.len() - 3]) } else { w[..w.len() - suf.len()].to_string() };
        }
    }
    w
}

/// Lower-case words of a text, split on anything that is not a letter or digit, lightly stemmed.
pub fn words(text: &str) -> Vec<String> {
    let mut out = vec![];
    let mut cur = String::new();
    for ch in text.chars() {
        if ch.is_alphanumeric() {
            cur.push(ch);
        } else if !cur.is_empty() {
            out.push(stem(&cur));
            cur.clear();
        }
    }
    if !cur.is_empty() {
        out.push(stem(&cur));
    }
    out
}

fn strs(v: &Json, k: &str) -> Vec<String> {
    v.get(k).and_then(|x| x.as_array()).map(|a| a.iter().filter_map(|s| s.as_str().map(String::from)).collect()).unwrap_or_default()
}

fn s(v: &Json, k: &str) -> String {
    v.get(k).and_then(|x| x.as_str()).unwrap_or_default().to_string()
}

fn make(kind: &'static str, v: &Json) -> Entry {
    let (name, aliases, keywords) = (s(v, "name"), strs(v, "aliases"), strs(v, "keywords"));
    let (category, summary, description) = (s(v, "category"), s(v, "summary"), s(v, "description"));
    Entry {
        kind,
        name_lc: name.to_lowercase(),
        name_norm: norm(&name),
        w_name: words(&name),
        w_alias: aliases.iter().flat_map(|a| words(a)).collect(),
        w_kw: keywords.iter().flat_map(|a| words(a)).collect(),
        w_sum: words(&summary),
        w_cat: words(&category),
        w_desc: words(&description),
        name,
        aliases,
        category,
        summary,
        keywords,
        description,
        raw: v.clone(),
    }
}

impl Catalog {
    pub fn load(stdlib_dir: &Path) -> Result<Catalog, String> {
        let v: Json = serde_json::from_str(&crate::catalog::export_text(stdlib_dir)).map_err(|e| format!("catalog is not valid JSON: {e}"))?;
        Ok(Catalog::from_json(&v))
    }

    pub fn from_json(v: &Json) -> Catalog {
        let mut entries = vec![];
        for (section, kind) in [("functions", "function"), ("constants", "constant"), ("keywords", "keyword")] {
            for e in v.get(section).and_then(|x| x.as_array()).into_iter().flatten() {
                entries.push(make(kind, e));
            }
        }
        let mut df: HashMap<String, u32> = HashMap::new();
        for e in &entries {
            let mut seen: Vec<&String> = e.w_name.iter().chain(&e.w_alias).chain(&e.w_kw).chain(&e.w_sum).chain(&e.w_cat).collect();
            seen.sort();
            seen.dedup();
            for w in seen {
                *df.entry(w.clone()).or_insert(0) += 1;
            }
        }
        Catalog { entries, df, pages: v.get("pages").and_then(|x| x.as_array()).cloned().unwrap_or_default() }
    }

    pub fn len(&self) -> usize {
        self.entries.len()
    }

    fn idf(&self, w: &str) -> f64 {
        let n = self.entries.len().max(1) as f64;
        let d = *self.df.get(w).unwrap_or(&0) as f64;
        ((n + 1.0) / (d + 1.0)).ln().max(0.2)
    }

    fn score(&self, e: &Entry, query: &str, qw: &[String]) -> f64 {
        let q_lc = query.trim().to_lowercase();
        let q_norm = norm(query);
        let mut total = 0.0;
        if e.name_norm == q_norm {
            total += 200.0;
        } else if e.aliases.iter().any(|a| norm(a) == q_norm) {
            total += 170.0;
        } else if q_norm.len() >= 3 && e.name_norm.starts_with(&q_norm) {
            total += 40.0;
        }
        let mut matched = 0usize;
        for w in qw {
            let idf = self.idf(w);
            let hit = |ws: &Vec<String>| ws.iter().any(|x| x == w);
            let prefix = |ws: &Vec<String>| w.len() >= 3 && ws.iter().any(|x| x.starts_with(w.as_str()));
            let mut best = 0.0f64;
            if hit(&e.w_name) {
                best = best.max(30.0);
            } else if prefix(&e.w_name) {
                best = best.max(14.0);
            }
            if hit(&e.w_alias) {
                best = best.max(26.0);
            } else if prefix(&e.w_alias) {
                best = best.max(10.0);
            }
            if hit(&e.w_kw) {
                best = best.max(20.0);
            } else if prefix(&e.w_kw) {
                best = best.max(8.0);
            }
            if hit(&e.w_sum) {
                best = best.max(12.0);
            }
            if hit(&e.w_cat) {
                best = best.max(8.0);
            }
            if hit(&e.w_desc) {
                best = best.max(3.0);
            }
            if best > 0.0 {
                matched += 1;
                total += best * idf;
            }
        }
        if qw.len() > 1 {
            total *= 0.55 + 0.45 * (matched as f64 / qw.len() as f64);
            if matched == qw.len() {
                total *= 1.35;
            }
            // the whole phrase in a keyword or near the start of the summary is the best evidence there is
            if q_norm.len() >= 5 {
                if e.keywords.iter().any(|k| norm(k) == q_norm) {
                    total += 140.0;
                } else if e.keywords.iter().any(|k| norm(k).contains(&q_norm)) {
                    total += 50.0;
                }
                let sum_lc = e.summary.to_lowercase();
                if let Some(pos) = sum_lc.find(&q_lc) {
                    total += 25.0 + 35.0 * (1.0 - (pos as f64 / sum_lc.len().max(1) as f64));
                }
            }
        }
        if total > 0.0 {
            total = (total - e.summary.len() as f64 * 0.04).max(1.0); // between equals, the more focused entry wins
        }
        if matched == 0 && total < 100.0 {
            return 0.0;
        }
        total
    }

    /// Best matches for a free-text query, best first. `kind` limits to "function", "constant" or "keyword".
    pub fn search(&self, query: &str, limit: usize, kind: Option<&str>) -> Vec<Json> {
        let qw: Vec<String> = words(query).into_iter().filter(|w| !STOP.contains(&w.as_str())).collect();
        let qw = if qw.is_empty() { words(query) } else { qw };
        let mut scored: Vec<(f64, &Entry)> = self
            .entries
            .iter()
            .filter(|e| kind.is_none_or(|k| e.kind == k))
            .map(|e| (self.score(e, query, &qw), e))
            .filter(|(sc, _)| *sc > 0.0)
            .collect();
        scored.sort_by(|a, b| b.0.partial_cmp(&a.0).unwrap_or(std::cmp::Ordering::Equal).then_with(|| a.1.name.cmp(&b.1.name)));
        scored
            .into_iter()
            .take(limit.clamp(1, 50))
            .map(|(sc, e)| {
                let mut o = json!({"name": e.name, "kind": e.kind, "summary": e.summary, "category": e.category, "score": (sc * 10.0).round() / 10.0});
                for k in ["sig", "syntax", "type", "value", "unit"] {
                    if let Some(v) = e.raw.get(k) {
                        o[k] = v.clone();
                    }
                }
                if !e.aliases.is_empty() {
                    o["aliases"] = json!(e.aliases);
                }
                o
            })
            .collect()
    }

    /// Everything the catalog knows about one name or alias (case-insensitive).
    pub fn describe(&self, name: &str) -> Option<Json> {
        let n = name.trim().to_lowercase();
        let e = self.entries.iter().find(|e| e.name_lc == n).or_else(|| self.entries.iter().find(|e| e.aliases.iter().any(|a| a.to_lowercase() == n)))?;
        let mut o = e.raw.clone();
        o["kind"] = json!(e.kind);
        let _ = &e.description;
        Some(o)
    }

    /// Names close to `name`, for "did you mean" answers.
    pub fn suggest(&self, name: &str, limit: usize) -> Vec<String> {
        self.search(name, limit, None).iter().filter_map(|r| r["name"].as_str().map(String::from)).collect()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn cat() -> Catalog {
        let home = crate::paths::find_home().expect("repo home");
        Catalog::load(&home.join("stdlib")).unwrap()
    }

    /// `SCRUB_Q="a query" cargo test -p scrub-driver --lib dump_query -- --ignored --nocapture`
    #[test]
    #[ignore]
    fn dump_query() {
        let c = cat();
        for q in std::env::var("SCRUB_Q").unwrap_or_default().split('|') {
            println!("== {q}");
            for r in c.search(q, 8, None) {
                println!("  {:7.1} {:10} {:28} {}", r["score"].as_f64().unwrap(), r["kind"].as_str().unwrap(), r["name"].as_str().unwrap(), r["summary"].as_str().unwrap().chars().take(70).collect::<String>());
            }
        }
    }

    #[test]
    fn finds_the_usual_suspects() {
        let c = cat();
        assert!(c.len() > 3000);
        // (query, names any of which must be in the top 3)
        let cases: &[(&str, &[&str])] = &[
            ("moving average", &["sma", "ema", "wma"]),
            ("standard deviation", &["stdev", "stdev_pop"]),
            ("simple moving average", &["sma"]),
            ("black scholes call price", &["bs_call", "black_scholes_call", "bs_price", "black_scholes"]),
            ("normal cdf", &["normcdf"]),
            ("correlation between two series", &["corr", "correlation", "pearson", "pearson_r"]),
            ("relative strength index", &["rsi"]),
            ("sharpe ratio", &["sharpe_ratio"]),
        ];
        let mut failed = vec![];
        for (q, want) in cases {
            let top: Vec<String> = c.search(q, 3, None).iter().map(|r| r["name"].as_str().unwrap().to_string()).collect();
            if !want.iter().any(|w| top.iter().any(|t| t == w)) {
                failed.push(format!("{q}: got {top:?}, wanted one of {want:?}"));
            }
        }
        assert!(failed.len() <= 1, "search misses:\n{}", failed.join("\n"));
        // an exact name or alias is always first
        assert_eq!(c.search("popcount", 3, None)[0]["name"], "popcount");
        assert_eq!(c.search("hamming_weight", 3, None)[0]["name"], "popcount");
        assert!(c.search("qqqqzzzz", 5, None).is_empty());
        let d = c.describe("BIT_COUNT").unwrap();
        assert_eq!(d["name"], "popcount");
        assert!(c.describe("nope_not_a_function").is_none());
        assert!(c.search("pi", 5, Some("constant")).iter().all(|r| r["kind"] == "constant"));
    }
}
