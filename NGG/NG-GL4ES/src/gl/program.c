#include "program.h"

#include <stdlib.h>
#include <string.h>
#include <GL/gl.h>
#include <regex.h>
#include "../glx/hardext.h"
#include "debug.h"
#include "fpe.h"
#include "gl4es.h"
#include "glstate.h"
#include "loader.h"
#include "shaderconv.h"
#include "fpe_shader.h"
#include "string_utils.h"
#include "ngg_rust.h"

// #define DEBUG
#ifdef DEBUG
#define DBG(a) a
#else
#define DBG(a)
#endif

// KH Map implementations
KHASH_MAP_IMPL_INT(attribloclist, attribloc_t*);
KHASH_MAP_IMPL_INT(uniformlist, uniform_t*);
KHASH_MAP_IMPL_STR(uniformloc, GLint);
KHASH_MAP_IMPL_INT(programlist, program_t*);

void VISIBLE glBindFragDataLocation(GLuint program, GLuint colorNumber, const GLchar* name) {
    DBG(SHUT_LOGD("glBindFragDataLocation(%d, %d, \"%s\")\n", program, colorNumber, name))
    FLUSH_BEGINEND;
    CHECK_PROGRAM(void, program)
    if (!glprogram->last_frag || !glprogram->last_frag->converted || !name) return;
    shader_t* frag = glprogram->last_frag;
    if (!frag->before_patch) frag->before_patch = strdup(frag->converted);
    if (!frag->before_patch) return;

    // Always patch from the original converted source so repeated calls do not
    // stack duplicate layout qualifiers.
    char* cur = strdup(frag->before_patch);
    if (!cur) return;

    size_t tlen = strlen(name) + 32;
    char* targetPattern = malloc(tlen);
    if (!targetPattern) {
        free(cur);
        return;
    }
    snprintf(targetPattern, tlen, "out[ ]+[A-Za-z0-9 ]+[ ]+%s", name);
    regex_t regex;
    regmatch_t pmatch[1];
    if (regcomp(&regex, targetPattern, REG_EXTENDED) != 0) {
        fprintf(stderr, "Failed to compile regex\n");
        free(targetPattern);
        free(cur);
        return;
    }
    free(targetPattern);

    size_t search_off = 0;
    while (cur[search_off] && regexec(&regex, cur + search_off, 1, pmatch, 0) == 0) {
        size_t so = search_off + (size_t)pmatch[0].rm_so;
        size_t eo = search_off + (size_t)pmatch[0].rm_eo;
        size_t matchLen = eo - so;
        char* origin = malloc(matchLen + 1);
        if (!origin) break;
        memcpy(origin, cur + so, matchLen);
        origin[matchLen] = '\0';

        size_t resultLen = strlen(origin) + 32;
        char* result = malloc(resultLen);
        if (!result) {
            free(origin);
            break;
        }
        snprintf(result, resultLen, "layout (location = %d) %s", colorNumber, origin);
        size_t result_len = strlen(result);
        size_t tail_len = strlen(cur) - eo;
        size_t newLen = so + result_len + tail_len + 1;
        char* next = malloc(newLen);
        if (!next) {
            free(origin);
            free(result);
            break;
        }
        memcpy(next, cur, so);
        memcpy(next + so, result, result_len);
        memcpy(next + so + result_len, cur + eo, tail_len + 1);
        free(cur);
        cur = next;
        search_off = so + result_len;
        free(origin);
        free(result);
    }
    regfree(&regex);
    free(frag->converted);
    frag->converted = cur;
    glprogram->frag_data_changed = 1;
}

    /*if (!program) {
        noerrorShim();
        return;
    }
    program_t* glprogram = NULL;
    khint_t k_program;
    {
        int ret;
        khash_t(programlist)* programs = glstate->glsl->programs;
        k_program = kh_get(programlist, programs, program);
        if (k_program != kh_end(programs)) {
            glprogram = kh_value(programs, k_program);
        }
    }
    if (!glprogram) {
        errorShim(GL_INVALID_OPERATION);
        return;
    }
    shader_t* frag_shader = glprogram->last_frag;
    if (!frag_shader) {
        errorShim(GL_INVALID_OPERATION);
        return;
    }
    GLint location = -1;
    for (int i = 0; i < glprogram->num_uniform; i++) {
        uniform_t* uniform = &glprogram->uniform[i];
        if (strcmp(uniform->name, name) == 0) {
            location = i;
            break;
        }
    }
    if (location == -1) {
        errorShim(GL_INVALID_OPERATION);
        return;
    }
    khash_t(attribloclist)* attribloc = glprogram->attribloc;
    khint_t k = kh_get(attribloclist, attribloc, colorNumber);
    if (k == kh_end(attribloc)) {
        attribloc_t* new_attribloc = (attribloc_t*)malloc(sizeof(attribloc_t));
        new_attribloc->index = colorNumber;
        new_attribloc->real_index = location;
        new_attribloc->name = strdup(name);
        kh_put(attribloclist, attribloc, colorNumber, &k);
        kh_value(attribloc, k) = new_attribloc;
    }
    else {
        attribloc_t* existing_attribloc = kh_value(attribloc, k);
        existing_attribloc->real_index = location;
        existing_attribloc->name = strdup(name);
    }
    glprogram->linked = 1;
    noerrorShim();*/
void merge_uniforms(uniforms_declarations uniforms1, uniforms_declarations uniforms2) {
    int i = 0, j = 0;
    // ҵһյλã initial_value == NULL
    while (i < MAX_UNIFORM_VARIABLE_NUMBER && uniforms1[i].initial_value[0] != '\0') {
        i++; // ѳʼԪ
    }
    // ӵһյλÿʼ uniforms_declarations2 еݸƹȥ
    while (i < MAX_UNIFORM_VARIABLE_NUMBER && j < MAX_UNIFORM_VARIABLE_NUMBER) {
        //  uniforms_declarations2 еԪص uniforms_declarations1
        if (uniforms2[j].initial_value[0] != '\0') { // ֻƷǿյԪ
            strncpy(uniforms1[i].variable, uniforms2[j].variable, MAX_VARIABLE_LENGTH);
            strncpy(uniforms1[i].initial_value, uniforms2[j].initial_value, MAX_INITIAL_VALUE_LENGTH);
            i++;
        }
        j++;
    }
}

void APIENTRY_GL4ES gl4es_glAttachShader(GLuint program, GLuint shader) {
    DBG(SHUT_LOGD("glAttachShader(%d, %d)\n", program, shader))
    FLUSH_BEGINEND;
    // sanity tests
    CHECK_PROGRAM(void, program)
    CHECK_SHADER(void, shader)

    // add shader reference to program
    if (glprogram->attach_cap == glprogram->attach_size) {
        glprogram->attach_cap += 4;
        glprogram->attach = (GLuint*)realloc(glprogram->attach, sizeof(GLuint) * glprogram->attach_cap);
    }
    glprogram->attach[glprogram->attach_size++] = glshader->id;
    glshader->attached++;
    // save last vertex or fragment attached
    if (glshader->type == GL_VERTEX_SHADER && !glprogram->last_vert)
        glprogram->last_vert = glshader;
    else if (glshader->type == GL_FRAGMENT_SHADER && !glprogram->last_frag)
        glprogram->last_frag = glshader;
    else if (glshader->type == GL_COMPUTE_SHADER)
        glprogram->last_comp = glshader;
    // merge uniforms_declarations
    merge_uniforms(glprogram->declarations, glshader->uniforms_declarations);
    // send to hadware
    LOAD_GLES2(glAttachShader);
    if (gles_glAttachShader) {
        gles_glAttachShader(glprogram->id, glshader->id);
        errorGL();
    } else
        noerrorShim();
}

void APIENTRY_GL4ES gl4es_glBindAttribLocation(GLuint program, GLuint index, const GLchar* name) {
    DBG(SHUT_LOGD("glBindAttribLocation(%d, %d, \"%s\")\n", program, index, name))
    FLUSH_BEGINEND;
    // sanity tests
    CHECK_PROGRAM(void, program)
    // look / create attribloc at index
    attribloc_t* attribloc = NULL;
    {
        khint_t k;
        int ret;
        khash_t(attribloclist)* attribloclist = glprogram->attribloc;
        k = kh_get(attribloclist, attribloclist, index);
        if (k != kh_end(attribloclist)) {
            attribloc = kh_value(attribloclist, k);
        } else {
            k = kh_put(attribloclist, attribloclist, index, &ret);
            attribloc = kh_value(attribloclist, k) = malloc(sizeof(attribloc_t));
            memset(attribloc, 0, sizeof(attribloc_t));
            attribloc->real_index = -1;
            attribloc->index = index;
        }
    }
    // update name
    if (attribloc->name) free(attribloc->name);
    attribloc->name = strdup(name);
    attribloc->glname = attribloc->name;
    // send to hardware
    LOAD_GLES2(glBindAttribLocation);
    if (gles_glBindAttribLocation) {
        gles_glBindAttribLocation(glprogram->id, index, attribloc->name);
        errorGL();
    } else
        noerrorShim();
}

