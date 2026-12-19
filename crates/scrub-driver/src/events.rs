//! Event plumbing: the `Sink` the pipelines report to, tailing of the program's `SCRUB_EVENTS` NDJSON file and
//! normalization of its lines into `run.output` payloads.

use serde_json::{Value as Json, json};
use std::io::{Read, Seek, SeekFrom};
use std::path::{Path, PathBuf};
use std::sync::Arc;
use std::sync::atomic::{AtomicBool, Ordering};
use std::thread::JoinHandle;
use std::time::Duration;

pub trait Sink: Send + Sync {
    fn emit(&self, event: &str, params: Json);
}

pub struct NullSink;
impl Sink for NullSink {
    fn emit(&self, _event: &str, _params: Json) {}
}

/// Splits a byte stream into complete lines, keeping the unterminated tail for the next chunk.
#[derive(Default)]
pub struct LineSplitter {
    partial: Vec<u8>,
}

impl LineSplitter {
    pub fn push(&mut self, bytes: &[u8]) -> Vec<String> {
        self.partial.extend_from_slice(bytes);
        let mut out = vec![];
        let mut start = 0;
        while let Some(p) = self.partial[start..].iter().position(|b| *b == b'\n') {
            let end = start + p;
            let line = String::from_utf8_lossy(&self.partial[start..end]).trim_end_matches('\r').to_string();
            if !line.trim().is_empty() {
                out.push(line);
            }
            start = end + 1;
        }
        self.partial.drain(..start);
        out
    }

    /// End of stream: an unterminated last line counts if it is complete JSON.
    pub fn finish(&mut self) -> Option<String> {
        let s = String::from_utf8_lossy(&self.partial).trim().to_string();
        self.partial.clear();
        if !s.is_empty() && serde_json::from_str::<Json>(&s).is_ok() { Some(s) } else { None }
    }
}

fn absolutize(file: &str, out_dir: &Path) -> String {
    let p = Path::new(file);
    if p.is_absolute() { file.to_string() } else { crate::util::path_str(&out_dir.join(p)) }
}

/// One NDJSON line from the program -> `run.output` payload (`file` made absolute against the output dir).
pub fn normalize_output(line: &str, out_dir: &Path) -> Option<Json> {
    let v: Json = serde_json::from_str(line).ok()?;
    let o = v.as_object()?;
    let kind = o.get("kind")?.as_str()?;
    let s = |k: &str| o.get(k).and_then(|x| x.as_str()).unwrap_or("").to_string();
    Some(match kind {
        "table" => json!({
            "kind": "table", "title": s("title"),
            "file": absolutize(&s("file"), out_dir),
            "rows": o.get("rows").cloned().unwrap_or(json!(0)),
            "cols": o.get("cols").cloned().unwrap_or(json!(0)),
        }),
        "plot" => json!({"kind": "plot", "title": s("title"), "file": absolutize(&s("file"), out_dir)}),
        "value" => json!({"kind": "value", "name": s("name"), "text": s("text")}),
        _ => {
            // forward-compatible: unknown kinds keep their fields, files become absolute
            let mut m = o.clone();
            if let Some(f) = o.get("file").and_then(|f| f.as_str()) {
                m.insert("file".into(), json!(absolutize(f, out_dir)));
            }
            Json::Object(m)
        }
    })
}

/// Background tail of the events file. `on_line(raw, normalized)` runs on the tail thread, in file order.
pub struct Tailer {
    stop: Arc<AtomicBool>,
    handle: Option<JoinHandle<()>>,
}

impl Tailer {
    pub fn start(events: PathBuf, out_dir: PathBuf, on_line: Arc<dyn Fn(&str, Option<Json>) + Send + Sync>) -> Tailer {
        let stop = Arc::new(AtomicBool::new(false));
        let stop2 = stop.clone();
        let handle = std::thread::spawn(move || {
            let mut offset = 0u64;
            let mut splitter = LineSplitter::default();
            let mut buf = vec![0u8; 64 * 1024];
            loop {
                let finishing = stop2.load(Ordering::SeqCst);
                // read everything currently available
                if let Ok(mut f) = std::fs::File::open(&events) {
                    let len = f.metadata().map(|m| m.len()).unwrap_or(0);
                    if len < offset {
                        offset = 0; // truncated: start over
                        splitter = LineSplitter::default();
                    }
                    if f.seek(SeekFrom::Start(offset)).is_ok() {
                        loop {
                            match f.read(&mut buf) {
                                Ok(0) | Err(_) => break,
                                Ok(n) => {
                                    offset += n as u64;
                                    for line in splitter.push(&buf[..n]) {
                                        let norm = normalize_output(&line, &out_dir);
                                        on_line(&line, norm);
                                    }
                                }
                            }
                        }
                    }
                }
                if finishing {
                    if let Some(last) = splitter.finish() {
                        let norm = normalize_output(&last, &out_dir);
                        on_line(&last, norm);
                    }
                    return;
                }
                std::thread::sleep(Duration::from_millis(20));
            }
        });
        Tailer { stop, handle: Some(handle) }
    }

