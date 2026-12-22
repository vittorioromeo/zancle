#include "Zancle/Window/WindowBase.hpp"

// Other 1st party headers
#include "StringifyOptionalUtil.hpp"
#include "SystemUtil.hpp"
#include "Tst/Tst.hpp"
#include "WindowUtil.hpp"

#include "Zancle/Window/Event.hpp"
#include "Zancle/Window/Mouse.hpp"
#include "Zancle/Window/WindowContext.hpp"
#include "Zancle/Window/WindowHandle.hpp"
#include "Zancle/Window/WindowSettings.hpp" // IWYU pragma: keep

#include "Zancle/Chrono/Clock.hpp"
#include "Zancle/Chrono/Time.hpp"

#include "Zancle/Geometry/Priv/Vec2Base.hpp"

#include "Zancle/Vocabulary/Optional.hpp"

#include "Zancle/Trait/HasVirtualDestructor.hpp"
#include "Zancle/Trait/IsCopyAssignable.hpp"
#include "Zancle/Trait/IsCopyConstructible.hpp"
#include "Zancle/Trait/IsNothrowMoveAssignable.hpp"
#include "Zancle/Trait/IsNothrowMoveConstructible.hpp"

#ifdef ZA_TEST_SDL_EVENTS
    #include <SDL3/SDL_events.h>
    #include <SDL3/SDL_mouse.h>
    #include <SDL3/SDL_touch.h>
    #include <SDL3/SDL_video.h>
#endif


namespace
{

template <typename T>
constexpr const T& asConst(T& t) noexcept
{
    return t;
}

#ifdef ZA_TEST_SDL_EVENTS
// Next queued event of type `T`, skipping the others (e.g. from a joystick that happens to be connected)
template <typename T>
[[nodiscard]] za::Optional<T> pollEventOfType(za::WindowBase& window)
{
    while (const auto event = window.pollEvent())
        if (const auto* result = event->getIf<T>())
            return za::makeOptional<T>(*result);

    return za::nullOpt;
}
#endif

} // namespace