GLuint APIENTRY_GL4ES gl4es_glCreateProgram(void) {
    DBG(SHUT_LOGD("glCreateProgram()\n"))
    FLUSH_BEGINEND;
    static GLuint lastprogram = 0;
    GLuint program;
    // create the program
    LOAD_GLES2(glCreateProgram);
    if (gles_glCreateProgram) {
        program = gles_glCreateProgram();
        if (!program) {
            errorGL();
            return 0;
        }
    } else {
        program = ++lastprogram;
        noerrorShim();
    }
    // store the new empty shader in the list for later use
    khint_t k;
    int ret;
    khash_t(programlist)* programs = glstate->glsl->programs;
    k = kh_get(programlist, programs, program);
    program_t* glprogram = NULL;
    if (k == kh_end(programs)) {
        k = kh_put(programlist, programs, program, &ret);
        glprogram = kh_value(programs, k) = (program_t*)calloc(1, sizeof(program_t));
    } else {
        glprogram = kh_value(programs, k);
        if (glprogram->attribloc) {
            attribloc_t* m;
            kh_foreach_value(glprogram->attribloc, m, free(m->name); free(m);)
                kh_destroy(attribloclist, glprogram->attribloc);
            glprogram->attribloc = NULL;
        }
        if (glprogram->uniformloc) {
            khint_t k;
            for (k = kh_begin(glprogram->uniformloc); k != kh_end(glprogram->uniformloc); ++k)
                if (kh_exist(glprogram->uniformloc, k)) free((void*)kh_key(glprogram->uniformloc, k));
            kh_destroy(uniformloc, glprogram->uniformloc);
            glprogram->uniformloc = NULL;
        }
        memset(glprogram, 0, sizeof(program_t));
    }
    glprogram->id = program;
    // initialize attribloc hashmap
    khash_t(attribloclist)* attribloc = glprogram->attribloc = kh_init(attribloclist);
    // initialize uniform hashmap
    khash_t(uniformlist)* uniform = glprogram->uniform = kh_init(uniformlist);
    // NGG: initialize the uniform location cache
    glprogram->uniformloc = kh_init(uniformloc);
    // all done
    return program;
}

void actually_deleteshader(GLuint shader);
void actually_detachshader(GLuint shader);

void deleteProgram(program_t* glprogram, khint_t k_program) {
    free(glprogram->attach);
    // NGG: dense uniform lookup table
    if (glprogram->uniform_fast) {
        free(glprogram->uniform_fast);
        glprogram->uniform_fast = NULL;
        glprogram->uniform_fast_size = 0;
    }
    // clean attribloc
    if (glprogram->attribloc) {
        attribloc_t* m;
        kh_foreach_value(glprogram->attribloc, m, free(m->name); free(m);)
            kh_destroy(attribloclist, glprogram->attribloc);
        glprogram->attribloc = NULL;
    }
    // clean uniform list
    if (glprogram->uniform) {
        uniform_t* m;
        kh_foreach_value(glprogram->uniform, m, free(m->name); free(m);) kh_destroy(uniformlist, glprogram->uniform);
        glprogram->uniform = NULL;
    }
    // NGG: clean the uniform location cache
    if (glprogram->uniformloc) {
        khint_t k;
        for (k = kh_begin(glprogram->uniformloc); k != kh_end(glprogram->uniformloc); ++k)
            if (kh_exist(glprogram->uniformloc, k)) free((void*)kh_key(glprogram->uniformloc, k));
        kh_destroy(uniformloc, glprogram->uniformloc);
        glprogram->uniformloc = NULL;
    }
    // clean cache
    if (glprogram->cache.cache) free(glprogram->cache.cache);
    // clean fpe cache if it exist
    if (glprogram->fpe_cache) fpe_disposeCache((fpe_cache_t*)glprogram->fpe_cache, 1);
    if (glprogram->ngg_fpe_fast) {
        free(glprogram->ngg_fpe_fast);
        glprogram->ngg_fpe_fast = NULL;
    }
    // delete program
    kh_del(programlist, glstate->glsl->programs, k_program);
    free(glprogram);
}

void APIENTRY_GL4ES gl4es_glDeleteProgram(GLuint program) {
    DBG(SHUT_LOGD("glDeleteProgram(%d)\n", program))
    if (!glstate) return; // in case a program delete shaders after deleteing all context
    FLUSH_BEGINEND;
    CHECK_PROGRAM(void, program)
    // send to hardware
    LOAD_GLES2(glDeleteProgram);
    if (gles_glDeleteProgram) {
        gles_glDeleteProgram(glprogram->id);
        errorGL();
    } else
        noerrorShim();
    // TODO: check GL ERROR to not clean in case of error?
    // clean attached shaders
    for (int i = 0; i < glprogram->attach_size; i++) {
        actually_detachshader(glprogram->attach[i]); // auto delete if marked as delete!
    }
    deleteProgram(glprogram, k_program);
}

void APIENTRY_GL4ES gl4es_glDetachShader(GLuint program, GLuint shader) {
    DBG(SHUT_LOGD("glDetachShader(%d, %d)\n", program, shader))
    FLUSH_BEGINEND;
    CHECK_PROGRAM(void, program)
    CHECK_SHADER(void, shader)
    // is shader attached?
    int f = 0;
    while (f < glprogram->attach_size && glprogram->attach[f] != shader)
        f++;
    // if program is linked, don't try anything....
    if (glprogram->linked) {
        noerrorShim();
        return;
    }
    // send to hardware
    LOAD_GLES2(glDetachShader);
    if (gles_glDetachShader) {
        gles_glDetachShader(glprogram->id, glshader->id);
        errorGL();
    } else
        noerrorShim();
    // marked as detached
    actually_detachshader(shader);
}

void APIENTRY_GL4ES gl4es_glGetActiveAttrib(GLuint program, GLuint index, GLsizei bufSize, GLsizei* length, GLint* size,
                                            GLenum* type, GLchar* name) {
    DBG(SHUT_LOGD("glGetActiveAttrib(%d, %d, %d, %p, %p, %p, %p)\n", program, index, bufSize, length, size, type, name))
    FLUSH_BEGINEND;
    CHECK_PROGRAM(void, program)

    if (glprogram->attribloc) {
        attribloc_t* attribloc;
        kh_foreach_value(
            glprogram->attribloc, attribloc, if (attribloc->real_index == index) {
                if (type) *type = attribloc->type;
                if (size) *size = attribloc->size;
                if (bufSize > 0 && name) {
                    size_t nlen = strlen(attribloc->glname);
                    if (nlen > (size_t)bufSize - 1) nlen = (size_t)bufSize - 1;
                    memcpy(name, attribloc->glname, nlen);
                    name[nlen] = '\0';
                    if (length) *length = (GLsizei)nlen;
                } else if (length) {
                    *length = (GLsizei)strlen(attribloc->glname);
                }
                DBG(SHUT_LOGD("found, type=%s, size=%d, name=%s/%s\n", PrintEnum(attribloc->type), attribloc->size,
                              attribloc->name, attribloc->glname))
                noerrorShim();
                return;
            });
    }
    DBG(SHUT_LOGD("not found\n"))
    errorShim(GL_INVALID_VALUE);
}

void APIENTRY_GL4ES gl4es_glGetAttachedShaders(GLuint program, GLsizei maxCount, GLsizei* count, GLuint* shaders) {
    DBG(SHUT_LOGD("glGetAttachedShaders(%d, %d, %p, %p)\n", program, maxCount, count, shaders))
    FLUSH_BEGINEND;
    CHECK_PROGRAM(void, program)

    int n = glprogram->attach_size;
    if (n > maxCount) n = maxCount;

    if (count) *count = n;
    if (shaders)
        for (int i = 0; i < n; i++)
            shaders[i] = glprogram->attach[i];

    noerrorShim();
}

GLint APIENTRY_GL4ES gl4es_glGetAttribLocation(GLuint program, const GLchar* name) {
    DBG(SHUT_LOGD("glGetAttribLocation(%d, %s)\n", program, name));
    FLUSH_BEGINEND;
    CHECK_PROGRAM(GLint, program);

    if (!glprogram->linked) {
        errorShim(GL_INVALID_OPERATION);
        DBG(SHUT_LOGD(" program unlinked: -1\n"));
        return -1;
    }
    noerrorShim();
    if (strncmp(name, "gl_", 3) == 0) {
        DBG(SHUT_LOGD(" internal attrib: -1\n"));
        return -1;
    }

    int rloc = -1;
    int loc = -1;
    // look in already created attribloc
    if (glprogram->attribloc) {
        attribloc_t* m;
        kh_foreach_value(
            glprogram->attribloc, m, if (strcmp(m->glname, name) == 0) {
                loc = m->index;
                rloc = m->real_index;
            })
    }
    // if found, just return the value, it's done...
    if (loc != -1) {
        DBG(SHUT_LOGD(" found in cache: %d\n", loc))
        return loc;
    }
    // end
    DBG(SHUT_LOGD(" asked hardware: %d\n", loc))
    return loc;
}

