#ifndef _NGG_GL32_H_
#define _NGG_GL32_H_

#include "gles.h"

// NGG: GLES 3.0 framebuffer invalidation entry points that gl4es did not
// wrap yet. They are discard hints forwarded only for user FBOs.

void APIENTRY_GL4ES gl4es_glInvalidateFramebuffer(GLenum target, GLsizei numAttachments, const GLenum* attachments);
void APIENTRY_GL4ES gl4es_glInvalidateSubFramebuffer(GLenum target, GLsizei numAttachments, const GLenum* attachments,
                                                     GLint x, GLint y, GLsizei width, GLsizei height);

#endif
