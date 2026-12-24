#include "Tst/Tst.hpp"
#include "WindowUtil.hpp"

#include "Zancle/Window/Vulkan.hpp"

#include "Zancle/Window/WindowContext.hpp"

#include "Zancle/Vocabulary/Optional.hpp"

#ifdef ZA_TEST_SDL_EVENTS
    #include <SDL3/SDL_video.h>
    #include <SDL3/SDL_vulkan.h>
#endif


#ifdef ZA_TEST_SDL_EVENTS
TEST_CASE("[Window] za::Vulkan is only available while a window context exists" * tst::skip(skipDisplayTests))
{
    CHECK(!za::Vulkan::isAvailable());

    for (int i = 0; i < 2; ++i)
    {
        {
            auto windowContext = za::WindowContext::create().value();

            const bool systemHasVulkan = SDL_Vulkan_LoadLibrary(nullptr);
            if (systemHasVulkan)
                SDL_Vulkan_UnloadLibrary();

            // SDL loads the library for its own Vulkan window, and drops that reference with the window
            SDL_Window* const sdlWindow = SDL_CreateWindow("", 100, 100, SDL_WINDOW_HIDDEN | SDL_WINDOW_VULKAN);

            CHECK(za::Vulkan::isAvailable() == systemHasVulkan);
            CHECK((za::Vulkan::getFunction("vkCreateInstance", {}) != nullptr) == systemHasVulkan);

            SDL_DestroyWindow(sdlWindow);
            CHECK((SDL_Vulkan_GetVkGetInstanceProcAddr() != nullptr) == systemHasVulkan);
        }

        CHECK(!za::Vulkan::isAvailable());
        CHECK(za::Vulkan::getGraphicsRequiredInstanceExtensions().empty());
    }
}
#endif


TEST_CASE("[Window] za::Vulkan" * tst::skip(skipDisplayTests))
{
    [[maybe_unused]] auto& windowContext = TST_CASE_SHARED(za::WindowContext::create().value());

    SECTION("getFunction()")
    {
        CHECK(za::Vulkan::getFunction("", {}) == nullptr);
        CHECK(za::Vulkan::getFunction(" ", {}) == nullptr);
        CHECK(za::Vulkan::getFunction("a string that will never resolve to a Vulkan function", {}) == nullptr);

        if (za::Vulkan::isAvailable())
        {
            CHECK(za::Vulkan::getFunction("vkCreateInstance", {}) != nullptr);
        }
    }

    SECTION("getGraphicsRequiredInstanceExtensions()")
    {
        // If Vulkan is not available this function may or may not return a non-empty vector
        // If Vulkan is available then it will always return a non-empty vector
        if (za::Vulkan::isAvailable())
        {
            CHECK(!za::Vulkan::getGraphicsRequiredInstanceExtensions().empty());
        }
    }
}
