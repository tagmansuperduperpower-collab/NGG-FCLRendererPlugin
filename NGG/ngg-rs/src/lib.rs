//! Rust fast-path runtime for lightRenDererv1 (fork of NG-GL4ES / Krypton Wrapper).
//!
//! The crate is linked into libng_gl4es.so as a static library. All public C
//! ABI entry points are intentionally small and use only plain pointers so the
//! C renderer can call them without bindgen.

#![allow(clippy::missing_safety_doc)]

pub mod cache;
pub mod diag;
pub mod hash;
pub mod pool;
pub mod program;
pub mod shader;
pub mod state;
pub mod tune;

use std::ffi::CStr;
use std::os::raw::{c_char, c_int, c_uint, c_void};

extern "C" {
    fn malloc(size: usize) -> *mut c_void;
    fn free(ptr: *mut c_void);
}

/// Copy `data` into a malloc'd, NUL-terminated buffer. The caller frees it
/// with `ngg_free`. Returns NULL on allocation failure.
pub(crate) fn alloc_bytes(data: &[u8]) -> *mut c_char {
    unsafe {
        let ptr = malloc(data.len() + 1) as *mut u8;
        if ptr.is_null() {
            return std::ptr::null_mut();
        }
        std::ptr::copy_nonoverlapping(data.as_ptr(), ptr, data.len());
        *ptr.add(data.len()) = 0;
        ptr as *mut c_char
    }
}

#[no_mangle]
pub unsafe extern "C" fn ngg_free(ptr: *mut c_void) {
    if !ptr.is_null() {
        free(ptr);
    }
}

#[no_mangle]
pub extern "C" fn ngg_version() -> *const c_char {
    b"ngg_core 0.6.0\0".as_ptr() as *const c_char
}

#[no_mangle]
pub extern "C" fn ngg_init() {
    // Touch the cache root once so the first shader compile does not pay for
    // directory creation while the render thread is busy.
    let cache_dir = cache::root().map(|p| p.to_string_lossy().into_owned());
    let fast = !std::env::var("NGG_FASTPATH").map(|v| v == "0").unwrap_or(false);
    tune::init_log();
    diag::line(&format!(
        "init {} tier={} fastpath={} cache={} hw: {}",
        env!("CARGO_PKG_VERSION"),
        tune::tier(),
        fast as u8,
        cache_dir.as_deref().unwrap_or("(none)"),
        tune::description()
    ));
}

#[no_mangle]
pub unsafe extern "C" fn ngg_cache_dir() -> *const c_char {
    // Returned pointer is owned by the OnceLock and lives for the process.
    static DIR: std::sync::OnceLock<std::ffi::CString> = std::sync::OnceLock::new();
    DIR.get_or_init(|| {
        let s = cache::root()
            .map(|p| p.to_string_lossy().into_owned())
            .unwrap_or_default();
        std::ffi::CString::new(s).unwrap_or_default()
    })
    .as_ptr()
}

#[no_mangle]
pub unsafe extern "C" fn ngg_pool_alloc(size: usize, align: usize) -> *mut c_void {
    match std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| pool::alloc(size, align))) {
        Ok(p) => p as *mut c_void,
        Err(_) => std::ptr::null_mut(),
    }
}

#[no_mangle]
pub extern "C" fn ngg_pool_reset() {
    pool::reset();
}

#[no_mangle]
pub extern "C" fn ngg_state_set(slot: c_uint, value: u64) -> c_int {
    state::set(slot, value) as c_int
}

#[no_mangle]
pub extern "C" fn ngg_state_get(slot: c_uint, value: *mut u64) -> c_int {
    if value.is_null() {
        return 0;
    }
    match state::get(slot) {
        Some(v) => unsafe {
            *value = v;
            1
        },
        None => 0,
    }
}

#[no_mangle]
pub extern "C" fn ngg_state_invalidate(slot: c_uint) {
    state::invalidate(slot);
}

#[no_mangle]
pub extern "C" fn ngg_state_reset() {
    state::reset();
}

#[no_mangle]
pub extern "C" fn ngg_device_tier() -> c_int {
    tune::tier() as c_int
}

/// Called from the C renderer with the real GLES driver strings.
#[no_mangle]
pub unsafe extern "C" fn ngg_hw_set_gpu(
    renderer: *const c_char,
    vendor: *const c_char,
    es_version: c_int,
) {
    let _ = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| {
        tune::ffi_set_gpu(renderer, vendor, es_version);
    }));
}

/// Diagnostic line for the field log after GPU detection.
#[no_mangle]
pub extern "C" fn ngg_hw_log() {
    diag::line(&format!(
        "hw tier={} {}",
        tune::tier(),
        tune::description()
    ));
}

#[no_mangle]
pub extern "C" fn ngg_device_desc() -> *const c_char {
    static DESC: std::sync::OnceLock<std::ffi::CString> = std::sync::OnceLock::new();
    DESC.get_or_init(|| std::ffi::CString::new(tune::description()).unwrap_or_default())
        .as_ptr()
}

/// True when the build can run the Rust fast paths (always 1 for this crate).
#[no_mangle]
pub extern "C" fn ngg_available() -> c_int {
    1
}

/// Optional helper for C: parse a string and return its FNV key, useful for
/// quick diagnostics without exposing Rust's hash type.
#[no_mangle]
pub unsafe extern "C" fn ngg_hash_string(ptr: *const c_char) -> u64 {
    if ptr.is_null() {
        return 0;
    }
    let bytes = CStr::from_ptr(ptr).to_bytes();
    let mut h = hash::Hasher::new(0x4e474748415348);
    h.write(bytes);
    h.finish()
}
