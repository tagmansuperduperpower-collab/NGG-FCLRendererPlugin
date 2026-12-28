#ifndef _NGG_RUST_H_
#define _NGG_RUST_H_

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Rust core (NGG/ngg-rs). All functions are safe to call when the Rust core
 * is not linked: the wrapper in ngg_rust.c returns NULL/0 and the C fallback
 * stays in charge. */
void ngg_init(void);
void ngg_free(void* ptr);
const char* ngg_version(void);
const char* ngg_cache_dir(void);
int ngg_device_tier(void);
const char* ngg_device_desc(void);
/* Feed the real GLES driver renderer/vendor + ES version into hardware detection. */
void ngg_hw_set_gpu(const char* renderer, const char* vendor, int es_version);
void ngg_hw_log(void);
int ngg_available(void);

char* ngg_shader_get(const char* src, int shader_type, unsigned es_version, unsigned glsl_version, size_t* out_len);
void ngg_shader_put(const char* src, int shader_type, unsigned es_version, unsigned glsl_version,
                    const char* data, size_t data_len);
void ngg_shader_prefetch(const char* src, int shader_type, unsigned es_version, unsigned glsl_version);

uint8_t* ngg_program_get(const uint8_t* material, size_t material_len, uint32_t* out_format, size_t* out_len);
void ngg_program_put(const uint8_t* material, size_t material_len, uint32_t format, const void* data, size_t data_len);

void* ngg_pool_alloc(size_t size, size_t align);
void ngg_pool_reset(void);

int ngg_state_set(unsigned slot, uint64_t value);
int ngg_state_get(unsigned slot, uint64_t* value);
void ngg_state_invalidate(unsigned slot);
void ngg_state_reset(void);

/* Convenience wrapper used by the C renderer. Returns 1 when the Rust fast
 * path is compiled in and not disabled by NGG_FASTPATH=0. */
int ngg_rust_enabled(void);
/* Cache root, or "" when unavailable. */
const char* ngg_cache_root(void);
/* Append a diagnostic line to the capped field log (no-op without Rust). */
void ngg_logf(const char* fmt, ...);

#ifdef __cplusplus
}
#endif

#endif /* _NGG_RUST_H_ */
