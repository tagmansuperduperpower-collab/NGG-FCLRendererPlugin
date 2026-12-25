// NGG spatial upscaler (FSR 1 style EASU + RCAS) for low-end Android GPUs.
//
// The game renders its scene into its own main framebuffer (normally created
// at window resolution). For the selected main framebuffer we scale its color
// and depth attachments down using gl4es' per-texture fbtex_ratio mechanism
// (viewport/scissor are scaled to match). MC then presents that lower
// resolution color texture into framebuffer 0 as usual. Right before the EGL
// swap we overwrite framebuffer 0 with a proper EASU upscale + RCAS sharpen
// pass, executed with raw GLES3 calls so gl4es' cached state is untouched.

#include "ngg_upscale.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "gl4es.h"
#include "glstate.h"
#include "loader.h"
#include "ngg_perf.h"
#include "logs.h"

// Implemented in framebuffers.c: checks if a glframebuffer_t is still tracked
// by the current glstate.
extern int ngg_framebuffer_tracked(const void* fb);

#ifdef __GNUC__
#define NGG_EXPORT __attribute__((visibility("default")))
#else
#define NGG_EXPORT
#endif

// ---------------------------------------------------------------------------
// Raw GLES3 entry points (resolved directly from the native GLES library)
// ---------------------------------------------------------------------------

typedef struct {
    PFNGLGETERRORPROC getError;
    PFNGLGETINTEGERVPROC getIntegerv;
    PFNGLGETBOOLEANVPROC getBooleanv;
    PFNGLISENABLEDPROC isEnabled;
    PFNGLENABLEPROC enable;
    PFNGLDISABLEPROC disable;
    PFNGLCOLORMASKPROC colorMask;
    PFNGLDEPTHMASKPROC depthMask;
    PFNGLVIEWPORTPROC viewport;
    PFNGLSCISSORPROC scissor;
    PFNGLDRAWARRAYSPROC drawArrays;
    PFNGLGENTEXTURESPROC genTextures;
    PFNGLDELETETEXTURESPROC deleteTextures;
    PFNGLBINDTEXTUREPROC bindTexture;
    PFNGLACTIVETEXTUREPROC activeTexture;
    PFNGLTEXIMAGE2DPROC texImage2D;
    PFNGLTEXPARAMETERIPROC texParameteri;
    PFNGLGENSAMPLERSPROC genSamplers;
    PFNGLDELETESAMPLERSPROC deleteSamplers;
    PFNGLBINDSAMPLERPROC bindSampler;
    PFNGLGENFRAMEBUFFERSPROC genFramebuffers;
    PFNGLDELETEFRAMEBUFFERSPROC deleteFramebuffers;
    PFNGLBINDFRAMEBUFFERPROC bindFramebuffer;
    PFNGLFRAMEBUFFERTEXTURE2DPROC framebufferTexture2D;
    PFNGLCHECKFRAMEBUFFERSTATUSPROC checkFramebufferStatus;
    PFNGLGENVERTEXARRAYSPROC genVertexArrays;
    PFNGLDELETEVERTEXARRAYSPROC deleteVertexArrays;
    PFNGLBINDVERTEXARRAYPROC bindVertexArray;
    PFNGLCREATESHADERPROC createShader;
    PFNGLDELETESHADERPROC deleteShader;
    PFNGLSHADERSOURCEPROC shaderSource;
    PFNGLCOMPILESHADERPROC compileShader;
    PFNGLGETSHADERIVPROC getShaderiv;
    PFNGLGETSHADERINFOLOGPROC getShaderInfoLog;
    PFNGLCREATEPROGRAMPROC createProgram;
    PFNGLDELETEPROGRAMPROC deleteProgram;
    PFNGLATTACHSHADERPROC attachShader;
    PFNGLLINKPROGRAMPROC linkProgram;
    PFNGLGETPROGRAMIVPROC getProgramiv;
    PFNGLGETPROGRAMINFOLOGPROC getProgramInfoLog;
    PFNGLUSEPROGRAMPROC useProgram;
    PFNGLGETUNIFORMLOCATIONPROC getUniformLocation;
    PFNGLUNIFORM1IPROC uniform1i;
    PFNGLUNIFORM2IPROC uniform2i;
    PFNGLUNIFORM4FPROC uniform4f;
    PFNGLUNIFORM1FPROC uniform1f;
    PFNGLISPROGRAMPROC isProgram;
    PFNGLISTEXTUREPROC isTexture;
    PFNGLISFRAMEBUFFERPROC isFramebuffer;
    PFNGLISVERTEXARRAYPROC isVertexArray;
    PFNGLBLITFRAMEBUFFERPROC blitFramebuffer;
    int ok;
    int tried;
} raw_gl_t;

static raw_gl_t rgl;

static void* ngg_gl_proc(const char* name) {
    if (!gles) return NULL;
    return proc_address(gles, name);
}

