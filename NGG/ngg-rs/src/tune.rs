//! Low-end Android autotuning hints.
//!
//! This never changes Minecraft graphics or settings. It only selects which
//! renderer fast paths are safe/profitable for the detected GPU/SoC tier.

use std::ffi::CStr;
use std::os::raw::{c_char, c_int};
use std::sync::OnceLock;

pub const TIER_LOW: i32 = 0;
pub const TIER_MID: i32 = 1;
pub const TIER_HIGH: i32 = 2;

extern "C" {
    fn __system_property_get(name: *const c_char, value: *mut c_char) -> c_int;
}

fn android_prop(name: &str) -> String {
    let mut name_c: Vec<u8> = name.as_bytes().to_vec();
    name_c.push(0);
    let mut buf = [0u8; 128];
    let n = unsafe { __system_property_get(name_c.as_ptr() as *const c_char, buf.as_mut_ptr() as *mut c_char) };
    if n <= 0 {
        return String::new();
    }
    unsafe { CStr::from_ptr(buf.as_ptr() as *const c_char) }
        .to_string_lossy()
        .trim()
        .to_string()
}

fn read_cpuinfo() -> String {
    std::fs::read_to_string("/proc/cpuinfo").unwrap_or_default()
}

fn detect_tier() -> (i32, String) {
    let soc = android_prop("ro.soc.model");
    let board = android_prop("ro.board.platform");
    let hw = android_prop("ro.hardware.egl");
    let cpu = read_cpuinfo();
    let mut hay = format!("{} {} {} {}", soc, board, hw, cpu).to_lowercase();

    // Explicit override for testing / user tuning.
    if let Ok(v) = std::env::var("NGG_DEVICE_TIER") {
        let tier = match v.trim() {
            "0" | "low" => TIER_LOW,
            "1" | "mid" | "medium" => TIER_MID,
            "2" | "high" => TIER_HIGH,
            _ => -1,
        };
        if tier >= 0 {
            return (tier, format!("override:{}", v));
        }
    }

    let mut tier = TIER_MID;
    // Snapdragon 6xx / Adreno 610 and older: lowest tier.
    let low_markers = [
        "adreno (tm) 610",
        "adreno 610",
        "adreno (tm) 605",
        "adreno 605",
        "adreno (tm) 506",
        "adreno 506",
        "adreno (tm) 505",
        "adreno 505",
        "adreno (tm) 308",
        "adreno 308",
        "sm6125", // Snapdragon 665
        "sm6115", // Snapdragon 662
        "sdm660",
        "sdm636",
        "sdm632",
        "msm8953", // Snapdragon 625/626/450
        "trinket", // Snapdragon 665/460
        "bengal",  // Snapdragon 662/680
    ];
    if low_markers.iter().any(|m| hay.contains(m)) {
        tier = TIER_LOW;
    }

    let high_markers = [
        "adreno (tm) 7",
        "adreno 7",
        "adreno (tm) 6",
        "adreno 6",
        "sm8450",
        "sm8550",
        "sm8650",
        "sm8750",
        "snapdragon 8",
    ];
    if tier != TIER_LOW && high_markers.iter().any(|m| hay.contains(m)) {
        tier = TIER_HIGH;
    }

    if hay.is_empty() {
        hay = "unknown".to_string();
    }
    (tier, hay.chars().take(96).collect())
}

static TIER: OnceLock<(i32, String)> = OnceLock::new();

pub fn tier() -> i32 {
    TIER.get_or_init(detect_tier).0
}

pub fn description() -> &'static str {
    TIER.get_or_init(detect_tier).1.as_str()
}