void APIENTRY_GL4ES gl4es_glGetActiveUniform(GLuint program, GLuint index, GLsizei bufSize, GLsizei* length,
                                             GLint* size, GLenum* type, GLchar* name) {
    DBG(SHUT_LOGD("glGetActiveUniform(%d, %d, %d, %p, %p, %p, %p)\n", program, index, bufSize, length, size, type,
                  name))
    FLUSH_BEGINEND;
    CHECK_PROGRAM(GLvoid, program);

    if (!glprogram->linked) {
        errorShim(GL_INVALID_OPERATION);
        DBG(SHUT_LOGD(" not linked\n"))
        return;
    }
    noerrorShim();
    if (strncmp(name, "gl_", 3) == 0) {
        DBG(SHUT_LOGD(" internal uniform\n"))
        return;
    }

    // look in uniform cache, that is filled when program is linked
    if (glprogram->uniform) {
        uniform_t* m;
        kh_foreach_value(
            glprogram->uniform, m, if (m->internal_id == index) {
                if (type) *type = m->type;
                if (size) *size = m->size;
                if (bufSize > 0 && name) {
                    size_t nlen = strlen(m->name);
                    if (nlen > (size_t)bufSize - 1) nlen = (size_t)bufSize - 1;
                    memcpy(name, m->name, nlen);
                    name[nlen] = '\0';
                    if (length) *length = (GLsizei)nlen;
                } else if (length) {
                    *length = (GLsizei)strlen(m->name);
                }
                DBG(SHUT_LOGD(" found %s (%zd), type=%s, size=%d\n", m->name, strlen(m->name), PrintEnum(m->type),
                              m->size))
                return;
            });
    }
    // end
    DBG(SHUT_LOGD(" not found\n"))
    errorShim(GL_INVALID_VALUE);
}

static const char* notlinked = "Program not linked";
static const char* linked = "Program linked, but no shader support";
static const char* validated = "Program validated, but no shader support";
const char* getFakeProgramInfo(program_t* glprogram) {
    return (glprogram->linked) ? ((glprogram->validated) ? validated : linked) : notlinked;
}

void APIENTRY_GL4ES gl4es_glGetProgramInfoLog(GLuint program, GLsizei maxLength, GLsizei* length, GLchar* infoLog) {
    DBG(SHUT_LOGD("glGetProgramInfoLog(%d, %d, %p, %p)\n", program, maxLength, length, infoLog))
    FLUSH_BEGINEND;
    CHECK_PROGRAM(void, program)

    if (maxLength < 0) {
        errorShim(GL_INVALID_VALUE);
        return;
    }
    if (!maxLength) {
        noerrorShim();
        return;
    }

    LOAD_GLES2(glGetProgramInfoLog);
    if (gles_glGetProgramInfoLog) {
        gles_glGetProgramInfoLog(glprogram->id, maxLength, length, infoLog);
        errorGL();
    } else {
        const char* res = getFakeProgramInfo(glprogram);
        int l = strlen(res) + 1;
        if (l > maxLength) l = maxLength;
        if (length) *length = l - 1;
        if (infoLog) strncpy(infoLog, res, l);
        noerrorShim();
    }
}

void APIENTRY_GL4ES gl4es_glGetProgramiv(GLuint program, GLenum pname, GLint* params) {
    DBG(SHUT_LOGD("glGetProgramiv(%d, %s, %p)\n", program, PrintEnum(pname), params))
    FLUSH_BEGINEND;
    CHECK_PROGRAM(void, program)

    LOAD_GLES2(glGetProgramiv);
    noerrorShim();
    switch (pname) {
    case GL_DELETE_STATUS:
        if (gles_glGetProgramiv) {
            gles_glGetProgramiv(glprogram->id, pname, params);
            errorGL();
        } else
            *params = GL_FALSE;
        break;
    case GL_LINK_STATUS:
        *params = glprogram->linked ? GL_TRUE : GL_FALSE;
        break;
    case GL_VALIDATE_STATUS:
        *params = glprogram->valid_result;
        break;
    case GL_INFO_LOG_LENGTH:
        if (gles_glGetProgramiv) {
            gles_glGetProgramiv(glprogram->id, pname, params);
            errorGL();
        } else
            *params = strlen(getFakeProgramInfo(glprogram));
        break;
    case GL_ATTACHED_SHADERS:
        *params = glprogram->attach_size;
        break;
    case GL_ACTIVE_ATTRIBUTES:
    case GL_ACTIVE_ATTRIBUTE_MAX_LENGTH:
        if (gles_glGetProgramiv) {
            gles_glGetProgramiv(glprogram->id, pname, params);
            errorGL();
        } else
            *params = 0;
        break;
    case GL_ACTIVE_UNIFORMS:
        *params = (glprogram->uniform) ? glprogram->num_uniform : 0;
        break;
    case GL_ACTIVE_UNIFORM_MAX_LENGTH: {
        int l = 0;
        uniform_t* m;
        kh_foreach_value(glprogram->uniform, m, if (l < strlen(m->name) + 1) l = strlen(m->name) + 1;)* params = l;
    } break;
    case GL_PROGRAM_BINARY_LENGTH:
        // TODO: check if extension is present
        if (gles_glGetProgramiv) {
            gles_glGetProgramiv(glprogram->id, pname, params);
            errorGL();
        } else
            errorShim(GL_INVALID_ENUM);
        break;

    default:
        if (gles_glGetProgramiv) {
            gles_glGetProgramiv(glprogram->id, pname, params);
            errorGL();
        } else
            errorShim(GL_INVALID_ENUM);
        break;
    }
}

GLint APIENTRY_GL4ES gl4es_glGetUniformLocation(GLuint program, const GLchar* name) {
    DBG(SHUT_LOGD("glGetUniformLocation(%d, %s)\n", program, name))
    FLUSH_BEGINEND;
    CHECK_PROGRAM(GLint, program)

    noerrorShim();
    int res = -1;
    if (!name) return res;
    if (strncmp(name, "gl_", 3) == 0) {
        DBG(SHUT_LOGD(" internal uniform: -1\n"))
        return res;
    }

    if (glprogram->uniformloc) {
        khint_t k = kh_get(uniformloc, glprogram->uniformloc, name);
        if (k != kh_end(glprogram->uniformloc)) return kh_value(glprogram->uniformloc, k);
    }

    int index = 0;
    int l = strlen(name);
    // get array (only if end with ])
    if (l > 0 && name[l - 1] == ']') {
        char* p = strrchr(name, '[');
        if (p) {
            l = (int)(p - name);
            p++;
            while (*p >= '0' && *p <= '9') {
                index = index * 10 + *(p++) - '0';
            }
        }
    }
    if (glprogram->uniform) {
        uniform_t* m;
        kh_foreach_value(
            glprogram->uniform, m, if (strlen(m->name) == l && strncmp(m->name, name, l) == 0) {
                res = m->id;
                if (index > m->size) {
                    res = -1; // too big !
                } else
                    res += index;
                break;
            })
    }
    if (!glprogram->uniformloc) glprogram->uniformloc = kh_init(uniformloc);
    if (glprogram->uniformloc) {
        khint_t k = kh_get(uniformloc, glprogram->uniformloc, name);
        if (k == kh_end(glprogram->uniformloc)) {
            char* key = strdup(name);
            int ret;
            k = kh_put(uniformloc, glprogram->uniformloc, key, &ret);
            if (ret)
                kh_value(glprogram->uniformloc, k) = res;
            else
                free(key);
        }
    }
    DBG(SHUT_LOGD(" location: %d\n", res))
    return res;
}

GLboolean APIENTRY_GL4ES gl4es_glIsProgram(GLuint program) {
    DBG(SHUT_LOGD("glIsProgram(%d)\n", program))
    FLUSH_BEGINEND;
    noerrorShim();
    if (!program) {
        return GL_FALSE;
    }
    program_t* glprogram = NULL;
    khint_t k;
    khash_t(programlist)* programs = glstate->glsl->programs;
    k = kh_get(programlist, programs, program);
    if (k != kh_end(programs)) return GL_TRUE;
    return GL_FALSE;
}

