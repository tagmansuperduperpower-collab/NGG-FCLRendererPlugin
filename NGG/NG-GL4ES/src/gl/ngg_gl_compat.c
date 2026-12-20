#include "ngg_gl_compat.h"

#include "gl4es.h"
#include "glstate.h"
#include "loader.h"
#include "init.h"
#include "logs.h"
#include "program.h"
#include "uniform.h"
#include "directstate.h"
#include "buffers.h"
#include "framebuffers.h"

#ifndef GL_TEXTURE_SWIZZLE_RGBA
#define GL_TEXTURE_SWIZZLE_RGBA 0x8E46
#endif
#ifndef GL_TEXTURE_BINDING_BUFFER
#define GL_TEXTURE_BINDING_BUFFER 0x8C2A
#endif

// Entry points that live in files without a shared header.
void APIENTRY_GL4ES gl4es_glColorMask(GLboolean red, GLboolean green, GLboolean blue, GLboolean alpha);
void APIENTRY_GL4ES gl4es_glTexParameteriv(GLenum target, GLenum pname, const GLint* params);
void APIENTRY_GL4ES gl4es_glGetTexParameteriv(GLenum target, GLenum pname, GLint* params);
void glBindFragDataLocation(GLuint program, GLuint colorNumber, const GLchar* name);

// ---------------------------------------------------------------------------
// Native GLES3 function resolution (lazy, cached per entry point).
// ---------------------------------------------------------------------------

static void* ngg_gles_proc(const char* name) {
    if (!gles) return NULL;
    return proc_address(gles, name);
}

