#ifndef _NGG_PERF_H_
#define _NGG_PERF_H_

#ifdef __cplusplus
extern "C" {
#endif

// Reads performance configuration once (config.json + environment overrides),
// sets up ADPF and big-core affinity on the render thread.
// Safe to call multiple times; only the first call does the work.
void ngg_perf_init(void);

// Called once per frame from the swap hook (render thread) for ADPF feedback.
void ngg_perf_on_swap(int width, int height);

// Spatial upscaler settings. scale is a percentage (0 = off, 100 = off).
int ngg_perf_upscale_scale(void);
float ngg_perf_upscale_sharpness(void);
int ngg_perf_upscale_enabled(void);

// Optional runtime-exposed flags for diagnostics.
int ngg_perf_adpf_enabled(void);
int ngg_perf_bigcore_enabled(void);

#ifdef __cplusplus
}
#endif

#endif