#define LOAD_RAW_GL(field, name)                                                                                       \
    do {                                                                                                               \
        rgl.field = (void*)ngg_gl_proc(name);                                                                          \
        if (!rgl.field) {                                                                                              \
            LOGD("upscale: missing raw GL function %s", name);                                                     \
            return 0;                                                                                                  \
        }                                                                                                              \
    } while (0)

static int load_raw_gl(void) {
    if (rgl.ok) return 1;
    if (rgl.tried) return 0;
    rgl.tried = 1;
#define LOAD(field, name) LOAD_RAW_GL(field, name)
    LOAD(getError, "glGetError");
    LOAD(getIntegerv, "glGetIntegerv");
    LOAD(getBooleanv, "glGetBooleanv");
    LOAD(isEnabled, "glIsEnabled");
    LOAD(enable, "glEnable");
    LOAD(disable, "glDisable");
    LOAD(colorMask, "glColorMask");
    LOAD(depthMask, "glDepthMask");
    LOAD(viewport, "glViewport");
    LOAD(scissor, "glScissor");
    LOAD(drawArrays, "glDrawArrays");
    LOAD(genTextures, "glGenTextures");
    LOAD(deleteTextures, "glDeleteTextures");
    LOAD(bindTexture, "glBindTexture");
    LOAD(activeTexture, "glActiveTexture");
    LOAD(texImage2D, "glTexImage2D");
    LOAD(texParameteri, "glTexParameteri");
    LOAD(genFramebuffers, "glGenFramebuffers");
    LOAD(deleteFramebuffers, "glDeleteFramebuffers");
    LOAD(bindFramebuffer, "glBindFramebuffer");
    LOAD(framebufferTexture2D, "glFramebufferTexture2D");
    LOAD(checkFramebufferStatus, "glCheckFramebufferStatus");
    LOAD(genVertexArrays, "glGenVertexArrays");
    LOAD(deleteVertexArrays, "glDeleteVertexArrays");
    LOAD(bindVertexArray, "glBindVertexArray");
    LOAD(createShader, "glCreateShader");
    LOAD(deleteShader, "glDeleteShader");
    LOAD(shaderSource, "glShaderSource");
    LOAD(compileShader, "glCompileShader");
    LOAD(getShaderiv, "glGetShaderiv");
    LOAD(getShaderInfoLog, "glGetShaderInfoLog");
    LOAD(createProgram, "glCreateProgram");
    LOAD(deleteProgram, "glDeleteProgram");
    LOAD(attachShader, "glAttachShader");
    LOAD(linkProgram, "glLinkProgram");
    LOAD(getProgramiv, "glGetProgramiv");
    LOAD(getProgramInfoLog, "glGetProgramInfoLog");
    LOAD(useProgram, "glUseProgram");
    LOAD(getUniformLocation, "glGetUniformLocation");
    LOAD(uniform1i, "glUniform1i");
    LOAD(uniform2i, "glUniform2i");
    LOAD(uniform4f, "glUniform4f");
    LOAD(uniform1f, "glUniform1f");
    LOAD(isProgram, "glIsProgram");
    LOAD(isTexture, "glIsTexture");
    LOAD(isFramebuffer, "glIsFramebuffer");
    LOAD(isVertexArray, "glIsVertexArray");
    rgl.genSamplers = (void*)ngg_gl_proc("glGenSamplers");
    rgl.deleteSamplers = (void*)ngg_gl_proc("glDeleteSamplers");
    rgl.bindSampler = (void*)ngg_gl_proc("glBindSampler");
    rgl.blitFramebuffer = (void*)ngg_gl_proc("glBlitFramebuffer");
#undef LOAD
    rgl.ok = 1;
    return 1;
}

static void raw_drain_errors(void) {
    if (!rgl.getError) return;
    for (int i = 0; i < 16; ++i) {
        if (rgl.getError() == GL_NO_ERROR) break;
    }
}

// ---------------------------------------------------------------------------
// Main framebuffer selection
// ---------------------------------------------------------------------------

static int g_sel_inited = 0;
static int g_sel_valid = 0;
static void* g_main_fb = NULL;
static GLuint g_main_fb_native = 0;
static GLuint g_main_tex_gl = 0;
static int g_main_in_w = 0;
static int g_main_in_h = 0;
static float g_ratio = 0.0f;
static int g_scene_dirty = 0;
static int g_frame_count = 0;

static void clear_selection(void) {
    g_sel_valid = 0;
    g_main_fb = NULL;
    g_main_fb_native = 0;
    g_main_tex_gl = 0;
    g_main_in_w = 0;
    g_main_in_h = 0;
    g_ratio = 0.0f;
    g_scene_dirty = 0;
}