static void clear_program(program_t* glprogram) {
    // clear all Attrib location cache
    if (glprogram->attribloc) {
        attribloc_t* m;
        khint_t k;
        int ret;
        // attribloc->glname must not be freed
        kh_foreach(glprogram->attribloc, k, m, free(m->name); free(m); kh_del(attribloclist, glprogram->attribloc, k);)
            kh_destroy(attribloclist, glprogram->attribloc);
        khash_t(attribloclist)* attribloc = glprogram->attribloc = kh_init(attribloclist);
        kh_put(attribloclist, attribloc, 1, &ret);
        kh_del(attribloclist, attribloc, 1);
    }
    // clear all Uniform cache
    glprogram->num_uniform = 0;
    // NGG: dense uniform lookup table is rebuilt by fill_program
    if (glprogram->uniform_fast) {
        free(glprogram->uniform_fast);
        glprogram->uniform_fast = NULL;
        glprogram->uniform_fast_size = 0;
    }
    if (glprogram->uniform) {
        uniform_t* m;
        khint_t k;
        kh_foreach(glprogram->uniform, k, m, free(m->name); free(m); kh_del(uniformlist, glprogram->uniform, k);)
    }
    // NGG: relink invalidates cached uniform locations
    if (glprogram->uniformloc) {
        khint_t k;
        for (k = kh_begin(glprogram->uniformloc); k != kh_end(glprogram->uniformloc); ++k)
            if (kh_exist(glprogram->uniformloc, k)) free((void*)kh_key(glprogram->uniformloc, k));
        kh_destroy(uniformloc, glprogram->uniformloc);
        glprogram->uniformloc = kh_init(uniformloc);
    }
    glprogram->cache.size = 0; // reset cache buffer
    // NGG: relink invalidates any FPE-customized child programs and resolution cache
    if (glprogram->fpe_cache) {
        fpe_disposeCache((fpe_cache_t*)glprogram->fpe_cache, 1);
        glprogram->fpe_cache = NULL;
    }
    if (glprogram->ngg_fpe_fast) {
        free(glprogram->ngg_fpe_fast);
        glprogram->ngg_fpe_fast = NULL;
    }
    // NGG: relink starts from an empty vertex-attribute set. Leaving stale
    // va_mask/va_size bits enabled attributes from the old program forever.
    glprogram->va_mask = 0;
    memset(glprogram->va_size, 0, sizeof(glprogram->va_size));
}

static void fill_program(program_t* glprogram) {
    LOAD_GLES(glGetError);
    LOAD_GLES2(glGetProgramiv);
    LOAD_GLES2(glGetActiveUniform);
    LOAD_GLES2(glGetUniformLocation);
    LOAD_GLES2(glGetActiveAttrib);
    LOAD_GLES2(glGetAttribLocation);
    int n = 0;
    int maxsize = 0;
    khint_t k;
    int ret;
    DBG(GLenum e2);

    // init bluitin emulation first
    builtin_Init(glprogram);
    // NGG: rebuild the active-attribute table from scratch every fill.
    glprogram->va_mask = 0;
    memset(glprogram->va_size, 0, sizeof(glprogram->va_size));
    // Grab all Uniform
    gles_glGetProgramiv(glprogram->id, GL_ACTIVE_UNIFORMS, &n);
    gles_glGetProgramiv(glprogram->id, GL_ACTIVE_UNIFORM_MAX_LENGTH, &maxsize);
    khash_t(uniformlist)* uniforms = glprogram->uniform;
    uniform_t* gluniform = NULL;
    int uniform_cache = 0;
    GLint size = 0;
    GLenum type = 0;
    GLchar* name = (char*)malloc(maxsize);
    int tu_idx = 0;
    for (int i = 0; i < n; i++) {
        gles_glGetActiveUniform(glprogram->id, i, maxsize, NULL, &size, &type, name);
        DBG(e2 = gles_glGetError());
        DBG(if (e2 == GL_NO_ERROR)) {
            // remove any ending "[]" that could be present
            if (name[strlen(name) - 1] == ']' && strrchr(name, '[')) (*strrchr(name, '[')) = '\0';
            GLint id = gles_glGetUniformLocation(glprogram->id, name);
            if (id != -1) {
                for (int j = 0; j < size; j++) {
                    k = kh_put(uniformlist, uniforms, id, &ret);
                    gluniform = kh_value(uniforms, k) = malloc(sizeof(uniform_t));
                    memset(gluniform, 0, sizeof(uniform_t));
                    if (j) {
                        gluniform->name = malloc(strlen(name) + 1 + 5);
                        sprintf(gluniform->name, "%s[%d]", name, j);
                    } else
                        gluniform->name = strdup(name);
                    gluniform->id = id;
                    gluniform->internal_id = i;
                    gluniform->size = size - j;
                    gluniform->type = type;
                    gluniform->cache_offs = uniform_cache + j * uniformsize(type);
                    gluniform->cache_size = uniformsize(type) * (size - j);
                    gluniform->builtin = builtin_CheckUniform(glprogram, name, id, size - j);
                    // TextureUnit grabbing...
                    if (type == GL_SAMPLER_CUBE) {
                        glprogram->texunits[tu_idx].id = id;
                        glprogram->texunits[tu_idx].type = TU_CUBE;
                        glprogram->texunits[tu_idx].req_tu = glprogram->texunits[tu_idx].act_tu = 0;
                        ++tu_idx;
                    } else if (type == GL_SAMPLER_2D) {
                        glprogram->texunits[tu_idx].id = id;
                        glprogram->texunits[tu_idx].type = TU_TEX2D;
                        glprogram->texunits[tu_idx].req_tu = glprogram->texunits[tu_idx].act_tu = 0;
                        ++tu_idx;
                    } else if (type == GL_SAMPLER_2D_SHADOW) {
                        glprogram->texunits[tu_idx].id = id;
                        glprogram->texunits[tu_idx].type = TU_TEX2DSH;
                        glprogram->texunits[tu_idx].req_tu = glprogram->texunits[tu_idx].act_tu = 0;
                        ++tu_idx;
                    } else if (type == GL_SAMPLER_3D) {
                        glprogram->texunits[tu_idx].id = id;
                        glprogram->texunits[tu_idx].type = TU_TEX3D;
                        glprogram->texunits[tu_idx].req_tu = glprogram->texunits[tu_idx].act_tu = 0;
                        ++tu_idx;
                    }
                    DBG(SHUT_LOGD(" uniform #%d : \"%s\"%s type=%s size=%d\n", id, gluniform->name,
                                  gluniform->builtin ? " (builtin) " : "", PrintEnum(gluniform->type), gluniform->size))
                    if (gluniform->size == 1) ++glprogram->num_uniform;
                    id++;
                }
                uniform_cache += uniformsize(type) * size;
            }
        }
        DBG(else SHUT_LOGD("LIBGL: Warning, getting Uniform #%d info failed with %s\n", i, PrintEnum(e2)))
    }
    free(name);
    // NGG: build dense location -> uniform_t* table once per link/load so the
    // per-draw uniform path avoids a khash lookup for every builtin.
    if (glprogram->uniform_fast) {
        free(glprogram->uniform_fast);
        glprogram->uniform_fast = NULL;
        glprogram->uniform_fast_size = 0;
    }
    if (glprogram->uniform) {
        uniform_t* m;
        khint_t k;
        int max_loc = -1;
        kh_foreach(glprogram->uniform, k, m, if (m->id >= 0 && (int)m->id > max_loc) max_loc = (int)m->id;)
        if (max_loc >= 0 && max_loc < 4096) {
            glprogram->uniform_fast = (uniform_t**)calloc((size_t)max_loc + 1, sizeof(uniform_t*));
            if (glprogram->uniform_fast) {
                glprogram->uniform_fast_size = max_loc + 1;
                kh_foreach(glprogram->uniform, k, m, if (m->id >= 0 && (int)m->id < glprogram->uniform_fast_size)
                                                       glprogram->uniform_fast[m->id] = m;)
            }
        }
    }
    // reset uniform cache
    if (glprogram->cache.cap < uniform_cache) {
        void* new_cache = realloc(glprogram->cache.cache, uniform_cache);
        if (new_cache) {
            glprogram->cache.cache = new_cache;
            glprogram->cache.cap = uniform_cache;
        }
    }
    if (glprogram->cache.cache) memset(glprogram->cache.cache, 0, glprogram->cache.cap);
    // Maybe Sampler uniform should not be initialized to 0, but to -1, to be sure the value is initialized?
    if (glprogram->uniform) {
        uniform_t* m;
        khint_t k;
        kh_foreach(glprogram->uniform, k, m,
                   if (m->type == GL_SAMPLER_2D || m->type == GL_SAMPLER_CUBE || m->type == GL_SAMPLER_2D_SHADOW ||
                       m->type == GL_SAMPLER_3D)
                       memset((char*)glprogram->cache.cache + m->cache_offs, 0xff, m->cache_size);)
    }

    // Grab all Attrib
    gles_glGetProgramiv(glprogram->id, GL_ACTIVE_ATTRIBUTES, &n);
    gles_glGetProgramiv(glprogram->id, GL_ACTIVE_ATTRIBUTE_MAX_LENGTH, &maxsize);
    name = (char*)malloc(maxsize);
    for (int i = 0; i < n; i++) {
        DBG(e2 = gles_glGetError());
        DBG(if (e2 == GL_NO_ERROR)) {
            gles_glGetActiveAttrib(glprogram->id, i, maxsize, NULL, &size, &type, name);
            GLint id = gles_glGetAttribLocation(glprogram->id, name);
            if (id != -1) {
                attribloc_t* glattribloc = NULL;
                k = kh_put(attribloclist, glprogram->attribloc, id, &ret);
                if (ret == 0) {
                    // already there
                    glattribloc = kh_value(glprogram->attribloc, k);
                    if (glattribloc->name) free(glattribloc->name);
                } else {
                    glattribloc = kh_value(glprogram->attribloc, k) = malloc(sizeof(attribloc_t));
                }
                memset(glattribloc, 0, sizeof(attribloc_t));
                glattribloc->name = strdup(name);
                glattribloc->glname = builtinAttribGLName(glattribloc->name);
                glattribloc->size = size;
                glattribloc->type = type;
                glattribloc->index = id;
                glattribloc->real_index = i;
                int builtin = builtin_CheckVertexAttrib(glprogram, name, id);
                glprogram->va_size[id] = n_uniform(type); // same as uniform
                if (id >= 0 && id < 32) glprogram->va_mask |= 1u << id;
                DBG(SHUT_LOGD(" attrib #%d : \"%s\"%s type=%s size=%d\n", id, glattribloc->name,
                              builtin ? " (builtin) " : "", PrintEnum(glattribloc->type), glattribloc->size))
            }
        }
        DBG(else SHUT_LOGD("LIBGL: Warning, getting Attrib #%d info failed with %s\n", i, PrintEnum(e2)))
    }
    free(name);
}

