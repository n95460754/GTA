// Minimal OpenGL loader: GL 1.1 entry points come from the system GL library; everything newer
// is resolved at runtime through the platform layer (no GLEW/GLAD dependency).
#pragma once
#if defined(__ANDROID__)
// Android: OpenGL ES 3.2 headers, functions linked directly from libGLESv3 (no loader needed).
#include <GLES3/gl32.h>
#define TW_GL_NO_LOADER 1
namespace tw { class Platform; inline bool loadGLFunctions(Platform*) { return true; } }
#else
// SDL_opengl.h pulls in the system gl.h plus SDL's bundled glext.h, so this also builds with MSVC
// (whose Windows SDK ships no glext.h). Function prototypes are not used: see loader below.
#include <SDL_opengl.h>
#endif
#ifndef TW_GL_NO_LOADER

namespace tw {
class Platform;
bool loadGLFunctions(Platform* p);  // returns false if any GL 3.3 entry point is missing

#define TW_GL_FUNCS(X)                                                    \
    X(PFNGLCREATESHADERPROC, glCreateShader)                              \
    X(PFNGLSHADERSOURCEPROC, glShaderSource)                              \
    X(PFNGLCOMPILESHADERPROC, glCompileShader)                            \
    X(PFNGLGETSHADERIVPROC, glGetShaderiv)                                \
    X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog)                      \
    X(PFNGLCREATEPROGRAMPROC, glCreateProgram)                            \
    X(PFNGLATTACHSHADERPROC, glAttachShader)                              \
    X(PFNGLLINKPROGRAMPROC, glLinkProgram)                                \
    X(PFNGLGETPROGRAMIVPROC, glGetProgramiv)                              \
    X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog)                    \
    X(PFNGLUSEPROGRAMPROC, glUseProgram)                                  \
    X(PFNGLDELETESHADERPROC, glDeleteShader)                              \
    X(PFNGLDELETEPROGRAMPROC, glDeleteProgram)                            \
    X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation)                  \
    X(PFNGLUNIFORM1IPROC, glUniform1i)                                    \
    X(PFNGLUNIFORM1FPROC, glUniform1f)                                    \
    X(PFNGLUNIFORM2FPROC, glUniform2f)                                    \
    X(PFNGLUNIFORM3FPROC, glUniform3f)                                    \
    X(PFNGLUNIFORM3FVPROC, glUniform3fv)                                  \
    X(PFNGLUNIFORM4FVPROC, glUniform4fv)                                  \
    X(PFNGLUNIFORMMATRIX4FVPROC, glUniformMatrix4fv)                      \
    X(PFNGLGENBUFFERSPROC, glGenBuffers)                                  \
    X(PFNGLBINDBUFFERPROC, glBindBuffer)                                  \
    X(PFNGLBUFFERDATAPROC, glBufferData)                                  \
    X(PFNGLBUFFERSUBDATAPROC, glBufferSubData)                            \
    X(PFNGLDELETEBUFFERSPROC, glDeleteBuffers)                            \
    X(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays)                        \
    X(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray)                        \
    X(PFNGLDELETEVERTEXARRAYSPROC, glDeleteVertexArrays)                  \
    X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray)        \
    X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer)                \
    X(PFNGLVERTEXATTRIBDIVISORPROC, glVertexAttribDivisor)                \
    X(PFNGLDRAWARRAYSINSTANCEDPROC, glDrawArraysInstanced)                \
    X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers)                        \
    X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer)                        \
    X(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D)              \
    X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, glCheckFramebufferStatus)          \
    X(PFNGLDELETEFRAMEBUFFERSPROC, glDeleteFramebuffers)                  \
    X(PFNGLACTIVETEXTUREPROC, glActiveTexture)                            \
    X(PFNGLDRAWBUFFERSPROC, glDrawBuffers)                                \
    X(PFNGLTEXIMAGE3DPROC, glTexImage3D)                                  \
    X(PFNGLTEXSUBIMAGE3DPROC, glTexSubImage3D)                            \
    X(PFNGLGENERATEMIPMAPPROC, glGenerateMipmap)                          \
    X(PFNGLDRAWELEMENTSINSTANCEDPROC, glDrawElementsInstanced)

#define TW_GL_DECLARE(type, name) extern type p_##name;
TW_GL_FUNCS(TW_GL_DECLARE)
#undef TW_GL_DECLARE
}  // namespace tw

// Route calls through our pointers (works whether or not gl.h declared prototypes).
#define glCreateShader tw::p_glCreateShader
#define glShaderSource tw::p_glShaderSource
#define glCompileShader tw::p_glCompileShader
#define glGetShaderiv tw::p_glGetShaderiv
#define glGetShaderInfoLog tw::p_glGetShaderInfoLog
#define glCreateProgram tw::p_glCreateProgram
#define glAttachShader tw::p_glAttachShader
#define glLinkProgram tw::p_glLinkProgram
#define glGetProgramiv tw::p_glGetProgramiv
#define glGetProgramInfoLog tw::p_glGetProgramInfoLog
#define glUseProgram tw::p_glUseProgram
#define glDeleteShader tw::p_glDeleteShader
#define glDeleteProgram tw::p_glDeleteProgram
#define glGetUniformLocation tw::p_glGetUniformLocation
#define glUniform1i tw::p_glUniform1i
#define glUniform1f tw::p_glUniform1f
#define glUniform2f tw::p_glUniform2f
#define glUniform3f tw::p_glUniform3f
#define glUniform3fv tw::p_glUniform3fv
#define glUniform4fv tw::p_glUniform4fv
#define glUniformMatrix4fv tw::p_glUniformMatrix4fv
#define glGenBuffers tw::p_glGenBuffers
#define glBindBuffer tw::p_glBindBuffer
#define glBufferData tw::p_glBufferData
#define glBufferSubData tw::p_glBufferSubData
#define glDeleteBuffers tw::p_glDeleteBuffers
#define glGenVertexArrays tw::p_glGenVertexArrays
#define glBindVertexArray tw::p_glBindVertexArray
#define glDeleteVertexArrays tw::p_glDeleteVertexArrays
#define glEnableVertexAttribArray tw::p_glEnableVertexAttribArray
#define glVertexAttribPointer tw::p_glVertexAttribPointer
#define glVertexAttribDivisor tw::p_glVertexAttribDivisor
#define glDrawArraysInstanced tw::p_glDrawArraysInstanced
#define glGenFramebuffers tw::p_glGenFramebuffers
#define glBindFramebuffer tw::p_glBindFramebuffer
#define glFramebufferTexture2D tw::p_glFramebufferTexture2D
#define glCheckFramebufferStatus tw::p_glCheckFramebufferStatus
#define glDeleteFramebuffers tw::p_glDeleteFramebuffers
#define glActiveTexture tw::p_glActiveTexture
#define glDrawBuffers tw::p_glDrawBuffers
#define glTexImage3D tw::p_glTexImage3D
#define glTexSubImage3D tw::p_glTexSubImage3D
#define glGenerateMipmap tw::p_glGenerateMipmap
#define glDrawElementsInstanced tw::p_glDrawElementsInstanced
#endif  // TW_GL_NO_LOADER
