//! Hardware auto-detection and low-end Android tuning hints.
//!
//! This never changes Minecraft graphics or settings. It detects the GPU
//! family/series, RAM, CPU cores, OpenGL ES and Vulkan level, then picks a
//! conservative device tier (low = Snapdragon 6/6s/4xx and below, Adreno 610
//! and below, or 4 GB RAM; mid = Snapdragon 7 / 6-8 GB; high = Adreno 7xx+,
//! flagship / 12 GB+). Renderer fast paths and cache budgets use this tier.

use std::ffi::{CStr, CString};
use std::os::raw::{c_char, c_int, c_uint, c_void};
use std::sync::atomic::{AtomicI32, AtomicPtr, AtomicU32, Ordering};
use std::sync::{Mutex, OnceLock};

pub const TIER_LOW: i32 = 0;
pub const TIER_MID: i32 = 1;
pub const TIER_HIGH: i32 = 2;

extern "C" {
    fn __system_property_get(name: *const c_char, value: *mut c_char) -> c_int;
    fn dlopen(filename: *const c_char, flags: c_int) -> *mut c_void;
    fn dlsym(handle: *mut c_void, symbol: *const c_char) -> *mut c_void;
    fn dlclose(handle: *mut c_void) -> c_int;
}

const RTLD_NOW: c_int = 2;

#[derive(Clone)]
struct HwInfo {
    gpu: String,
    vendor: String,
    soc: String,
    board: String,
    adreno: u32,
    family: String,
    ram_mb: u32,
    cores: u32,
    gles: String,
    vulkan: String,
    tier: i32,
}

impl HwInfo {
    fn empty() -> Self {
        Self {
            gpu: String::new(),
            vendor: String::new(),
            soc: String::new(),
            board: String::new(),
            adreno: 0,
            family: String::from("unknown"),
            ram_mb: 0,
            cores: 1,
            gles: String::from("unknown"),
            vulkan: String::from("unknown"),
            tier: TIER_MID,
        }
    }
}

fn android_prop(name: &str) -> String {
    let mut name_c: Vec<u8> = name.as_bytes().to_vec();
    name_c.push(0);
    let mut buf = [0u8; 128];
    let n = unsafe {
        __system_property_get(
            name_c.as_ptr() as *const c_char,
            buf.as_mut_ptr() as *mut c_char,
        )
    };
    if n <= 0 {
        return String::new();
    }
    unsafe { CStr::from_ptr(buf.as_ptr() as *const c_char) }
        .to_string_lossy()
        .trim()
        .to_string()
}

fn read_mem_total_mb() -> u32 {
    let Ok(text) = std::fs::read_to_string("/proc/meminfo") else {
        return 0;
    };
    for line in text.lines() {
        if let Some(rest) = line.strip_prefix("MemTotal:") {
            let kb = rest
                .split_whitespace()
                .next()
                .and_then(|v| v.parse::<u64>().ok())
                .unwrap_or(0);
            return (kb / 1024) as u32;
        }
    }
    0
}

fn cpu_cores() -> u32 {
    std::thread::available_parallelism()
        .map(|n| n.get() as u32)
        .unwrap_or(1)
}

fn parse_gles_prop() -> Option<String> {
    let raw = android_prop("ro.opengles.version");
    let v = raw.parse::<u32>().ok()?;
    if v == 0 {
        return None;
    }
    let major = v >> 16;
    let minor = (v >> 8) & 0xff;
    if major == 0 || major > 9 {
        return None;
    }
    Some(format!("{}.{}", major, minor))
}

fn detect_vulkan() -> String {
    let path = CString::new("libvulkan.so").unwrap_or_default();
    let handle = unsafe { dlopen(path.as_ptr(), RTLD_NOW) };
    if !handle.is_null() {
        let sym = CString::new("vkEnumerateInstanceVersion").unwrap_or_default();
        let fp = unsafe { dlsym(handle, sym.as_ptr()) };
        let mut version: u32 = 0;
        if !fp.is_null() {
            let f: extern "C" fn(*mut u32) -> i32 = unsafe { std::mem::transmute(fp) };
            if f(&mut version as *mut u32) == 0 && version > 0 {
                let major = version >> 22;
                let minor = (version >> 12) & 0x3ff;
                unsafe {
                    dlclose(handle);
                }
                return format!("{}.{}", major, minor);
            }
        }
        unsafe {
            dlclose(handle);
        }
    }
    // Fallback: the loader is present and the HAL reports a Vulkan backend.
    let hw = android_prop("ro.hardware.vulkan");
    if !hw.is_empty() && !hw.eq_ignore_ascii_case("none") {
        return String::from("present");
    }
    String::from("none")
}

fn parse_adreno(gpu_lower: &str) -> u32 {
    let Some(pos) = gpu_lower.find("adreno") else {
        return 0;
    };
    let rest = &gpu_lower[pos + 6..];
    let mut digits = String::new();
    let mut started = false;
    for ch in rest.chars() {
        if ch.is_ascii_digit() {
            digits.push(ch);
            started = true;
            if digits.len() >= 4 {
                break;
            }
        } else if started {
            break;
        } else if ch != ' ' && ch != '(' && ch != ')' && ch != 't' && ch != 'm' && ch != '-' {
            break;
        }
    }
    digits.parse().unwrap_or(0)
}