static glProgramBinary_PTR ngg_glProgramBinary = NULL;
static glGetProgramBinary_PTR ngg_glGetProgramBinary = NULL;
static int ngg_progbin_loaded = 0;

static void ngg_load_gles_program_binary_fns(void) {
    if (ngg_progbin_loaded) return;
    ngg_progbin_loaded = 1;
    if (gles == NULL) return;
    ngg_glProgramBinary = (glProgramBinary_PTR)proc_address(gles, "glProgramBinary");
    if (!ngg_glProgramBinary) ngg_glProgramBinary = (glProgramBinary_PTR)proc_address(gles, "glProgramBinaryOES");
    ngg_glGetProgramBinary = (glGetProgramBinary_PTR)proc_address(gles, "glGetProgramBinary");
    if (!ngg_glGetProgramBinary)
        ngg_glGetProgramBinary = (glGetProgramBinary_PTR)proc_address(gles, "glGetProgramBinaryOES");
}

int gl4es_useProgramBinary(GLuint program, int length, GLenum format, const void* binary) {
    if (hardext.prgbin_n == 0) return 0;
    DBG(SHUT_LOGD("useProgramBinary(%d, %d, %d, %p)\n", program, length, format, binary))
    CHECK_PROGRAM(int, program)
    noerrorShim();

    clear_program(glprogram);

    ngg_load_gles_program_binary_fns();
    LOAD_GLES2(glGetProgramiv);

    if (!ngg_glProgramBinary) return 0;
    ngg_glProgramBinary(glprogram->id, format, binary, length);

    gles_glGetProgramiv(glprogram->id, GL_LINK_STATUS, &glprogram->linked);
    DBG(SHUT_LOGD(" link status = %d\n", glprogram->linked))
    if (glprogram->linked) {
        fill_program(glprogram);
    } else {
        // should DBG the linker error?
        DBG(SHUT_LOGD(" Load failed!\n"))
        glprogram->linked = 0;
        errorGL();
    }
    return glprogram->linked;
}

int gl4es_getProgramBinary(GLuint program, int* length, GLenum* format, void** binary) {
    if (hardext.prgbin_n == 0) return 0;
    DBG(SHUT_LOGD("getProgramBinary(%d, %p, %p, %p)\n", program, length, format, binary))
    CHECK_PROGRAM(int, program)
    noerrorShim();

    ngg_load_gles_program_binary_fns();
    LOAD_GLES2(glGetProgramiv);

    if (!ngg_glGetProgramBinary) return 0;
    int l;
    gles_glGetProgramiv(glprogram->id, GL_PROGRAM_BINARY_LENGTH_OES, &l);
    if (!l) return 0;

    *binary = malloc(l);
    ngg_glGetProgramBinary(glprogram->id, l, length, format, *binary);

    return (*length);
}

void APIENTRY_GL4ES gl4es_glGetProgramBinary(GLuint program, GLsizei bufSize, GLsizei* length, GLenum* binaryFormat,
                                             void* binary) {
    if (hardext.prgbin_n == 0) {
        errorShim(GL_INVALID_OPERATION);
        return;
    }
    DBG(SHUT_LOGD("glGetProgramBinary(%d, %d, %p, %p, %p)\n", program, bufSize, length, binaryFormat, binary))
    CHECK_PROGRAM(void, program)
    ngg_load_gles_program_binary_fns();
    if (!ngg_glGetProgramBinary) {
        errorShim(GL_INVALID_OPERATION);
        return;
    }
    ngg_glGetProgramBinary(glprogram->id, bufSize, length, binaryFormat, binary);
    errorGL();
}

void APIENTRY_GL4ES gl4es_glProgramBinary(GLuint program, GLenum binaryFormat, const void* binary, GLsizei length) {
    if (hardext.prgbin_n == 0) {
        errorShim(GL_INVALID_OPERATION);
        return;
    }
    DBG(SHUT_LOGD("glProgramBinary(%d, %d, %p, %d)\n", program, binaryFormat, binary, length))
    if (gl4es_useProgramBinary(program, length, binaryFormat, binary))
        noerrorShim();
    else
        errorShim(GL_INVALID_OPERATION);
}


// ---------------------------------------------------------------------------
// NGG program binary cache (Rust content-addressed store)
// ---------------------------------------------------------------------------
typedef struct {
    uint8_t* data;
    size_t len;
    size_t cap;
    int oom;
} ngg_bytes_t;

static void ngg_bytes_append(ngg_bytes_t* b, const void* data, size_t len) {
    if (b->oom) return;
    if (b->len + len > b->cap) {
        size_t cap = b->cap ? b->cap : 1024;
        while (cap < b->len + len) cap *= 2;
        uint8_t* n = (uint8_t*)realloc(b->data, cap);
        if (!n) {
            b->oom = 1;
            return;
        }
        b->data = n;
        b->cap = cap;
    }
    if (data && len) memcpy(b->data + b->len, data, len);
    b->len += len;
}

static void ngg_bytes_u32(ngg_bytes_t* b, uint32_t v) { ngg_bytes_append(b, &v, sizeof(v)); }

static void ngg_bytes_str(ngg_bytes_t* b, const char* s) {
    if (!s) s = "";
    uint32_t len = (uint32_t)strlen(s);
    ngg_bytes_u32(b, len);
    ngg_bytes_append(b, s, len);
}

typedef struct {
    GLuint index;
    const char* name;
} ngg_bind_t;

typedef struct {
    GLuint index;
    char* name;
} ngg_saved_bind_t;

typedef struct {
    ngg_saved_bind_t* items;
    int count;
} ngg_saved_binds_t;

// Snapshot `glBindAttribLocation` calls before clear_program drops the CPU
// table: they must be part of the program-binary cache key.
static void ngg_saved_binds_take(program_t* glprogram, ngg_saved_binds_t* out) {
    out->items = NULL;
    out->count = 0;
    if (!glprogram->attribloc) return;
    int n = (int)kh_size(glprogram->attribloc);
    if (n <= 0) return;
    out->items = (ngg_saved_bind_t*)calloc((size_t)n, sizeof(ngg_saved_bind_t));
    if (!out->items) return;
    attribloc_t* m;
    kh_foreach_value(glprogram->attribloc, m, if (m && m->name && out->count < n) {
        out->items[out->count].index = m->index;
        out->items[out->count].name = strdup(m->name);
        if (out->items[out->count].name) out->count++;
    })
}

static void ngg_saved_binds_free(ngg_saved_binds_t* saved) {
    if (saved->items) {
        for (int i = 0; i < saved->count; i++) free(saved->items[i].name);
        free(saved->items);
    }
    saved->items = NULL;
    saved->count = 0;
}

