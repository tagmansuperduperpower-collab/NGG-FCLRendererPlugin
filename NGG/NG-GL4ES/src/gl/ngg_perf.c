#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "ngg_perf.h"

#include <dlfcn.h>
#include <errno.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#include "config.h"
#include "logs.h"
#include "ngg_rust.h"

// ---------------------------------------------------------------------------
// Configuration
// ---------------------------------------------------------------------------

static int cfg_done = 0;
static int cfg_upscale_on = 0;     // native resolution by default
static int cfg_upscale_scale = 100; // percent of native resolution rendered (only if enabled)
static float cfg_upscale_sharpness = 0.25f;
static int cfg_adpf = 1;
static int cfg_bigcore = 1;
static int cfg_adpf_target_ms = 0; // 0 = auto by hardware tier

static int env_int(const char* name, int def) {
    const char* v = getenv(name);
    if (!v || !v[0]) return def;
    char* end = NULL;
    long n = strtol(v, &end, 10);
    if (end == v) return def;
    return (int)n;
}

static float env_float(const char* name, float def) {
    const char* v = getenv(name);
    if (!v || !v[0]) return def;
    char* end = NULL;
    float f = strtof(v, &end);
    if (end == v) return def;
    return f;
}

static void read_config(void) {
    if (cfg_done) return;
    cfg_done = 1;

    // Native resolution is the default. The upscaler is opt-in via `upscale=1`
    // so an old `upscale_scale=70` left in config.json cannot silently blur
    // Minecraft after the update.
    int v = config_get_int("upscale");
    if (v >= 0) cfg_upscale_on = v ? 1 : 0;
    v = config_get_int("upscale_scale");
    if (v >= 0 && v <= 100) cfg_upscale_scale = v;
    v = config_get_int("upscale_sharpness");
    if (v >= 0) {
        // Allow both percent (0..100) and direct 0..200 values, the config
        // UI writes percent: 25 -> 0.25.
        cfg_upscale_sharpness = (float)v / 100.0f;
    }
    v = config_get_int("adpf");
    if (v >= 0) cfg_adpf = v ? 1 : 0;
    v = config_get_int("bigcore");
    if (v >= 0) cfg_bigcore = v ? 1 : 0;
    v = config_get_int("adpf_target_ms");
    if (v >= 0 && v <= 33) cfg_adpf_target_ms = v;

    const char* up = getenv("NGG_UPSCALE");
    if (up && up[0]) {
        int uv = env_int("NGG_UPSCALE", -1);
        if (uv >= 0) {
            cfg_upscale_scale = uv;
            cfg_upscale_on = (uv > 0 && uv < 100) ? 1 : 0;
        }
    }
    const char* sh = getenv("NGG_SHARPNESS");
    if (sh && sh[0]) cfg_upscale_sharpness = env_float("NGG_SHARPNESS", cfg_upscale_sharpness);
    cfg_adpf = env_int("NGG_ADPF", cfg_adpf) ? 1 : 0;
    cfg_bigcore = env_int("NGG_BIGCORE", cfg_bigcore) ? 1 : 0;
    {
        int tv = env_int("NGG_ADPF_TARGET_MS", -1);
        if (tv >= 0 && tv <= 33) cfg_adpf_target_ms = tv;
    }

    if (cfg_upscale_scale > 100) cfg_upscale_scale = 100;
    if (cfg_upscale_scale <= 0 || cfg_upscale_scale >= 100) cfg_upscale_on = 0;
    if (cfg_upscale_on && cfg_upscale_scale < 30) cfg_upscale_scale = 30;
    if (cfg_upscale_sharpness < 0.0f) cfg_upscale_sharpness = 0.0f;
    if (cfg_upscale_sharpness > 2.0f) cfg_upscale_sharpness = 2.0f;
    if (cfg_adpf_target_ms > 0 && cfg_adpf_target_ms < 4) cfg_adpf_target_ms = 4;
    if (cfg_adpf_target_ms > 33) cfg_adpf_target_ms = 33;
}