float ngg_upscale_attachment_ratio(void* fb, void* texv, GLenum attachment, GLenum textarget, GLint level) {
    glframebuffer_t* fbp = (glframebuffer_t*)fb;
    gltexture_t* tex = (gltexture_t*)texv;
    if (!g_sel_inited) {
        g_sel_inited = 1;
        ngg_perf_init();
    }
    int scale = ngg_perf_upscale_scale();
    if (scale <= 0) return 0.0f;
    if (!fbp || !tex) return 0.0f;
    if (!glstate) return 0.0f;

    if (g_sel_valid && !ngg_framebuffer_tracked(g_main_fb)) {
        clear_selection();
    }

    float ratio = (float)scale / 100.0f;

    if (!g_sel_valid) {
        if (attachment == GL_COLOR_ATTACHMENT0 && level == 0 && textarget == GL_TEXTURE_2D &&
            tex->width >= 128 && tex->height >= 128) {
            int type_ok = (tex->type == GL_UNSIGNED_BYTE);
            int fmt_ok = (tex->format == GL_RGBA || tex->format == GL_RGBA8);
            int int_ok = (tex->internalformat == GL_RGBA8 || tex->internalformat == GL_RGBA ||
                          tex->internalformat == 4 || tex->orig_internal == GL_RGBA8 ||
                          tex->orig_internal == GL_RGBA);
            if (type_ok && fmt_ok && int_ok) {
                g_sel_valid = 1;
                g_main_fb = fbp;
                g_main_fb_native = fbp->id;
                g_main_tex_gl = 0;
                g_main_in_w = 0;
                g_main_in_h = 0;
                g_ratio = ratio;
                g_scene_dirty = 1;
                LOGD("upscale: selected main FBO id=%u size=%dx%d ratio=%.2f", fbp->id, tex->width, tex->height,
                         ratio);
            }
        }
        if (!g_sel_valid) return 0.0f;
    }

    if (fbp != (glframebuffer_t*)g_main_fb) return 0.0f;
    if (level != 0 || textarget != GL_TEXTURE_2D) return 0.0f;
    if (attachment == GL_COLOR_ATTACHMENT0 || attachment == GL_DEPTH_ATTACHMENT ||
        attachment == GL_STENCIL_ATTACHMENT || attachment == GL_DEPTH_STENCIL_ATTACHMENT) {
        return g_ratio;
    }
    return 0.0f;
}

void ngg_upscale_attachment_post(void* fb, void* texv, GLenum attachment) {
    gltexture_t* tex = (gltexture_t*)texv;
    if (!g_sel_valid || !fb || fb != g_main_fb || !tex) return;
    if (attachment != GL_COLOR_ATTACHMENT0) return;
    if (tex->nwidth <= 0 || tex->nheight <= 0 || tex->glname == 0) return;
    if (g_main_tex_gl != tex->glname || g_main_in_w != tex->nwidth || g_main_in_h != tex->nheight) {
        g_main_tex_gl = tex->glname;
        g_main_in_w = tex->nwidth;
        g_main_in_h = tex->nheight;
        LOGD("upscale: main color tex gl=%u input=%dx%d", g_main_tex_gl, g_main_in_w, g_main_in_h);
    }
    g_scene_dirty = 1;
}

void ngg_upscale_on_fbo_deleted(void* fb) {
    if (g_sel_valid && fb == g_main_fb) {
        LOGD("upscale: main FBO deleted, selection cleared");
        clear_selection();
    }
}

void ngg_upscale_on_bind(void* fb) {
    if (g_sel_valid && fb == g_main_fb) {
        g_scene_dirty = 1;
    }
}

// ---------------------------------------------------------------------------
// Upscaler GL objects and shaders
// ---------------------------------------------------------------------------

static GLuint g_vs = 0;
static GLuint g_easu_prog = 0;
static GLuint g_rcas_prog = 0;
static GLint g_easu_u_tex = -1, g_easu_u_insize = -1, g_easu_u_con0 = -1;
static GLint g_rcas_u_tex = -1, g_rcas_u_outsize = -1, g_rcas_u_sharp = -1;
static GLuint g_mid_tex = 0;
static GLuint g_mid_fbo = 0;
static int g_mid_w = 0, g_mid_h = 0;
static GLuint g_vao = 0;
static int g_objs_ready = 0;
static int g_init_failed = 0;

static const char* kFullscreenVS = "#version 300 es\n"
                                   "precision highp float;\n"
                                   "void main(){\n"
                                   "  float x = (gl_VertexID == 1) ? 3.0 : -1.0;\n"
                                   "  float y = (gl_VertexID == 2) ? 3.0 : -1.0;\n"
                                   "  gl_Position = vec4(x, y, 0.0, 1.0);\n"
                                   "}\n";

