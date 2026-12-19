#include "ngg_gl32.h"

#include "gl4es.h"
#include "glstate.h"
#include "loader.h"
#include "init.h"
#include "logs.h"

// NGG: forward framebuffer invalidation hints to the driver for user FBOs.
// The default framebuffer in gl4es is an internal main FBO that gets blitted
// on swap, so discarding it would be wrong; for it this is a safe no-op hint.

typedef void (*ngg_pInvalidateFramebuffer)(GLenum, GLsizei, const GLenum*);
typedef void (*ngg_pInvalidateSubFramebuffer)(GLenum, GLsizei, const GLenum*, GLint, GLint, GLsizei, GLsizei);

static void* ngg_gles_proc(const char* name) {
    if (!gles) return NULL;
    return proc_address(gles, name);
}

void APIENTRY_GL4ES gl4es_glInvalidateFramebuffer(GLenum target, GLsizei numAttachments, const GLenum* attachments) {
    if (!glstate) return;
    if (numAttachments < 0 || (numAttachments > 0 && !attachments)) {
        errorShim(GL_INVALID_VALUE);
        return;
    }
    if (glstate->list.active) {
        // A hint; no need to record it in a display list.
        noerrorShim();
        return;
    }
    // Only forward when the hardware draw framebuffer really is fbo_draw;
    // GL_READ_FRAMEBUFFER invalidation is a pure hint and is skipped.
    if (target != GL_READ_FRAMEBUFFER && glstate->fbo.current_fb == glstate->fbo.fbo_draw &&
        glstate->fbo.fbo_draw && glstate->fbo.fbo_draw->id != 0) {
        static ngg_pInvalidateFramebuffer p = NULL;
        static int tried = 0;
        if (!tried) {
            tried = 1;
            p = (ngg_pInvalidateFramebuffer)ngg_gles_proc("glInvalidateFramebuffer");
        }
        if (p) {
            p(GL_DRAW_FRAMEBUFFER, numAttachments, attachments);
            errorGL();
            return;
        }
    }
    noerrorShim();
}

void APIENTRY_GL4ES gl4es_glInvalidateSubFramebuffer(GLenum target, GLsizei numAttachments, const GLenum* attachments,
                                                     GLint x, GLint y, GLsizei width, GLsizei height) {
    if (!glstate) return;
    if (numAttachments < 0 || (numAttachments > 0 && !attachments)) {
        errorShim(GL_INVALID_VALUE);
        return;
    }
    if (glstate->list.active) {
        noerrorShim();
        return;
    }
    if (target != GL_READ_FRAMEBUFFER && glstate->fbo.current_fb == glstate->fbo.fbo_draw &&
        glstate->fbo.fbo_draw && glstate->fbo.fbo_draw->id != 0) {
        static ngg_pInvalidateSubFramebuffer p = NULL;
        static int tried = 0;
        if (!tried) {
            tried = 1;
            p = (ngg_pInvalidateSubFramebuffer)ngg_gles_proc("glInvalidateSubFramebuffer");
        }
        if (p) {
            p(GL_DRAW_FRAMEBUFFER, numAttachments, attachments, x, y, width, height);
            errorGL();
            return;
        }
    }
    noerrorShim();
}

AliasExport(void, glInvalidateFramebuffer, , (GLenum target, GLsizei numAttachments, const GLenum* attachments));
AliasExport(void, glInvalidateSubFramebuffer, ,
            (GLenum target, GLsizei numAttachments, const GLenum* attachments, GLint x, GLint y, GLsizei width,
             GLsizei height));
