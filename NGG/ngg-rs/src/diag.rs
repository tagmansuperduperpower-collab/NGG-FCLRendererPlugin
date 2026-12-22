//! Lightweight always-on diagnostic log for field debugging.
//!
//! Writes a capped, line-oriented log so problems like a stuck loading screen
//! can be diagnosed from a user's device without `logcat` or a debug build.
//! The file lives at `/sdcard/NGG/ngg.log` when that folder is writable and
//! otherwise next to the shader cache (the app-private cache directory).

use std::fs::{self, File, OpenOptions};
use std::io::Write;
use std::path::PathBuf;
use std::sync::{Mutex, OnceLock};
use std::time::Instant;

const MAX_LOG_BYTES: u64 = 768 * 1024;
const MAX_LINE_BYTES: usize = 1024;

struct LogState {
    file: File,
    bytes: u64,
}

static START: OnceLock<Instant> = OnceLock::new();
static STATE: Mutex<Option<LogState>> = Mutex::new(None);

fn open_log() -> Option<LogState> {
    let mut candidates: Vec<PathBuf> = Vec::new();
    if let Ok(p) = std::env::var("NGG_LOG_PATH") {
        if !p.is_empty() {
            candidates.push(PathBuf::from(p));
        }
    }
    candidates.push(PathBuf::from("/sdcard/NGG/ngg.log"));
    if let Some(root) = crate::cache::root() {
        candidates.push(root.join("ngg.log"));
    }
    for path in candidates {
        if let Some(parent) = path.parent() {
            if fs::create_dir_all(parent).is_err() {
                continue;
            }
        }
        if let Ok(file) = OpenOptions::new().create(true).append(true).open(&path) {
            let bytes = file.metadata().map(|m| m.len()).unwrap_or(0);
            return Some(LogState { file, bytes });
        }
    }
    None
}

/// Append one timestamped line to the diagnostic log. Never panics.
pub fn line(msg: &str) {
    let start = START.get_or_init(Instant::now);
    let ms = start.elapsed().as_millis();
    let pid = std::process::id();
    let trimmed: String = msg
        .chars()
        .take(MAX_LINE_BYTES)
        .map(|c| if c == '\n' || c == '\r' { ' ' } else { c })
        .collect();
    let mut guard = match STATE.lock() {
        Ok(g) => g,
        Err(e) => e.into_inner(),
    };
    if guard.is_none() {
        *guard = open_log();
    }
    let Some(state) = guard.as_mut() else {
        return;
    };
    if state.bytes > MAX_LOG_BYTES {
        // Start over rather than growing without bound.
        let _ = state.file.set_len(0);
        state.bytes = 0;
        let _ = writeln!(state.file, "--- lightRenDererv1 log truncated ---");
    }
    let text = format!("[+{}ms pid={}] {}\n", ms, pid, trimmed);
    if state.file.write_all(text.as_bytes()).is_ok() {
        state.bytes = state.bytes.saturating_add(text.len() as u64);
    }
}

#[no_mangle]
pub unsafe extern "C" fn ngg_log_line(msg: *const std::os::raw::c_char) {
    if msg.is_null() {
        return;
    }
    let _ = std::panic::catch_unwind(|| {
        let raw = unsafe { std::ffi::CStr::from_ptr(msg) };
        line(&raw.to_string_lossy());
    });
}
