#include "GLFuncs.h"
#ifndef TW_GL_NO_LOADER
#include "../../Platform/Platform.h"
#include <cstdio>

namespace tw {
#define TW_GL_DEFINE(type, name) type p_##name = nullptr;
TW_GL_FUNCS(TW_GL_DEFINE)
#undef TW_GL_DEFINE

bool loadGLFunctions(Platform* p) {
    bool ok = true;
#define TW_GL_LOAD(type, name)                                                  \
    p_##name = reinterpret_cast<type>(p->glGetProc(#name));                     \
    if (!p_##name) { std::fprintf(stderr, "Missing GL function: %s\n", #name); ok = false; }
    TW_GL_FUNCS(TW_GL_LOAD)
#undef TW_GL_LOAD
    return ok;
}
}  // namespace tw
#endif
