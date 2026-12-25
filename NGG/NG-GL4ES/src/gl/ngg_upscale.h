#ifndef _NGG_UPSCALE_H_
#define _NGG_UPSCALE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <GLES3/gl32.h>

struct glframebuffer_s;
struct gltexture_s;

// Called from gl4es_glFramebufferTexture2D before the texture is resized.
// Selects the game's main framebuffer (first RGBA8 color attachment) and
// returns the scale ratio for its attachments (0.0f = do not scale).
float ngg_upscale_attachment_ratio(void* fb, void* tex, GLenum attachment, GLenum textarget, GLint level);
// Called after the texture has been resized and attached, to record final
// dimensions and native GL texture name.
void ngg_upscale_attachment_post(void* fb, void* tex, GLenum attachment);
// Called when a tracked framebuffer object is deleted.
void ngg_upscale_on_fbo_deleted(void* fb);
// Called when a framebuffer is bound for drawing.
void ngg_upscale_on_bind(void* fb);

// Swap hooks called by the EGL shim around the real eglSwapBuffers.
void ngg_swap_pre(int surfW, int surfH);
void ngg_swap_post(void);

// Small logging bridge for the EGL shim (uses the same ngg.log file).
void ngg_shim_log(const char* msg);

#ifdef __cplusplus
}
#endif

#endif