static const char* kEasuFS =
    "#version 300 es\n"
    "precision highp float;\n"
    "precision highp int;\n"
    "uniform sampler2D u_tex;\n"
    "uniform ivec2 u_inSize;\n"
    "uniform vec4 u_con0;\n"
    "out vec4 o_color;\n"
    "float prxLoRcp(float a){ return uintBitsToFloat(0x7ef07ebbu - floatBitsToUint(a)); }\n"
    "float prxLoRsq(float a){ return uintBitsToFloat(0x5f347d74u - (floatBitsToUint(a) >> 1)); }\n"
    "vec3 loadTap(ivec2 p){\n"
    "  return texelFetch(u_tex, clamp(p, ivec2(0), u_inSize - ivec2(1)), 0).rgb;\n"
    "}\n"
    "float lum(vec3 c){ return 0.5*c.b + (0.5*c.r + c.g); }\n"
    "void easuSet(inout vec2 dir, inout float len, float w,\n"
    "             float lA, float lB, float lC, float lD, float lE){\n"
    "  float dc = lD - lC;\n"
    "  float cb = lC - lB;\n"
    "  float lenX = max(abs(dc), abs(cb));\n"
    "  lenX = prxLoRcp(lenX);\n"
    "  float dirX = lD - lB;\n"
    "  dir.x += dirX * w;\n"
    "  lenX = clamp(abs(dirX) * lenX, 0.0, 1.0);\n"
    "  lenX *= lenX;\n"
    "  len += lenX * w;\n"
    "  float ec = lE - lC;\n"
    "  float ca = lC - lA;\n"
    "  float lenY = max(abs(ec), abs(ca));\n"
    "  lenY = prxLoRcp(lenY);\n"
    "  float dirY = lE - lA;\n"
    "  dir.y += dirY * w;\n"
    "  lenY = clamp(abs(dirY) * lenY, 0.0, 1.0);\n"
    "  lenY *= lenY;\n"
    "  len += lenY * w;\n"
    "}\n"
    "void easuTap(inout vec3 aC, inout float aW, vec2 off, vec2 dir, vec2 len, float lob, float clp, vec3 c){\n"
    "  vec2 v;\n"
    "  v.x = (off.x * dir.x) + (off.y * dir.y);\n"
    "  v.y = (off.x * (-dir.y)) + (off.y * dir.x);\n"
    "  v *= len;\n"
    "  float d2 = v.x*v.x + v.y*v.y;\n"
    "  d2 = min(d2, clp);\n"
    "  float wB = (2.0/5.0)*d2 - 1.0;\n"
    "  float wA = lob*d2 - 1.0;\n"
    "  wB *= wB;\n"
    "  wA *= wA;\n"
    "  wB = (25.0/16.0)*wB - (25.0/16.0 - 1.0);\n"
    "  float w = wB * wA;\n"
    "  aC += c * w;\n"
    "  aW += w;\n"
    "}\n"
    "void main(){\n"
    "  vec2 pp = vec2(ivec2(gl_FragCoord.xy)) * u_con0.xy + u_con0.zw;\n"
    "  ivec2 F = ivec2(floor(pp));\n"
    "  pp -= vec2(F);\n"
    "  vec3 b = loadTap(F + ivec2( 0, -1));\n"
    "  vec3 c = loadTap(F + ivec2( 1, -1));\n"
    "  vec3 e = loadTap(F + ivec2(-1,  0));\n"
    "  vec3 f = loadTap(F + ivec2( 0,  0));\n"
    "  vec3 g = loadTap(F + ivec2( 1,  0));\n"
    "  vec3 h = loadTap(F + ivec2( 2,  0));\n"
    "  vec3 i = loadTap(F + ivec2(-1,  1));\n"
    "  vec3 j = loadTap(F + ivec2( 0,  1));\n"
    "  vec3 k = loadTap(F + ivec2( 1,  1));\n"
    "  vec3 l = loadTap(F + ivec2( 2,  1));\n"
    "  vec3 n = loadTap(F + ivec2( 0,  2));\n"
    "  vec3 o = loadTap(F + ivec2( 1,  2));\n"
    "  float bL = lum(b), cL = lum(c), eL = lum(e), fL = lum(f), gL = lum(g), hL = lum(h);\n"
    "  float iL = lum(i), jL = lum(j), kL = lum(k), lL = lum(l), nL = lum(n), oL = lum(o);\n"
    "  vec2 dir = vec2(0.0);\n"
    "  float len = 0.0;\n"
    "  easuSet(dir, len, (1.0 - pp.x) * (1.0 - pp.y), bL, eL, fL, gL, jL);\n"
    "  easuSet(dir, len, pp.x * (1.0 - pp.y),          cL, fL, gL, hL, kL);\n"
    "  easuSet(dir, len, (1.0 - pp.x) * pp.y,          fL, iL, jL, kL, nL);\n"
    "  easuSet(dir, len, pp.x * pp.y,                  gL, jL, kL, lL, oL);\n"
    "  vec2 dir2 = dir * dir;\n"
    "  float dirR = dir2.x + dir2.y;\n"
    "  bool zro = dirR < (1.0 / 32768.0);\n"
    "  dirR = prxLoRsq(dirR);\n"
    "  dirR = zro ? 1.0 : dirR;\n"
    "  dir.x = zro ? 1.0 : dir.x;\n"
    "  dir *= dirR;\n"
    "  len *= 0.5;\n"
    "  len *= len;\n"
    "  float stretch = (dir.x*dir.x + dir.y*dir.y) * prxLoRcp(max(abs(dir.x), abs(dir.y)));\n"
    "  vec2 len2 = vec2(1.0 + (stretch - 1.0) * len, 1.0 + (-0.5) * len);\n"
    "  float lob = 0.5 + ((1.0/4.0 - 0.04) - 0.5) * len;\n"
    "  float clp = prxLoRcp(lob);\n"
    "  vec3 min4 = min(min(min(f, g), j), k);\n"
    "  vec3 max4 = max(max(max(f, g), j), k);\n"
    "  vec3 aC = vec3(0.0);\n"
    "  float aW = 0.0;\n"
    "  easuTap(aC, aW, vec2( 0.0, -1.0) - pp, dir, len2, lob, clp, b);\n"
    "  easuTap(aC, aW, vec2( 1.0, -1.0) - pp, dir, len2, lob, clp, c);\n"
    "  easuTap(aC, aW, vec2(-1.0,  1.0) - pp, dir, len2, lob, clp, i);\n"
    "  easuTap(aC, aW, vec2( 0.0,  1.0) - pp, dir, len2, lob, clp, j);\n"
    "  easuTap(aC, aW, vec2( 0.0,  0.0) - pp, dir, len2, lob, clp, f);\n"
    "  easuTap(aC, aW, vec2(-1.0,  0.0) - pp, dir, len2, lob, clp, e);\n"
    "  easuTap(aC, aW, vec2( 1.0,  1.0) - pp, dir, len2, lob, clp, k);\n"
    "  easuTap(aC, aW, vec2( 2.0,  1.0) - pp, dir, len2, lob, clp, l);\n"
    "  easuTap(aC, aW, vec2( 2.0,  0.0) - pp, dir, len2, lob, clp, h);\n"
    "  easuTap(aC, aW, vec2( 1.0,  0.0) - pp, dir, len2, lob, clp, g);\n"
    "  easuTap(aC, aW, vec2( 1.0,  2.0) - pp, dir, len2, lob, clp, o);\n"
    "  easuTap(aC, aW, vec2( 0.0,  2.0) - pp, dir, len2, lob, clp, n);\n"
    "  vec3 pix = clamp(aC * (1.0 / aW), min4, max4);\n"
    "  o_color = vec4(pix, 1.0);\n"
    "}\n";