#define NGG_DEFINE_PROC(NAME, RET, ARGS)                                                                               \
    typedef RET (*ngg_##NAME##_fn) ARGS;                                                                               \
    static ngg_##NAME##_fn ngg_##NAME##_proc(void) {                                                                   \
        static ngg_##NAME##_fn fn = NULL;                                                                              \
        static int tried = 0;                                                                                          \
        if (!tried) {                                                                                                  \
            tried = 1;                                                                                                 \
            fn = (ngg_##NAME##_fn)ngg_gles_proc(#NAME);                                                                \
        }                                                                                                              \
        return fn;                                                                                                     \
    }

NGG_DEFINE_PROC(glGetFragDataLocation, GLint, (GLuint, const GLchar*))
NGG_DEFINE_PROC(glTexParameterIiv, void, (GLenum, GLenum, const GLint*))
NGG_DEFINE_PROC(glTexParameterIuiv, void, (GLenum, GLenum, const GLuint*))
NGG_DEFINE_PROC(glGetTexParameterIiv, void, (GLenum, GLenum, GLint*))
NGG_DEFINE_PROC(glGetTexParameterIuiv, void, (GLenum, GLenum, GLuint*))
NGG_DEFINE_PROC(glColorMaski, void, (GLuint, GLboolean, GLboolean, GLboolean, GLboolean))
NGG_DEFINE_PROC(glGetBooleani_v, void, (GLenum, GLuint, GLboolean*))
NGG_DEFINE_PROC(glGetIntegeri_v, void, (GLenum, GLuint, GLint*))
NGG_DEFINE_PROC(glBeginTransformFeedback, void, (GLenum))
NGG_DEFINE_PROC(glEndTransformFeedback, void, (void))
NGG_DEFINE_PROC(glTransformFeedbackVaryings, void, (GLuint, GLsizei, const GLchar* const*, GLenum))
NGG_DEFINE_PROC(glGetTransformFeedbackVarying,
                void, (GLuint, GLuint, GLsizei, GLsizei*, GLsizei*, GLenum*, GLchar*))
NGG_DEFINE_PROC(glPrimitiveRestartIndex, void, (GLuint))
NGG_DEFINE_PROC(glGetUniformIndices, void, (GLuint, GLsizei, const GLchar* const*, GLuint*))
NGG_DEFINE_PROC(glGetActiveUniformsiv, void, (GLuint, GLsizei, const GLuint*, GLenum, GLint*))
NGG_DEFINE_PROC(glGetActiveUniformBlockiv, void, (GLuint, GLuint, GLenum, GLint*))
NGG_DEFINE_PROC(glGetActiveUniformBlockName, void, (GLuint, GLuint, GLsizei, GLsizei*, GLchar*))
NGG_DEFINE_PROC(glGetActiveUniform, void, (GLuint, GLuint, GLsizei, GLsizei*, GLint*, GLenum*, GLchar*))
NGG_DEFINE_PROC(glGetBufferParameteri64v, void, (GLenum, GLenum, GLint64*))
NGG_DEFINE_PROC(glProvokingVertex, void, (GLenum))
NGG_DEFINE_PROC(glTexImage2DMultisample, void, (GLenum, GLsizei, GLenum, GLsizei, GLsizei, GLboolean))
NGG_DEFINE_PROC(glTexImage3DMultisample, void, (GLenum, GLsizei, GLenum, GLsizei, GLsizei, GLsizei, GLboolean))
NGG_DEFINE_PROC(glGetMultisamplefv, void, (GLenum, GLuint, GLfloat*))
NGG_DEFINE_PROC(glSampleMaski, void, (GLuint, GLbitfield))
NGG_DEFINE_PROC(glGetInteger64v, void, (GLenum, GLint64*))
NGG_DEFINE_PROC(glGetInteger64i_v, void, (GLenum, GLuint, GLint64*))
NGG_DEFINE_PROC(glGetFragDataIndexEXT, GLint, (GLuint, const GLchar*))

// ---------------------------------------------------------------------------
// GL 3.0
// ---------------------------------------------------------------------------

void APIENTRY_GL4ES gl4es_glVertexAttribI4bv(GLuint index, const GLbyte* v) {
    if (!v) return;
    GLint t[4] = {v[0], v[1], v[2], v[3]};
    glVertexAttribI4iv(index, t);
}
void APIENTRY_GL4ES gl4es_glVertexAttribI4sv(GLuint index, const GLshort* v) {
    if (!v) return;
    GLint t[4] = {v[0], v[1], v[2], v[3]};
    glVertexAttribI4iv(index, t);
}
void APIENTRY_GL4ES gl4es_glVertexAttribI4ubv(GLuint index, const GLubyte* v) {
    if (!v) return;
    GLuint t[4] = {v[0], v[1], v[2], v[3]};
    glVertexAttribI4uiv(index, t);
}
void APIENTRY_GL4ES gl4es_glVertexAttribI4usv(GLuint index, const GLushort* v) {
    if (!v) return;
    GLuint t[4] = {v[0], v[1], v[2], v[3]};
    glVertexAttribI4uiv(index, t);
}

GLint APIENTRY_GL4ES gl4es_glGetFragDataLocation(GLuint program, const GLchar* name) {
    if (!glstate) return -1;
    FLUSH_BEGINEND;
    if (!program) {
        noerrorShim();
        return -1;
    }
    CHECK_PROGRAM(GLint, program);
    ngg_glGetFragDataLocation_fn fn = ngg_glGetFragDataLocation_proc();
    if (!fn || !name) {
        errorShim(GL_INVALID_OPERATION);
        return -1;
    }
    GLint r = fn(glprogram->id, name);
    errorGL();
    return r;
}

void APIENTRY_GL4ES gl4es_glBeginConditionalRender(GLuint id, GLenum mode) {
    (void)id;
    (void)mode;
    if (!glstate) return;
    FLUSH_BEGINEND;
    // Conditional rendering is a hint for occlusion queries. gl4es does not
    // expose query objects to this path, so accept it as a no-op.
    noerrorShim();
}
void APIENTRY_GL4ES gl4es_glEndConditionalRender(void) {
    if (!glstate) return;
    noerrorShim();
}

static int ngg_tex_param_count(GLenum pname) {
    switch (pname) {
    case GL_TEXTURE_SWIZZLE_RGBA:
    case GL_TEXTURE_BORDER_COLOR:
        return 4;
    default:
        return 1;
    }
}

void APIENTRY_GL4ES gl4es_glTexParameterIiv(GLenum target, GLenum pname, const GLint* params) {
    if (!glstate) return;
    FLUSH_BEGINEND;
    ngg_glTexParameterIiv_fn fn = ngg_glTexParameterIiv_proc();
    if (fn) {
        fn(target, pname, params);
        errorGL();
        return;
    }
    gl4es_glTexParameteriv(target, pname, params);
}
void APIENTRY_GL4ES gl4es_glTexParameterIuiv(GLenum target, GLenum pname, const GLuint* params) {
    if (!glstate) return;
    FLUSH_BEGINEND;
    ngg_glTexParameterIuiv_fn fn = ngg_glTexParameterIuiv_proc();
    if (fn) {
        fn(target, pname, params);
        errorGL();
        return;
    }
    GLint tmp[4] = {0, 0, 0, 0};
    int n = ngg_tex_param_count(pname);
    if (params)
        for (int i = 0; i < n; i++) tmp[i] = (GLint)params[i];
    gl4es_glTexParameteriv(target, pname, tmp);
}
void APIENTRY_GL4ES gl4es_glGetTexParameterIiv(GLenum target, GLenum pname, GLint* params) {
    if (!glstate) return;
    ngg_glGetTexParameterIiv_fn fn = ngg_glGetTexParameterIiv_proc();
    if (fn) {
        fn(target, pname, params);
        errorGL();
        return;
    }
    gl4es_glGetTexParameteriv(target, pname, params);
}
void APIENTRY_GL4ES gl4es_glGetTexParameterIuiv(GLenum target, GLenum pname, GLuint* params) {
    if (!glstate) return;
    ngg_glGetTexParameterIuiv_fn fn = ngg_glGetTexParameterIuiv_proc();
    if (fn) {
        fn(target, pname, params);
        errorGL();
        return;
    }
    GLint tmp[4] = {0, 0, 0, 0};
    gl4es_glGetTexParameteriv(target, pname, tmp);
    int n = ngg_tex_param_count(pname);
    if (params)
        for (int i = 0; i < n; i++) params[i] = (GLuint)tmp[i];
}

void APIENTRY_GL4ES gl4es_glColorMaski(GLuint index, GLboolean r, GLboolean g, GLboolean b, GLboolean a) {
    if (!glstate) return;
    FLUSH_BEGINEND;
    if (index == 0) {
        gl4es_glColorMask(r, g, b, a);
        return;
    }
    ngg_glColorMaski_fn fn = ngg_glColorMaski_proc();
    if (fn) {
        fn(index, r, g, b, a);
        errorGL();
    } else {
        noerrorShim();
    }
}

static int ngg_is_gl4es_indexed_target(GLenum target) {
    switch (target) {
    case GL_TEXTURE_BINDING_1D:
    case GL_TEXTURE_BINDING_2D:
    case GL_TEXTURE_BINDING_3D:
    case GL_TEXTURE_BINDING_CUBE_MAP:
    case GL_TEXTURE_BINDING_2D_ARRAY:
    case GL_TEXTURE_BINDING_BUFFER:
    case GL_TEXTURE_1D:
    case GL_TEXTURE_2D:
    case GL_TEXTURE_3D:
    case GL_TEXTURE_CUBE_MAP:
    case GL_TEXTURE_COORD_ARRAY:
        return 1;
    default:
        return 0;
    }
}

void APIENTRY_GL4ES gl4es_glGetIntegeri_v(GLenum target, GLuint index, GLint* data) {
    if (!glstate) return;
    if (ngg_is_gl4es_indexed_target(target)) {
        gl4es_glGetIntegerIndexedv(target, index, data);
        return;
    }
    ngg_glGetIntegeri_v_fn fn = ngg_glGetIntegeri_v_proc();
    if (fn) {
        fn(target, index, data);
        errorGL();
        return;
    }
    gl4es_glGetIntegerIndexedv(target, index, data);
}

void APIENTRY_GL4ES gl4es_glGetBooleani_v(GLenum target, GLuint index, GLboolean* data) {
    if (!glstate) return;
    ngg_glGetBooleani_v_fn fn = ngg_glGetBooleani_v_proc();
    if (fn) {
        fn(target, index, data);
        errorGL();
        return;
    }
    GLint tmp = 0;
    gl4es_glGetIntegeri_v(target, index, &tmp);
    if (data) *data = tmp ? GL_TRUE : GL_FALSE;
}

void APIENTRY_GL4ES gl4es_glEnablei(GLenum target, GLuint index) {
    if (!glstate) return;
    FLUSH_BEGINEND;
    if (index == 0) {
        gl4es_glEnable(target);
        return;
    }
    // Indexed rendering state (per-draw-buffer blend/scissor) is not tracked
    // by gl4es; only index 0 is meaningful for the main framebuffer.
    noerrorShim();
}
void APIENTRY_GL4ES gl4es_glDisablei(GLenum target, GLuint index) {
    if (!glstate) return;
    FLUSH_BEGINEND;
    if (index == 0) {
        gl4es_glDisable(target);
        return;
    }
    noerrorShim();
}
GLboolean APIENTRY_GL4ES gl4es_glIsEnabledi(GLenum target, GLuint index) {
    if (!glstate) return GL_FALSE;
    if (index == 0) return gl4es_glIsEnabled(target);
    noerrorShim();
    return GL_FALSE;
}

void APIENTRY_GL4ES gl4es_glBeginTransformFeedback(GLenum primitiveMode) {
    if (!glstate) return;
    FLUSH_BEGINEND;
    ngg_glBeginTransformFeedback_fn fn = ngg_glBeginTransformFeedback_proc();
    if (fn) {
        fn(primitiveMode);
        errorGL();
    } else {
        errorShim(GL_INVALID_OPERATION);
    }
}
void APIENTRY_GL4ES gl4es_glEndTransformFeedback(void) {
    if (!glstate) return;
    ngg_glEndTransformFeedback_fn fn = ngg_glEndTransformFeedback_proc();
    if (fn) {
        fn();
        errorGL();
    } else {
        errorShim(GL_INVALID_OPERATION);
    }
}
void APIENTRY_GL4ES gl4es_glTransformFeedbackVaryings(GLuint program, GLsizei count,
                                                      const GLchar* const* varyings, GLenum bufferMode) {
    if (!glstate) return;
    FLUSH_BEGINEND;
    CHECK_PROGRAM(void, program);
    ngg_glTransformFeedbackVaryings_fn fn = ngg_glTransformFeedbackVaryings_proc();
    if (!fn) {
        errorShim(GL_INVALID_OPERATION);
        return;
    }
    fn(glprogram->id, count, varyings, bufferMode);
    errorGL();
}
void APIENTRY_GL4ES gl4es_glGetTransformFeedbackVarying(GLuint program, GLuint index, GLsizei bufSize,
                                                        GLsizei* length, GLsizei* size, GLenum* type,
                                                        GLchar* name) {
    if (!glstate) return;
    FLUSH_BEGINEND;
    CHECK_PROGRAM(void, program);
    ngg_glGetTransformFeedbackVarying_fn fn = ngg_glGetTransformFeedbackVarying_proc();
    if (!fn) {
        errorShim(GL_INVALID_OPERATION);
        return;
    }
    fn(glprogram->id, index, bufSize, length, size, type, name);
    errorGL();
}

// ---------------------------------------------------------------------------
// GL 3.1
// ---------------------------------------------------------------------------

void APIENTRY_GL4ES gl4es_glPrimitiveRestartIndex(GLuint index) {
    if (!glstate) return;
    ngg_glPrimitiveRestartIndex_fn fn = ngg_glPrimitiveRestartIndex_proc();
    if (fn) {
        fn(index);
        errorGL();
    } else {
        // GLES3 uses a fixed restart index (all ones); nothing to store.
        noerrorShim();
    }
}

void APIENTRY_GL4ES gl4es_glGetUniformIndices(GLuint program, GLsizei uniformCount,
                                              const GLchar* const* uniformNames, GLuint* uniformIndices) {
    if (!glstate) return;
    FLUSH_BEGINEND;
    CHECK_PROGRAM(void, program);
    ngg_glGetUniformIndices_fn fn = ngg_glGetUniformIndices_proc();
    if (!fn) {
        errorShim(GL_INVALID_OPERATION);
        return;
    }
    fn(glprogram->id, uniformCount, uniformNames, uniformIndices);
    errorGL();
}
void APIENTRY_GL4ES gl4es_glGetActiveUniformsiv(GLuint program, GLsizei uniformCount, const GLuint* uniformIndices,
                                                GLenum pname, GLint* params) {
    if (!glstate) return;
    FLUSH_BEGINEND;
    CHECK_PROGRAM(void, program);
    ngg_glGetActiveUniformsiv_fn fn = ngg_glGetActiveUniformsiv_proc();
    if (!fn) {
        errorShim(GL_INVALID_OPERATION);
        return;
    }
    fn(glprogram->id, uniformCount, uniformIndices, pname, params);
    errorGL();
}
void APIENTRY_GL4ES gl4es_glGetActiveUniformName(GLuint program, GLuint uniformIndex, GLsizei bufSize,
                                                 GLsizei* length, GLchar* uniformName) {
    if (!glstate) return;
    FLUSH_BEGINEND;
    CHECK_PROGRAM(void, program);
    ngg_glGetActiveUniform_fn fn = ngg_glGetActiveUniform_proc();
    if (!fn) {
        errorShim(GL_INVALID_OPERATION);
        return;
    }
    GLint size = 0;
    GLenum type = 0;
    fn(glprogram->id, uniformIndex, bufSize, length, &size, &type, uniformName);
    errorGL();
}
void APIENTRY_GL4ES gl4es_glGetActiveUniformBlockiv(GLuint program, GLuint uniformBlockIndex, GLenum pname,
                                                    GLint* params) {
    if (!glstate) return;
    FLUSH_BEGINEND;
    CHECK_PROGRAM(void, program);
    ngg_glGetActiveUniformBlockiv_fn fn = ngg_glGetActiveUniformBlockiv_proc();
    if (!fn) {
        errorShim(GL_INVALID_OPERATION);
        return;
    }
    fn(glprogram->id, uniformBlockIndex, pname, params);
    errorGL();
}
void APIENTRY_GL4ES gl4es_glGetActiveUniformBlockName(GLuint program, GLuint uniformBlockIndex, GLsizei bufSize,
                                                      GLsizei* length, GLchar* uniformBlockName) {
    if (!glstate) return;
    FLUSH_BEGINEND;
    CHECK_PROGRAM(void, program);
    ngg_glGetActiveUniformBlockName_fn fn = ngg_glGetActiveUniformBlockName_proc();
    if (!fn) {
        errorShim(GL_INVALID_OPERATION);
        return;
    }
    fn(glprogram->id, uniformBlockIndex, bufSize, length, uniformBlockName);
    errorGL();
}

// ---------------------------------------------------------------------------
// GL 3.2
// ---------------------------------------------------------------------------

void APIENTRY_GL4ES gl4es_glGetBufferParameteri64v(GLenum target, GLenum pname, GLint64* params) {
    if (!glstate) return;
    ngg_glGetBufferParameteri64v_fn fn = ngg_glGetBufferParameteri64v_proc();
    if (fn) {
        fn(target, pname, params);
        errorGL();
        return;
    }
    GLint tmp = 0;
    gl4es_glGetBufferParameteriv(target, pname, &tmp);
    if (params) *params = (GLint64)tmp;
}

void APIENTRY_GL4ES gl4es_glProvokingVertex(GLenum mode) {
    if (!glstate) return;
    if (mode != GL_FIRST_VERTEX_CONVENTION && mode != GL_LAST_VERTEX_CONVENTION) {
        errorShim(GL_INVALID_ENUM);
        return;
    }
    ngg_glProvokingVertex_fn fn = ngg_glProvokingVertex_proc();
    if (fn) {
        fn(mode);
        errorGL();
    } else {
        // GLES has a fixed provoking vertex convention; keep it a no-op hint.
        noerrorShim();
    }
}

void APIENTRY_GL4ES gl4es_glTexImage2DMultisample(GLenum target, GLsizei samples, GLenum internalformat,
                                                  GLsizei width, GLsizei height, GLboolean fixedsamplelocations) {
    if (!glstate) return;
    FLUSH_BEGINEND;
    ngg_glTexImage2DMultisample_fn fn = ngg_glTexImage2DMultisample_proc();
    if (fn) {
        fn(target, samples, internalformat, width, height, fixedsamplelocations);
        errorGL();
    } else {
        errorShim(GL_INVALID_OPERATION);
    }
}
void APIENTRY_GL4ES gl4es_glTexImage3DMultisample(GLenum target, GLsizei samples, GLenum internalformat,
                                                  GLsizei width, GLsizei height, GLsizei depth,
                                                  GLboolean fixedsamplelocations) {
    if (!glstate) return;
    FLUSH_BEGINEND;
    ngg_glTexImage3DMultisample_fn fn = ngg_glTexImage3DMultisample_proc();
    if (fn) {
        fn(target, samples, internalformat, width, height, depth, fixedsamplelocations);
        errorGL();
    } else {
        errorShim(GL_INVALID_OPERATION);
    }
}

void APIENTRY_GL4ES gl4es_glGetMultisamplefv(GLenum pname, GLuint index, GLfloat* val) {
    if (!glstate) return;
    ngg_glGetMultisamplefv_fn fn = ngg_glGetMultisamplefv_proc();
    if (fn) {
        fn(pname, index, val);
        errorGL();
    } else {
        errorShim(GL_INVALID_OPERATION);
    }
}
void APIENTRY_GL4ES gl4es_glSampleMaski(GLuint maskNumber, GLbitfield mask) {
    if (!glstate) return;
    ngg_glSampleMaski_fn fn = ngg_glSampleMaski_proc();
    if (fn) {
        fn(maskNumber, mask);
        errorGL();
    } else {
        noerrorShim();
    }
}

void APIENTRY_GL4ES gl4es_glFramebufferTexture(GLenum target, GLenum attachment, GLuint texture, GLint level) {
    if (!glstate) return;
    gl4es_glFramebufferTexture2D(target, attachment, GL_TEXTURE_2D, texture, level);
}

void APIENTRY_GL4ES gl4es_glGetInteger64v(GLenum pname, GLint64* data) {
    if (!glstate) return;
    ngg_glGetInteger64v_fn fn = ngg_glGetInteger64v_proc();
    if (fn) {
        fn(pname, data);
        errorGL();
        return;
    }
    GLint tmp = 0;
    gl4es_glGetIntegerv(pname, &tmp);
    if (data) *data = (GLint64)tmp;
}
void APIENTRY_GL4ES gl4es_glGetInteger64i_v(GLenum target, GLuint index, GLint64* data) {
    if (!glstate) return;
    ngg_glGetInteger64i_v_fn fn = ngg_glGetInteger64i_v_proc();
    if (fn) {
        fn(target, index, data);
        errorGL();
        return;
    }
    GLint tmp = 0;
    gl4es_glGetIntegeri_v(target, index, &tmp);
    if (data) *data = (GLint64)tmp;
}

// ---------------------------------------------------------------------------
// GL 3.3 packed vertex attributes (GL_UNSIGNED_INT_2_10_10_10_REV)
// ---------------------------------------------------------------------------

static inline GLfloat ngg_c0(GLuint v) { return (GLfloat)(v & 0x3FFu) / 1023.0f; }
static inline GLfloat ngg_c1(GLuint v) { return (GLfloat)((v >> 10) & 0x3FFu) / 1023.0f; }
static inline GLfloat ngg_c2(GLuint v) { return (GLfloat)((v >> 20) & 0x3FFu) / 1023.0f; }
static inline GLfloat ngg_a2(GLuint v) { return (GLfloat)((v >> 30) & 0x3u) / 3.0f; }

void APIENTRY_GL4ES gl4es_glTexCoordP1ui(GLenum type, GLuint coords) {
    (void)type;
    gl4es_glTexCoord4f(ngg_c0(coords), 0.0f, 0.0f, 1.0f);
}
void APIENTRY_GL4ES gl4es_glTexCoordP2ui(GLenum type, GLuint coords) {
    (void)type;
    gl4es_glTexCoord4f(ngg_c0(coords), ngg_c1(coords), 0.0f, 1.0f);
}
void APIENTRY_GL4ES gl4es_glTexCoordP3ui(GLenum type, GLuint coords) {
    (void)type;
    gl4es_glTexCoord4f(ngg_c0(coords), ngg_c1(coords), ngg_c2(coords), 1.0f);
}
void APIENTRY_GL4ES gl4es_glTexCoordP4ui(GLenum type, GLuint coords) {
    (void)type;
    gl4es_glTexCoord4f(ngg_c0(coords), ngg_c1(coords), ngg_c2(coords), ngg_a2(coords));
}
void APIENTRY_GL4ES gl4es_glTexCoordP1uiv(GLenum type, const GLuint* coords) {
    if (coords) gl4es_glTexCoordP1ui(type, coords[0]);
}
void APIENTRY_GL4ES gl4es_glTexCoordP2uiv(GLenum type, const GLuint* coords) {
    if (coords) gl4es_glTexCoordP2ui(type, coords[0]);
}
void APIENTRY_GL4ES gl4es_glTexCoordP3uiv(GLenum type, const GLuint* coords) {
    if (coords) gl4es_glTexCoordP3ui(type, coords[0]);
}
void APIENTRY_GL4ES gl4es_glTexCoordP4uiv(GLenum type, const GLuint* coords) {
    if (coords) gl4es_glTexCoordP4ui(type, coords[0]);
}

void APIENTRY_GL4ES gl4es_glMultiTexCoordP1ui(GLenum texture, GLenum type, GLuint coords) {
    (void)type;
    gl4es_glMultiTexCoord4f(texture, ngg_c0(coords), 0.0f, 0.0f, 1.0f);
}
void APIENTRY_GL4ES gl4es_glMultiTexCoordP2ui(GLenum texture, GLenum type, GLuint coords) {
    (void)type;
    gl4es_glMultiTexCoord4f(texture, ngg_c0(coords), ngg_c1(coords), 0.0f, 1.0f);
}
void APIENTRY_GL4ES gl4es_glMultiTexCoordP3ui(GLenum texture, GLenum type, GLuint coords) {
    (void)type;
    gl4es_glMultiTexCoord4f(texture, ngg_c0(coords), ngg_c1(coords), ngg_c2(coords), 1.0f);
}
void APIENTRY_GL4ES gl4es_glMultiTexCoordP4ui(GLenum texture, GLenum type, GLuint coords) {
    (void)type;
    gl4es_glMultiTexCoord4f(texture, ngg_c0(coords), ngg_c1(coords), ngg_c2(coords), ngg_a2(coords));
}
void APIENTRY_GL4ES gl4es_glMultiTexCoordP1uiv(GLenum texture, GLenum type, const GLuint* coords) {
    if (coords) gl4es_glMultiTexCoordP1ui(texture, type, coords[0]);
}
void APIENTRY_GL4ES gl4es_glMultiTexCoordP2uiv(GLenum texture, GLenum type, const GLuint* coords) {
    if (coords) gl4es_glMultiTexCoordP2ui(texture, type, coords[0]);
}
void APIENTRY_GL4ES gl4es_glMultiTexCoordP3uiv(GLenum texture, GLenum type, const GLuint* coords) {
    if (coords) gl4es_glMultiTexCoordP3ui(texture, type, coords[0]);
}
void APIENTRY_GL4ES gl4es_glMultiTexCoordP4uiv(GLenum texture, GLenum type, const GLuint* coords) {
    if (coords) gl4es_glMultiTexCoordP4ui(texture, type, coords[0]);
}

void APIENTRY_GL4ES gl4es_glNormalP3ui(GLenum type, GLuint coords) {
    (void)type;
    gl4es_glNormal3f(ngg_c0(coords) * 2.0f - 1.0f, ngg_c1(coords) * 2.0f - 1.0f, ngg_c2(coords) * 2.0f - 1.0f);
}
void APIENTRY_GL4ES gl4es_glNormalP3uiv(GLenum type, const GLuint* coords) {
    if (coords) gl4es_glNormalP3ui(type, coords[0]);
}

void APIENTRY_GL4ES gl4es_glColorP3ui(GLenum type, GLuint color) {
    (void)type;
    gl4es_glColor4f(ngg_c0(color), ngg_c1(color), ngg_c2(color), 1.0f);
}
void APIENTRY_GL4ES gl4es_glColorP4ui(GLenum type, GLuint color) {
    (void)type;
    gl4es_glColor4f(ngg_c0(color), ngg_c1(color), ngg_c2(color), ngg_a2(color));
}
void APIENTRY_GL4ES gl4es_glColorP3uiv(GLenum type, const GLuint* color) {
    if (color) gl4es_glColorP3ui(type, color[0]);
}
void APIENTRY_GL4ES gl4es_glColorP4uiv(GLenum type, const GLuint* color) {
    if (color) gl4es_glColorP4ui(type, color[0]);
}

void APIENTRY_GL4ES gl4es_glSecondaryColorP3ui(GLenum type, GLuint color) {
    (void)type;
    gl4es_glSecondaryColor3f(ngg_c0(color), ngg_c1(color), ngg_c2(color));
}
void APIENTRY_GL4ES gl4es_glSecondaryColorP3uiv(GLenum type, const GLuint* color) {
    if (color) gl4es_glSecondaryColorP3ui(type, color[0]);
}

// ---------------------------------------------------------------------------
// GL 3.3 fragment outputs
// ---------------------------------------------------------------------------

void APIENTRY_GL4ES gl4es_glBindFragDataLocationIndexed(GLuint program, GLuint colorNumber, GLuint index,
                                                         const GLchar* name) {
    if (!glstate) return;
    if (!name) {
        errorShim(GL_INVALID_VALUE);
        return;
    }
    if (index == 0) {
        glBindFragDataLocation(program, colorNumber, name);
        return;
    }
    // Dual-source blending outputs (index 1) cannot be expressed in the
    // shader patcher gl4es uses; ignore with a clean error state.
    noerrorShim();
}

GLint APIENTRY_GL4ES gl4es_glGetFragDataIndex(GLuint program, const GLchar* name) {
    if (!glstate) return -1;
    FLUSH_BEGINEND;
    if (!program) {
        noerrorShim();
        return -1;
    }
    CHECK_PROGRAM(GLint, program);
    ngg_glGetFragDataIndexEXT_fn fn = ngg_glGetFragDataIndexEXT_proc();
    if (fn && name) {
        GLint r = fn(glprogram->id, name);
        errorGL();
        return r;
    }
    GLint loc = gl4es_glGetFragDataLocation(program, name);
    return (loc >= 0) ? 0 : -1;
}

// ---------------------------------------------------------------------------
// Exported entry points
// ---------------------------------------------------------------------------

AliasExport(void, glVertexAttribI4bv, , (GLuint index, const GLbyte* v));
AliasExport(void, glVertexAttribI4sv, , (GLuint index, const GLshort* v));
AliasExport(void, glVertexAttribI4ubv, , (GLuint index, const GLubyte* v));
AliasExport(void, glVertexAttribI4usv, , (GLuint index, const GLushort* v));
AliasExport(GLint, glGetFragDataLocation, , (GLuint program, const GLchar* name));
AliasExport(void, glBeginConditionalRender, , (GLuint id, GLenum mode));
AliasExport(void, glEndConditionalRender, , (void));
AliasExport(void, glTexParameterIiv, , (GLenum target, GLenum pname, const GLint* params));
AliasExport(void, glTexParameterIuiv, , (GLenum target, GLenum pname, const GLuint* params));
AliasExport(void, glGetTexParameterIiv, , (GLenum target, GLenum pname, GLint* params));
AliasExport(void, glGetTexParameterIuiv, , (GLenum target, GLenum pname, GLuint* params));
AliasExport(void, glColorMaski, , (GLuint index, GLboolean r, GLboolean g, GLboolean b, GLboolean a));
AliasExport(void, glGetBooleani_v, , (GLenum target, GLuint index, GLboolean* data));
AliasExport(void, glGetIntegeri_v, , (GLenum target, GLuint index, GLint* data));
AliasExport(void, glEnablei, , (GLenum target, GLuint index));
AliasExport(void, glDisablei, , (GLenum target, GLuint index));
AliasExport(GLboolean, glIsEnabledi, , (GLenum target, GLuint index));
AliasExport(void, glBeginTransformFeedback, , (GLenum primitiveMode));
AliasExport(void, glEndTransformFeedback, , (void));
AliasExport(void, glTransformFeedbackVaryings, ,
            (GLuint program, GLsizei count, const GLchar* const* varyings, GLenum bufferMode));
AliasExport(void, glGetTransformFeedbackVarying, ,
            (GLuint program, GLuint index, GLsizei bufSize, GLsizei* length, GLsizei* size, GLenum* type,
             GLchar* name));
AliasExport(void, glPrimitiveRestartIndex, , (GLuint index));
AliasExport(void, glGetUniformIndices, ,
            (GLuint program, GLsizei uniformCount, const GLchar* const* uniformNames, GLuint* uniformIndices));
AliasExport(void, glGetActiveUniformsiv, ,
            (GLuint program, GLsizei uniformCount, const GLuint* uniformIndices, GLenum pname, GLint* params));
AliasExport(void, glGetActiveUniformName, ,
            (GLuint program, GLuint uniformIndex, GLsizei bufSize, GLsizei* length, GLchar* uniformName));
AliasExport(void, glGetActiveUniformBlockiv, ,
            (GLuint program, GLuint uniformBlockIndex, GLenum pname, GLint* params));
AliasExport(void, glGetActiveUniformBlockName, ,
            (GLuint program, GLuint uniformBlockIndex, GLsizei bufSize, GLsizei* length, GLchar* uniformBlockName));
AliasExport(void, glGetBufferParameteri64v, , (GLenum target, GLenum pname, GLint64* params));
AliasExport(void, glProvokingVertex, , (GLenum mode));
AliasExport(void, glTexImage2DMultisample, ,
            (GLenum target, GLsizei samples, GLenum internalformat, GLsizei width, GLsizei height,
             GLboolean fixedsamplelocations));
AliasExport(void, glTexImage3DMultisample, ,
            (GLenum target, GLsizei samples, GLenum internalformat, GLsizei width, GLsizei height, GLsizei depth,
             GLboolean fixedsamplelocations));
AliasExport(void, glGetMultisamplefv, , (GLenum pname, GLuint index, GLfloat* val));
AliasExport(void, glSampleMaski, , (GLuint maskNumber, GLbitfield mask));
AliasExport(void, glFramebufferTexture, , (GLenum target, GLenum attachment, GLuint texture, GLint level));
AliasExport(void, glGetInteger64v, , (GLenum pname, GLint64* data));
AliasExport(void, glGetInteger64i_v, , (GLenum target, GLuint index, GLint64* data));

AliasExport(void, glTexCoordP1ui, , (GLenum type, GLuint coords));
AliasExport(void, glTexCoordP2ui, , (GLenum type, GLuint coords));
AliasExport(void, glTexCoordP3ui, , (GLenum type, GLuint coords));
AliasExport(void, glTexCoordP4ui, , (GLenum type, GLuint coords));
AliasExport(void, glTexCoordP1uiv, , (GLenum type, const GLuint* coords));
AliasExport(void, glTexCoordP2uiv, , (GLenum type, const GLuint* coords));
AliasExport(void, glTexCoordP3uiv, , (GLenum type, const GLuint* coords));
AliasExport(void, glTexCoordP4uiv, , (GLenum type, const GLuint* coords));
AliasExport(void, glMultiTexCoordP1ui, , (GLenum texture, GLenum type, GLuint coords));
AliasExport(void, glMultiTexCoordP2ui, , (GLenum texture, GLenum type, GLuint coords));
AliasExport(void, glMultiTexCoordP3ui, , (GLenum texture, GLenum type, GLuint coords));
AliasExport(void, glMultiTexCoordP4ui, , (GLenum texture, GLenum type, GLuint coords));
AliasExport(void, glMultiTexCoordP1uiv, , (GLenum texture, GLenum type, const GLuint* coords));
AliasExport(void, glMultiTexCoordP2uiv, , (GLenum texture, GLenum type, const GLuint* coords));
AliasExport(void, glMultiTexCoordP3uiv, , (GLenum texture, GLenum type, const GLuint* coords));
AliasExport(void, glMultiTexCoordP4uiv, , (GLenum texture, GLenum type, const GLuint* coords));
AliasExport(void, glNormalP3ui, , (GLenum type, GLuint coords));
AliasExport(void, glNormalP3uiv, , (GLenum type, const GLuint* coords));
AliasExport(void, glColorP3ui, , (GLenum type, GLuint color));
AliasExport(void, glColorP4ui, , (GLenum type, GLuint color));
AliasExport(void, glColorP3uiv, , (GLenum type, const GLuint* color));
AliasExport(void, glColorP4uiv, , (GLenum type, const GLuint* color));
AliasExport(void, glSecondaryColorP3ui, , (GLenum type, GLuint color));
AliasExport(void, glSecondaryColorP3uiv, , (GLenum type, const GLuint* color));

AliasExport(void, glBindFragDataLocationIndexed, ,
            (GLuint program, GLuint colorNumber, GLuint index, const GLchar* name));
AliasExport(GLint, glGetFragDataIndex, , (GLuint program, const GLchar* name));
