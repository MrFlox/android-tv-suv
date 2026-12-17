#pragma once
#define SDL_MAIN_HANDLED
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <SDL.h>
#include <SDL_opengl.h>
#include <string>
#include <string_view>
#include <windows.h>
#undef near
#undef far
#define glBlendColor desktopBlendColor

inline std::string_view resource(const char *name) {
  std::string key(name);
  for (char &c : key)
    if (c == '.')
      c = '_';
  auto id = FindResourceA(nullptr, key.c_str(), MAKEINTRESOURCEA(10));
  if (!id)
    return {};
  auto data = LockResource(LoadResource(nullptr, id));
  if (!data)
    return {};
  return {static_cast<const char *>(data), SizeofResource(nullptr, id)};
}

#define GL_FUNCTIONS(X)                                                        \
  X(PFNGLCREATEPROGRAMPROC, glCreateProgram)                                   \
  X(PFNGLCREATESHADERPROC, glCreateShader)                                     \
  X(PFNGLSHADERSOURCEPROC, glShaderSource)                                     \
  X(PFNGLCOMPILESHADERPROC, glCompileShader)                                   \
  X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog)                             \
  X(PFNGLATTACHSHADERPROC, glAttachShader)                                     \
  X(PFNGLDELETESHADERPROC, glDeleteShader)                                     \
  X(PFNGLBINDATTRIBLOCATIONPROC, glBindAttribLocation)                         \
  X(PFNGLLINKPROGRAMPROC, glLinkProgram)                                       \
  X(PFNGLGETPROGRAMIVPROC, glGetProgramiv)                                     \
  X(PFNGLUSEPROGRAMPROC, glUseProgram)                                         \
  X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation)                         \
  X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray)               \
  X(PFNGLBINDBUFFERPROC, glBindBuffer)                                         \
  X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer)                       \
  X(PFNGLUNIFORM1IPROC, glUniform1i)                                           \
  X(PFNGLUNIFORM4FPROC, glUniform4f)                                           \
  X(PFNGLUNIFORM3FPROC, glUniform3f)                                           \
  X(PFNGLUNIFORM1FPROC, glUniform1f)                                           \
  X(PFNGLDISABLEVERTEXATTRIBARRAYPROC, glDisableVertexAttribArray)             \
  X(PFNGLVERTEXATTRIB3FPROC, glVertexAttrib3f)                                 \
  X(PFNGLBLENDCOLORPROC, glBlendColor)                                         \
  X(PFNGLGENBUFFERSPROC, glGenBuffers)                                         \
  X(PFNGLBUFFERDATAPROC, glBufferData)
#define DECLARE_GL(type, name) inline type name;
GL_FUNCTIONS(DECLARE_GL)
inline bool loadGL() {
#define LOAD_GL(type, name)                                                    \
  if (!(name = reinterpret_cast<type>(SDL_GL_GetProcAddress(#name))))          \
    return false;
  GL_FUNCTIONS(LOAD_GL)
  return true;
}
#undef LOAD_GL
#undef DECLARE_GL
#undef GL_FUNCTIONS
