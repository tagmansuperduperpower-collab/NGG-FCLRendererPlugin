//! Fast, allocation-light hashing used for cache keys.
//!
//! FNV-1a is not cryptographic, but cache keys only need to be stable and
//! collision-resistant enough for content-addressed shader/program blobs.

#[derive(Clone, Copy)]
pub struct Hasher {
    state: u64,
}

impl Hasher {
    pub const fn new(seed: u64) -> Self {
        Self {
            state: seed ^ 0xcbf29ce484222325,
        }
    }

    #[inline]
    pub fn write(&mut self, bytes: &[u8]) {
        for &b in bytes {
            self.state ^= b as u64;
            self.state = self.state.wrapping_mul(0x100000001b3);
        }
    }

    #[inline]
    pub fn write_u32(&mut self, value: u32) {
        self.write(&value.to_le_bytes());
    }

    #[inline]
    pub fn write_u64(&mut self, value: u64) {
        self.write(&value.to_le_bytes());
    }

    #[inline]
    pub fn finish(self) -> u64 {
        // Final avalanche, so short keys still spread over the whole 64-bit range.
        let mut z = self.state;
        z = (z ^ (z >> 33)).wrapping_mul(0xff51afd7ed558ccd);
        z = (z ^ (z >> 33)).wrapping_mul(0xc4ceb9fe1a85ec53);
        z ^ (z >> 33)
    }
}

pub fn hex(key: u64) -> String {
    const DIGITS: &[u8; 16] = b"0123456789abcdef";
    let mut out = String::with_capacity(16);
    for shift in (0..64).step_by(4).rev() {
        out.push(DIGITS[((key >> shift) & 0xf) as usize] as char);
    }
    out
}