TEST_CASE("[Window] za::WindowBase" * tst::skip(skipDisplayTests))
{
    [[maybe_unused]] auto& windowContext = TST_CASE_SHARED(za::WindowContext::create().value());

    SECTION("Type traits")
    {
        STATIC_CHECK(!ZA_HAS_VIRTUAL_DESTRUCTOR(za::WindowBase));
        STATIC_CHECK(!ZA_IS_COPY_CONSTRUCTIBLE(za::WindowBase));
        STATIC_CHECK(!ZA_IS_COPY_ASSIGNABLE(za::WindowBase));
        STATIC_CHECK(ZA_IS_NOTHROW_MOVE_CONSTRUCTIBLE(za::WindowBase));
        STATIC_CHECK(ZA_IS_NOTHROW_MOVE_ASSIGNABLE(za::WindowBase));
    }

    SECTION("Construction")
    {
        SECTION("Mode and title constructor")
        {
            {
                const auto windowBase = za::WindowBase::create({.size{360u, 240u}, .title = ""}).value();

                CHECK(windowBase.getSize() == za::Vec2u{360, 240});
                CHECK(windowBase.getNativeHandle() != za::WindowHandle());
            }
            {
                const auto windowBase = za::WindowBase::create({.size{360u, 240u}, .title = "WindowBase Tests"}).value();

                CHECK(windowBase.getSize() == za::Vec2u{360, 240});
                CHECK(windowBase.getNativeHandle() != za::WindowHandle());
            }
        }

        SECTION("Mode, title, and style constructor")
        {
            const auto windowBase = za::WindowBase::create({.size{360u, 240u}, .title = "WindowBase Tests"}).value();

            CHECK(windowBase.getSize() == za::Vec2u{360, 240});
            CHECK(windowBase.getNativeHandle() != za::WindowHandle());
        }

        SECTION("Mode, title, style, and state constructor")
        {
            const auto windowBase = za::WindowBase::create({.size{360u, 240u}, .title = "WindowBase Tests"}).value();

            CHECK(windowBase.getSize() == za::Vec2u{360, 240});
            CHECK(windowBase.getNativeHandle() != za::WindowHandle());
        }

        SECTION("Mode, title, and state constructor")
        {
            const auto windowBase = za::WindowBase::create({.size{360u, 240u}, .title = "WindowBase Tests"}).value();

            CHECK(windowBase.getSize() == za::Vec2u{360, 240});
            CHECK(windowBase.getNativeHandle() != za::WindowHandle());
        }
    }

    SECTION("waitEvent()")
    {
        SECTION("Initialized window")
        {
            auto windowBase = za::WindowBase::create({.size{360u, 240u}, .title = "WindowBase Tests"}).value();

            constexpr auto timeout = za::milliseconds(10);

            za::Clock clock;

            const auto startTime = clock.getElapsedTime();
            const auto event     = windowBase.waitEvent(timeout);
            const auto elapsed   = clock.getElapsedTime() - startTime;

            REQUIRE(elapsed < (timeout + za::milliseconds(100)));

            // An event can also arrive at the very end of the timeout
            CHECK((event.hasValue() || elapsed > timeout));
        }
    }

    SECTION("Set/get position")
    {
        auto windowBase = za::WindowBase::create({.size{360u, 240u}, .title = "WindowBase Tests"}).value();

        windowBase.setPosition({12, 34});

        // TODO P1: unreliable, depends on window manager behavior
        // CHECK(windowBase.getPosition() == za::Vec2i{12, 34});
    }

    SECTION("Set/get size")
    {
        SECTION("Initialized window")
        {
            auto windowBase = za::WindowBase::create({.size{360u, 240u}, .title = "WindowBase Tests"}).value();

            windowBase.setSize({128, 256});
            CHECK(windowBase.getSize() == za::Vec2u{128, 256});
        }

        SECTION("Minimum size")
        {
            auto windowBase = za::WindowBase::create({.size{360u, 240u}, .title = "WindowBase Tests"}).value();

            windowBase.setMinimumSize({128u, 256u});
            windowBase.setSize({100, 100});
            CHECK(windowBase.getSize() == za::Vec2u{128, 256});
        }

        SECTION("Maximum size")
        {
            auto windowBase = za::WindowBase::create({.size{360u, 240u}, .title = "WindowBase Tests"}).value();

            windowBase.setMaximumSize({128u, 256u});
            windowBase.setSize({400, 400});
            CHECK(windowBase.getSize() == za::Vec2u{128, 256});
        }
    }

    SECTION("setMinimumSize()")
    {
        auto windowBase = za::WindowBase::create({.size{100u, 100u}, .title = "WindowBase Tests"}).value();

        windowBase.setMinimumSize({200u, 300u});
        CHECK(windowBase.getSize() == za::Vec2u{200, 300});
        windowBase.setMaximumSize({200u, 300u});
    }

    SECTION("setMinimumSize()")
    {
        auto windowBase = za::WindowBase::create({.size{400u, 400u}, .title = "WindowBase Tests"}).value();

        windowBase.setMaximumSize({200u, 300u});
        CHECK(windowBase.getSize() == za::Vec2u{200, 300});
        windowBase.setMinimumSize({200u, 300u});
    }

    // Test for compilation but do not run. This code sometimes hangs indefinitely
    // when running on the BuildBot CI pipeline. Because it contains no
    // assertions we have nothing to gain by running it anyways
    (void)[]
    {
        auto windowBase = za::WindowBase::create({.size{360u, 240u}, .title = "WindowBase Tests"}).value();

        // Should compile if user provides only a specific handler
        windowBase.pollAndHandleEvents([](za::Event::Closed) {});

        // Should compile if user provides only a catch-all
        windowBase.pollAndHandleEvents([](const auto&) {});

        // Should compile if user provides both a specific handler and a catch-all
        windowBase.pollAndHandleEvents([](za::Event::Closed) {}, [](const auto&) {});
        windowBase.pollAndHandleEvents([](const za::Event::Closed&) {}, [](const auto&) {});

        // Should compile if user provides a handler taking an event subtype by value or reference,
        // but not rvalue reference because it would never be called.
        windowBase.pollAndHandleEvents([](za::Event::Closed) {});
        windowBase.pollAndHandleEvents([](const za::Event::Closed) {});
        windowBase.pollAndHandleEvents([](za::Event::Closed&) {});
        windowBase.pollAndHandleEvents([](const za::Event::Closed&) {});

        // Should compile if user provides a move-only handler
        struct MoveOnly
        {
            MoveOnly()                = default;
            MoveOnly(const MoveOnly&) = delete;
            MoveOnly(MoveOnly&&)      = default;
        };

        windowBase.pollAndHandleEvents([p = MoveOnly{}](const za::Event::Closed&) { (void)p; });

        // Should compile if user provides a handler with deleted rvalue ref-qualified call operator
        struct LvalueOnlyHandler
        {
            void operator()(const za::Event::Closed&) &
            {
            }

            void operator()(const za::Event::Closed&) && = delete;
        };

        windowBase.pollAndHandleEvents(LvalueOnlyHandler{});

        // Should compile if user provides a reference to a handler
        auto handler = [](const za::Event::Closed&) {};
        windowBase.pollAndHandleEvents(handler);
        windowBase.pollAndHandleEvents(asConst(handler));

        // Should compile if user provides a function pointer
        windowBase.pollAndHandleEvents(+[](const za::Event::Closed&) {});
        // clang-format off
    };
    // clang-format on
}


