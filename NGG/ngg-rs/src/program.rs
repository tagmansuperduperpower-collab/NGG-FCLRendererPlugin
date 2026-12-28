//! Content-addressed cache for linked GL program binaries.
//!
//! On Adreno, glGetProgramBinary/glProgramBinary (ES 3 core) can bypass the
//! 50-300 ms shader linker on every later launch. The C layer supplies a key
//! material that includes shader source hashes, GLSL/ES versions and the
//! driver's GL_VERSION/GL_RENDERER strings. Format is stored alongside the
//! binary so a driver update naturally misses the old entry.

use std::collections::HashMap;
use std::os::raw::c_void;
use std::sync::{Arc, Mutex};

use crate::cache;
use crate::hash::Hasher;

const MEM_CACHE_LIMIT_MB: usize = 24;

struct MemCache {
    map: HashMap<u64, Arc<(u32, Vec<u8>)>>,
    bytes: usize,
}

impl MemCache {
    fn new() -> Self {
        Self {
            map: HashMap::new(),
            bytes: 0,
        }
    }

    fn get(&self, key: u64) -> Option<Arc<(u32, Vec<u8>)>> {
        self.map.get(&key).cloned()
    }

    fn put(&mut self, key: u64, value: Arc<(u32, Vec<u8>)>) {
        if self.map.contains_key(&key) {
            return;
        }
        if self.bytes + value.1.len() > crate::tune::cache_limit_mb(MEM_CACHE_LIMIT_MB) * 1024 * 1024 {
            self.map.clear();
            self.bytes = 0;
        }
        self.bytes += value.1.len();
        self.map.insert(key, value);
    }
}

static MEM: Mutex<Option<MemCache>> = Mutex::new(None);

pub fn key_of(material: &[u8]) -> u64 {
    let mut h = Hasher::new(0x4e474750524f4752); // "NGGPROGR"
    h.write(b"ngg-program-v2");
    h.write_u64(material.len() as u64);
    h.write(material);
    h.finish()
}

fn mem_get(key: u64) -> Option<Arc<(u32, Vec<u8>)>> {
    let guard = match MEM.lock() {
        Ok(g) => g,
        Err(p) => p.into_inner(),
    };
    guard.as_ref().and_then(|c| c.get(key))
}

fn mem_put(key: u64, value: Arc<(u32, Vec<u8>)>) {
    let mut guard = match MEM.lock() {
        Ok(g) => g,
        Err(p) => p.into_inner(),
    };
    guard.get_or_insert_with(MemCache::new).put(key, value);
}

fn decode(raw: Vec<u8>) -> Option<(u32, Vec<u8>)> {
    if raw.len() < 8 {
        return None;
    }
    let format = u32::from_le_bytes([raw[0], raw[1], raw[2], raw[3]]);
    let len = u32::from_le_bytes([raw[4], raw[5], raw[6], raw[7]]) as usize;
    if len == 0 || raw.len() != 8 + len {
        return None;
    }
    Some((format, raw[8..].to_vec()))
}

fn encode(format: u32, data: &[u8]) -> Vec<u8> {
    let mut out = Vec::with_capacity(8 + data.len());
    out.extend_from_slice(&format.to_le_bytes());
    out.extend_from_slice(&(data.len() as u32).to_le_bytes());
    out.extend_from_slice(data);
    out
}

pub fn get(material: &[u8]) -> Option<(u32, Vec<u8>)> {
    let key = key_of(material);
    if let Some(hit) = mem_get(key) {
        return Some((hit.0, hit.1.clone()));
    }
    if let Some(raw) = cache::get("program", key) {
        if let Some((format, data)) = decode(raw) {
            mem_put(key, Arc::new((format, data.clone())));
            return Some((format, data));
        }
    }
    None
}

pub fn put(material: &[u8], format: u32, data: &[u8]) {
    if data.is_empty() || data.len() > 16 * 1024 * 1024 {
        return;
    }
    let key = key_of(material);
    let value = Arc::new((format, data.to_vec()));
    mem_put(key, Arc::clone(&value));
    cache::put("program", key, &encode(format, &value.1));
}

fn guarded<R, F: FnOnce() -> R>(fallback: R, f: F) -> R {
    match std::panic::catch_unwind(std::panic::AssertUnwindSafe(f)) {
        Ok(v) => v,
        Err(_) => fallback,
    }
}

/// Returns a malloc'd buffer and writes format/len; free with ngg_free.
#[no_mangle]
pub unsafe extern "C" fn ngg_program_get(
    material: *const u8,
    material_len: usize,
    out_format: *mut u32,
    out_len: *mut usize,
) -> *mut u8 {
    if material.is_null() || material_len == 0 {
        return std::ptr::null_mut();
    }
    let bytes = std::slice::from_raw_parts(material, material_len);
    match guarded(None, || get(bytes)) {
        Some((format, data)) => {
            if !out_format.is_null() {
                *out_format = format;
            }
            if !out_len.is_null() {
                *out_len = data.len();
            }
            crate::alloc_bytes(&data) as *mut u8
        }
        None => std::ptr::null_mut(),
    }
}

#[no_mangle]
pub unsafe extern "C" fn ngg_program_put(
    material: *const u8,
    material_len: usize,
    format: u32,
    data: *const c_void,
    data_len: usize,
) {
    if material.is_null() || material_len == 0 || data.is_null() || data_len == 0 {
        return;
    }
    let material = std::slice::from_raw_parts(material, material_len);
    let data = std::slice::from_raw_parts(data as *const u8, data_len);
    guarded((), || put(material, format, data));
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn roundtrip() {
        let key = b"shader-a|shader-b|Adreno 610|OpenGL ES 3.2";
        put(key, 0x1234, &[1, 2, 3, 4]);
        let (fmt, data) = get(key).unwrap();
        assert_eq!(fmt, 0x1234);
        assert_eq!(data, vec![1, 2, 3, 4]);
    }
}
