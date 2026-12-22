// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/GLUtils/GLDebugCallback.hpp"

#include "Zancle/Config.hpp" // IWYU pragma: keep

#include "Zancle/GLUtils/GLCheck.hpp"
#include "Zancle/GLUtils/Glad.hpp"

#include "Zancle/Err/Err.hpp"

#include "Zancle/String/StringView.hpp"


namespace
{
////////////////////////////////////////////////////////////
[[maybe_unused]] void GLAPIENTRY debugGLMessageCallback(
    GLenum       source,
    GLenum       type,
    unsigned int id,
    GLenum       severity,
    GLsizei /* length */,
    const char* message,
    const void* /* userParam */)
{
    // ignore non-significant error/warning codes
    if (id == 131'169 || id == 131'185 || id == 131'218 || id == 131'204 || id == 1 || id == 2)
        return;

    const auto sourceStr = [&]() -> za::StringView
    {
        // clang-format off
        switch (source)
        {
            case GL_DEBUG_SOURCE_API:             return "API";
            case GL_DEBUG_SOURCE_WINDOW_SYSTEM:   return "Window System";
            case GL_DEBUG_SOURCE_SHADER_COMPILER: return "Shader Compiler";
            case GL_DEBUG_SOURCE_THIRD_PARTY:     return "Third Party";
            case GL_DEBUG_SOURCE_APPLICATION:     return "Application";
            case GL_DEBUG_SOURCE_OTHER:           return "Other";
        }
        // clang-format on
        return "";
    }();

    const auto typeStr = [&]() -> za::StringView
    {
        // clang-format off
        switch (type)
        {
            case GL_DEBUG_TYPE_ERROR:               return "Error";
            case GL_DEBUG_TYPE_DEPRECATED_BEHAVIOR: return "Deprecated Behaviour";
            case GL_DEBUG_TYPE_UNDEFINED_BEHAVIOR:  return "Undefined Behaviour";
            case GL_DEBUG_TYPE_PORTABILITY:         return "Portability";
            case GL_DEBUG_TYPE_PERFORMANCE:         return "Performance";
            case GL_DEBUG_TYPE_MARKER:              return "Marker";
            case GL_DEBUG_TYPE_PUSH_GROUP:          return "Push Group";
            case GL_DEBUG_TYPE_POP_GROUP:           return "Pop Group";
            case GL_DEBUG_TYPE_OTHER:               return "Other";
        }
        // clang-format on
        return "";
    }();

    const auto severityStr = [&]() -> za::StringView
    {
        // clang-format off
        switch (severity)
        {
            case GL_DEBUG_SEVERITY_HIGH:         return "High";
            case GL_DEBUG_SEVERITY_MEDIUM:       return "Medium";
            case GL_DEBUG_SEVERITY_LOW:          return "Low";
            case GL_DEBUG_SEVERITY_NOTIFICATION: return "Notification";
        }
        // clang-format on
        return "";
    }();

    za::priv::errMsg("---------------\nDebug message ({}): {}\nSource: {}\nType: {}\nSeverity: {}",
                     id,
                     message,
                     sourceStr,
                     typeStr,
                     severityStr);
}

} // namespace


namespace za::priv
{
////////////////////////////////////////////////////////////
void setupGLDebugCallback()
{
#ifndef ZA_SYSTEM_EMSCRIPTEN // TODO P1: revisit this ifdef
    #ifdef ZA_OPENGL_ES      // optional before OpenGL ES 3.2
    if (glDebugMessageCallbackKHR == nullptr)
    {
        errMsg("No OpenGL debug output: the driver does not support `GL_KHR_debug`");
        return;
    }
    #endif

    glCheck(glEnable(GL_DEBUG_OUTPUT));
    if (glGetError() != 0u)
        errMsg("Failed to enable OpenGL debug output");

    glCheck(glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS));
    if (glGetError() != 0u)
        errMsg("Failed to enable OpenGL synchronous debug output");

    #ifdef ZA_OPENGL_ES // the name without suffix does not work before OpenGL ES 3.2
    glCheck(glDebugMessageCallbackKHR(debugGLMessageCallback, nullptr));
    #else
    glCheck(glDebugMessageCallback(debugGLMessageCallback, nullptr));
    #endif
    if (glGetError() != 0u)
        errMsg("Failed to setup OpenGL debug output callback");
#endif
}

} // namespace za::priv