static int ngg_bind_cmp(const void* a, const void* b) {
    const ngg_bind_t* x = (const ngg_bind_t*)a;
    const ngg_bind_t* y = (const ngg_bind_t*)b;
    if (x->index != y->index) return (x->index > y->index) - (x->index < y->index);
    return strcmp(x->name, y->name);
}

static uint8_t* ngg_build_program_material(program_t* glprogram, const ngg_saved_binds_t* saved, size_t* out_len) {
    ngg_bytes_t b = {0};
    ngg_bytes_append(&b, "NGGPROGBIN4", 11);
    LOAD_GLES(glGetString);
    if (gles_glGetString) {
        ngg_bytes_str(&b, (const char*)gles_glGetString(GL_VENDOR));
        ngg_bytes_str(&b, (const char*)gles_glGetString(GL_RENDERER));
        ngg_bytes_str(&b, (const char*)gles_glGetString(GL_VERSION));
    } else {
        ngg_bytes_str(&b, "");
        ngg_bytes_str(&b, "");
        ngg_bytes_str(&b, "");
    }
    if (glprogram->last_vert) {
        ngg_bytes_str(&b, glprogram->last_vert->converted ? glprogram->last_vert->converted
                                                          : glprogram->last_vert->source);
    } else {
        ngg_bytes_str(&b, NULL);
    }
    if (glprogram->last_frag) {
        ngg_bytes_str(&b, glprogram->last_frag->converted ? glprogram->last_frag->converted
                                                          : glprogram->last_frag->source);
    } else {
        ngg_bytes_str(&b, NULL);
    }
    ngg_bytes_u32(&b, (uint32_t)glprogram->frag_data_changed);
    // Attribute bindings affect link result and therefore the binary.
    int maxbinds = (saved ? saved->count : 0) +
                   (glprogram->attribloc ? (int)kh_size(glprogram->attribloc) : 0);
    ngg_bind_t* binds = maxbinds > 0 ? (ngg_bind_t*)calloc((size_t)maxbinds, sizeof(ngg_bind_t)) : NULL;
    int nbinds = 0;
    if (binds && saved) {
        for (int i = 0; i < saved->count; i++) {
            if (!saved->items[i].name) continue;
            binds[nbinds].index = saved->items[i].index;
            binds[nbinds].name = saved->items[i].name;
            nbinds++;
        }
    }
    if (binds && glprogram->attribloc) {
        attribloc_t* m;
        kh_foreach_value(glprogram->attribloc, m, if (m && m->name && nbinds < maxbinds) {
            binds[nbinds].index = m->index;
            binds[nbinds].name = m->name;
            nbinds++;
        })
    }
    if (binds) qsort(binds, (size_t)nbinds, sizeof(binds[0]), ngg_bind_cmp);
    ngg_bytes_u32(&b, (uint32_t)nbinds);
    for (int i = 0; i < nbinds; i++) {
        ngg_bytes_u32(&b, (uint32_t)binds[i].index);
        ngg_bytes_str(&b, binds[i].name);
    }
    free(binds);
    if (b.oom) {
        free(b.data);
        if (out_len) *out_len = 0;
        return NULL;
    }
    if (out_len) *out_len = b.len;
    return b.data;
}

static int ngg_try_load_program_binary(GLuint program, program_t* glprogram, const uint8_t* material, size_t len) {
    if (!material || !len || hardext.prgbin_n <= 0 || !ngg_rust_enabled()) return 0;
    uint32_t format = 0;
    size_t blen = 0;
    uint8_t* data = ngg_program_get(material, len, &format, &blen);
    if (!data) {
        ngg_logf("progbin id=%u MISS material=%zu", glprogram->id, len);
        return 0;
    }
    ngg_load_gles_program_binary_fns();
    LOAD_GLES2(glGetProgramiv);
    if (!ngg_glProgramBinary || !gles_glGetProgramiv) {
        ngg_free(data);
        return 0;
    }
    ngg_logf("progbin id=%u TRY bytes=%zu fmt=0x%x", glprogram->id, blen, format);
    ngg_glProgramBinary(glprogram->id, format, data, (GLsizei)blen);
    LOAD_GLES(glGetError);
    if (gles_glGetError) gles_glGetError(); // consume any load error
    GLint linked = 0;
    gles_glGetProgramiv(glprogram->id, GL_LINK_STATUS, &linked);
    ngg_free(data);
    if (!linked) {
        glprogram->linked = 0;
        ngg_logf("progbin id=%u LOAD FAILED (driver rejected)", glprogram->id);
        return 0;
    }
    glprogram->linked = 1;
    set_uniforms_default_value(program, glprogram->declarations, MAX_UNIFORM_VARIABLE_NUMBER);
    fill_program(glprogram);
    ngg_logf("progbin id=%u HIT", glprogram->id);
    noerrorShimNoPurge();
    return 1;
}

static void ngg_save_program_binary(program_t* glprogram, const uint8_t* material, size_t len) {
    if (!material || !len || hardext.prgbin_n <= 0 || !ngg_rust_enabled()) return;
    ngg_load_gles_program_binary_fns();
    LOAD_GLES2(glGetProgramiv);
    if (!ngg_glGetProgramBinary || !gles_glGetProgramiv) return;
    GLint l = 0;
    gles_glGetProgramiv(glprogram->id, GL_PROGRAM_BINARY_LENGTH_OES, &l);
    if (l <= 0 || l > 16 * 1024 * 1024) return;
    void* buf = malloc((size_t)l);
    if (!buf) return;
    GLsizei written = 0;
    GLenum format = 0;
    ngg_glGetProgramBinary(glprogram->id, l, &written, &format, buf);
    if (written > 0) {
        ngg_program_put(material, len, (uint32_t)format, buf, (size_t)written);
        ngg_logf("progbin id=%u SAVED bytes=%d fmt=0x%x", glprogram->id, written, format);
    }
    free(buf);
}

