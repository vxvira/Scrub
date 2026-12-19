//! Cache keys and the LRU evictor shared by compiled programs, datasets and cached results.

use crate::util::{dir_size, now_ms};
use std::path::{Path, PathBuf};
use std::sync::Mutex;
use std::time::{Duration, Instant, SystemTime};

/// Stamp of the runtime header tree: (relative path, size, mtime) of every file. A header edit changes the compile-cache
/// key, so stale executables are never reused. Memoized for one second (a compile storm does not re-walk the tree).
pub fn runtime_stamp(home: &Path) -> String {
    static MEMO: Mutex<Option<(PathBuf, Instant, String)>> = Mutex::new(None);
    if let Some((h, t, s)) = MEMO.lock().unwrap().as_ref() {
        if h == home && t.elapsed() < Duration::from_secs(1) {
            return s.clone();
        }
    }
    let mut items: Vec<(String, u64, u128)> = vec![];
    fn walk(root: &Path, dir: &Path, items: &mut Vec<(String, u64, u128)>) {
        let Ok(rd) = std::fs::read_dir(dir) else { return };
        for e in rd.flatten() {
            let p = e.path();
            let Ok(md) = e.metadata() else { continue };
            if md.is_dir() {
                walk(root, &p, items);
            } else {
                let mt = md.modified().ok().and_then(|t| t.duration_since(SystemTime::UNIX_EPOCH).ok()).map(|d| d.as_nanos()).unwrap_or(0);
                let rel = p.strip_prefix(root).unwrap_or(&p).to_string_lossy().replace('\\', "/");
                items.push((rel, md.len(), mt));
            }
        }
    }
    let root = home.join("runtime").join("include");
    walk(&root, &root, &mut items);
    items.sort();
    let mut h = blake3::Hasher::new();
    for (p, l, m) in &items {
        h.update(p.as_bytes());
        h.update(&l.to_le_bytes());
        h.update(&m.to_le_bytes());
    }
    let s = h.finalize().to_hex()[..16].to_string();
    *MEMO.lock().unwrap() = Some((home.to_path_buf(), Instant::now(), s.clone()));
    s
}

/// Identity of this machine's CPU for `-march=native` builds (an exe built for one CPU must not be reused on another
/// when a cache directory is shared or copied).
pub fn cpu_id() -> String {
    #[cfg(target_arch = "x86_64")]
    {
        use core::arch::x86_64::__cpuid;
        let mut brand = Vec::new();
        unsafe {
            let max = __cpuid(0x8000_0000).eax;
            if max >= 0x8000_0004 {
                for leaf in 0x8000_0002..=0x8000_0004u32 {
                    let r = __cpuid(leaf);
                    for reg in [r.eax, r.ebx, r.ecx, r.edx] {
                        brand.extend_from_slice(&reg.to_le_bytes());
                    }
                }
            }
            let f = __cpuid(1);
            let f7 = __cpuid(7);
            let s = String::from_utf8_lossy(&brand).trim_matches(char::from(0)).trim().to_string();
            format!("x86_64:{s}:{:x}:{:x}:{:x}:{:x}", f.eax, f.ecx, f7.ebx, f7.ecx)
        }
    }
    #[cfg(not(target_arch = "x86_64"))]
    {
        format!("{}:{}", std::env::consts::ARCH, std::env::consts::OS)
    }
}

/// Mark a cache entry as just used (LRU bookkeeping).
pub fn touch(dir: &Path) {
    let _ = std::fs::write(dir.join(".used"), now_ms().to_string());
}

fn last_used(dir: &Path) -> SystemTime {
    let mt = |p: &Path| std::fs::metadata(p).and_then(|m| m.modified()).ok();
    mt(&dir.join(".used")).or_else(|| mt(dir)).unwrap_or(SystemTime::UNIX_EPOCH)
}

pub struct EvictReport {
    pub total_before: u64,
    pub removed: Vec<PathBuf>,
    pub freed: u64,
}

