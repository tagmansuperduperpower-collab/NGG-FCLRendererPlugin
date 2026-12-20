#ifndef _NGG_GL_COMPAT_H_
#define _NGG_GL_COMPAT_H_

#include "gles.h"

// NGG: GL 2.1 - 3.3 entry points that gl4es did not implement yet.
// Everything is routed to native GLES3 (or converted to the gl4es state).

#define NGG_COMPAT_DECL(ret, name, args) ret APIENTRY_GL4ES gl4es_##name args;

// GL 3.0
NGG_COMPAT_DECL(void, glVertexAttribI4bv, (GLuint index, const GLbyte* v));
NGG_COMPAT_DECL(void, glVertexAttribI4sv, (GLuint index, const GLshort* v));
NGG_COMPAT_DECL(void, glVertexAttribI4ubv, (GLuint index, const GLubyte* v));
NGG_COMPAT_DECL(void, glVertexAttribI4usv, (GLuint index, const GLushort* v));
NGG_COMPAT_DECL(GLint, glGetFragDataLocation, (GLuint program, const GLchar* name));
NGG_COMPAT_DECL(void, glBeginConditionalRender, (GLuint id, GLenum mode));
NGG_COMPAT_DECL(void, glEndConditionalRender, (void));
NGG_COMPAT_DECL(void, glTexParameterIiv, (GLenum target, GLenum pname, const GLint* params));
NGG_COMPAT_DECL(void, glTexParameterIuiv, (GLenum target, GLenum pname, const GLuint* params));
NGG_COMPAT_DECL(void, glGetTexParameterIiv, (GLenum target, GLenum pname, GLint* params));
NGG_COMPAT_DECL(void, glGetTexParameterIuiv, (GLenum target, GLenum pname, GLuint* params));
NGG_COMPAT_DECL(void, glColorMaski, (GLuint index, GLboolean r, GLboolean g, GLboolean b, GLboolean a));
NGG_COMPAT_DECL(void, glGetBooleani_v, (GLenum target, GLuint index, GLboolean* data));
NGG_COMPAT_DECL(void, glGetIntegeri_v, (GLenum target, GLuint index, GLint* data));
NGG_COMPAT_DECL(void, glEnablei, (GLenum target, GLuint index));
NGG_COMPAT_DECL(void, glDisablei, (GLenum target, GLuint index));
NGG_COMPAT_DECL(GLboolean, glIsEnabledi, (GLenum target, GLuint index));
NGG_COMPAT_DECL(void, glBeginTransformFeedback, (GLenum primitiveMode));
NGG_COMPAT_DECL(void, glEndTransformFeedback, (void));
NGG_COMPAT_DECL(void, glTransformFeedbackVaryings,
                (GLuint program, GLsizei count, const GLchar* const* varyings, GLenum bufferMode));
NGG_COMPAT_DECL(void, glGetTransformFeedbackVarying,
                (GLuint program, GLuint index, GLsizei bufSize, GLsizei* length, GLsizei* size, GLenum* type,
                 GLchar* name));

// GL 3.1
NGG_COMPAT_DECL(void, glPrimitiveRestartIndex, (GLuint index));
NGG_COMPAT_DECL(void, glGetUniformIndices,
                (GLuint program, GLsizei uniformCount, const GLchar* const* uniformNames, GLuint* uniformIndices));
NGG_COMPAT_DECL(void, glGetActiveUniformsiv,
                (GLuint program, GLsizei uniformCount, const GLuint* uniformIndices, GLenum pname, GLint* params));
NGG_COMPAT_DECL(void, glGetActiveUniformName,
                (GLuint program, GLuint uniformIndex, GLsizei bufSize, GLsizei* length, GLchar* uniformName));
NGG_COMPAT_DECL(void, glGetActiveUniformBlockiv, (GLuint program, GLuint uniformBlockIndex, GLenum pname,
                                                  GLint* params));
NGG_COMPAT_DECL(void, glGetActiveUniformBlockName, (GLuint program, GLuint uniformBlockIndex, GLsizei bufSize,
                                                    GLsizei* length, GLchar* uniformBlockName));