static const char* kRcasFS = "#version 300 es\n"
                             "precision highp float;\n"
                             "precision highp int;\n"
                             "uniform sampler2D u_tex;\n"
                             "uniform ivec2 u_outSize;\n"
                             "uniform float u_sharp;\n"
                             "out vec4 o_color;\n"
                             "float prxMedRcp(float a){\n"
                             "  float b = uintBitsToFloat(0x7ef19fffu - floatBitsToUint(a));\n"
                             "  return b * (-b * a + 2.0);\n"
                             "}\n"
                             "vec3 loadTap(ivec2 p){\n"
                             "  return texelFetch(u_tex, clamp(p, ivec2(0), u_outSize - ivec2(1)), 0).rgb;\n"
                             "}\n"
                             "float lum(vec3 c){ return 0.5*c.b + (0.5*c.r + c.g); }\n"
                             "void main(){\n"
                             "  ivec2 ip = ivec2(gl_FragCoord.xy);\n"
                             "  vec3 b = loadTap(ip + ivec2( 0, -1));\n"
                             "  vec3 d = loadTap(ip + ivec2(-1,  0));\n"
                             "  vec3 e = loadTap(ip);\n"
                             "  vec3 f = loadTap(ip + ivec2( 1,  0));\n"
                             "  vec3 h = loadTap(ip + ivec2( 0,  1));\n"
                             "  float bL = lum(b), dL = lum(d), eL = lum(e), fL = lum(f), hL = lum(h);\n"
                             "  float mnL = min(min(min(min(bL, dL), eL), fL), hL);\n"
                             "  float mxL = max(max(max(max(bL, dL), eL), fL), hL);\n"
                             "  float nz = 0.25*bL + 0.25*dL + 0.25*fL + 0.25*hL - eL;\n"
                             "  nz = clamp(abs(nz) * prxMedRcp(mxL - mnL), 0.0, 1.0);\n"
                             "  nz = -0.5 * nz + 1.0;\n"
                             "  vec3 mn4 = min(min(min(b, d), f), h);\n"
                             "  vec3 mx4 = max(max(max(b, d), f), h);\n"
                             "  vec3 hitMin = min(mn4, e) * (1.0 / max(4.0 * mx4, vec3(1e-7)));\n"
                             "  vec3 hitMax = (1.0 - max(mx4, e)) * (1.0 / min(4.0 * mn4 - 4.0, vec3(-1e-7)));\n"
                             "  vec3 lobe3 = max(-hitMin, hitMax);\n"
                             "  float lobe = max(-0.1875, min(max(max(lobe3.r, lobe3.g), lobe3.b), 0.0)) * u_sharp;\n"
                             "  lobe *= nz;\n"
                             "  float rcpL = prxMedRcp(4.0 * lobe + 1.0);\n"
                             "  vec3 pix = (lobe * (b + d + f + h) + e) * rcpL;\n"
                             "  o_color = vec4(clamp(pix, 0.0, 1.0), 1.0);\n"
                             "}\n";