fn gpu_family(gpu_lower: &str) -> String {
    if gpu_lower.contains("adreno") {
        String::from("adreno")
    } else if gpu_lower.contains("mali") {
        String::from("mali")
    } else if gpu_lower.contains("powervr") {
        String::from("powervr")
    } else if gpu_lower.contains("xclipse") {
        String::from("xclipse")
    } else if gpu_lower.contains("angle") {
        String::from("angle")
    } else if gpu_lower.contains("swiftshader") || gpu_lower.contains("llvmpipe") {
        String::from("software")
    } else {
        String::from("unknown")
    }
}

fn classify(info: &HwInfo) -> i32 {
    let mut tier = TIER_MID;
    let gpu_lower = info.gpu.to_lowercase();
    let hay = format!(
        "{} {} {} {} {}",
        info.soc, info.board, gpu_lower, android_prop("ro.hardware"), android_prop("ro.board.platform")
    )
    .to_lowercase();

    let low_soc = [
        "sm6115", // Snapdragon 662 / 6s Gen 1 class
        "sm6125", // Snapdragon 665
        "sm6225", // Snapdragon 680
        "sdm660", // Snapdragon 636/660
        "sdm636",
        "sdm632",
        "msm8953", // Snapdragon 450/625/626
        "trinket", // Snapdragon 460/665
        "bengal",  // Snapdragon 662/680
        "khaje",   // Snapdragon 680/685
        "snapdragon 4",
        "snapdragon 6",
        "snapdragon 662",
        "snapdragon 680",
    ];
    let low_gpu = info.adreno > 0 && info.adreno <= 610;
    let low_generic = ["adreno 506", "adreno 505", "adreno 308", "adreno 504", "adreno 509", "adreno 512"];
    if low_gpu || low_soc.iter().any(|m| hay.contains(m)) || low_generic.iter().any(|m| hay.contains(m)) {
        tier = TIER_LOW;
    }

    let high_soc = [
        "sm8450", "sm8475", "sm8550", "sm8650", "sm8750", "sm8850", "sm7475", "sm7550", "sm7675",
        "snapdragon 7+", "snapdragon 8", "dimensity 8", "dimensity 9",
    ];
    let high_gpu = info.adreno >= 700;
    if tier != TIER_LOW && (high_gpu || high_soc.iter().any(|m| hay.contains(m))) {
        tier = TIER_HIGH;
    }

    // RAM is the second strongest signal. Values are MemTotal, so a 4 GB phone
    // reports ~3.7 GB, a 6-8 GB phone ~5.4-7.4 GB, a 12 GB phone ~10.5+ GB.
    if info.ram_mb > 0 {
        if info.ram_mb <= 4200 {
            tier = TIER_LOW;
        } else if info.ram_mb > 8600 {
            tier = TIER_HIGH;
        }
    }
    tier
}

fn summary(info: &HwInfo) -> String {
    let gpu = if info.gpu.is_empty() {
        android_prop("ro.hardware.egl")
    } else {
        info.gpu.clone()
    };
    let gpu = if gpu.is_empty() { String::from("unknown") } else { gpu };
    let soc = if info.soc.is_empty() { String::from("unknown") } else { info.soc.clone() };
    let tier_name = match info.tier {
        TIER_LOW => "low",
        TIER_HIGH => "high",
        _ => "mid",
    };
    let adreno = if info.adreno > 0 {
        format!(" adreno={}", info.adreno)
    } else {
        String::new()
    };
    format!(
        "gpu=\"{}\" family={}{} soc={} board={} cores={} ram={}MB gles={} vulkan={} tier={}",
        gpu,
        info.family,
        adreno,
        soc,
        if info.board.is_empty() { "unknown" } else { info.board.as_str() },
        info.cores,
        info.ram_mb,
        info.gles,
        info.vulkan,
        tier_name
    )
}

fn recompute(info: &mut HwInfo) {
    let gpu_lower = if info.gpu.is_empty() {
        android_prop("ro.hardware.egl").to_lowercase()
    } else {
        info.gpu.to_lowercase()
    };
    info.family = gpu_family(&gpu_lower);
    info.adreno = parse_adreno(&gpu_lower);
    info.tier = classify(info);
}

fn detect_initial() -> HwInfo {
    let mut info = HwInfo::empty();
    info.soc = {
        let s = android_prop("ro.soc.model");
        if s.is_empty() { android_prop("ro.board.platform") } else { s }
    };
    info.board = android_prop("ro.board.platform");
    info.ram_mb = read_mem_total_mb();
    info.cores = cpu_cores();
    info.gles = parse_gles_prop().unwrap_or_else(|| String::from("unknown"));
    info.vulkan = detect_vulkan();

    // Explicit override for testing / user tuning.
    if let Ok(v) = std::env::var("NGG_DEVICE_TIER") {
        if let Ok(t) = match v.trim() {
            "0" | "low" => Ok(TIER_LOW),
            "1" | "mid" | "medium" => Ok(TIER_MID),
            "2" | "high" => Ok(TIER_HIGH),
            _ => Err(()),
        } {
            recompute(&mut info);
            info.tier = t;
            return info;
        }
    }
    recompute(&mut info);
    info
}

