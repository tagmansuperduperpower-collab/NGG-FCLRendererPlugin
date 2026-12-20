#include "uniform.h"

#include "../glx/hardext.h"
#include "gl4es.h"
#include "glstate.h"
#include "loader.h"
#include "matvec.h"
#include "GL/gl.h"

// #define DEBUG
#ifdef DEBUG
#define DBG(a) a
#else
#define DBG(a)
#endif

int uniformsize(GLenum type) {
#define GO(T, t, s)                                                                                                    \
    case T:                                                                                                            \
        return sizeof(t) * s
#define GOV(T, t)                                                                                                      \
    GO(T, t, 1);                                                                                                       \
    GO(T##_VEC2, t, 2);                                                                                                \
    GO(T##_VEC3, t, 3);                                                                                                \
    GO(T##_VEC4, t, 4)
#define GOM(T, t)                                                                                                      \
    GO(T##_MAT2, t, 2 * 2);                                                                                            \
    GO(T##_MAT3, t, 3 * 3);                                                                                            \
    GO(T##_MAT4, t, 4 * 4);
#define GOM_NM(T, t)                                                                                                   \
    GO(T##_MAT2x3, t, 2 * 3);                                                                                          \
    GO(T##_MAT3x2, t, 3 * 2);                                                                                          \
    GO(T##_MAT2x4, t, 2 * 4);                                                                                          \
    GO(T##_MAT4x2, t, 4 * 2);                                                                                          \
    GO(T##_MAT3x4, t, 3 * 4);                                                                                          \
    GO(T##_MAT4x3, t, 4 * 3);
#define GOS(T)                                                                                                         \
    GO(T, GLint, 1)
    switch (type) {
        // GLES2 types
        GOV(GL_FLOAT, GLfloat);
        GOV(GL_INT, GLint);
        GOV(GL_UNSIGNED_INT, GLuint);
        GOV(GL_BOOL, /*GLboolean*/ GLint); // GLboolean is an unsigned char and is not suitable here
        GOM(GL_FLOAT, GLfloat);
        GOM_NM(GL_FLOAT, GLfloat);
        // Samplers are all stored as a single GLint location
        GOS(GL_SAMPLER_2D);
        GOS(GL_SAMPLER_3D);
        GOS(GL_SAMPLER_CUBE);
        GOS(GL_SAMPLER_2D_SHADOW);
        GOS(GL_SAMPLER_2D_ARRAY);
        GOS(GL_SAMPLER_2D_ARRAY_SHADOW);
        GOS(GL_SAMPLER_CUBE_SHADOW);
        GOS(GL_SAMPLER_2D_MULTISAMPLE);
        GOS(GL_SAMPLER_2D_MULTISAMPLE_ARRAY);
        GOS(GL_SAMPLER_BUFFER);
        GOS(GL_INT_SAMPLER_2D);
        GOS(GL_INT_SAMPLER_3D);
        GOS(GL_INT_SAMPLER_CUBE);
        GOS(GL_INT_SAMPLER_2D_ARRAY);
        GOS(GL_UNSIGNED_INT_SAMPLER_2D);
        GOS(GL_UNSIGNED_INT_SAMPLER_3D);
        GOS(GL_UNSIGNED_INT_SAMPLER_CUBE);
        GOS(GL_UNSIGNED_INT_SAMPLER_2D_ARRAY);
        // Need other types?
    }
    return 0;
#undef GOS
#undef GOM_NM
#undef GOM
#undef GOV
#undef GO
}

int is_uniform_float(GLenum type) {
    switch (type) {
    case GL_FLOAT:
    case GL_FLOAT_VEC2:
    case GL_FLOAT_VEC3:
    case GL_FLOAT_VEC4:
    case GL_FLOAT_MAT2:
    case GL_FLOAT_MAT3:
    case GL_FLOAT_MAT4:
    case GL_FLOAT_MAT2x3:
    case GL_FLOAT_MAT3x2:
    case GL_FLOAT_MAT2x4:
    case GL_FLOAT_MAT4x2:
    case GL_FLOAT_MAT3x4:
    case GL_FLOAT_MAT4x3:
        return 1;
    }
    return 0;
}
int is_uniform_int(GLenum type) {
    switch (type) {
    case GL_INT:
    case GL_UNSIGNED_INT:
    case GL_INT_VEC2:
    case GL_UNSIGNED_INT_VEC2:
    case GL_INT_VEC3:
    case GL_UNSIGNED_INT_VEC3:
    case GL_INT_VEC4:
    case GL_UNSIGNED_INT_VEC4:
    case GL_BOOL:
    case GL_BOOL_VEC2:
    case GL_BOOL_VEC3:
    case GL_BOOL_VEC4:
    case GL_SAMPLER_2D:
    case GL_SAMPLER_3D:
    case GL_SAMPLER_CUBE:
    case GL_SAMPLER_2D_SHADOW:
    case GL_SAMPLER_2D_ARRAY:
    case GL_SAMPLER_2D_ARRAY_SHADOW:
    case GL_SAMPLER_CUBE_SHADOW:
    case GL_SAMPLER_2D_MULTISAMPLE:
    case GL_SAMPLER_2D_MULTISAMPLE_ARRAY:
    case GL_SAMPLER_BUFFER:
    case GL_INT_SAMPLER_2D:
    case GL_INT_SAMPLER_3D:
    case GL_INT_SAMPLER_CUBE:
    case GL_INT_SAMPLER_2D_ARRAY:
    case GL_UNSIGNED_INT_SAMPLER_2D:
    case GL_UNSIGNED_INT_SAMPLER_3D:
    case GL_UNSIGNED_INT_SAMPLER_CUBE:
    case GL_UNSIGNED_INT_SAMPLER_2D_ARRAY:
        return 1;
    }
    return 0;
}
int is_uniform_matrix(GLenum type) {
    switch (type) {
    case GL_FLOAT_MAT2:
    case GL_FLOAT_MAT3:
    case GL_FLOAT_MAT4:
    case GL_FLOAT_MAT2x3:
    case GL_FLOAT_MAT3x2:
    case GL_FLOAT_MAT2x4:
    case GL_FLOAT_MAT4x2:
    case GL_FLOAT_MAT3x4:
    case GL_FLOAT_MAT4x3:
        return 1;
    }
    return 0;
}

int n_uniform(GLenum type) {
    // matrix type will return 0
    switch (type) {
    case GL_FLOAT:
    case GL_INT:
    case GL_UNSIGNED_INT:
    case GL_BOOL:
    case GL_SAMPLER_2D:
    case GL_SAMPLER_3D:
    case GL_SAMPLER_CUBE:
    case GL_SAMPLER_2D_SHADOW:
    case GL_SAMPLER_2D_ARRAY:
    case GL_SAMPLER_2D_ARRAY_SHADOW:
    case GL_SAMPLER_CUBE_SHADOW:
    case GL_SAMPLER_2D_MULTISAMPLE:
    case GL_SAMPLER_2D_MULTISAMPLE_ARRAY:
    case GL_SAMPLER_BUFFER:
    case GL_INT_SAMPLER_2D:
    case GL_INT_SAMPLER_3D:
    case GL_INT_SAMPLER_CUBE:
    case GL_INT_SAMPLER_2D_ARRAY:
    case GL_UNSIGNED_INT_SAMPLER_2D:
    case GL_UNSIGNED_INT_SAMPLER_3D:
    case GL_UNSIGNED_INT_SAMPLER_CUBE:
    case GL_UNSIGNED_INT_SAMPLER_2D_ARRAY:
        return 1;
    case GL_FLOAT_VEC2:
    case GL_INT_VEC2:
    case GL_UNSIGNED_INT_VEC2:
    case GL_BOOL_VEC2:
        return 2;
    case GL_FLOAT_VEC3:
    case GL_INT_VEC3:
    case GL_UNSIGNED_INT_VEC3:
    case GL_BOOL_VEC3:
        return 3;
    case GL_FLOAT_VEC4:
    case GL_INT_VEC4:
    case GL_UNSIGNED_INT_VEC4:
    case GL_BOOL_VEC4:
        return 4;
    }
    return 0;
}


// NGG: O(1) uniform lookup using the dense table built in fill_program,
// falling back to the khash for unusual/sparse locations.
static inline uniform_t* ngg_uniform_at(program_t* glprogram, GLint location) {
    if (!glprogram || location < 0) return NULL;
    if (glprogram->uniform_fast && location < glprogram->uniform_fast_size)
        return glprogram->uniform_fast[location];
    if (!glprogram->uniform) return NULL;
    khint_t k = kh_get(uniformlist, glprogram->uniform, location);
    if (k == kh_end(glprogram->uniform)) return NULL;
    return kh_value(glprogram->uniform, k);
}

void APIENTRY_GL4ES gl4es_glGetUniformfv(GLuint program, GLint location, GLfloat* params) {
    DBG(SHUT_LOGD("glGetUniformfv(%d, %d, %p)\n", program, location, params);)
    FLUSH_BEGINEND;
    CHECK_PROGRAM(void, program);

    uniform_t* gluniform = ngg_uniform_at(glprogram, location);
    if (gluniform) {
        uintptr_t offs = gluniform->cache_offs;
        int size = gluniform->cache_size;
        if (is_uniform_float(gluniform->type)) {
            memcpy(params, (char*)glprogram->cache.cache + offs, size);
            noerrorShim();
            return;
        }
        // if it's not float, it can be only int for now
        int n = size / sizeof(GLint);
        GLint* fl = (GLint*)((char*)glprogram->cache.cache + offs);
        for (int i = 0; i < n; i++)
            params[i] = fl[i]; // this is probably good, int->float is straight forward
        noerrorShim();
        return;
    }
    errorShim(GL_INVALID_VALUE);
}
void APIENTRY_GL4ES gl4es_glGetUniformiv(GLuint program, GLint location, GLint* params) {
    DBG(SHUT_LOGD("glGetUniformiv(%d, %d, %p)\n", program, location, params);)
    FLUSH_BEGINEND;
    CHECK_PROGRAM(void, program);

    uniform_t* gluniform = ngg_uniform_at(glprogram, location);
    if (gluniform) {
        uintptr_t offs = gluniform->cache_offs;
        int size = gluniform->cache_size;
        if (is_uniform_int(gluniform->type)) {
            memcpy(params, (char*)glprogram->cache.cache + offs, size);
            noerrorShim();
            return;
        }
        // if it's not int, it can be only float for now
        int n = size / sizeof(GLfloat);
        GLfloat* fl = (GLfloat*)((char*)glprogram->cache.cache + offs);
        for (int i = 0; i < n; i++)
            params[i] = fl[i]; // is this correct? float -> int without adjustment?
        noerrorShim();
        return;
    }
    errorShim(GL_INVALID_VALUE);
}

void APIENTRY_GL4ES gl4es_glGetUniformuiv(GLuint program, GLint location, GLuint* params) {
    DBG(SHUT_LOGD("glGetUniformuiv(%d, %d, %p)\n", program, location, params);)
    FLUSH_BEGINEND;
    CHECK_PROGRAM(void, program);

    uniform_t* gluniform = ngg_uniform_at(glprogram, location);
    if (gluniform) {
        if (is_uniform_int(gluniform->type)) {
            memcpy(params, (char*)glprogram->cache.cache + gluniform->cache_offs, gluniform->cache_size);
            noerrorShim();
            return;
        }
        int n = gluniform->cache_size / sizeof(GLfloat);
        GLfloat* fl = (GLfloat*)((char*)glprogram->cache.cache + gluniform->cache_offs);
        for (int i = 0; i < n; i++)
            params[i] = (GLuint)fl[i];
        noerrorShim();
        return;
    }
    errorShim(GL_INVALID_VALUE);
}

void GoUniformfv(program_t* glprogram, GLint location, int size, int count, const GLfloat* value) {
    DBG(SHUT_LOGD("GoUniformfv(%p[%d], %d, %d, %d, %p) =>(%f...)\n", glprogram, glprogram->id, location, size, count,
                  value, value[0]);)
    if (location == -1) {
        noerrorShim();
        return;
    }
    if (count < 0) {
        errorShim(GL_INVALID_VALUE);
        return;
    }

    uniform_t* m = ngg_uniform_at(glprogram, location);
    if (!m) {
        errorShim(GL_INVALID_OPERATION);
        return;
    }
    if (size != n_uniform(m->type) || !is_uniform_float(m->type) || count > m->size) {
        errorShim(GL_INVALID_OPERATION);
        return;
    }
    // ok, check the value in the cache
    int rsize = sizeof(GLfloat) * size * count;
    if (memcmp((char*)glprogram->cache.cache + m->cache_offs, value, rsize) == 0) {
        noerrorShim();
        return; // nothing to do, same value already there
    }
    // update uniform
    memcpy((char*)glprogram->cache.cache + m->cache_offs, value, rsize);
    LOAD_GLES2(glUniform1fv);
    LOAD_GLES2(glUniform2fv);
    LOAD_GLES2(glUniform3fv);
    LOAD_GLES2(glUniform4fv);
    if (gles_glUniform1fv) {
        switch (size) {
        case 1:
            gles_glUniform1fv(m->id, count, value);
            break;
        case 2:
            gles_glUniform2fv(m->id, count, value);
            break;
        case 3:
            gles_glUniform3fv(m->id, count, value);
            break;
        case 4:
            gles_glUniform4fv(m->id, count, value);
            break;
        }
        errorGL();
    } else
        errorShim(GL_INVALID_OPERATION); // no GLLS hardware
}
void GoUniformiv(program_t* glprogram, GLint location, int size, int count, const GLint* value) {
    DBG(SHUT_LOGD("GoUniformiv(%p[%d], %d, %d, %d, %p) =>(%d...)\n", glprogram, glprogram->id, location, size, count,
                  value, value[0]);)
    if (location == -1) {
        noerrorShim();
        return;
    }
    if (count < 0) {
        errorShim(GL_INVALID_VALUE);
        return;
    }

    uniform_t* m = ngg_uniform_at(glprogram, location);
    if (!m) {
        errorShim(GL_INVALID_OPERATION);
        return;
    }
    if (size != n_uniform(m->type) || !is_uniform_int(m->type) || count > m->size) {
        errorShim(GL_INVALID_OPERATION);
        return;
    }
    // ok, check the value in the cache
    int rsize = sizeof(GLint) * size * count;
    if (memcmp((char*)glprogram->cache.cache + m->cache_offs, value, rsize) == 0) {
        noerrorShim();
        return; // nothing to do, same value already there
    }
    DBG(SHUT_LOGD("Uniform updated, cache=%p(%d/%d), offset=%p, size=%d\n", glprogram->cache.cache,
                  glprogram->cache.size, glprogram->cache.cap, (void*)m->cache_offs, rsize);)
    // update uniform
    memcpy((char*)glprogram->cache.cache + m->cache_offs, value, rsize);
    LOAD_GLES2(glUniform1iv);
    LOAD_GLES2(glUniform2iv);
    LOAD_GLES2(glUniform3iv);
    LOAD_GLES2(glUniform4iv);
    if (gles_glUniform1iv) {
        switch (size) {
        case 1:
            gles_glUniform1iv(m->id, count, value);
            break;
        case 2:
            gles_glUniform2iv(m->id, count, value);
            break;
        case 3:
            gles_glUniform3iv(m->id, count, value);
            break;
        case 4:
            gles_glUniform4iv(m->id, count, value);
            break;
        }
        errorGL();
    } else
        errorShim(GL_INVALID_OPERATION); // no GLLS hardware
}

void GoUniformuiv(program_t* glprogram, GLint location, int size, int count, const GLuint* value) {
    DBG(SHUT_LOGD("GoUniformuiv(%p[%d], %d, %d, %d, %p)\n", glprogram, glprogram->id, location, size, count, value);)
    if (location == -1) {
        noerrorShim();
        return;
    }
    if (count < 0) {
        errorShim(GL_INVALID_VALUE);
        return;
    }
    uniform_t* m = ngg_uniform_at(glprogram, location);
    if (!m) {
        errorShim(GL_INVALID_OPERATION);
        return;
    }
    if (size != n_uniform(m->type) || !is_uniform_int(m->type) || count > m->size) {
        errorShim(GL_INVALID_OPERATION);
        return;
    }
    int rsize = sizeof(GLuint) * size * count;
    if (memcmp((char*)glprogram->cache.cache + m->cache_offs, value, rsize) == 0) {
        noerrorShim();
        return;
    }
    memcpy((char*)glprogram->cache.cache + m->cache_offs, value, rsize);
    static void* procs[4] = {NULL, NULL, NULL, NULL};
    static int tried = 0;
    if (!tried) {
        tried = 1;
        if (gles) {
            procs[0] = proc_address(gles, "glUniform1uiv");
            procs[1] = proc_address(gles, "glUniform2uiv");
            procs[2] = proc_address(gles, "glUniform3uiv");
            procs[3] = proc_address(gles, "glUniform4uiv");
        }
    }
    typedef void (*PFN)(GLint, GLsizei, const GLuint*);
    PFN fn = (size >= 1 && size <= 4) ? (PFN)procs[size - 1] : NULL;
    if (fn) {
        fn(m->id, count, value);
        errorGL();
    } else
        errorShim(GL_INVALID_OPERATION);
}

// GL 2.1 non-square matrices. The cache keeps the column-major layout that
// the driver expects, so transposed input is converted once before upload.
static void ngg_go_uniform_matrix_nm(program_t* glprogram, GLint location, int cols, int rows, GLsizei count,
                                     GLboolean transpose, const GLfloat* value) {
    if (location == -1) {
        noerrorShim();
        return;
    }
    if (count < 0) {
        errorShim(GL_INVALID_VALUE);
        return;
    }
    uniform_t* m = ngg_uniform_at(glprogram, location);
    if (!m) {
        errorShim(GL_INVALID_OPERATION);
        return;
    }
    GLenum type = 0;
    const char* procname = NULL;
    if (cols == 2 && rows == 3) {
        type = GL_FLOAT_MAT2x3;
        procname = "glUniformMatrix2x3fv";
    } else if (cols == 3 && rows == 2) {
        type = GL_FLOAT_MAT3x2;
        procname = "glUniformMatrix3x2fv";
    } else if (cols == 2 && rows == 4) {
        type = GL_FLOAT_MAT2x4;
        procname = "glUniformMatrix2x4fv";
    } else if (cols == 4 && rows == 2) {
        type = GL_FLOAT_MAT4x2;
        procname = "glUniformMatrix4x2fv";
    } else if (cols == 3 && rows == 4) {
        type = GL_FLOAT_MAT3x4;
        procname = "glUniformMatrix3x4fv";
    } else if (cols == 4 && rows == 3) {
        type = GL_FLOAT_MAT4x3;
        procname = "glUniformMatrix4x3fv";
    }
    if (!procname || m->type != type || count > m->size) {
        errorShim(GL_INVALID_OPERATION);
        return;
    }
    int n = cols * rows;
    GLfloat stackbuf[12];
    GLfloat* v = (GLfloat*)value;
    if (transpose) {
        GLfloat* tmp = (count == 1) ? stackbuf : (GLfloat*)malloc((size_t)n * count * sizeof(GLfloat));
        if (!tmp) {
            errorShim(GL_OUT_OF_MEMORY);
            return;
        }
        for (int k = 0; k < count; k++) {
            const GLfloat* src = value + (size_t)k * n;
            GLfloat* dst = tmp + (size_t)k * n;
            for (int c = 0; c < cols; c++)
                for (int r = 0; r < rows; r++) dst[c * rows + r] = src[r * cols + c];
        }
        v = tmp;
    }
    int rsize = sizeof(GLfloat) * n * count;
    if (memcmp((char*)glprogram->cache.cache + m->cache_offs, v, rsize) != 0) {
        memcpy((char*)glprogram->cache.cache + m->cache_offs, v, rsize);
        static void* procs[6] = {NULL, NULL, NULL, NULL, NULL, NULL};
        static int tried = 0;
        if (!tried) {
            tried = 1;
            if (gles) {
                procs[0] = proc_address(gles, "glUniformMatrix2x3fv");
                procs[1] = proc_address(gles, "glUniformMatrix3x2fv");
                procs[2] = proc_address(gles, "glUniformMatrix2x4fv");
                procs[3] = proc_address(gles, "glUniformMatrix4x2fv");
                procs[4] = proc_address(gles, "glUniformMatrix3x4fv");
                procs[5] = proc_address(gles, "glUniformMatrix4x3fv");
            }
        }
        int idx = (cols == 2 && rows == 3)   ? 0
                  : (cols == 3 && rows == 2) ? 1
                  : (cols == 2 && rows == 4) ? 2
                  : (cols == 4 && rows == 2) ? 3
                  : (cols == 3 && rows == 4) ? 4
                                             : 5;
        typedef void (*PFN)(GLint, GLsizei, GLboolean, const GLfloat*);
        PFN fn = (PFN)procs[idx];
        if (fn) {
            fn(m->id, count, GL_FALSE, v);
            errorGL();
        } else
            errorShim(GL_INVALID_OPERATION);
    } else
        noerrorShim();
    if (transpose && v != value && v != stackbuf) free(v);
}

void APIENTRY_GL4ES gl4es_glUniform1f(GLint location, GLfloat v0) {
    DBG(SHUT_LOGD("glUniform1f(%d, %f)\n", location, v0);)
    PUSH_IF_COMPILING(glUniform1f);
    GLuint program = glstate->glsl->program;
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformfv(glprogram, location, 1, 1, &v0);
}
void APIENTRY_GL4ES gl4es_glUniform2f(GLint location, GLfloat v0, GLfloat v1) {
    DBG(SHUT_LOGD("glUniform2f(%d, %f, %f)\n", location, v0, v1);)
    PUSH_IF_COMPILING(glUniform2f);
    GLfloat fl[2] = {v0, v1};
    GLuint program = glstate->glsl->program;
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformfv(glprogram, location, 2, 1, fl);
}
void APIENTRY_GL4ES gl4es_glUniform3f(GLint location, GLfloat v0, GLfloat v1, GLfloat v2) {
    DBG(SHUT_LOGD("glUniform3f(%d, %f, %f, %f)\n", location, v0, v1, v2);)
    PUSH_IF_COMPILING(glUniform3f);
    GLfloat fl[3] = {v0, v1, v2};
    GLuint program = glstate->glsl->program;
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformfv(glprogram, location, 3, 1, fl);
}
void APIENTRY_GL4ES gl4es_glUniform4f(GLint location, GLfloat v0, GLfloat v1, GLfloat v2, GLfloat v3) {
    DBG(SHUT_LOGD("glUniform4f(%d, %f, %f, %f, %f)\n", location, v0, v1, v2, v3);)
    PUSH_IF_COMPILING(glUniform4f);
    GLfloat fl[4] = {v0, v1, v2, v3};
    GLuint program = glstate->glsl->program;
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformfv(glprogram, location, 4, 1, fl);
}
void APIENTRY_GL4ES gl4es_glUniform1i(GLint location, GLint v0) {
    DBG(SHUT_LOGD("glUniform1i(%d, %d)\n", location, v0);)
    PUSH_IF_COMPILING(glUniform1i);
    GLuint program = glstate->glsl->program;
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformiv(glprogram, location, 1, 1, &v0);
}
void APIENTRY_GL4ES gl4es_glUniform2i(GLint location, GLint v0, GLint v1) {
    DBG(SHUT_LOGD("glUniform2i(%d, %d, %d)\n", location, v0, v1);)
    PUSH_IF_COMPILING(glUniform2i);
    GLint fl[2] = {v0, v1};
    GLuint program = glstate->glsl->program;
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformiv(glprogram, location, 2, 1, fl);
}
void APIENTRY_GL4ES gl4es_glUniform3i(GLint location, GLint v0, GLint v1, GLint v2) {
    DBG(SHUT_LOGD("glUniform3i(%d, %d, %d, %d)\n", location, v0, v1, v2);)
    PUSH_IF_COMPILING(glUniform3i);
    GLint fl[3] = {v0, v1, v2};
    GLuint program = glstate->glsl->program;
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformiv(glprogram, location, 3, 1, fl);
}
void APIENTRY_GL4ES gl4es_glUniform4i(GLint location, GLint v0, GLint v1, GLint v2, GLint v3) {
    DBG(SHUT_LOGD("glUniform4i(%d, %d, %d, %d, %d)\n", location, v0, v1, v2, v3);)
    PUSH_IF_COMPILING(glUniform4i);
    GLint fl[4] = {v0, v1, v2, v3};
    GLuint program = glstate->glsl->program;
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformiv(glprogram, location, 4, 1, fl);
}
// TODO: the "v" variant and matrix variant cannot be pushed simply...
void APIENTRY_GL4ES gl4es_glUniform1fv(GLint location, GLsizei count, const GLfloat* value) {
    DBG(SHUT_LOGD("glUniform1fv(%d, %d, %p) =>(%f)\n", location, count, value, value[0]);)
    PUSH_IF_COMPILING(glUniform1fv);
    GLuint program = glstate->glsl->program;
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformfv(glprogram, location, 1, count, value);
}
void APIENTRY_GL4ES gl4es_glUniform2fv(GLint location, GLsizei count, const GLfloat* value) {
    DBG(SHUT_LOGD("glUniform2fv(%d, %d, %p) =>(%f %f)\n", location, count, value, value[0], value[1]);)
    PUSH_IF_COMPILING(glUniform2fv);
    GLuint program = glstate->glsl->program;
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformfv(glprogram, location, 2, count, value);
}
void APIENTRY_GL4ES gl4es_glUniform3fv(GLint location, GLsizei count, const GLfloat* value) {
    DBG(SHUT_LOGD("glUniform3fv(%d, %d, %p) =>(%f %f, %f)\n", location, count, value, value[0], value[1], value[2]);)
    PUSH_IF_COMPILING(glUniform3fv);
    GLuint program = glstate->glsl->program;
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformfv(glprogram, location, 3, count, value);
}
void APIENTRY_GL4ES gl4es_glUniform4fv(GLint location, GLsizei count, const GLfloat* value) {
    DBG(SHUT_LOGD("glUniform4fv(%d, %d, %p) =>(%f %f, %f, %f)\n", location, count, value, value[0], value[1], value[2],
                  value[3]);)
    PUSH_IF_COMPILING(glUniform4fv);
    GLuint program = glstate->glsl->program;
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformfv(glprogram, location, 4, count, value);
}
void APIENTRY_GL4ES gl4es_glUniform1iv(GLint location, GLsizei count, const GLint* value) {
    PUSH_IF_COMPILING(glUniform1iv);
    GLuint program = glstate->glsl->program;
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformiv(glprogram, location, 1, count, value);
}
void APIENTRY_GL4ES gl4es_glUniform2iv(GLint location, GLsizei count, const GLint* value) {
    PUSH_IF_COMPILING(glUniform2iv);
    GLuint program = glstate->glsl->program;
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformiv(glprogram, location, 2, count, value);
}
void APIENTRY_GL4ES gl4es_glUniform3iv(GLint location, GLsizei count, const GLint* value) {
    PUSH_IF_COMPILING(glUniform3iv);
    GLuint program = glstate->glsl->program;
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformiv(glprogram, location, 3, count, value);
}
void APIENTRY_GL4ES gl4es_glUniform4iv(GLint location, GLsizei count, const GLint* value) {
    PUSH_IF_COMPILING(glUniform4iv);
    GLuint program = glstate->glsl->program;
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformiv(glprogram, location, 4, count, value);
}

// GL 3.0 unsigned integer uniforms. Stored through the same cache as the
// signed variants; GLES3 takes GLuint natively.
void APIENTRY_GL4ES gl4es_glUniform1ui(GLint location, GLuint v0) {
    GLuint program = glstate->glsl->program;
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformuiv(glprogram, location, 1, 1, &v0);
}
void APIENTRY_GL4ES gl4es_glUniform2ui(GLint location, GLuint v0, GLuint v1) {
    GLuint v[2] = {v0, v1};
    GLuint program = glstate->glsl->program;
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformuiv(glprogram, location, 2, 1, v);
}
void APIENTRY_GL4ES gl4es_glUniform3ui(GLint location, GLuint v0, GLuint v1, GLuint v2) {
    GLuint v[3] = {v0, v1, v2};
    GLuint program = glstate->glsl->program;
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformuiv(glprogram, location, 3, 1, v);
}
void APIENTRY_GL4ES gl4es_glUniform4ui(GLint location, GLuint v0, GLuint v1, GLuint v2, GLuint v3) {
    GLuint v[4] = {v0, v1, v2, v3};
    GLuint program = glstate->glsl->program;
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformuiv(glprogram, location, 4, 1, v);
}
void APIENTRY_GL4ES gl4es_glUniform1uiv(GLint location, GLsizei count, const GLuint* value) {
    GLuint program = glstate->glsl->program;
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformuiv(glprogram, location, 1, count, value);
}
void APIENTRY_GL4ES gl4es_glUniform2uiv(GLint location, GLsizei count, const GLuint* value) {
    GLuint program = glstate->glsl->program;
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformuiv(glprogram, location, 2, count, value);
}
void APIENTRY_GL4ES gl4es_glUniform3uiv(GLint location, GLsizei count, const GLuint* value) {
    GLuint program = glstate->glsl->program;
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformuiv(glprogram, location, 3, count, value);
}
void APIENTRY_GL4ES gl4es_glUniform4uiv(GLint location, GLsizei count, const GLuint* value) {
    GLuint program = glstate->glsl->program;
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformuiv(glprogram, location, 4, count, value);
}

void APIENTRY_GL4ES gl4es_glUniformMatrix2fv(GLint location, GLsizei count, GLboolean transpose, const GLfloat* value) {
    DBG(SHUT_LOGD("glUniformMatrix2fv(%d, %d, %d, %p)\n", location, count, transpose, value);)
    PUSH_IF_COMPILING(glUniformMatrix2fv);
    GLuint program = glstate->glsl->program;
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformMatrix2fv(glprogram, location, count, transpose, value);
}

void APIENTRY_GL4ES gl4es_glProgramUniform1f(GLuint program, GLint location, GLfloat v0) {
    DBG(SHUT_LOGD("glUniform1f(%d, %f)\n", location, v0);)
    PUSH_IF_COMPILING(glUniform1f);
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformfv(glprogram, location, 1, 1, &v0);
}
void APIENTRY_GL4ES gl4es_glProgramUniform2f(GLuint program, GLint location, GLfloat v0, GLfloat v1) {
    DBG(SHUT_LOGD("glUniform2f(%d, %f, %f)\n", location, v0, v1);)
    PUSH_IF_COMPILING(glUniform2f);
    GLfloat fl[2] = {v0, v1};
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformfv(glprogram, location, 2, 1, fl);
}
void APIENTRY_GL4ES gl4es_glProgramUniform3f(GLuint program, GLint location, GLfloat v0, GLfloat v1, GLfloat v2) {
    DBG(SHUT_LOGD("glUniform3f(%d, %f, %f, %f)\n", location, v0, v1, v2);)
    PUSH_IF_COMPILING(glUniform3f);
    GLfloat fl[3] = {v0, v1, v2};
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformfv(glprogram, location, 3, 1, fl);
}
void APIENTRY_GL4ES gl4es_glProgramUniform4f(GLuint program, GLint location, GLfloat v0, GLfloat v1, GLfloat v2,
                                             GLfloat v3) {
    DBG(SHUT_LOGD("glUniform4f(%d, %f, %f, %f, %f)\n", location, v0, v1, v2, v3);)
    PUSH_IF_COMPILING(glUniform4f);
    GLfloat fl[4] = {v0, v1, v2, v3};
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformfv(glprogram, location, 4, 1, fl);
}
void APIENTRY_GL4ES gl4es_glProgramUniform1i(GLuint program, GLint location, GLint v0) {
    DBG(SHUT_LOGD("glUniform1i(%d, %d)\n", location, v0);)
    PUSH_IF_COMPILING(glUniform1i);
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformiv(glprogram, location, 1, 1, &v0);
}
void APIENTRY_GL4ES gl4es_glProgramUniform2i(GLuint program, GLint location, GLint v0, GLint v1) {
    DBG(SHUT_LOGD("glUniform2i(%d, %d, %d)\n", location, v0, v1);)
    PUSH_IF_COMPILING(glUniform2i);
    GLint fl[2] = {v0, v1};
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformiv(glprogram, location, 2, 1, fl);
}
void APIENTRY_GL4ES gl4es_glProgramUniform3i(GLuint program, GLint location, GLint v0, GLint v1, GLint v2) {
    DBG(SHUT_LOGD("glUniform3i(%d, %d, %d, %d)\n", location, v0, v1, v2);)
    PUSH_IF_COMPILING(glUniform3i);
    GLint fl[3] = {v0, v1, v2};
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformiv(glprogram, location, 3, 1, fl);
}
void APIENTRY_GL4ES gl4es_glProgramUniform4i(GLuint program, GLint location, GLint v0, GLint v1, GLint v2, GLint v3) {
    DBG(SHUT_LOGD("glUniform4i(%d, %d, %d, %d, %d)\n", location, v0, v1, v2, v3);)
    PUSH_IF_COMPILING(glUniform4i);
    GLint fl[4] = {v0, v1, v2, v3};
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformiv(glprogram, location, 4, 1, fl);
}
// TODO: the "v" variant and matrix variant cannot be pushed simply...
void APIENTRY_GL4ES gl4es_glProgramUniform1fv(GLuint program, GLint location, GLsizei count, const GLfloat* value) {
    DBG(SHUT_LOGD("glUniform1fv(%d, %d, %p) =>(%f)\n", location, count, value, value[0]);)
    PUSH_IF_COMPILING(glUniform1fv);
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformfv(glprogram, location, 1, count, value);
}
void APIENTRY_GL4ES gl4es_glProgramUniform2fv(GLuint program, GLint location, GLsizei count, const GLfloat* value) {
    DBG(SHUT_LOGD("glUniform2fv(%d, %d, %p) =>(%f %f)\n", location, count, value, value[0], value[1]);)
    PUSH_IF_COMPILING(glUniform2fv);
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformfv(glprogram, location, 2, count, value);
}
void APIENTRY_GL4ES gl4es_glProgramUniform3fv(GLuint program, GLint location, GLsizei count, const GLfloat* value) {
    DBG(SHUT_LOGD("glUniform3fv(%d, %d, %p) =>(%f %f, %f)\n", location, count, value, value[0], value[1], value[2]);)
    PUSH_IF_COMPILING(glUniform3fv);
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformfv(glprogram, location, 3, count, value);
}
void APIENTRY_GL4ES gl4es_glProgramUniform4fv(GLuint program, GLint location, GLsizei count, const GLfloat* value) {
    DBG(SHUT_LOGD("glUniform4fv(%d, %d, %p) =>(%f %f, %f, %f)\n", location, count, value, value[0], value[1], value[2],
                  value[3]);)
    PUSH_IF_COMPILING(glUniform4fv);
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformfv(glprogram, location, 4, count, value);
}
void APIENTRY_GL4ES gl4es_glProgramUniform1iv(GLuint program, GLint location, GLsizei count, const GLint* value) {
    PUSH_IF_COMPILING(glUniform1iv);
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformiv(glprogram, location, 1, count, value);
}
void APIENTRY_GL4ES gl4es_glProgramUniform2iv(GLuint program, GLint location, GLsizei count, const GLint* value) {
    PUSH_IF_COMPILING(glUniform2iv);
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformiv(glprogram, location, 2, count, value);
}
void APIENTRY_GL4ES gl4es_glProgramUniform3iv(GLuint program, GLint location, GLsizei count, const GLint* value) {
    PUSH_IF_COMPILING(glUniform3iv);
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformiv(glprogram, location, 3, count, value);
}
void APIENTRY_GL4ES gl4es_glProgramUniform4iv(GLuint program, GLint location, GLsizei count, const GLint* value) {
    PUSH_IF_COMPILING(glUniform4iv);
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformiv(glprogram, location, 4, count, value);
}

void APIENTRY_GL4ES gl4es_glProgramUniformMatrix2fv(GLuint program, GLint location, GLsizei count, GLboolean transpose,
                                                    const GLfloat* value) {
    DBG(SHUT_LOGD("glUniformMatrix2fv(%d, %d, %d, %p)\n", location, count, transpose, value);)
    PUSH_IF_COMPILING(glUniformMatrix2fv);
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformMatrix2fv(glprogram, location, count, transpose, value);
}

void GoUniformMatrix2fv(program_t* glprogram, GLint location, GLsizei count, GLboolean transpose,
                        const GLfloat* value) {
    DBG(SHUT_LOGD("GoUniformMatrix2fv(%p[%d], %d, %d, %d, %p)\n", glprogram, glprogram->id, location, count, transpose,
                  value);)
    if (location == -1) {
        noerrorShim();
        return;
    }
    if (count < 0) {
        errorShim(GL_INVALID_VALUE);
        return;
    }
    uniform_t* m = ngg_uniform_at(glprogram, location);
    if (!m) {
        errorShim(GL_INVALID_OPERATION);
        return;
    }
    if (m->type != GL_FLOAT_MAT2 || count > m->size) {
        errorShim(GL_INVALID_OPERATION);
        return;
    }
    // transpose if needed
    GLfloat* v = (GLfloat*)value;
    GLfloat tmp[4];
    if (transpose) {
        v = tmp;
        for (int n = 0; n < count; n++)
            for (int i = 0; i < 2; i++)
                for (int j = 0; j < 2; j++)
                    v[n * 2 * 2 + i * 2 + j] = value[n * 2 * 2 + i + j * 2];
    }
    // ok, check the value in the cache
    int rsize = sizeof(GLfloat) * 2 * 2 * count;
    if (memcmp((char*)glprogram->cache.cache + m->cache_offs, v, rsize) == 0) {
        noerrorShim();
        return; // nothing to do, same value already there
    }
    // update uniform
    memcpy((char*)glprogram->cache.cache + m->cache_offs, v, rsize);
    LOAD_GLES2(glUniformMatrix2fv);
    if (gles_glUniformMatrix2fv) {
        gles_glUniformMatrix2fv(m->id, count, GL_FALSE, v);
        errorGL();
    } else
        errorShim(GL_INVALID_OPERATION); // no GLSL hardware
}

void APIENTRY_GL4ES gl4es_glUniformMatrix3fv(GLint location, GLsizei count, GLboolean transpose, const GLfloat* value) {
    DBG(SHUT_LOGD("glUniformMatrix3fv(%d, %d, %d, %p)\n", location, count, transpose, value);)
    PUSH_IF_COMPILING(glUniformMatrix3fv);
    GLuint program = glstate->glsl->program;
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformMatrix3fv(glprogram, location, count, transpose, value);
}

void APIENTRY_GL4ES gl4es_glProgramUniformMatrix3fv(GLuint program, GLint location, GLsizei count, GLboolean transpose,
                                                    const GLfloat* value) {
    DBG(SHUT_LOGD("glUniformMatrix3fv(%d, %d, %d, %p)\n", location, count, transpose, value);)
    PUSH_IF_COMPILING(glUniformMatrix3fv);
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformMatrix3fv(glprogram, location, count, transpose, value);
}

void GoUniformMatrix3fv(program_t* glprogram, GLint location, GLsizei count, GLboolean transpose,
                        const GLfloat* value) {
    DBG(SHUT_LOGD("GoUniformMatrix3fv(%p[%d], %d, %d, %d, %p)\n", glprogram, glprogram->id, location, count, transpose,
                  value);)
    if (location == -1) {
        noerrorShim();
        return;
    }
    if (count < 0) {
        errorShim(GL_INVALID_VALUE);
        return;
    }
    uniform_t* m = ngg_uniform_at(glprogram, location);
    if (!m) {
        errorShim(GL_INVALID_OPERATION);
        return;
    }
    if (m->type != GL_FLOAT_MAT3 || count > m->size) {
        errorShim(GL_INVALID_OPERATION);
        return;
    }
    // transpose if needed
    GLfloat* v = (GLfloat*)value;
    GLfloat tmp[9];
    if (transpose) {
        v = tmp;
        for (int n = 0; n < count; n++)
            for (int i = 0; i < 3; i++)
                for (int j = 0; j < 3; j++)
                    v[n * 3 * 3 + i * 3 + j] = value[n * 3 * 3 + i + j * 3];
    }
    // ok, check the value in the cache
    int rsize = sizeof(GLfloat) * 3 * 3 * count;
    if (memcmp((char*)glprogram->cache.cache + m->cache_offs, v, rsize) == 0) {
        noerrorShim();
        return; // nothing to do, same value already there
    }
    // update uniform
    memcpy((char*)glprogram->cache.cache + m->cache_offs, v, rsize);
    LOAD_GLES2(glUniformMatrix3fv);
    if (gles_glUniformMatrix3fv) {
        gles_glUniformMatrix3fv(m->id, count, GL_FALSE, v);
        errorGL();
    } else
        errorShim(GL_INVALID_OPERATION); // no GLSL hardware
}
void APIENTRY_GL4ES gl4es_glUniformMatrix4fv(GLint location, GLsizei count, GLboolean transpose, const GLfloat* value) {
    DBG(SHUT_LOGD("glUniformMatrix4fv(%d, %d, %d, %p) p=>(%f, %f, %f, %f, %f...)\n", location, count, transpose, value,
                  value[0], value[1], value[2], value[3], value[4]);)
    PUSH_IF_COMPILING(glUniformMatrix4fv);
    GLuint program = glstate->glsl->program;
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformMatrix4fv(glprogram, location, count, transpose, value);
}

// GL 2.1 non-square matrix uniforms.
#define NGG_MATRIX_NM_ENTRY(NAME, COLS, ROWS)                                                                          \
    void APIENTRY_GL4ES gl4es_##NAME(GLint location, GLsizei count, GLboolean transpose, const GLfloat* value) {       \
        GLuint program = glstate->glsl->program;                                                                       \
        CHECK_PROGRAM(void, program);                                                                                  \
        APPLY_PROGRAM(program, glprogram);                                                                             \
        ngg_go_uniform_matrix_nm(glprogram, location, COLS, ROWS, count, transpose, value);                            \
    }
NGG_MATRIX_NM_ENTRY(glUniformMatrix2x3fv, 2, 3)
NGG_MATRIX_NM_ENTRY(glUniformMatrix3x2fv, 3, 2)
NGG_MATRIX_NM_ENTRY(glUniformMatrix2x4fv, 2, 4)
NGG_MATRIX_NM_ENTRY(glUniformMatrix4x2fv, 4, 2)
NGG_MATRIX_NM_ENTRY(glUniformMatrix3x4fv, 3, 4)
NGG_MATRIX_NM_ENTRY(glUniformMatrix4x3fv, 4, 3)
#undef NGG_MATRIX_NM_ENTRY

void APIENTRY_GL4ES gl4es_glProgramUniformMatrix4fv(GLuint program, GLint location, GLsizei count, GLboolean transpose,
                                                    const GLfloat* value) {
    DBG(SHUT_LOGD("glUniformMatrix4fv(%d, %d, %d, %p) p=>(%f, %f, %f, %f, %f...)\n", location, count, transpose, value,
                  value[0], value[1], value[2], value[3], value[4]);)
    PUSH_IF_COMPILING(glUniformMatrix4fv);
    CHECK_PROGRAM(void, program);
    APPLY_PROGRAM(program, glprogram);
    GoUniformMatrix4fv(glprogram, location, count, transpose, value);
}

void GoUniformMatrix4fv(program_t* glprogram, GLint location, GLsizei count, GLboolean transpose,
                        const GLfloat* value) {
    DBG(SHUT_LOGD("GoUniformMatrix4fv(%p[%d], %d, %d, %d, %p) p=>(%f, %f, %f, %f, %f...)\n", glprogram, glprogram->id,
                  location, count, transpose, value, value[0], value[1], value[2], value[3], value[4]);)
    if (location == -1) {
        noerrorShim();
        return;
    }
    if (count < 0) {
        errorShim(GL_INVALID_VALUE);
        return;
    }
    uniform_t* m = ngg_uniform_at(glprogram, location);
    if (!m) {
        errorShim(GL_INVALID_OPERATION);
        return;
    }
    if (m->type != GL_FLOAT_MAT4 || count > m->size) {
        errorShim(GL_INVALID_OPERATION);
        return;
    }
    // transpose if needed
    GLfloat* v = (GLfloat*)value;
    GLfloat tmp[16];
    if (transpose) {
        v = tmp;
        for (int n = 0; n < count; n++)
            matrix_transpose(value + n * 4 * 4, v + n * 4 * 4);
    }
    // ok, check the value in the cache
    int rsize = sizeof(GLfloat) * 4 * 4 * count;
    if (memcmp((char*)glprogram->cache.cache + m->cache_offs, v, rsize) == 0) {
        noerrorShim();
        return; // nothing to do, same value already there
    }
    // update uniform
    memcpy((char*)glprogram->cache.cache + m->cache_offs, v, rsize);
    LOAD_GLES2(glUniformMatrix4fv);
    if (gles_glUniformMatrix4fv) {
        gles_glUniformMatrix4fv(m->id, count, GL_FALSE, v);
        errorGL();
    } else {
        // printf("No GLES2 function\n");
        errorShim(GL_INVALID_OPERATION); // no GLSL hardware
    }
}

int GetUniformi(program_t* glprogram, GLint location) {
    if (location == -1) {
        noerrorShim();
        return 0;
    }

    uniform_t* m = ngg_uniform_at(glprogram, location);
    if (!m) {
        return 0;
    }

    // ok, grab the value in the cache
    GLint ret;
    memcpy(&ret, (char*)glprogram->cache.cache + m->cache_offs, sizeof(GLint));
    return ret;
}

const char* GetUniformName(program_t* glprogram, GLint location) {
    if (location == -1) {
        noerrorShim();
        return 0;
    }

    uniform_t* m = ngg_uniform_at(glprogram, location);
    if (!m) {
        return 0;
    }

    // ok, grab the value in the cache
    return m->name;
}

AliasExport(void, glGetUniformfv, , (GLuint program, GLint location, GLfloat* params));
AliasExport(void, glGetUniformiv, , (GLuint program, GLint location, GLint* params));
AliasExport(void, glUniform1f, , (GLint location, GLfloat v0));
AliasExport(void, glUniform2f, , (GLint location, GLfloat v0, GLfloat v1));
AliasExport(void, glUniform3f, , (GLint location, GLfloat v0, GLfloat v1, GLfloat v2));
AliasExport(void, glUniform4f, , (GLint location, GLfloat v0, GLfloat v1, GLfloat v2, GLfloat v3));
AliasExport(void, glUniform1i, , (GLint location, GLint v0));
AliasExport(void, glUniform2i, , (GLint location, GLint v0, GLint v1));
AliasExport(void, glUniform3i, , (GLint location, GLint v0, GLint v1, GLint v2));
AliasExport(void, glUniform4i, , (GLint location, GLint v0, GLint v1, GLint v2, GLint v3));
AliasExport(void, glUniform1fv, , (GLint location, GLsizei count, const GLfloat* value));
AliasExport(void, glUniform2fv, , (GLint location, GLsizei count, const GLfloat* value));
AliasExport(void, glUniform3fv, , (GLint location, GLsizei count, const GLfloat* value));
AliasExport(void, glUniform4fv, , (GLint location, GLsizei count, const GLfloat* value));
AliasExport(void, glUniform1iv, , (GLint location, GLsizei count, const GLint* value));
AliasExport(void, glUniform2iv, , (GLint location, GLsizei count, const GLint* value));
AliasExport(void, glUniform3iv, , (GLint location, GLsizei count, const GLint* value));
AliasExport(void, glUniform4iv, , (GLint location, GLsizei count, const GLint* value));
AliasExport(void, glUniformMatrix2fv, , (GLint location, GLsizei count, GLboolean transpose, const GLfloat* value));
AliasExport(void, glUniformMatrix3fv, , (GLint location, GLsizei count, GLboolean transpose, const GLfloat* value));
AliasExport(void, glUniformMatrix4fv, , (GLint location, GLsizei count, GLboolean transpose, const GLfloat* value));
AliasExport(void, glUniform1ui, , (GLint location, GLuint v0));
AliasExport(void, glUniform2ui, , (GLint location, GLuint v0, GLuint v1));
AliasExport(void, glUniform3ui, , (GLint location, GLuint v0, GLuint v1, GLuint v2));
AliasExport(void, glUniform4ui, , (GLint location, GLuint v0, GLuint v1, GLuint v2, GLuint v3));
AliasExport(void, glUniform1uiv, , (GLint location, GLsizei count, const GLuint* value));
AliasExport(void, glUniform2uiv, , (GLint location, GLsizei count, const GLuint* value));
AliasExport(void, glUniform3uiv, , (GLint location, GLsizei count, const GLuint* value));
AliasExport(void, glUniform4uiv, , (GLint location, GLsizei count, const GLuint* value));
AliasExport(void, glUniformMatrix2x3fv, , (GLint location, GLsizei count, GLboolean transpose, const GLfloat* value));
AliasExport(void, glUniformMatrix3x2fv, , (GLint location, GLsizei count, GLboolean transpose, const GLfloat* value));
AliasExport(void, glUniformMatrix2x4fv, , (GLint location, GLsizei count, GLboolean transpose, const GLfloat* value));
AliasExport(void, glUniformMatrix4x2fv, , (GLint location, GLsizei count, GLboolean transpose, const GLfloat* value));
AliasExport(void, glUniformMatrix3x4fv, , (GLint location, GLsizei count, GLboolean transpose, const GLfloat* value));
AliasExport(void, glUniformMatrix4x3fv, , (GLint location, GLsizei count, GLboolean transpose, const GLfloat* value));
AliasExport(void, glGetUniformuiv, , (GLuint program, GLint location, GLuint* params));

// ============ GL_ARB_shader_objects ================

AliasExport(GLvoid, glUniform1f, ARB, (GLint location, GLfloat v0));
AliasExport(GLvoid, glUniform2f, ARB, (GLint location, GLfloat v0, GLfloat v1));
AliasExport(GLvoid, glUniform3f, ARB, (GLint location, GLfloat v0, GLfloat v1, GLfloat v2));
AliasExport(GLvoid, glUniform4f, ARB, (GLint location, GLfloat v0, GLfloat v1, GLfloat v2, GLfloat v3));

AliasExport(GLvoid, glUniform1i, ARB, (GLint location, GLint v0));
AliasExport(GLvoid, glUniform2i, ARB, (GLint location, GLint v0, GLint v1));
AliasExport(GLvoid, glUniform3i, ARB, (GLint location, GLint v0, GLint v1, GLint v2));
AliasExport(GLvoid, glUniform4i, ARB, (GLint location, GLint v0, GLint v1, GLint v2, GLint v3));

AliasExport(GLvoid, glUniform1fv, ARB, (GLint location, GLsizei count, const GLfloat* value));
AliasExport(GLvoid, glUniform2fv, ARB, (GLint location, GLsizei count, const GLfloat* value));
AliasExport(GLvoid, glUniform3fv, ARB, (GLint location, GLsizei count, const GLfloat* value));
AliasExport(GLvoid, glUniform4fv, ARB, (GLint location, GLsizei count, const GLfloat* value));

AliasExport(GLvoid, glUniform1iv, ARB, (GLint location, GLsizei count, const GLint* value));
AliasExport(GLvoid, glUniform2iv, ARB, (GLint location, GLsizei count, const GLint* value));
AliasExport(GLvoid, glUniform3iv, ARB, (GLint location, GLsizei count, const GLint* value));
AliasExport(GLvoid, glUniform4iv, ARB, (GLint location, GLsizei count, const GLint* value));

AliasExport(GLvoid, glUniformMatrix2fv, ARB,
            (GLint location, GLsizei count, GLboolean transpose, const GLfloat* value));
AliasExport(GLvoid, glUniformMatrix3fv, ARB,
            (GLint location, GLsizei count, GLboolean transpose, const GLfloat* value));
AliasExport(GLvoid, glUniformMatrix4fv, ARB,
            (GLint location, GLsizei count, GLboolean transpose, const GLfloat* value));

AliasExport(GLvoid, glGetUniformfv, ARB, (GLhandleARB programObj, GLint location, GLfloat* params));
AliasExport(GLvoid, glGetUniformiv, ARB, (GLhandleARB programObj, GLint location, GLint* params));

// ===============
AliasExport(void, glProgramUniform1f, , (GLuint program, GLint location, GLfloat v0));
AliasExport(void, glProgramUniform2f, , (GLuint program, GLint location, GLfloat v0, GLfloat v1));
AliasExport(void, glProgramUniform3f, , (GLuint program, GLint location, GLfloat v0, GLfloat v1, GLfloat v2));
AliasExport(void, glProgramUniform4f, ,
            (GLuint program, GLint location, GLfloat v0, GLfloat v1, GLfloat v2, GLfloat v3));
AliasExport(void, glProgramUniform1i, , (GLuint program, GLint location, GLint v0));
AliasExport(void, glProgramUniform2i, , (GLuint program, GLint location, GLint v0, GLint v1));
AliasExport(void, glProgramUniform3i, , (GLuint program, GLint location, GLint v0, GLint v1, GLint v2));
AliasExport(void, glProgramUniform4i, , (GLuint program, GLint location, GLint v0, GLint v1, GLint v2, GLint v3));
AliasExport(void, glProgramUniform1fv, , (GLuint program, GLint location, GLsizei count, const GLfloat* value));
AliasExport(void, glProgramUniform2fv, , (GLuint program, GLint location, GLsizei count, const GLfloat* value));
AliasExport(void, glProgramUniform3fv, , (GLuint program, GLint location, GLsizei count, const GLfloat* value));
AliasExport(void, glProgramUniform4fv, , (GLuint program, GLint location, GLsizei count, const GLfloat* value));
AliasExport(void, glProgramUniform1iv, , (GLuint program, GLint location, GLsizei count, const GLint* value));
AliasExport(void, glProgramUniform2iv, , (GLuint program, GLint location, GLsizei count, const GLint* value));
AliasExport(void, glProgramUniform3iv, , (GLuint program, GLint location, GLsizei count, const GLint* value));
AliasExport(void, glProgramUniform4iv, , (GLuint program, GLint location, GLsizei count, const GLint* value));
AliasExport(void, glProgramUniformMatrix2fv, ,
            (GLuint program, GLint location, GLsizei count, GLboolean transpose, const GLfloat* value));
AliasExport(void, glProgramUniformMatrix3fv, ,
            (GLuint program, GLint location, GLsizei count, GLboolean transpose, const GLfloat* value));
AliasExport(void, glProgramUniformMatrix4fv, ,
            (GLuint program, GLint location, GLsizei count, GLboolean transpose, const GLfloat* value));
// ===============	EXT_direct_state_access (part of it)
AliasExport(void, glProgramUniform1f, EXT, (GLuint program, GLint location, GLfloat v0));
AliasExport(void, glProgramUniform2f, EXT, (GLuint program, GLint location, GLfloat v0, GLfloat v1));
AliasExport(void, glProgramUniform3f, EXT, (GLuint program, GLint location, GLfloat v0, GLfloat v1, GLfloat v2));
AliasExport(void, glProgramUniform4f, EXT,
            (GLuint program, GLint location, GLfloat v0, GLfloat v1, GLfloat v2, GLfloat v3));
AliasExport(void, glProgramUniform1i, EXT, (GLuint program, GLint location, GLint v0));
AliasExport(void, glProgramUniform2i, EXT, (GLuint program, GLint location, GLint v0, GLint v1));
AliasExport(void, glProgramUniform3i, EXT, (GLuint program, GLint location, GLint v0, GLint v1, GLint v2));
AliasExport(void, glProgramUniform4i, EXT, (GLuint program, GLint location, GLint v0, GLint v1, GLint v2, GLint v3));
AliasExport(void, glProgramUniform1fv, EXT, (GLuint program, GLint location, GLsizei count, const GLfloat* value));
AliasExport(void, glProgramUniform2fv, EXT, (GLuint program, GLint location, GLsizei count, const GLfloat* value));
AliasExport(void, glProgramUniform3fv, EXT, (GLuint program, GLint location, GLsizei count, const GLfloat* value));
AliasExport(void, glProgramUniform4fv, EXT, (GLuint program, GLint location, GLsizei count, const GLfloat* value));
AliasExport(void, glProgramUniform1iv, EXT, (GLuint program, GLint location, GLsizei count, const GLint* value));
AliasExport(void, glProgramUniform2iv, EXT, (GLuint program, GLint location, GLsizei count, const GLint* value));
AliasExport(void, glProgramUniform3iv, EXT, (GLuint program, GLint location, GLsizei count, const GLint* value));
AliasExport(void, glProgramUniform4iv, EXT, (GLuint program, GLint location, GLsizei count, const GLint* value));
AliasExport(void, glProgramUniformMatrix2fv, EXT,
            (GLuint program, GLint location, GLsizei count, GLboolean transpose, const GLfloat* value));
AliasExport(void, glProgramUniformMatrix3fv, EXT,
            (GLuint program, GLint location, GLsizei count, GLboolean transpose, const GLfloat* value));
AliasExport(void, glProgramUniformMatrix4fv, EXT,
            (GLuint program, GLint location, GLsizei count, GLboolean transpose, const GLfloat* value));