static GLuint compile_stage(GLenum type, const char* src, const char* tag) {
    GLuint sh = rgl.createShader(type);
    if (!sh) return 0;
    rgl.shaderSource(sh, 1, &src, NULL);
    rgl.compileShader(sh);
    GLint ok = 0;
    rgl.getShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[192];
        GLsizei len = 0;
        log[0] = 0;
        rgl.getShaderInfoLog(sh, (GLsizei)sizeof(log) - 1, &len, log);
        log[sizeof(log) - 1] = 0;
        LOGD("upscale: %s shader compile failed: %s", tag, log);
        rgl.deleteShader(sh);
        return 0;
    }
    return sh;
}

static GLuint link_program(const char* fs_src, const char* tag) {
    GLuint vs = compile_stage(GL_VERTEX_SHADER, kFullscreenVS, tag);
    if (!vs) return 0;
    GLuint fs = compile_stage(GL_FRAGMENT_SHADER, fs_src, tag);
    if (!fs) {
        rgl.deleteShader(vs);
        return 0;
    }
    GLuint prog = rgl.createProgram();
    if (!prog) {
        rgl.deleteShader(vs);
        rgl.deleteShader(fs);
        return 0;
    }
    rgl.attachShader(prog, vs);
    rgl.attachShader(prog, fs);
    rgl.linkProgram(prog);
    rgl.deleteShader(vs);
    rgl.deleteShader(fs);
    GLint ok = 0;
    rgl.getProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[192];
        GLsizei len = 0;
        log[0] = 0;
        rgl.getProgramInfoLog(prog, (GLsizei)sizeof(log) - 1, &len, log);
        log[sizeof(log) - 1] = 0;
        LOGD("upscale: %s program link failed: %s", tag, log);
        rgl.deleteProgram(prog);
        return 0;
    }
    return prog;
}

static void reset_objects(void) {
    if (!rgl.ok) {
        g_objs_ready = 0;
        g_easu_prog = g_rcas_prog = g_mid_tex = g_mid_fbo = g_vao = 0;
        g_mid_w = g_mid_h = 0;
        return;
    }
    if (g_mid_fbo) rgl.deleteFramebuffers(1, &g_mid_fbo);
    if (g_mid_tex) rgl.deleteTextures(1, &g_mid_tex);
    if (g_easu_prog) rgl.deleteProgram(g_easu_prog);
    if (g_rcas_prog) rgl.deleteProgram(g_rcas_prog);
    if (g_vao) rgl.deleteVertexArrays(1, &g_vao);
    g_easu_prog = g_rcas_prog = g_mid_tex = g_mid_fbo = g_vao = 0;
    g_mid_w = g_mid_h = 0;
    g_objs_ready = 0;
}

static int ensure_mid_target(int w, int h) {
    if (g_mid_fbo && g_mid_tex && g_mid_w == w && g_mid_h == h) return 1;
    if (g_mid_fbo) {
        rgl.deleteFramebuffers(1, &g_mid_fbo);
        g_mid_fbo = 0;
    }
    if (g_mid_tex) {
        rgl.deleteTextures(1, &g_mid_tex);
        g_mid_tex = 0;
    }
    rgl.genTextures(1, &g_mid_tex);
    if (!g_mid_tex) return 0;
    rgl.bindTexture(GL_TEXTURE_2D, g_mid_tex);
    rgl.texParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    rgl.texParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    rgl.texParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    rgl.texParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    rgl.texImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    rgl.genFramebuffers(1, &g_mid_fbo);
    if (!g_mid_fbo) return 0;
    rgl.bindFramebuffer(GL_FRAMEBUFFER, g_mid_fbo);
    rgl.framebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_mid_tex, 0);
    GLenum status = rgl.checkFramebufferStatus(GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        LOGD("upscale: intermediate FBO incomplete status=0x%x", (unsigned)status);
        rgl.bindFramebuffer(GL_FRAMEBUFFER, 0);
        return 0;
    }
    rgl.bindFramebuffer(GL_FRAMEBUFFER, 0);
    g_mid_w = w;
    g_mid_h = h;
    LOGD("upscale: intermediate target %dx%d ready", w, h);
    return 1;
}