#ifdef ZA_TEST_SDL_EVENTS
TEST_CASE("[Window] za::WindowBase (SDL events)" * tst::skip(skipDisplayTests))
{
    [[maybe_unused]] auto& windowContext = TST_CASE_SHARED(za::WindowContext::create().value());

    auto window = za::WindowBase::create({.size{200u, 100u}, .title = "WindowBase Tests", .visible = false}).value();

    const SDL_WindowID windowID = SDL_GetWindowID(window.getSDLHandle());

    // Drop the events generated by the window creation
    while (window.pollEvent().hasValue())
        ;

    SECTION("Mouse motion")
    {
        SDL_Event e{};
        e.type            = SDL_EVENT_MOUSE_MOTION;
        e.motion.windowID = windowID;
        e.motion.x        = 12.f;
        e.motion.y        = 34.f;
        CHECK(SDL_PushEvent(&e));

        const auto moved = pollEventOfType<za::Event::MouseMoved>(window);
        REQUIRE(moved.hasValue());
        CHECK(moved->position == za::Vec2i{12, 34});

        // Order of many queued events
        for (int i = 0; i < 100; ++i)
        {
            e.motion.x = static_cast<float>(i);
            CHECK(SDL_PushEvent(&e));
        }

        for (int i = 0; i < 100; ++i)
        {
            const auto queued = pollEventOfType<za::Event::MouseMoved>(window);
            REQUIRE(queued.hasValue());
            CHECK(queued->position == za::Vec2i{i, 34});
        }

        CHECK(!pollEventOfType<za::Event::MouseMoved>(window).hasValue());
    }

    SECTION("Minimum and maximum size limit user resizes")
    {
        const auto minimumSize = [](const za::WindowBase& w)
        {
            za::Vec2i result;
            CHECK(SDL_GetWindowMinimumSize(w.getSDLHandle(), &result.x, &result.y));
            return result;
        };

        const auto maximumSize = [](const za::WindowBase& w)
        {
            za::Vec2i result;
            CHECK(SDL_GetWindowMaximumSize(w.getSDLHandle(), &result.x, &result.y));
            return result;
        };

        CHECK(minimumSize(window) == za::Vec2i{});
        CHECK(maximumSize(window) == za::Vec2i{});

        window.setMinimumSize({150u, 80u});
        window.setMaximumSize({300u, 301u});
        CHECK(minimumSize(window) == za::Vec2i{150, 80});
        CHECK(maximumSize(window) == za::Vec2i{300, 301});
        CHECK(window.getSize() == za::Vec2u{200u, 100u});

        // Limit a single axis
        window.setMaximumSize({300u, static_cast<unsigned int>(-1)});
        CHECK(maximumSize(window).x == 300);
        CHECK(maximumSize(window).y > 10'000);

        window.setMinimumSize(za::nullOpt);
        window.setMaximumSize(za::nullOpt);
        CHECK(minimumSize(window) == za::Vec2i{});
        CHECK(maximumSize(window) == za::Vec2i{});

        const auto other = za::WindowBase::create({
                                                      .size{200u, 100u},
                                                      .minimumSize{{210u, 80u}},
                                                      .maximumSize{{300u, 90u}},
                                                      .visible = false,
                                                  })
                               .value();

        CHECK(minimumSize(other) == za::Vec2i{210, 80});
        CHECK(maximumSize(other) == za::Vec2i{300, 90});
        CHECK(other.getSize() == za::Vec2u{210u, 90u});
    }

    SECTION("Mouse buttons")
    {
        const auto pushButton = [&](const SDL_EventType type, const int button)
        {
            SDL_Event e{};
            e.type            = type;
            e.button.windowID = windowID;
            e.button.button   = static_cast<Uint8>(button);
            CHECK(SDL_PushEvent(&e));
        };

        // Some mice have more buttons than `za::Mouse::Button`
        pushButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_X2 + 1);
        pushButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_X2 + 1);
        pushButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_X2);
        pushButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_X2);

        const auto pressed = pollEventOfType<za::Event::MouseButtonPressed>(window);
        REQUIRE(pressed.hasValue());
        CHECK(pressed->button == za::Mouse::Button::Extra2);

        const auto released = pollEventOfType<za::Event::MouseButtonReleased>(window);
        REQUIRE(released.hasValue());
        CHECK(released->button == za::Mouse::Button::Extra2);
    }

    SECTION("Mouse wheel")
    {
        SDL_Event e{};
        e.type           = SDL_EVENT_MOUSE_WHEEL;
        e.wheel.windowID = windowID;
        e.wheel.x        = 2.f;
        e.wheel.y        = 1.f;
        e.wheel.mouse_x  = 12.f;
        e.wheel.mouse_y  = 34.f;
        CHECK(SDL_PushEvent(&e));

        const auto vertical = pollEventOfType<za::Event::MouseWheelScrolled>(window);
        REQUIRE(vertical.hasValue());
        CHECK(vertical->wheel == za::Mouse::Wheel::Vertical);
        CHECK(vertical->delta == 1.f);
        CHECK(vertical->position == za::Vec2i{12, 34});

        const auto horizontal = pollEventOfType<za::Event::MouseWheelScrolled>(window);
        REQUIRE(horizontal.hasValue());
        CHECK(horizontal->wheel == za::Mouse::Wheel::Horizontal);
        CHECK(horizontal->delta == -2.f); // SDL: positive is right, Zancle: positive is left
        CHECK(horizontal->position == za::Vec2i{12, 34});

        // A purely horizontal scroll generates no vertical event
        e.wheel.y = 0.f;
        CHECK(SDL_PushEvent(&e));

        const auto onlyHorizontal = pollEventOfType<za::Event::MouseWheelScrolled>(window);
        REQUIRE(onlyHorizontal.hasValue());
        CHECK(onlyHorizontal->wheel == za::Mouse::Wheel::Horizontal);
    }

    SECTION("Touch")
    {
        const auto pushTouchTo = [&](const SDL_WindowID target, const SDL_EventType type, const SDL_FingerID fingerID)
        {
            SDL_Event e{};
            e.type             = type;
            e.tfinger.windowID = target;
            e.tfinger.touchID  = 1;
            e.tfinger.fingerID = fingerID;
            e.tfinger.x        = 0.5f;
            e.tfinger.y        = 0.5f;
            CHECK(SDL_PushEvent(&e));
        };

        const auto pushTouch = [&](const SDL_EventType type, const SDL_FingerID fingerID)
        { pushTouchTo(windowID, type, fingerID); };

        // A canceled touch ends like any other, so its index can be used again (more fingers than there are indices)
        for (SDL_FingerID id = 1; id <= 40; ++id)
        {
            pushTouch(SDL_EVENT_FINGER_DOWN, id);
            pushTouch(id % 2 == 0 ? SDL_EVENT_FINGER_UP : SDL_EVENT_FINGER_CANCELED, id);

            const auto began = pollEventOfType<za::Event::TouchBegan>(window);
            REQUIRE(began.hasValue());
            CHECK(began->finger == 0u);
            CHECK(began->position == za::Vec2i{100, 50});

            const auto ended = pollEventOfType<za::Event::TouchEnded>(window);
            REQUIRE(ended.hasValue());
            CHECK(ended->finger == 0u);
        }

        // Each finger keeps its index
        pushTouch(SDL_EVENT_FINGER_DOWN, 7);
        pushTouch(SDL_EVENT_FINGER_DOWN, 8);
        pushTouch(SDL_EVENT_FINGER_UP, 7);
        pushTouch(SDL_EVENT_FINGER_MOTION, 8);

        const auto moved = pollEventOfType<za::Event::TouchMoved>(window);
        REQUIRE(moved.hasValue());
        CHECK(moved->finger == 1u);

        pushTouch(SDL_EVENT_FINGER_UP, 8);
        CHECK(pollEventOfType<za::Event::TouchEnded>(window).hasValue());

        // The start of this touch was not seen
        pushTouch(SDL_EVENT_FINGER_MOTION, 9);
        CHECK(!pollEventOfType<za::Event::TouchMoved>(window).hasValue());

        // A window destroyed during a touch releases the index of its own finger only
        {
            auto other = za::WindowBase::create({.size{200u, 100u}, .visible = false}).value();
            pushTouchTo(SDL_GetWindowID(other.getSDLHandle()), SDL_EVENT_FINGER_DOWN, 10);
            pushTouch(SDL_EVENT_FINGER_DOWN, 11);

            const auto began = pollEventOfType<za::Event::TouchBegan>(other);
            REQUIRE(began.hasValue());
            CHECK(began->finger == 0u);
        }

        pushTouch(SDL_EVENT_FINGER_MOTION, 11);
        pushTouch(SDL_EVENT_FINGER_DOWN, 12);

        const auto beganBefore = pollEventOfType<za::Event::TouchBegan>(window);
        REQUIRE(beganBefore.hasValue());
        CHECK(beganBefore->finger == 1u);

        const auto stillHeld = pollEventOfType<za::Event::TouchMoved>(window);
        REQUIRE(stillHeld.hasValue());
        CHECK(stillHeld->finger == 1u);

        const auto beganAfter = pollEventOfType<za::Event::TouchBegan>(window);
        REQUIRE(beganAfter.hasValue());
        CHECK(beganAfter->finger == 0u);
    }
}
#endif