static HW: OnceLock<Mutex<HwInfo>> = OnceLock::new();
static TIER: AtomicI32 = AtomicI32::new(-1);
static RAM_MB: AtomicU32 = AtomicU32::new(0);
static DESC_PTR: AtomicPtr<c_char> = AtomicPtr::new(std::ptr::null_mut());
static OVERRIDE: AtomicI32 = AtomicI32::new(-1);

fn hw_lock() -> &'static Mutex<HwInfo> {
    HW.get_or_init(|| Mutex::new(detect_initial()))
}

fn tier_name(tier: i32) -> &'static str {
    match tier {
        TIER_LOW => "low",
        TIER_HIGH => "high",
        _ => "mid",
    }
}

fn publish(info: &HwInfo) {
    let tier = match OVERRIDE.load(Ordering::Relaxed) {
        t if t >= 0 => t,
        _ => info.tier,
    };
    TIER.store(tier, Ordering::Relaxed);
    RAM_MB.store(info.ram_mb, Ordering::Relaxed);
    let mut s = summary(info);
    if let Some(pos) = s.rfind("tier=") {
        s.truncate(pos);
        s.push_str("tier=");
        s.push_str(tier_name(tier));
    }
    if let Ok(c) = CString::new(s) {
        let old = DESC_PTR.swap(c.into_raw(), Ordering::Relaxed);
        if !old.is_null() {
            // Old descriptions are tiny and only replaced during init.
            let _ = old;
        }
    }
}

/// Called from the C renderer once the real GLES driver strings are known.
pub fn set_gpu(renderer: &str, vendor: &str, es_version: u32) {
    if let Ok(v) = std::env::var("NGG_DEVICE_TIER") {
        let t = match v.trim() {
            "0" | "low" => TIER_LOW,
            "1" | "mid" | "medium" => TIER_MID,
            "2" | "high" => TIER_HIGH,
            _ => -1,
        };
        if t >= 0 {
            OVERRIDE.store(t, Ordering::Relaxed);
        }
    }
    let mut guard = match hw_lock().lock() {
        Ok(g) => g,
        Err(p) => p.into_inner(),
    };
    let gpu = renderer.trim();
    if !gpu.is_empty() {
        guard.gpu = gpu.chars().take(120).collect();
    }
    let v = vendor.trim();
    if !v.is_empty() {
        guard.vendor = v.chars().take(64).collect();
    }
    if es_version >= 100 {
        guard.gles = format!("{}.{}", es_version / 100, (es_version % 100) / 10);
    }
    recompute(&mut guard);
    publish(&guard);
}

pub fn ensure() -> i32 {
    let guard = match hw_lock().lock() {
        Ok(g) => g,
        Err(p) => p.into_inner(),
    };
    if TIER.load(Ordering::Relaxed) < 0 {
        publish(&guard);
    }
    TIER.load(Ordering::Relaxed)
}

pub fn tier() -> i32 {
    if TIER.load(Ordering::Relaxed) < 0 {
        ensure()
    } else {
        TIER.load(Ordering::Relaxed)
    }
}

pub fn ram_mb() -> u32 {
    if RAM_MB.load(Ordering::Relaxed) == 0 {
        ensure();
    }
    RAM_MB.load(Ordering::Relaxed)
}

/// Memory cache budget for translated shaders/program binaries.
pub fn cache_limit_mb(full_mb: usize) -> usize {
    let ram = ram_mb();
    if ram > 0 && ram <= 4200 {
        (full_mb / 2).max(8)
    } else {
        full_mb
    }
}

pub fn description() -> &'static str {
    if TIER.load(Ordering::Relaxed) < 0 {
        ensure();
    }
    let ptr = DESC_PTR.load(Ordering::Relaxed);
    if ptr.is_null() {
        return "unknown";
    }
    unsafe { CStr::from_ptr(ptr) }.to_str().unwrap_or("unknown")
}

/// FFI entry called by libng_gl4es after querying the GLES driver.
pub unsafe fn ffi_set_gpu(renderer: *const c_char, vendor: *const c_char, es_version: c_int) {
    let gpu = if renderer.is_null() {
        String::new()
    } else {
        CStr::from_ptr(renderer).to_string_lossy().into_owned()
    };
    let ven = if vendor.is_null() {
        String::new()
    } else {
        CStr::from_ptr(vendor).to_string_lossy().into_owned()
    };
    set_gpu(&gpu, &ven, es_version.max(0) as u32);
}

/// Diagnostic hook used by ngg_init.
pub fn init_log() {
    let _ = ensure();
    let _ = tier();
}

// Keep c_uint referenced so the C ABI import list stays explicit for the
// static link on older Rust/NDK combinations.
#[allow(dead_code)]
fn _abi_width(_: c_uint) {}