static int ensure_objects(int w, int h) {
    if (!load_raw_gl()) return 0;
    if (g_init_failed) return 0;
    if (g_objs_ready) {
        if (rgl.isProgram(g_easu_prog) && rgl.isProgram(g_rcas_prog) && rgl.isTexture(g_mid_tex) &&
            rgl.isFramebuffer(g_mid_fbo) && rgl.isVertexArray(g_vao)) {
            if (ensure_mid_target(w, h)) return 1;
            return 0;
        }
        LOGD("upscale: GL objects lost, rebuilding");
        reset_objects();
    }
    raw_drain_errors();
    g_easu_prog = link_program(kEasuFS, "EASU");
    g_rcas_prog = link_program(kRcasFS, "RCAS");
    if (!g_easu_prog || !g_rcas_prog) {
        reset_objects();
        g_init_failed = 1;
        return 0;
    }
    g_easu_u_tex = rgl.getUniformLocation(g_easu_prog, "u_tex");
    g_easu_u_insize = rgl.getUniformLocation(g_easu_prog, "u_inSize");
    g_easu_u_con0 = rgl.getUniformLocation(g_easu_prog, "u_con0");
    rgl.useProgram(g_easu_prog);
    if (g_easu_u_tex >= 0) rgl.uniform1i(g_easu_u_tex, 0);
    g_rcas_u_tex = rgl.getUniformLocation(g_rcas_prog, "u_tex");
    g_rcas_u_outsize = rgl.getUniformLocation(g_rcas_prog, "u_outSize");
    g_rcas_u_sharp = rgl.getUniformLocation(g_rcas_prog, "u_sharp");
    rgl.useProgram(g_rcas_prog);
    if (g_rcas_u_tex >= 0) rgl.uniform1i(g_rcas_u_tex, 0);
    rgl.useProgram(0);
    rgl.genVertexArrays(1, &g_vao);
    if (!g_vao || !ensure_mid_target(w, h)) {
        reset_objects();
        g_init_failed = 1;
        return 0;
    }
    raw_drain_errors();
    g_objs_ready = 1;
    LOGD("upscale: EASU/RCAS programs ready");
    return 1;
}

// ---------------------------------------------------------------------------
// Raw GL state save/restore around our passes
// ---------------------------------------------------------------------------

typedef struct {
    GLint draw_fb;
    GLint read_fb;
    GLint viewport[4];
    GLint scissor[4];
    GLint program;
    GLint vao;
    GLint active_tex;
    GLint tex0;
    GLint sampler0;
    GLboolean color_mask[4];
    GLboolean depth_mask;
    GLboolean caps[10];
} raw_state_t;

static const GLenum kCaps[10] = {
    GL_SCISSOR_TEST,       GL_DEPTH_TEST,      GL_STENCIL_TEST,  GL_BLEND,          GL_CULL_FACE,
    GL_DITHER,             GL_RASTERIZER_DISCARD, GL_POLYGON_OFFSET_FILL, GL_SAMPLE_COVERAGE, GL_SAMPLE_ALPHA_TO_COVERAGE,
};

static void save_state(raw_state_t* st) {
    memset(st, 0, sizeof(*st));
    raw_drain_errors();
    rgl.getIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &st->draw_fb);
    rgl.getIntegerv(GL_READ_FRAMEBUFFER_BINDING, &st->read_fb);
    rgl.getIntegerv(GL_VIEWPORT, st->viewport);
    rgl.getIntegerv(GL_SCISSOR_BOX, st->scissor);
    rgl.getIntegerv(GL_CURRENT_PROGRAM, &st->program);
    rgl.getIntegerv(GL_VERTEX_ARRAY_BINDING, &st->vao);
    rgl.getIntegerv(GL_ACTIVE_TEXTURE, &st->active_tex);
    rgl.activeTexture(GL_TEXTURE0);
    rgl.getIntegerv(GL_TEXTURE_BINDING_2D, &st->tex0);
    rgl.getIntegerv(GL_SAMPLER_BINDING, &st->sampler0);
    rgl.getBooleanv(GL_COLOR_WRITEMASK, st->color_mask);
    rgl.getBooleanv(GL_DEPTH_WRITEMASK, &st->depth_mask);
    for (int i = 0; i < 10; ++i) {
        st->caps[i] = rgl.isEnabled(kCaps[i]);
    }
    raw_drain_errors();

    // Known state for our passes.
    rgl.disable(GL_SCISSOR_TEST);
    rgl.disable(GL_DEPTH_TEST);
    rgl.disable(GL_STENCIL_TEST);
    rgl.disable(GL_BLEND);
    rgl.disable(GL_CULL_FACE);
    rgl.disable(GL_DITHER);
    rgl.disable(GL_RASTERIZER_DISCARD);
    rgl.disable(GL_POLYGON_OFFSET_FILL);
    rgl.disable(GL_SAMPLE_COVERAGE);
    rgl.disable(GL_SAMPLE_ALPHA_TO_COVERAGE);
    rgl.colorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    rgl.depthMask(GL_FALSE);
    if (rgl.bindSampler) rgl.bindSampler(0, 0);
}

static void restore_state(const raw_state_t* st) {
    for (int i = 0; i < 10; ++i) {
        if (st->caps[i])
            rgl.enable(kCaps[i]);
        else
            rgl.disable(kCaps[i]);
    }
    rgl.colorMask(st->color_mask[0], st->color_mask[1], st->color_mask[2], st->color_mask[3]);
    rgl.depthMask(st->depth_mask);
    rgl.activeTexture(GL_TEXTURE0);
    rgl.bindTexture(GL_TEXTURE_2D, (GLuint)st->tex0);
    if (rgl.bindSampler) rgl.bindSampler(0, (GLuint)st->sampler0);
    rgl.activeTexture((GLenum)st->active_tex);
    rgl.bindVertexArray((GLuint)st->vao);
    rgl.useProgram((GLuint)st->program);
    rgl.viewport(st->viewport[0], st->viewport[1], st->viewport[2], st->viewport[3]);
    rgl.scissor(st->scissor[0], st->scissor[1], st->scissor[2], st->scissor[3]);
    rgl.bindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)st->draw_fb);
    rgl.bindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)st->read_fb);
    raw_drain_errors();
}