/// Remove least-recently-used entries of `bin/`, `results/` and `data/` until the total fits `max_bytes`.
/// Entries used within `protect` are never removed (a run in flight).
pub fn evict(cache_dir: &Path, max_bytes: u64, protect: Duration) -> EvictReport {
    let mut entries: Vec<(SystemTime, u64, PathBuf)> = vec![];
    for sub in ["bin", "results", "data"] {
        let Ok(rd) = std::fs::read_dir(cache_dir.join(sub)) else { continue };
        for e in rd.flatten() {
            let p = e.path();
            if !p.is_dir() || e.file_name().to_string_lossy().starts_with('.') {
                continue;
            }
            entries.push((last_used(&p), dir_size(&p), p));
        }
    }
    let total: u64 = entries.iter().map(|e| e.1).sum();
    let mut rep = EvictReport { total_before: total, removed: vec![], freed: 0 };
    if max_bytes == 0 || total <= max_bytes {
        return rep;
    }
    entries.sort_by_key(|e| e.0);
    let now = SystemTime::now();
    let mut cur = total;
    for (used, size, p) in entries {
        if cur <= max_bytes {
            break;
        }
        if now.duration_since(used).unwrap_or_default() < protect {
            continue;
        }
        if std::fs::remove_dir_all(&p).is_ok() || !p.exists() {
            cur = cur.saturating_sub(size);
            rep.freed += size;
            rep.removed.push(p);
        }
    }
    rep
}

static LAST_EVICT: Mutex<Option<Instant>> = Mutex::new(None);

/// Rate-limited background eviction (at most once a minute).
pub fn evict_soon(cache_dir: PathBuf, max_bytes: u64) {
    {
        let mut l = LAST_EVICT.lock().unwrap();
        if l.is_some_and(|t| t.elapsed() < Duration::from_secs(60)) {
            return;
        }
        *l = Some(Instant::now());
    }
    std::thread::spawn(move || {
        let _ = evict(&cache_dir, max_bytes, Duration::from_secs(600));
    });
}

#[cfg(test)]
mod tests {
    use super::*;

    fn mk(dir: &Path, name: &str, bytes: usize, age_secs: u64) -> PathBuf {
        let d = dir.join(name);
        std::fs::create_dir_all(&d).unwrap();
        std::fs::write(d.join("blob"), vec![0u8; bytes]).unwrap();
        let used = d.join(".used");
        std::fs::write(&used, "x").unwrap();
        let t = SystemTime::now() - Duration::from_secs(age_secs);
        std::fs::File::options().write(true).open(&used).unwrap().set_modified(t).unwrap();
        d
    }

    #[test]
    fn lru_evicts_oldest_first_and_spares_recent() {
        let t = tempfile::tempdir().unwrap();
        let bin = t.path().join("bin");
        let old = mk(&bin, "old", 1000, 5000);
        let mid = mk(&bin, "mid", 1000, 3000);
        let fresh = mk(&t.path().join("results"), "fresh", 1000, 10);
        let rep = evict(t.path(), 2500, Duration::from_secs(600));
        assert!(!old.exists(), "oldest goes first");
        assert!(mid.exists() && fresh.exists());
        assert_eq!(rep.removed.len(), 1);
        // everything over the cap but only a protected entry left: nothing else removed
        let rep = evict(t.path(), 100, Duration::from_secs(600));
        assert!(!mid.exists());
        assert!(fresh.exists());
        assert_eq!(rep.removed.len(), 1);
        // under the cap: no-op
        assert!(evict(t.path(), 1 << 30, Duration::from_secs(0)).removed.is_empty());
    }

    #[test]
    fn runtime_stamp_changes_with_headers() {
        let t = tempfile::tempdir().unwrap();
        let inc = t.path().join("runtime").join("include").join("scrub");
        std::fs::create_dir_all(&inc).unwrap();
        std::fs::write(inc.join("a.hpp"), "x").unwrap();
        let a = runtime_stamp(t.path());
        std::thread::sleep(Duration::from_millis(1100));
        std::fs::write(inc.join("a.hpp"), "xy").unwrap();
        let b = runtime_stamp(t.path());
        assert_ne!(a, b);
    }

    #[test]
    fn cpu_id_is_stable() {
        assert_eq!(cpu_id(), cpu_id());
        assert!(!cpu_id().is_empty());
    }
}
