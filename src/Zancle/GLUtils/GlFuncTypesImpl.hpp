#pragma once
// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Config.hpp" // IWYU pragma: keep

#include "Zancle/GLUtils/Glad.hpp"


////////////////////////////////////////////////////////////
#if defined(ZA_SYSTEM_WINDOWS)

using glGetErrorFuncType    = GLenum(GLAPIENTRY*)();
using glGetIntegervFuncType = void(GLAPIENTRY*)(GLenum, GLint*);
using glGetStringFuncType   = const GLubyte*(GLAPIENTRY*)(GLenum);
using glGetStringiFuncType  = const GLubyte*(GLAPIENTRY*)(GLenum, GLuint);

#else

using glGetErrorFuncType    = GLenum (*)();
using glGetIntegervFuncType = void (*)(GLenum, GLint*);
using glGetStringFuncType   = const GLubyte* (*)(GLenum);
using glGetStringiFuncType  = const GLubyte* (*)(GLenum, GLuint);

#endif
