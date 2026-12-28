#pragma once
#include "platform/gl_proc.hpp"
#include <SDL_opengl.h>
#ifdef _WIN32
#define glActiveTexture gp::require_gl_proc<PFNGLACTIVETEXTUREPROC>("glActiveTexture")
#define glBlendFuncSeparate gp::require_gl_proc<PFNGLBLENDFUNCSEPARATEPROC>("glBlendFuncSeparate")
#define glClientActiveTexture gp::require_gl_proc<PFNGLCLIENTACTIVETEXTUREARBPROC>("glClientActiveTexture")
#define glAttachShader gp::require_gl_proc<PFNGLATTACHSHADERPROC>("glAttachShader")
#define glBindFragDataLocation gp::require_gl_proc<PFNGLBINDFRAGDATALOCATIONPROC>("glBindFragDataLocation")
#define glBindFramebuffer gp::require_gl_proc<PFNGLBINDFRAMEBUFFERPROC>("glBindFramebuffer")
#define glBindVertexArray gp::require_gl_proc<PFNGLBINDVERTEXARRAYPROC>("glBindVertexArray")
#define glBlendEquation gp::require_gl_proc<PFNGLBLENDEQUATIONPROC>("glBlendEquation")
#define glCheckFramebufferStatus gp::require_gl_proc<PFNGLCHECKFRAMEBUFFERSTATUSPROC>("glCheckFramebufferStatus")
#define glCompileShader gp::require_gl_proc<PFNGLCOMPILESHADERPROC>("glCompileShader")
#define glCreateProgram gp::require_gl_proc<PFNGLCREATEPROGRAMPROC>("glCreateProgram")
#define glCreateShader gp::require_gl_proc<PFNGLCREATESHADERPROC>("glCreateShader")
#define glDeleteFramebuffers gp::require_gl_proc<PFNGLDELETEFRAMEBUFFERSPROC>("glDeleteFramebuffers")
#define glDeleteProgram gp::require_gl_proc<PFNGLDELETEPROGRAMPROC>("glDeleteProgram")
#define glDeleteShader gp::require_gl_proc<PFNGLDELETESHADERPROC>("glDeleteShader")
#define glDeleteVertexArrays gp::require_gl_proc<PFNGLDELETEVERTEXARRAYSPROC>("glDeleteVertexArrays")
#define glDrawArraysInstanced gp::require_gl_proc<PFNGLDRAWARRAYSINSTANCEDPROC>("glDrawArraysInstanced")
#define glDrawBuffers gp::require_gl_proc<PFNGLDRAWBUFFERSPROC>("glDrawBuffers")
#define glFramebufferTexture2D gp::require_gl_proc<PFNGLFRAMEBUFFERTEXTURE2DPROC>("glFramebufferTexture2D")
#define glGenFramebuffers gp::require_gl_proc<PFNGLGENFRAMEBUFFERSPROC>("glGenFramebuffers")
#define glGenVertexArrays gp::require_gl_proc<PFNGLGENVERTEXARRAYSPROC>("glGenVertexArrays")
#define glGenerateMipmap gp::require_gl_proc<PFNGLGENERATEMIPMAPPROC>("glGenerateMipmap")
#define glGetProgramInfoLog gp::require_gl_proc<PFNGLGETPROGRAMINFOLOGPROC>("glGetProgramInfoLog")
#define glGetProgramiv gp::require_gl_proc<PFNGLGETPROGRAMIVPROC>("glGetProgramiv")
#define glGetShaderInfoLog gp::require_gl_proc<PFNGLGETSHADERINFOLOGPROC>("glGetShaderInfoLog")
#define glGetShaderiv gp::require_gl_proc<PFNGLGETSHADERIVPROC>("glGetShaderiv")
#define glGetUniformLocation gp::require_gl_proc<PFNGLGETUNIFORMLOCATIONPROC>("glGetUniformLocation")
#define glLinkProgram gp::require_gl_proc<PFNGLLINKPROGRAMPROC>("glLinkProgram")
#define glShaderSource gp::require_gl_proc<PFNGLSHADERSOURCEPROC>("glShaderSource")
#define glUniform1f gp::require_gl_proc<PFNGLUNIFORM1FPROC>("glUniform1f")
#define glUniform1i gp::require_gl_proc<PFNGLUNIFORM1IPROC>("glUniform1i")
#define glUniform2f gp::require_gl_proc<PFNGLUNIFORM2FPROC>("glUniform2f")
#define glUniform2fv gp::require_gl_proc<PFNGLUNIFORM2FVPROC>("glUniform2fv")
#define glUniform2i gp::require_gl_proc<PFNGLUNIFORM2IPROC>("glUniform2i")
#define glUniform2iv gp::require_gl_proc<PFNGLUNIFORM2IVPROC>("glUniform2iv")
#define glUniform4f gp::require_gl_proc<PFNGLUNIFORM4FPROC>("glUniform4f")
#define glUniform4fv gp::require_gl_proc<PFNGLUNIFORM4FVPROC>("glUniform4fv")
#define glUseProgram gp::require_gl_proc<PFNGLUSEPROGRAMPROC>("glUseProgram")
#endif

namespace woj::glbinding {
inline bool crt_available() {
#ifdef _WIN32
    for(auto name:{"glActiveTexture","glAttachShader","glBindFramebuffer","glBindVertexArray","glCheckFramebufferStatus","glCompileShader","glCreateProgram","glCreateShader","glDeleteFramebuffers","glDeleteProgram","glDeleteShader","glDeleteVertexArrays","glFramebufferTexture2D","glGenFramebuffers","glGenVertexArrays","glGenerateMipmap","glGetProgramInfoLog","glGetProgramiv","glGetShaderInfoLog","glGetShaderiv","glGetUniformLocation","glLinkProgram","glShaderSource","glUniform1f","glUniform1i","glUniform2f","glUniform4f","glUseProgram"})if(!gp::gl_proc(name))return false;
#endif
    return true;
}
inline bool hud_available() {
#ifdef _WIN32
    for(auto name:{"glActiveTexture","glAttachShader","glBindFragDataLocation","glBindFramebuffer","glBindVertexArray","glBlendEquation","glCheckFramebufferStatus","glCompileShader","glCreateProgram","glCreateShader","glDeleteFramebuffers","glDeleteProgram","glDeleteShader","glDeleteVertexArrays","glDrawBuffers","glFramebufferTexture2D","glGenFramebuffers","glGenVertexArrays","glGetProgramInfoLog","glGetProgramiv","glGetShaderInfoLog","glGetShaderiv","glGetUniformLocation","glLinkProgram","glShaderSource","glUniform1f","glUniform1i","glUniform2f","glUniform2fv","glUniform2i","glUniform2iv","glUniform4fv","glUseProgram"})if(!gp::gl_proc(name))return false;
#endif
    return true;
}
inline bool instancing_available() {
#ifdef _WIN32
    return gp::gl_proc("glDrawArraysInstanced")!=nullptr;
#else
    return true;
#endif
}
}
