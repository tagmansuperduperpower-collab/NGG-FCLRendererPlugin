//! Small content-addressed disk cache.
//!
//! Cache root selection (first writable):
//!   1. NGG_CACHE_DIR
//!   2. $HOME/.cache/ngg
//!   3. /data/local/tmp/ngg-cache
//!   4. /sdcard/NGG/ngg-cache
//!
//! Files are written to a temporary name and renamed, so a killed process can
//! never leave a half-written entry that later looks valid.

use std::fs::{self, File};
use std::io::{Read, Write};
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::OnceLock;

use crate::hash;

const MAX_ENTRY_BYTES: usize = 16 * 1024 * 1024;

static ROOT: OnceLock<Option<PathBuf>> = OnceLock::new();
static TMP_SEQ: AtomicU64 = AtomicU64::new(0);

fn writable_dir(path: &Path) -> bool {
    if fs::create_dir_all(path).is_err() {
        return false;
    }
    let probe = path.join(".ngg-write-test");
    match File::create(&probe) {
        Ok(_) => {
            let _ = fs::remove_file(&probe);
            true
        }
        Err(_) => false,
    }
}

fn pick_root() -> Option<PathBuf> {
    if let Ok(dir) = std::env::var("NGG_CACHE_DIR") {
        let p = PathBuf::from(dir);
        if writable_dir(&p) {
            return Some(p);
        }
    }
    if let Ok(dir) = std::env::var("NGG_DIR_PATH") {
        if !dir.is_empty() {
            let p = PathBuf::from(dir).join("cache");
            if writable_dir(&p) {
                return Some(p);
            }
        }
    }
    if let Ok(home) = std::env::var("HOME") {
        if !home.is_empty() {
            let p = PathBuf::from(home).join(".cache").join("ngg");
            if writable_dir(&p) {
                return Some(p);
            }
        }
    }
    for fallback in ["/data/local/tmp/ngg-cache", "/sdcard/NGG/ngg-cache"] {
        let p = PathBuf::from(fallback);
        if writable_dir(&p) {
            return Some(p);
        }
    }
    None
}

pub fn root() -> Option<&'static Path> {
    ROOT.get_or_init(pick_root).as_deref()
}

pub fn ensure_subdir(name: &str) -> Option<PathBuf> {
    let dir = root()?.join(name);
    if fs::create_dir_all(&dir).is_ok() {
        Some(dir)
    } else {
        None
    }
}

pub fn get(subdir: &str, key: u64) -> Option<Vec<u8>> {
    let path = ensure_subdir(subdir)?.join(hash::hex(key));
    let meta = fs::metadata(&path).ok()?;
    if meta.len() == 0 || meta.len() as usize > MAX_ENTRY_BYTES {
        return None;
    }
    let mut file = File::open(path).ok()?;
    let mut data = Vec::with_capacity(meta.len() as usize);
    file.read_to_end(&mut data).ok()?;
    Some(data)
}

pub fn put(subdir: &str, key: u64, data: &[u8]) {
    if data.is_empty() || data.len() > MAX_ENTRY_BYTES {
        return;
    }
    let Some(dir) = ensure_subdir(subdir) else {
        return;
    };
    let name = hash::hex(key);
    let final_path = dir.join(&name);
    let seq = TMP_SEQ.fetch_add(1, Ordering::Relaxed);
    let tmp_path = dir.join(format!(".{}.{}.{}.tmp", name, std::process::id(), seq));
    let Ok(mut file) = File::create(&tmp_path) else {
        return;
    };
    if file.write_all(data).is_err() || file.flush().is_err() {
        drop(file);
        let _ = fs::remove_file(&tmp_path);
        return;
    }
    drop(file);
    let _ = fs::rename(&tmp_path, &final_path);
}
