//! Tiny dirty-tracking state shadow used by the C fast path.
//!
//! GL state is a small integer enum plus a value. Keeping the shadow in Rust
//! gives the C wrapper a branch-light "did this really change?" primitive and
//! keeps the layout out of the C ABI.

use std::sync::Mutex;

const SLOTS: usize = 64;

struct Shadow {
    valid: [bool; SLOTS],
    values: [u64; SLOTS],
}

impl Shadow {
    const fn new() -> Self {
        Self {
            valid: [false; SLOTS],
            values: [0; SLOTS],
        }
    }
}

static STATE: Mutex<Shadow> = Mutex::new(Shadow::new());

/// Returns true when the value differs from the cached shadow (or was unset).
pub fn set(slot: u32, value: u64) -> bool {
    let idx = slot as usize;
    if idx >= SLOTS {
        return true;
    }
    let mut guard = match STATE.lock() {
        Ok(g) => g,
        Err(p) => p.into_inner(),
    };
    let changed = !guard.valid[idx] || guard.values[idx] != value;
    guard.valid[idx] = true;
    guard.values[idx] = value;
    changed
}

pub fn get(slot: u32) -> Option<u64> {
    let idx = slot as usize;
    if idx >= SLOTS {
        return None;
    }
    let guard = match STATE.lock() {
        Ok(g) => g,
        Err(p) => p.into_inner(),
    };
    if guard.valid[idx] {
        Some(guard.values[idx])
    } else {
        None
    }
}

pub fn invalidate(slot: u32) {
    let idx = slot as usize;
    if idx >= SLOTS {
        return;
    }
    let mut guard = match STATE.lock() {
        Ok(g) => g,
        Err(p) => p.into_inner(),
    };
    guard.valid[idx] = false;
}

pub fn reset() {
    let mut guard = match STATE.lock() {
        Ok(g) => g,
        Err(p) => p.into_inner(),
    };
    guard.valid = [false; SLOTS];
    guard.values = [0; SLOTS];
}
