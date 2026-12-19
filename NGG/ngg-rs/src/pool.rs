//! Thread-safe bump arena for per-frame scratch allocations.
//!
//! The C renderer can call ngg_pool_reset() once per frame and hand out
//! temporary renderlist/scratch memory without touching malloc/free in the
//! hot path. Memory is still reclaimed when the arena is reset.

use std::alloc::{alloc as std_alloc, dealloc, Layout};
use std::ptr;
use std::sync::Mutex;

const CHUNK_BYTES: usize = 256 * 1024;
const MAX_CHUNK_BYTES: usize = 8 * 1024 * 1024;

struct Chunk {
    ptr: *mut u8,
    layout: Layout,
    used: usize,
}

struct Pool {
    chunks: Vec<Chunk>,
}

// Chunk pointers are owned by the pool and only handed to the render thread.
unsafe impl Send for Pool {}

impl Pool {
    fn new() -> Self {
        Self { chunks: Vec::new() }
    }

    unsafe fn alloc(&mut self, size: usize, align: usize) -> *mut u8 {
        if size == 0 || align > (1 << 20) || size > isize::MAX as usize / 2 {
            return ptr::null_mut();
        }
        let align = align.max(1).next_power_of_two();
        if let Some(chunk) = self.chunks.last_mut() {
            let start = (chunk.ptr as usize + chunk.used + align - 1) & !(align - 1);
            let end = start.saturating_add(size);
            let limit = chunk.ptr as usize + chunk.layout.size();
            if end <= limit {
                chunk.used = end - chunk.ptr as usize;
                return start as *mut u8;
            }
        }
        let want = CHUNK_BYTES
            .max(size.saturating_add(align))
            .min(MAX_CHUNK_BYTES.max(size.saturating_add(align)));
        let layout = match Layout::from_size_align(want, 16) {
            Ok(l) => l,
            Err(_) => return ptr::null_mut(),
        };
        let base = std_alloc(layout);
        if base.is_null() {
            return ptr::null_mut();
        }
        self.chunks.push(Chunk {
            ptr: base,
            layout,
            used: 0,
        });
        let chunk = self.chunks.last_mut().unwrap();
        let start = (chunk.ptr as usize + align - 1) & !(align - 1);
        let end = start.saturating_add(size);
        if end > chunk.ptr as usize + chunk.layout.size() {
            return ptr::null_mut();
        }
        chunk.used = end - chunk.ptr as usize;
        start as *mut u8
    }

    fn reset(&mut self) {
        for chunk in self.chunks.drain(..) {
            unsafe {
                dealloc(chunk.ptr, chunk.layout);
            }
        }
    }
}

impl Drop for Pool {
    fn drop(&mut self) {
        self.reset();
    }
}

static POOL: Mutex<Option<Pool>> = Mutex::new(None);

pub fn alloc(size: usize, align: usize) -> *mut u8 {
    let mut guard = match POOL.lock() {
        Ok(g) => g,
        Err(p) => p.into_inner(),
    };
    let pool = guard.get_or_insert_with(Pool::new);
    unsafe { pool.alloc(size, align) }
}

pub fn reset() {
    let mut guard = match POOL.lock() {
        Ok(g) => g,
        Err(p) => p.into_inner(),
    };
    if let Some(pool) = guard.as_mut() {
        pool.reset();
    }
}