void APIENTRY_GL4ES gl4es_glLinkProgram(GLuint program) {
    DBG(SHUT_LOGD("glLinkProgram(%d)\n", program))
    FLUSH_BEGINEND;
    CHECK_PROGRAM(void, program)
    noerrorShim();

    // NGG: clear_program frees the CPU attrib binding table; keep a snapshot
    // so the program-binary cache key reflects glBindAttribLocation calls.
    ngg_saved_binds_t ngg_saved_binds;
    ngg_saved_binds_take(glprogram, &ngg_saved_binds);
    clear_program(glprogram);

    if (!glprogram->last_comp) {
        // check if attached shaders are compatible in term of varying...
        shaderconv_need_t needs = {0};
        needs.need_texcoord = -1;
        // first get the compatible need
        for (int i = 0; i < glprogram->attach_size; i++) {
            accumShaderNeeds(glprogram->attach[i], &needs);
        }
        // create one vertex shader if needed!
        if (!glprogram->last_vert) {
            glprogram->default_need = (shaderconv_need_t*)malloc(sizeof(shaderconv_need_t));
            memcpy(glprogram->default_need, &needs, sizeof(shaderconv_need_t));
            glprogram->default_vertex = 1;
            GLenum vtx = gl4es_glCreateShader(GL_VERTEX_SHADER);
            gl4es_glShaderSource(vtx, 1, fpe_VertexShader(&needs, NULL), NULL);
            gl4es_glCompileShader(vtx);
            gl4es_glAttachShader(glprogram->id, vtx);
        }
        // create one fragment shader if needed!
        if (!glprogram->last_frag) {
            glprogram->default_need = (shaderconv_need_t*)malloc(sizeof(shaderconv_need_t));
            memcpy(glprogram->default_need, &needs, sizeof(shaderconv_need_t));
            glprogram->default_fragment = 1;
            GLenum vtx = gl4es_glCreateShader(GL_FRAGMENT_SHADER);
            gl4es_glShaderSource(vtx, 1, fpe_FragmentShader(&needs, NULL), NULL);
            gl4es_glCompileShader(vtx);
            gl4es_glAttachShader(glprogram->id, vtx);
        }
        int compatible = 1;
        // now is everyone ok?
        for (int i = 0; i < glprogram->attach_size && compatible; i++) {
            compatible = isShaderCompatible(glprogram->attach[i], &needs);
        }
        // someone is not compatible, redoing shaders...
        if (!compatible) {
            DBG(SHUT_LOGD("Need to redo some shaders...\n"))
            for (int i = 0; i < glprogram->attach_size; i++) {
                redoShader(glprogram->attach[i], &needs);
            }
        }
        // check if Built-in VA are used, and if so, bind them to their proper location

        if (glprogram->last_vert && !glprogram->last_vert->is_converted_essl_320) {
            int max_att = hardext.maxvattrib > 0 ? hardext.maxvattrib : ATT_MAX;
            for (int i = 0; i < ATT_MAX && i < max_att; ++i) {
                const char* attribute = hasBuiltinAttrib(glprogram->last_vert->converted, i);
                if (attribute && attribute[0]) gl4es_glBindAttribLocation(glprogram->id, i, attribute);
            }
        }
        // for glBindFragDataLocation
        if (glprogram->last_vert && glprogram->last_frag && glprogram->frag_data_changed == 1) {
            LOAD_GLES2(glShaderSource);
            LOAD_GLES2(glCompileShader);
            LOAD_GLES2(glAttachShader);
            if (gles_glShaderSource && gles_glCompileShader && gles_glAttachShader) {
                ngg_upload_shader_source(glprogram->last_frag->id, glprogram->last_frag->converted);
                gles_glCompileShader(glprogram->last_frag->id);
                LOAD_GLES2(glGetShaderiv);
                GLint status = 0;
                gles_glGetShaderiv(glprogram->last_frag->id, GL_COMPILE_STATUS, &status);
                if (status != GL_TRUE) {
                    DBG(char tmp[500]; GLint length; LOAD_GLES2(glGetShaderInfoLog);
                        gles_glGetShaderInfoLog(glprogram->last_frag->id, 500, &length, tmp);
                        DBG(SHUT_LOGD("Failed to compile patched shader, using default shader, log:\n%s\n", tmp);))
                    ngg_upload_shader_source(glprogram->last_frag->id, glprogram->last_frag->before_patch);
                    gles_glCompileShader(glprogram->last_frag->id);
                }
                gles_glAttachShader(glprogram->id, glprogram->last_frag->id);
            } else {
                noerrorShim();
            }
        }
    }
    // NGG: try a cached linked program binary before asking the driver to link.
    uint8_t* ngg_material = NULL;
    size_t ngg_material_len = 0;
    if (hardext.prgbin_n > 0 && ngg_rust_enabled() && !glprogram->last_comp && glprogram->last_vert &&
        glprogram->last_frag && !glprogram->last_vert->old && !glprogram->last_frag->old) {
        ngg_material = ngg_build_program_material(glprogram, &ngg_saved_binds, &ngg_material_len);
    }
    ngg_saved_binds_free(&ngg_saved_binds);
    if (ngg_material && ngg_try_load_program_binary(program, glprogram, ngg_material, ngg_material_len)) {
        free(ngg_material);
        return;
    }
    // ok, continue with linking
    LOAD_GLES2(glLinkProgram);
    if (gles_glLinkProgram) {
        LOAD_GLES(glGetError);
        LOAD_GLES2(glGetProgramiv);
        LOAD_GLES2(glGetAttachedShaders);
        LOAD_GLES2(glIsShader);
        LOAD_GLES2(glIsProgram);
        LOAD_GLES2(glGetShaderiv);
        // NGG diagnostics: snapshot what the driver actually sees before link.
        GLuint dbg_vid = glprogram->last_vert ? glprogram->last_vert->id : 0;
        GLuint dbg_fid = glprogram->last_frag ? glprogram->last_frag->id : 0;
        GLint dbg_isprog = gles_glIsProgram ? (GLint)gles_glIsProgram(glprogram->id) : -1;
        GLint dbg_isv = (gles_glIsShader && dbg_vid) ? (GLint)gles_glIsShader(dbg_vid) : -1;
        GLint dbg_isf = (gles_glIsShader && dbg_fid) ? (GLint)gles_glIsShader(dbg_fid) : -1;
        GLint dbg_vst = -1, dbg_fst = -1;
        if (gles_glGetShaderiv && dbg_vid) gles_glGetShaderiv(dbg_vid, GL_COMPILE_STATUS, &dbg_vst);
        if (gles_glGetShaderiv && dbg_fid) gles_glGetShaderiv(dbg_fid, GL_COMPILE_STATUS, &dbg_fst);
        GLint dbg_natt = -1;
        GLuint dbg_att[8] = {0, 0, 0, 0, 0, 0, 0, 0};
        if (gles_glGetAttachedShaders)
            gles_glGetAttachedShaders(glprogram->id, 8, &dbg_natt, dbg_att);
        ngg_logf("linkdbg id=%u isprog=%d attach_size=%d v=%u(is=%d,st=%d) f=%u(is=%d,st=%d) drvattached=%d [%u,%u,%u,%u]",
                 glprogram->id, dbg_isprog, glprogram->attach_size, dbg_vid, dbg_isv, dbg_vst, dbg_fid,
                 dbg_isf, dbg_fst, dbg_natt, dbg_att[0], dbg_att[1], dbg_att[2], dbg_att[3]);
        GLenum pre_err = gles_glGetError();
        gles_glLinkProgram(glprogram->id);
        GLenum err = gles_glGetError();
        ngg_logf("linkerr pre=0x%x post=0x%x", (unsigned)pre_err, (unsigned)err);
        // Get Link Status
        GLint raw_linked = -1;
        gles_glGetProgramiv(glprogram->id, GL_LINK_STATUS, &raw_linked);
        glprogram->linked = (raw_linked == GL_TRUE) ? 1 : 0;
        DBG(SHUT_LOGD(" link status = %d\n", glprogram->linked))
        if (glprogram->linked) {
            ngg_logf("program id=%u LINK OK (vfast=%d ffast=%d)", glprogram->id,
                     glprogram->last_vert ? (int)glprogram->last_vert->ngg_fast : -1,
                     glprogram->last_frag ? (int)glprogram->last_frag->ngg_fast : -1);
            set_uniforms_default_value(program, glprogram->declarations, MAX_UNIFORM_VARIABLE_NUMBER);
            fill_program(glprogram);
            ngg_save_program_binary(glprogram, ngg_material, ngg_material_len);
            noerrorShimNoPurge();
        } else {
            GLint log_length = 0;
            gles_glGetProgramiv(glprogram->id, GL_INFO_LOG_LENGTH, &log_length);
            DBG(SHUT_LOGD("Linker error length: %i\n", log_length));
            LOAD_GLES2(glGetProgramInfoLog);
            char log_chars[1024];
            GLsizei written = -1;
            memset(log_chars, 0, sizeof(log_chars));
            if (gles_glGetProgramInfoLog)
                gles_glGetProgramInfoLog(glprogram->id, (GLsizei)sizeof(log_chars) - 1, &written, log_chars);
            log_chars[sizeof(log_chars) - 1] = '\0';
            GLint dbg_aa = -1, dbg_au = -1;
            gles_glGetProgramiv(glprogram->id, GL_ACTIVE_ATTRIBUTES, &dbg_aa);
            gles_glGetProgramiv(glprogram->id, GL_ACTIVE_UNIFORMS, &dbg_au);
            ngg_logf("program id=%u LINK FAILED raw=%d err=0x%x loglen=%d written=%d aa=%d au=%d log=%.500s",
                     glprogram->id, raw_linked, (unsigned)err, log_length, (int)written, dbg_aa, dbg_au, log_chars);
            static int dbg_fail_dumps = 0;
            if (dbg_fail_dumps < 3) {
                dbg_fail_dumps++;
                if (glprogram->last_vert && glprogram->last_vert->converted)
                    ngg_logf("  vsh %u converted head: %.400s", glprogram->last_vert->id,
                             glprogram->last_vert->converted);
                if (glprogram->last_frag && glprogram->last_frag->converted)
                    ngg_logf("  fsh %u converted head: %.400s", glprogram->last_frag->id,
                             glprogram->last_frag->converted);
            }
            // should DBG the linker error?
            DBG(SHUT_LOGD(" Link failled!\n"))
            glprogram->linked = 0;
            free(ngg_material);
            errorShim(err);
            return;
        }

    } else {
        noerrorShim();
    }
    free(ngg_material);
    glprogram->linked = 1;
}

void APIENTRY_GL4ES gl4es_glUseProgram(GLuint program) {
    DBG(SHUT_LOGD("glUseProgram(%d) old=%d\n", program, glstate->glsl->program))
    if (!glstate->list.active && program == glstate->glsl->program) {
        noerrorShim();
        return;
    }
    PUSH_IF_COMPILING(glUseProgram);
    if (program == 0) {
        glstate->glsl->program = 0;
        glstate->glsl->glprogram = NULL;
        return;
    }
    CHECK_PROGRAM(void, program)
    noerrorShim();
    DBG(SHUT_LOGD("program id=%d\n", glprogram->id))

    glstate->glsl->program = glprogram->id;
    glstate->glsl->glprogram = glprogram;
}