    /// Signal the end of the run, do a last read and wait for the thread.
    pub fn finish(mut self) {
        self.stop.store(true, Ordering::SeqCst);
        if let Some(h) = self.handle.take() {
            let _ = h.join();
        }
    }
}

impl Drop for Tailer {
    fn drop(&mut self) {
        self.stop.store(true, Ordering::SeqCst);
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::io::Write;
    use std::sync::Mutex;

    #[test]
    fn splitter_handles_partial_lines_and_crlf() {
        let mut s = LineSplitter::default();
        assert!(s.push(b"{\"a\":1}\n{\"b\"").len() == 1);
        let v = s.push(b":2}\r\n\r\n{\"c\":3}");
        assert_eq!(v, vec!["{\"b\":2}".to_string()]);
        assert_eq!(s.finish().as_deref(), Some("{\"c\":3}"));
        let mut s = LineSplitter::default();
        s.push(b"{\"half\":");
        assert!(s.finish().is_none());
    }

    #[test]
    fn normalizes_kinds() {
        let out = Path::new("C:/runs/1/out");
        let t = normalize_output("{\"kind\":\"table\",\"title\":\"trades\",\"file\":\"3.table.json\",\"rows\":123,\"cols\":4}", out).unwrap();
        assert_eq!(t["kind"], "table");
        assert!(t["file"].as_str().unwrap().replace('\\', "/").ends_with("runs/1/out/3.table.json"));
        assert_eq!(t["rows"], 123);
        let p = normalize_output("{\"kind\":\"plot\",\"title\":\"Equity\",\"file\":\"4.plot/plot.json\"}", out).unwrap();
        assert!(p["file"].as_str().unwrap().ends_with("plot.json"));
        let v = normalize_output("{\"kind\":\"value\",\"name\":\"x\",\"text\":\"3.14\"}", out).unwrap();
        assert_eq!(v, json!({"kind":"value","name":"x","text":"3.14"}));
        assert!(normalize_output("not json", out).is_none());
        assert!(normalize_output("{\"nokind\":1}", out).is_none());
    }

    #[test]
    fn tailer_follows_a_growing_file_with_split_writes() {
        let dir = tempfile::tempdir().unwrap();
        let ev = dir.path().join("events.ndjson");
        let got: Arc<Mutex<Vec<Json>>> = Arc::new(Mutex::new(vec![]));
        let g2 = got.clone();
        let t = Tailer::start(
            ev.clone(),
            dir.path().to_path_buf(),
            Arc::new(move |_raw, n| {
                if let Some(n) = n {
                    g2.lock().unwrap().push(n);
                }
            }),
        );
        std::thread::sleep(Duration::from_millis(60)); // file does not exist yet: the tailer must wait for it
        let mut f = std::fs::OpenOptions::new().create(true).append(true).open(&ev).unwrap();
        f.write_all(b"{\"kind\":\"value\",\"name\":\"a\",").unwrap();
        f.flush().unwrap();
        std::thread::sleep(Duration::from_millis(80));
        assert!(got.lock().unwrap().is_empty(), "a partial line must not be emitted");
        f.write_all(b"\"text\":\"1\"}\n{\"kind\":\"value\",\"name\":\"b\",\"text\":\"2\"}\n").unwrap();
        f.write_all(b"{\"kind\":\"value\",\"name\":\"c\",\"text\":\"3\"}").unwrap(); // no trailing newline
        f.flush().unwrap();
        drop(f);
        t.finish();
        let g = got.lock().unwrap();
        let names: Vec<&str> = g.iter().map(|v| v["name"].as_str().unwrap()).collect();
        assert_eq!(names, vec!["a", "b", "c"]);
    }
}
