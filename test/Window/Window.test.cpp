#include "Zancle/Window/Window.hpp"

#include "Zancle/Window/WindowContext.hpp"
#include "Zancle/Window/WindowHandle.hpp"
#include "Zancle/Window/WindowSettings.hpp"

#include "Zancle/Geometry/Priv/Vec2Base.hpp"

// Other 1st party headers
#include "SystemUtil.hpp"
#include "Tst/Tst.hpp"
#include "WindowUtil.hpp"

#include "Zancle/Vocabulary/Optional.hpp"

#include "Zancle/Trait/HasVirtualDestructor.hpp"
#include "Zancle/Trait/IsCopyAssignable.hpp"
#include "Zancle/Trait/IsCopyConstructible.hpp"
#include "Zancle/Trait/IsNothrowMoveAssignable.hpp"
#include "Zancle/Trait/IsNothrowMoveConstructible.hpp"

#if defined(ZA_SYSTEM_LINUX_OR_BSD) && defined(ZA_TEST_SDL_EVENTS)
    #include <SDL3/SDL_video.h>
#endif


TEST_CASE("[Window] za::Window" * tst::skip(skipDisplayTests))
{
    [[maybe_unused]] auto& windowContext = TST_CASE_SHARED(za::WindowContext::create().value());

    SECTION("Type traits")
    {
        STATIC_CHECK(!ZA_HAS_VIRTUAL_DESTRUCTOR(za::Window));
        STATIC_CHECK(!ZA_IS_COPY_CONSTRUCTIBLE(za::Window));
        STATIC_CHECK(!ZA_IS_COPY_ASSIGNABLE(za::Window));
        STATIC_CHECK(ZA_IS_NOTHROW_MOVE_CONSTRUCTIBLE(za::Window));
        STATIC_CHECK(ZA_IS_NOTHROW_MOVE_ASSIGNABLE(za::Window));
    }

    SECTION("Construction")
    {
        SECTION("Mode and title constructor")
        {
            const auto window = za::Window::create({.size{360u, 240u}, .title = "Window Tests"}).value();

            CHECK(window.getSize() == za::Vec2u{360, 240});
            CHECK(window.getNativeHandle() != za::WindowHandle());
            CHECK(window.getSettings().attributeFlags == za::ContextSettings{}.attributeFlags);
        }

        SECTION("Mode, title, and style constructor")
        {
            const auto window = za::Window::create({.size{360u, 240u}, .title = "Window Tests"}).value();

            CHECK(window.getSize() == za::Vec2u{360, 240});
            CHECK(window.getNativeHandle() != za::WindowHandle());
            CHECK(window.getSettings().attributeFlags == za::ContextSettings{}.attributeFlags);
        }

        SECTION("Mode, title, style, and state constructor")
        {
            const auto window = za::Window::create({.size{360u, 240u}, .title = "Window Tests"}).value();

            CHECK(window.getSize() == za::Vec2u{360, 240});
            CHECK(window.getNativeHandle() != za::WindowHandle());
            CHECK(window.getSettings().attributeFlags == za::ContextSettings{}.attributeFlags);
        }

        SECTION("Mode, title, style, state, and context settings constructor")
        {
            const auto window = za::Window::create({.size{360u, 240u},
                                                    .title = "Window Tests",
                                                    .contextSettings{.depthBits = 1, .stencilBits = 1}})
                                    .value();

            CHECK(window.getSize() == za::Vec2u{360, 240});
            CHECK(window.getNativeHandle() != za::WindowHandle());
            CHECK(window.getSettings().depthBits >= 1);
            CHECK(window.getSettings().stencilBits >= 1);
        }

        SECTION("Mode, title, and state")
        {
            const auto window = za::Window::create({.size{360u, 240u}, .title = "Window Tests"}).value();

            CHECK(window.getSize() == za::Vec2u{360, 240});
            CHECK(window.getNativeHandle() != za::WindowHandle());
            CHECK(window.getSettings().attributeFlags == za::ContextSettings{}.attributeFlags);
        }

        SECTION("Mode, title, state, and context settings constructor")
        {
            const auto window = za::Window::create({.size{360u, 240u},
                                                    .title = "Window Tests",
                                                    .contextSettings{.depthBits = 1, .stencilBits = 1}})
                                    .value();

            CHECK(window.getSize() == za::Vec2u{360, 240});
            CHECK(window.getNativeHandle() != za::WindowHandle());
            CHECK(window.getSettings().depthBits >= 1);
            CHECK(window.getSettings().stencilBits >= 1);
        }
    }

#if defined(ZA_SYSTEM_LINUX_OR_BSD) && defined(ZA_TEST_SDL_EVENTS)
    SECTION("Handle constructor (X11)")
    {
        // Stands for a window of another toolkit
        SDL_Window* const native = SDL_CreateWindow("", 120, 90, SDL_WINDOW_HIDDEN);
        REQUIRE(native != nullptr);

        const Sint64 handle = SDL_GetNumberProperty(SDL_GetWindowProperties(native), SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);

        if (handle != 0) // `0` with the Wayland driver
        {
            auto window = za::Window::create(static_cast<za::WindowHandle>(handle)).value();
            CHECK(window.getSize() == za::Vec2u{120, 90});
            CHECK(window.setActive(true));
            window.display();
        }

        SDL_DestroyWindow(native);
    }
#endif

// Creating multiple windows in Emscripten is not supported
#ifndef ZA_SYSTEM_EMSCRIPTEN
    SECTION("Multiple windows display orderings")
    {
        auto window      = za::Window::create({.size{256u, 256u}, .title = "A"}).value();
        auto childWindow = za::Window::create(za::WindowSettings{.size{256u, 256u}, .title = "B"});

        // Variant 1: parent display, child reset, parent display
        window.display();
        childWindow->display();
        window.display();
        childWindow->display();
        window.display();
        childWindow.reset();
        window.display();
    }
#endif
}