// GL 3.2
NGG_COMPAT_DECL(void, glGetBufferParameteri64v, (GLenum target, GLenum pname, GLint64* params));
NGG_COMPAT_DECL(void, glProvokingVertex, (GLenum mode));
NGG_COMPAT_DECL(void, glTexImage2DMultisample, (GLenum target, GLsizei samples, GLenum internalformat, GLsizei width,
                                                GLsizei height, GLboolean fixedsamplelocations));
NGG_COMPAT_DECL(void, glTexImage3DMultisample, (GLenum target, GLsizei samples, GLenum internalformat, GLsizei width,
                                                GLsizei height, GLsizei depth, GLboolean fixedsamplelocations));
NGG_COMPAT_DECL(void, glGetMultisamplefv, (GLenum pname, GLuint index, GLfloat* val));
NGG_COMPAT_DECL(void, glSampleMaski, (GLuint maskNumber, GLbitfield mask));
NGG_COMPAT_DECL(void, glFramebufferTexture, (GLenum target, GLenum attachment, GLuint texture, GLint level));
NGG_COMPAT_DECL(void, glGetInteger64v, (GLenum pname, GLint64* data));
NGG_COMPAT_DECL(void, glGetInteger64i_v, (GLenum target, GLuint index, GLint64* data));

// GL 3.3 packed vertex attributes
NGG_COMPAT_DECL(void, glTexCoordP1ui, (GLenum type, GLuint coords));
NGG_COMPAT_DECL(void, glTexCoordP2ui, (GLenum type, GLuint coords));
NGG_COMPAT_DECL(void, glTexCoordP3ui, (GLenum type, GLuint coords));
NGG_COMPAT_DECL(void, glTexCoordP4ui, (GLenum type, GLuint coords));
NGG_COMPAT_DECL(void, glTexCoordP1uiv, (GLenum type, const GLuint* coords));
NGG_COMPAT_DECL(void, glTexCoordP2uiv, (GLenum type, const GLuint* coords));
NGG_COMPAT_DECL(void, glTexCoordP3uiv, (GLenum type, const GLuint* coords));
NGG_COMPAT_DECL(void, glTexCoordP4uiv, (GLenum type, const GLuint* coords));
NGG_COMPAT_DECL(void, glMultiTexCoordP1ui, (GLenum texture, GLenum type, GLuint coords));
NGG_COMPAT_DECL(void, glMultiTexCoordP2ui, (GLenum texture, GLenum type, GLuint coords));
NGG_COMPAT_DECL(void, glMultiTexCoordP3ui, (GLenum texture, GLenum type, GLuint coords));
NGG_COMPAT_DECL(void, glMultiTexCoordP4ui, (GLenum texture, GLenum type, GLuint coords));
NGG_COMPAT_DECL(void, glMultiTexCoordP1uiv, (GLenum texture, GLenum type, const GLuint* coords));
NGG_COMPAT_DECL(void, glMultiTexCoordP2uiv, (GLenum texture, GLenum type, const GLuint* coords));
NGG_COMPAT_DECL(void, glMultiTexCoordP3uiv, (GLenum texture, GLenum type, const GLuint* coords));
NGG_COMPAT_DECL(void, glMultiTexCoordP4uiv, (GLenum texture, GLenum type, const GLuint* coords));
NGG_COMPAT_DECL(void, glNormalP3ui, (GLenum type, GLuint coords));
NGG_COMPAT_DECL(void, glNormalP3uiv, (GLenum type, const GLuint* coords));
NGG_COMPAT_DECL(void, glColorP3ui, (GLenum type, GLuint color));
NGG_COMPAT_DECL(void, glColorP4ui, (GLenum type, GLuint color));
NGG_COMPAT_DECL(void, glColorP3uiv, (GLenum type, const GLuint* color));
NGG_COMPAT_DECL(void, glColorP4uiv, (GLenum type, const GLuint* color));
NGG_COMPAT_DECL(void, glSecondaryColorP3ui, (GLenum type, GLuint color));
NGG_COMPAT_DECL(void, glSecondaryColorP3uiv, (GLenum type, const GLuint* color));

// GL 3.3 fragment outputs
NGG_COMPAT_DECL(void, glBindFragDataLocationIndexed,
                (GLuint program, GLuint colorNumber, GLuint index, const GLchar* name));
NGG_COMPAT_DECL(GLint, glGetFragDataIndex, (GLuint program, const GLchar* name));

#undef NGG_COMPAT_DECL

#endif
