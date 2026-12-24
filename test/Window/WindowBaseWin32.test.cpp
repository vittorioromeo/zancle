#include "Zancle/Config.hpp" // IWYU pragma: keep

#ifdef ZA_SYSTEM_WINDOWS

    #include "SystemUtil.hpp"
    #include "Tst/Tst.hpp"
    #include "WindowUtil.hpp"

    #include "Zancle/Window/Event.hpp"
    #include "Zancle/Window/VideoMode.hpp"
    #include "Zancle/Window/VideoModeUtils.hpp"
    #include "Zancle/Window/WindowBase.hpp"
    #include "Zancle/Window/WindowContext.hpp"
    #include "Zancle/Window/WindowHandle.hpp"
    #include "Zancle/Window/WindowSettings.hpp"

    #include "Zancle/Vocabulary/Optional.hpp"

    #include "Zancle/Base/Assert.hpp"
    #include "Zancle/Base/WindowsHeader.hpp" // IWYU pragma: keep

    #ifdef ZA_TEST_SDL_EVENTS
        #include <SDL3/SDL_events.h>
        #include <SDL3/SDL_video.h>
    #endif


namespace
{
class NativeWindow
{
public:
    NativeWindow()
    {
        m_classInfo.lpfnWndProc   = wndProc;
        m_classInfo.hInstance     = GetModuleHandleW(nullptr);
        m_classInfo.lpszClassName = L"zancle_WindowBaseTests";

        m_winClassId = RegisterClassW(&m_classInfo);
        ZA_ASSERT(m_winClassId);

        // Create the window already visible. The SDL-backed WindowBase wraps a
        // borrowed handle without altering its visibility, so the test exercises
        // takeover of an already-shown window.
        m_handle = CreateWindowW(reinterpret_cast<LPWSTR>(static_cast<ULONG_PTR>(m_winClassId)),
                                 L"WindowBase Tests",
                                 WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                 CW_USEDEFAULT,
                                 CW_USEDEFAULT,
                                 640,
                                 480,
                                 nullptr,
                                 nullptr,
                                 m_classInfo.hInstance,
                                 nullptr);
        ZA_ASSERT(m_handle);
    }

    ~NativeWindow()
    {
        DestroyWindow(m_handle);
        UnregisterClassW(m_classInfo.lpszClassName, m_classInfo.hInstance);
    }

    [[nodiscard]] HWND getHandle() const
    {
        return m_handle;
    }

private:
    static LRESULT WINAPI wndProc(HWND handle, UINT message, WPARAM wParam, LPARAM lParam)
    {
        if (message == WM_CLOSE)
        {
            PostQuitMessage(0);
            return 0;
        }
        return DefWindowProcW(handle, message, wParam, lParam);
    }

    WNDCLASSW m_classInfo{};
    ATOM      m_winClassId{};
    HWND      m_handle{};
};
} // namespace

TEST_CASE("[Window] za::WindowBase (Win32) hidden borderless window of the size of the desktop" * tst::skip(skipDisplayTests))
{
    [[maybe_unused]] auto& windowContext = TST_CASE_SHARED(za::WindowContext::create().value());

    const auto windowBase = za::WindowBase::create(
                                {
                                    .size        = za::VideoModeUtils::getDesktopMode().size,
                                    .resizable   = false,
                                    .closable    = false,
                                    .hasTitlebar = false,
                                    .visible     = false,
                                })
                                .value();

    CHECK(!IsWindowVisible(static_cast<HWND>(windowBase.getNativeHandle())));
}

TEST_CASE("[Window] za::WindowBase (Win32)" * tst::skip(skipDisplayTests))
{
    [[maybe_unused]] auto& windowContext = TST_CASE_SHARED(za::WindowContext::create().value());

    za::Optional<NativeWindow>   nativeWindow(za::inPlace);
    za::Optional<za::WindowBase> windowBase;

    const HWND handle          = nativeWindow->getHandle();
    const auto originalWndProc = GetWindowLongPtrW(handle, GWLP_WNDPROC);

    SECTION("WindowHandle constructor")
    {
        windowBase = za::WindowBase::create(handle);
        CHECK(windowBase.hasValue());
    }

    RECT rect{};
    GetClientRect(handle, &rect);
    CHECK(windowBase->getSize() == za::Vec2(rect.right - rect.left, rect.bottom - rect.top).toVec2u());
    CHECK(windowBase->getNativeHandle() == handle);

    CHECK(IsWindow(handle));

    windowBase.reset();
    CHECK(IsWindow(handle)); // The window is not destroyed.
    CHECK(GetWindowLongPtrW(handle, GWLP_WNDPROC) == originalWndProc);

    #ifndef ZA_TEST_MESA3D // Mesa does not let the pixel format of a window be set twice, not even to the same one
    // The same handle can be wrapped again
    windowBase = za::WindowBase::create(handle);
    CHECK(windowBase.hasValue());

    windowBase.reset();
    CHECK(GetWindowLongPtrW(handle, GWLP_WNDPROC) == originalWndProc);
    #endif

    nativeWindow.reset();
    CHECK(!IsWindow(handle)); // Now it is gone
}

    #ifdef ZA_TEST_SDL_EVENTS
TEST_CASE("[Window] za::WindowBase (Win32) created from a handle repeats held keys by default")
{
    [[maybe_unused]] auto& windowContext = TST_CASE_SHARED(za::WindowContext::create().value());

    const NativeWindow nativeWindow;
    auto               windowBase = za::WindowBase::create(nativeWindow.getHandle()).value();

    SDL_Event e{};
    e.type         = SDL_EVENT_KEY_DOWN;
    e.key.windowID = SDL_GetWindowID(windowBase.getSDLHandle());
    e.key.key      = SDLK_F24;
    e.key.repeat   = true;
    CHECK(SDL_PushEvent(&e));

    const auto countKeyPresses = [&]
    {
        int result = 0;

        while (const auto event = windowBase.pollEvent())
            if (const auto* keyPressed = event->getIf<za::Event::KeyPressed>())
                result += keyPressed->code == za::Keyboard::Key::F24;

        return result;
    };

    CHECK(countKeyPresses() == 1);

    windowBase.setKeyRepeatEnabled(false);
    CHECK(SDL_PushEvent(&e));
    CHECK(countKeyPresses() == 0);
}
    #endif

#endif