void APIENTRY_GL4ES gl4es_glValidateProgram(GLuint program) {
    CHECK_PROGRAM(void, program)
    FLUSH_BEGINEND;
    noerrorShim();

    LOAD_GLES2(glValidateProgram);
    if (gles_glValidateProgram) {
        LOAD_GLES(glGetError);
        LOAD_GLES2(glGetProgramiv);
        gles_glValidateProgram(glprogram->id);
        GLenum err = gles_glGetError();
        gles_glGetProgramiv(glprogram->id, GL_VALIDATE_STATUS, (GLint*)&glprogram->valid_result);
        errorShim(err);
        // TODO: grab all Uniform and Attrib of the program
    } else {
        noerrorShim();
    }
    glprogram->validated = 1;
}

// ============== GL_ARB_shader_objects ==================
// some are not simple alias but wrappers
GLvoid APIENTRY_GL4ES gl4es_glDeleteObject(GLhandleARB obj) {
    if (!obj) return;
    // find type of obj (shader or program)
    program_t* glprogram = NULL;
    khint_t k_program;
    {
        khash_t(programlist)* programs = glstate->glsl->programs;
        k_program = kh_get(programlist, programs, obj);
        if (k_program != kh_end(programs)) glprogram = kh_value(programs, k_program);
    }
    if (glprogram)
        gl4es_glDeleteProgram(obj);
    else
        gl4es_glDeleteShader(obj);
}

GLhandleARB APIENTRY_GL4ES gl4es_glGetHandle(GLenum pname) {
    FLUSH_BEGINEND;
    if (pname != GL_PROGRAM_OBJECT_ARB) {
        errorShim(GL_INVALID_ENUM);
        return 0;
    }
    return glstate->glsl->program;
}

GLvoid APIENTRY_GL4ES gl4es_glDetachObject(GLhandleARB containerObj, GLhandleARB attachedObj) {
    gl4es_glDetachShader(containerObj, attachedObj);
}

GLhandleARB APIENTRY_GL4ES gl4es_glCreateProgramObject(GLvoid) {
    return gl4es_glCreateProgram();
}

GLvoid APIENTRY_GL4ES gl4es_glAttachObject(GLhandleARB containerObj, GLhandleARB obj) {
    gl4es_glAttachShader(containerObj, obj);
}

GLvoid APIENTRY_GL4ES gl4es_glUseProgramObject(GLhandleARB programObj) {
    gl4es_glUseProgram(programObj);
}

GLvoid APIENTRY_GL4ES gl4es_glGetObjectParameterfv(GLhandleARB obj, GLenum pname, GLfloat* params) {
    if (!obj) return;
    // find type of obj (shader or program)
    program_t* glprogram = NULL;
    khint_t k_program;
    {
        khash_t(programlist)* programs = glstate->glsl->programs;
        k_program = kh_get(programlist, programs, obj);
        if (k_program != kh_end(programs)) glprogram = kh_value(programs, k_program);
    }
    // float, really?
    GLint p[4];
    if (glprogram)
        gl4es_glGetProgramiv(obj, pname, p);
    else
        gl4es_glGetShaderiv(obj, pname, p);

    params[0] = p[0]; // only 1-sized array here, right?
}
GLvoid APIENTRY_GL4ES gl4es_glGetObjectParameteriv(GLhandleARB obj, GLenum pname, GLint* params) {
    if (!obj) return;
    // find type of obj (shader or program)
    program_t* glprogram = NULL;
    khint_t k_program;
    {
        khash_t(programlist)* programs = glstate->glsl->programs;
        k_program = kh_get(programlist, programs, obj);
        if (k_program != kh_end(programs)) glprogram = kh_value(programs, k_program);
    }
    if (glprogram)
        gl4es_glGetProgramiv(obj, pname, params);
    else
        gl4es_glGetShaderiv(obj, pname, params);
    // hack, some programs don't take into account that the length returned by GL_OBJECT_INFO_LOG_LENGTH_ARB exclude the
    // '\0'.. so adding it here
    if (pname == GL_INFO_LOG_LENGTH) (*params)++;
}

GLvoid APIENTRY_GL4ES gl4es_glGetInfoLog(GLhandleARB obj, GLsizei maxLength, GLsizei* length, GLcharARB* infoLog) {
    if (!obj) return;
    // find type of obj (shader or program)
    program_t* glprogram = NULL;
    khint_t k_program;
    {
        khash_t(programlist)* programs = glstate->glsl->programs;
        k_program = kh_get(programlist, programs, obj);
        if (k_program != kh_end(programs)) glprogram = kh_value(programs, k_program);
    }

    if (glprogram)
        gl4es_glGetProgramInfoLog(obj, maxLength, length, infoLog);
    else
        gl4es_glGetShaderInfoLog(obj, maxLength, length, infoLog);
}

GLvoid APIENTRY_GL4ES gl4es_glGetAttachedObjects(GLhandleARB containerObj, GLsizei maxCount, GLsizei* count,
                                                 GLhandleARB* obj) {
    gl4es_glGetAttachedShaders(containerObj, maxCount, count, obj);
}

AliasExport(void, glAttachShader, , (GLuint program, GLuint shader));
AliasExport(void, glBindAttribLocation, , (GLuint program, GLuint index, const GLchar* name));
AliasExport_V(GLuint, glCreateProgram);
AliasExport(void, glDeleteProgram, , (GLuint program));
AliasExport(void, glDetachShader, , (GLuint program, GLuint shader));
AliasExport(void, glGetActiveAttrib, ,
            (GLuint program, GLuint index, GLsizei bufSize, GLsizei* length, GLint* size, GLenum* type, GLchar* name));
AliasExport(void, glGetAttachedShaders, , (GLuint program, GLsizei maxCount, GLsizei* count, GLuint* shaders));
AliasExport(GLint, glGetAttribLocation, , (GLuint program, const GLchar* name));
AliasExport(void, glGetActiveUniform, ,
            (GLuint program, GLuint index, GLsizei bufSize, GLsizei* length, GLint* size, GLenum* type, GLchar* name));
AliasExport(void, glGetProgramiv, , (GLuint program, GLenum pname, GLint* params));
AliasExport(GLint, glGetUniformLocation, , (GLuint program, const GLchar* name));
AliasExport(GLboolean, glIsProgram, , (GLuint program));
AliasExport(void, glLinkProgram, , (GLuint program));
AliasExport(void, glUseProgram, , (GLuint program));
AliasExport(void, glValidateProgram, , (GLuint program));
AliasExport(void, glGetProgramInfoLog, , (GLuint program, GLsizei maxLength, GLsizei* length, GLchar* infoLog));

AliasExport(void, glGetProgramBinary, ,
            (GLuint program, GLsizei bufSize, GLsizei* length, GLenum* binaryFormat, void* binary));
AliasExport(void, glProgramBinary, , (GLuint program, GLenum binaryFormat, const void* binary, GLsizei length));

// ================ GL_ARB_vertex_shader =================
AliasExport(GLvoid, glBindAttribLocation, ARB, (GLhandleARB programObj, GLuint index, const GLcharARB* name));

AliasExport(GLvoid, glGetActiveAttrib, ARB,
            (GLhandleARB programObj, GLuint index, GLsizei maxLength, GLsizei* length, GLint* size, GLenum* type,
             GLcharARB* name));

AliasExport(GLint, glGetAttribLocation, ARB, (GLhandleARB programObj, const GLcharARB* name));

AliasExport(GLvoid, glDeleteObject, ARB, (GLhandleARB obj));
AliasExport(GLhandleARB, glGetHandle, ARB, (GLenum pname));
AliasExport(GLvoid, glDetachObject, ARB, (GLhandleARB containerObj, GLhandleARB attachedObj));
AliasExport(GLhandleARB, glCreateProgramObject, ARB, ());
AliasExport(GLvoid, glAttachObject, ARB, (GLhandleARB containerObj, GLhandleARB obj));
AliasExport(GLvoid, glLinkProgram, ARB, (GLhandleARB programObj));
AliasExport(GLvoid, glUseProgramObject, ARB, (GLhandleARB programObj));
AliasExport(GLvoid, glValidateProgram, ARB, (GLhandleARB programObj));
AliasExport(GLvoid, glGetObjectParameterfv, ARB, (GLhandleARB obj, GLenum pname, GLfloat* params));
AliasExport(GLvoid, glGetObjectParameteriv, ARB, (GLhandleARB obj, GLenum pname, GLint* params));
AliasExport(GLvoid, glGetInfoLog, ARB, (GLhandleARB obj, GLsizei maxLength, GLsizei* length, GLcharARB* infoLog));
AliasExport(GLvoid, glGetAttachedObjects, ARB,
            (GLhandleARB containerObj, GLsizei maxCount, GLsizei* count, GLhandleARB* obj));
AliasExport(GLint, glGetUniformLocation, ARB, (GLhandleARB programObj, const GLcharARB* name));
AliasExport(GLvoid, glGetActiveUniform, ARB,
            (GLhandleARB programObj, GLuint index, GLsizei maxLength, GLsizei* length, GLint* size, GLenum* type,
             GLcharARB* name));