static int render_easu_rcas(const raw_state_t* st, int surfW, int surfH) {
    int inW = g_main_in_w;
    int inH = g_main_in_h;
    float outW = (float)surfW;
    float outH = (float)surfH;
    float con0[4];
    con0[0] = (float)inW * (1.0f / outW);
    con0[1] = (float)inH * (1.0f / outH);
    con0[2] = 0.5f * (float)inW * (1.0f / outW) - 0.5f;
    con0[3] = 0.5f * (float)inH * (1.0f / outH) - 0.5f;
    float sharp = ngg_perf_upscale_sharpness();

    rgl.bindVertexArray(g_vao);

    // Pass 1: EASU from the game's main color texture into our intermediate.
    rgl.bindFramebuffer(GL_DRAW_FRAMEBUFFER, g_mid_fbo);
    rgl.viewport(0, 0, surfW, surfH);
    rgl.scissor(0, 0, surfW, surfH);
    rgl.useProgram(g_easu_prog);
    rgl.activeTexture(GL_TEXTURE0);
    rgl.bindTexture(GL_TEXTURE_2D, g_main_tex_gl);
    rgl.uniform2i(g_easu_u_insize, inW, inH);
    rgl.uniform4f(g_easu_u_con0, con0[0], con0[1], con0[2], con0[3]);
    rgl.drawArrays(GL_TRIANGLES, 0, 3);
    GLenum err1 = rgl.getError();

    // Pass 2: RCAS from the intermediate into the window framebuffer (FB 0).
    rgl.bindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    rgl.viewport(0, 0, surfW, surfH);
    rgl.scissor(0, 0, surfW, surfH);
    rgl.useProgram(g_rcas_prog);
    rgl.bindTexture(GL_TEXTURE_2D, g_mid_tex);
    rgl.uniform2i(g_rcas_u_outsize, surfW, surfH);
    rgl.uniform1f(g_rcas_u_sharp, __builtin_exp2f(-sharp));
    rgl.drawArrays(GL_TRIANGLES, 0, 3);
    GLenum err2 = rgl.getError();

    rgl.useProgram((GLuint)st->program);
    raw_drain_errors();
    if (err1 != GL_NO_ERROR || err2 != GL_NO_ERROR) {
        if (g_frame_count < 4) {
            LOGD("upscale: draw errors easu=0x%x rcas=0x%x", (unsigned)err1, (unsigned)err2);
        }
        return 0;
    }
    return 1;
}

static void fallback_blit(int surfW, int surfH) {
    if (!rgl.blitFramebuffer) return;
    rgl.bindFramebuffer(GL_READ_FRAMEBUFFER, g_main_fb_native);
    rgl.bindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    rgl.blitFramebuffer(0, 0, g_main_in_w, g_main_in_h, 0, 0, surfW, surfH, GL_COLOR_BUFFER_BIT, GL_LINEAR);
    raw_drain_errors();
}

// ---------------------------------------------------------------------------
// Swap hooks
// ---------------------------------------------------------------------------

static int g_surf_w = 0;
static int g_surf_h = 0;

NGG_EXPORT void ngg_swap_pre(int surfW, int surfH) {
    ngg_perf_init();
    g_surf_w = surfW;
    g_surf_h = surfH;
    if (!ngg_perf_upscale_enabled()) return;
    if (!g_sel_valid || !g_main_fb || g_main_tex_gl == 0 || g_main_in_w <= 0 || g_main_in_h <= 0) return;
    if (surfW <= 0 || surfH <= 0) return;
    if (!ngg_framebuffer_tracked(g_main_fb)) {
        clear_selection();
        return;
    }
    if (!g_scene_dirty) return;
    g_scene_dirty = 0;
    if (!load_raw_gl()) return;

    // Validate that the tracked native objects are still alive.
    raw_drain_errors();
    if (!rgl.isTexture(g_main_tex_gl) || !rgl.isFramebuffer(g_main_fb_native)) {
        LOGD("upscale: main GL objects gone, clearing selection");
        clear_selection();
        return;
    }

    raw_state_t st;
    save_state(&st);

    int ok = ensure_objects(surfW, surfH);
    if (ok) {
        ok = render_easu_rcas(&st, surfW, surfH);
    }
    if (!ok) {
        fallback_blit(surfW, surfH);
    }

    restore_state(&st);
    if (g_frame_count < 3) {
        LOGD("upscale: frame %d %dx%d -> %dx%d %s", g_frame_count, g_main_in_w, g_main_in_h, surfW, surfH,
                 ok ? "fsr" : "blit");
    }
    ++g_frame_count;
}

NGG_EXPORT void ngg_swap_post(void) {
    ngg_perf_on_swap(g_surf_w, g_surf_h);
}

NGG_EXPORT void ngg_shim_log(const char* msg) {
    LOGD("eglshim: %s", msg ? msg : "");
}