int ngg_perf_upscale_scale(void) {
    read_config();
    if (!cfg_upscale_on || cfg_upscale_scale <= 0 || cfg_upscale_scale >= 100) return 0;
    return cfg_upscale_scale;
}

float ngg_perf_upscale_sharpness(void) {
    read_config();
    return cfg_upscale_sharpness;
}

int ngg_perf_upscale_enabled(void) {
    return ngg_perf_upscale_scale() > 0;
}

int ngg_perf_adpf_enabled(void) {
    read_config();
    return cfg_adpf;
}

int ngg_perf_bigcore_enabled(void) {
    read_config();
    return cfg_bigcore;
}

// ---------------------------------------------------------------------------
// CPU affinity: keep the render thread on the big cores.
// ---------------------------------------------------------------------------

static int read_cpu_capacity(int cpu) {
    char path[128];
    int val = 0;
    snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpu%d/cpu_capacity", cpu);
    FILE* f = fopen(path, "r");
    if (f) {
        if (fscanf(f, "%d", &val) != 1) val = 0;
        fclose(f);
    }
    if (val > 0) return val;
    // Fallback to max frequency if cpu_capacity is unavailable.
    snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpu%d/cpufreq/cpuinfo_max_freq", cpu);
    f = fopen(path, "r");
    if (f) {
        if (fscanf(f, "%d", &val) != 1) val = 0;
        fclose(f);
    }
    return val;
}

static void setup_affinity(void) {
    int ncpu = (int)sysconf(_SC_NPROCESSORS_ONLN);
    if (ncpu <= 0) return;
    if (ncpu > CPU_SETSIZE) ncpu = CPU_SETSIZE;

    int cap[CPU_SETSIZE];
    int maxcap = 0;
    for (int i = 0; i < ncpu; ++i) {
        cap[i] = read_cpu_capacity(i);
        if (cap[i] > maxcap) maxcap = cap[i];
    }
    if (maxcap <= 0) return;

    cpu_set_t set;
    CPU_ZERO(&set);
    int count = 0;
    // Low tier (Snapdragon 6/6s and below) stays on the top cluster only;
    // mid/high tiers can include more cores without hurting scheduling.
    int tier = ngg_device_tier();
    int pct = (tier == 0) ? 75 : (tier == 2 ? 60 : 70);
    int threshold = (int)((long long)maxcap * pct / 100);
    for (int i = 0; i < ncpu; ++i) {
        if (cap[i] >= threshold && cap[i] > 0) {
            CPU_SET(i, &set);
            ++count;
        }
    }
    if (count <= 0 || count >= ncpu) return;

    long rc = syscall(__NR_sched_setaffinity, 0, sizeof(set), &set);
    char mask[96];
    int pos = 0;
    for (int i = 0; i < ncpu && pos < (int)sizeof(mask) - 4; ++i) {
        if (CPU_ISSET(i, &set)) pos += snprintf(mask + pos, sizeof(mask) - pos, "%d,", i);
    }
    if (pos > 0) mask[pos - 1] = '\0';
    LOGD("perf: bigcore affinity cpus=%s count=%d rc=%ld errno=%d", mask, count, rc, errno);
}

// ---------------------------------------------------------------------------
// Android Dynamic Performance Framework (ADPF), API 33+
// ---------------------------------------------------------------------------

typedef struct APerformanceHintManager APerformanceHintManager;
typedef struct APerformanceHintSession APerformanceHintSession;
typedef APerformanceHintManager* (*PFN_getManager)(void);
typedef APerformanceHintSession* (*PFN_createSession)(APerformanceHintManager*, const int32_t*, size_t, int64_t);
typedef int (*PFN_updateTarget)(APerformanceHintSession*, int64_t);
typedef int (*PFN_reportActual)(APerformanceHintSession*, int64_t);
typedef void (*PFN_closeSession)(APerformanceHintSession*);

