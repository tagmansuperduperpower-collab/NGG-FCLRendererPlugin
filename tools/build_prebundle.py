#!/usr/bin/env python3
"""Build NGG/ngg-rs/prebundle.bin from a shader cache directory.

Usage:
    tools/build_prebundle.py [CACHE_ROOT]

CACHE_ROOT defaults to $NGG_CACHE_DIR, $HOME/.cache/ngg, or /sdcard/NGG/ngg-cache.
The shader cache files are named by their 64-bit hex key. Only files whose
name is 16 hex digits are embedded, so stale temp files are ignored.

Format (little endian):
    magic[8] = b"NGGPREB1"
    count    = u32
    entries  = count * (key: u64, len: u32, data: [u8; len])
"""
import os
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "NGG" / "ngg-rs" / "prebundle.bin"

def default_cache_root() -> Path:
    for env in ("NGG_CACHE_DIR",):
        if os.environ.get(env):
            return Path(os.environ[env])
    home = os.environ.get("HOME")
    if home:
        return Path(home) / ".cache" / "ngg"
    return Path("/data/local/tmp/ngg-cache")

def main() -> int:
    cache_root = Path(sys.argv[1]) if len(sys.argv) > 1 else default_cache_root()
    shader_dir = cache_root / "shader"
    entries = []
    if shader_dir.is_dir():
        for p in sorted(shader_dir.iterdir()):
            if len(p.name) == 16 and all(c in "0123456789abcdef" for c in p.name) and p.is_file():
                data = p.read_bytes()
                if 0 < len(data) <= 16 * 1024 * 1024:
                    entries.append((int(p.name, 16), data))
    with OUT.open("wb") as f:
        f.write(b"NGGPREB1")
        f.write(struct.pack("<I", len(entries)))
        for key, data in entries:
            f.write(struct.pack("<QI", key, len(data)))
            f.write(data)
    print(f"wrote {len(entries)} shader(s), {OUT.stat().st_size} bytes -> {OUT}")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
