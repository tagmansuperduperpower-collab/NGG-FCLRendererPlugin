#include "ngg_rust.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef NGG_USE_RUST

void ngg_log_line(const char* msg);

void ngg_logf(const char* fmt, ...) {
    if (!fmt) return;
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    buf[sizeof(buf) - 1] = '\0';
    ngg_log_line(buf);
}

int ngg_rust_enabled(void) {
    static int cached = -1;
    if (cached < 0) {
        const char* env = getenv("NGG_FASTPATH");
        cached = (env && env[0] == '0') ? 0 : 1;
    }
    return cached;
}

const char* ngg_cache_root(void) {
    const char* dir = ngg_cache_dir();
    return dir ? dir : "";
}

#else

void ngg_init(void) {}
void ngg_free(void* ptr) { (void)ptr; }
const char* ngg_version(void) { return "ngg_core (not linked)"; }
const char* ngg_cache_dir(void) { return ""; }
int ngg_device_tier(void) { return 1; }
const char* ngg_device_desc(void) { return "unknown"; }
void ngg_hw_set_gpu(const char* renderer, const char* vendor, int es_version) {
    (void)renderer; (void)vendor; (void)es_version;
}
void ngg_hw_log(void) {}
int ngg_available(void) { return 0; }

char* ngg_shader_get(const char* src, int shader_type, unsigned es_version, unsigned glsl_version, size_t* out_len) {
    (void)src; (void)shader_type; (void)es_version; (void)glsl_version; (void)out_len;
    return NULL;
}
void ngg_shader_put(const char* src, int shader_type, unsigned es_version, unsigned glsl_version,
                    const char* data, size_t data_len) {
    (void)src; (void)shader_type; (void)es_version; (void)glsl_version; (void)data; (void)data_len;
}
void ngg_shader_prefetch(const char* src, int shader_type, unsigned es_version, unsigned glsl_version) {
    (void)src; (void)shader_type; (void)es_version; (void)glsl_version;
}
uint8_t* ngg_program_get(const uint8_t* material, size_t material_len, uint32_t* out_format, size_t* out_len) {
    (void)material; (void)material_len; (void)out_format; (void)out_len;
    return NULL;
}
void ngg_program_put(const uint8_t* material, size_t material_len, uint32_t format, const void* data, size_t data_len) {
    (void)material; (void)material_len; (void)format; (void)data; (void)data_len;
}
void* ngg_pool_alloc(size_t size, size_t align) { (void)size; (void)align; return NULL; }
void ngg_pool_reset(void) {}
int ngg_state_set(unsigned slot, uint64_t value) { (void)slot; (void)value; return 1; }
int ngg_state_get(unsigned slot, uint64_t* value) { (void)slot; (void)value; return 0; }
void ngg_state_invalidate(unsigned slot) { (void)slot; }
void ngg_state_reset(void) {}
int ngg_rust_enabled(void) { return 0; }
const char* ngg_cache_root(void) { return ""; }
void ngg_logf(const char* fmt, ...) { (void)fmt; }

#endif