static APerformanceHintSession* adpf_session = NULL;
static PFN_updateTarget adpf_update_target = NULL;
static PFN_reportActual adpf_report_actual = NULL;
static PFN_closeSession adpf_close = NULL;
static int64_t adpf_target_ns = 0;
static int64_t last_swap_ns = 0;

static int64_t now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000000000LL + (int64_t)ts.tv_nsec;
}

static void setup_adpf(void) {
    void* lib = dlopen("libandroid.so", RTLD_NOW | RTLD_LOCAL);
    if (!lib) {
        LOGD("perf: adpf unavailable (dlopen libandroid.so failed)");
        return;
    }
    PFN_getManager getManager = (PFN_getManager)dlsym(lib, "APerformanceHint_getManager");
    PFN_createSession createSession = (PFN_createSession)dlsym(lib, "APerformanceHint_createSession");
    adpf_update_target = (PFN_updateTarget)dlsym(lib, "APerformanceHint_updateTargetWorkDuration");
    adpf_report_actual = (PFN_reportActual)dlsym(lib, "APerformanceHint_reportActualWorkDuration");
    adpf_close = (PFN_closeSession)dlsym(lib, "APerformanceHint_closeSession");
    if (!getManager || !createSession || !adpf_update_target || !adpf_report_actual) {
        LOGD("perf: adpf symbols missing");
        return;
    }
    APerformanceHintManager* mgr = getManager();
    if (!mgr) {
        LOGD("perf: adpf manager null");
        return;
    }
    int32_t tid = (int32_t)syscall(__NR_gettid);
    int64_t target = (int64_t)cfg_adpf_target_ms * 1000000LL;
    adpf_target_ns = target;
    adpf_session = createSession(mgr, &tid, 1, target);
    if (adpf_session) {
        adpf_update_target(adpf_session, target);
        LOGD("perf: adpf ok tid=%d target=%.1fms", tid, (double)target / 1e6);
    } else {
        LOGD("perf: adpf createSession failed");
    }
}

static int resolve_target_ms(void) {
    if (cfg_adpf_target_ms >= 4) return cfg_adpf_target_ms;
    // Auto: low-end phones get a 14 ms budget (sustained 60 fps, less thermal
    // throttling), 6-8 GB phones 12 ms, flagship 10 ms. Users can still set
    // adpf_target_ms in config.json or the app to override.
    int tier = ngg_device_tier();
    return (tier == 0) ? 14 : (tier == 2 ? 10 : 12);
}

void ngg_perf_init(void) {
    static int inited = 0;
    if (inited) return;
    inited = 1;
    read_config();
    int target = resolve_target_ms();
    int target_auto = (cfg_adpf_target_ms <= 0);
    cfg_adpf_target_ms = target;
    LOGD("perf: tier=%d hw=%s", ngg_device_tier(), ngg_device_desc());
    LOGD("perf: config upscale=%d%% enable=%d sharpness=%.2f adpf=%d bigcore=%d adpf_target=%dms%s",
             cfg_upscale_scale, cfg_upscale_on, cfg_upscale_sharpness, cfg_adpf, cfg_bigcore, cfg_adpf_target_ms,
             target_auto ? " (auto)" : "");
    if (cfg_bigcore) setup_affinity();
    if (cfg_adpf) setup_adpf();
}

void ngg_perf_on_swap(int width, int height) {
    (void)width;
    (void)height;
    ngg_perf_init();
    int64_t t = now_ns();
    if (adpf_session && adpf_report_actual) {
        if (last_swap_ns != 0) {
            int64_t dur = t - last_swap_ns;
            // Clamp to a sane frame budget window (1ms .. 200ms).
            if (dur < 1000000LL) dur = 1000000LL;
            if (dur > 200000000LL) dur = 200000000LL;
            adpf_report_actual(adpf_session, dur);
        }
        if (adpf_target_ns > 0 && adpf_update_target) {
            adpf_update_target(adpf_session, adpf_target_ns);
        }
    }
    last_swap_ns = t;
}
