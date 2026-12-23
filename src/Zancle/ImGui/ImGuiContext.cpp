// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/ImGui/ImGuiContext.hpp"

#include "Zancle/Graphics/Color.hpp"
#include "Zancle/Graphics/GraphicsContext.hpp"
#include "Zancle/Graphics/RenderTarget.hpp"
#include "Zancle/Graphics/RenderTexture.hpp"
#include "Zancle/Graphics/RenderWindow.hpp"
#include "Zancle/Graphics/Sprite.hpp"
#include "Zancle/Graphics/Texture.hpp"

#include "Zancle/ImGui/Backend.hpp"
#include "Zancle/ImGui/IncludeImGui.hpp"
#include "Zancle/ImGui/IncludeImGuiInternal.hpp"

#include "Zancle/Window/Clipboard.hpp"
#include "Zancle/Window/Cursor.hpp"
#include "Zancle/Window/Event.hpp"
#include "Zancle/Window/Joystick.hpp"
#include "Zancle/Window/Keyboard.hpp"
#include "Zancle/Window/Mouse.hpp"
#include "Zancle/Window/Window.hpp"

#include "Zancle/Geometry/Priv/Vec2Base.hpp"
#include "Zancle/Geometry/Rect2.hpp"

#include "Zancle/Err/Err.hpp"

#include "Zancle/String/Utf8String.hpp"

#include "Zancle/Container/Array.hpp"

#include "Zancle/Chrono/Time.hpp"

#include "Zancle/Math/Fabs.hpp"

#include "Zancle/Vocabulary/Optional.hpp"
#include "Zancle/Vocabulary/UniquePtr.hpp"

#include "Zancle/Base/Abort.hpp"
#include "Zancle/Base/Assert.hpp"
#include "Zancle/Base/Memcpy.hpp"
#include "Zancle/Base/SizeT.hpp"

#if defined(__APPLE__)
    #pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif

// TODO P0: cleanup and rename funcs, etc

static_assert(sizeof(unsigned int) <= sizeof(ImTextureID), "ImTextureID is not large enough to fit unsigned int.");

namespace za
{

namespace
{
////////////////////////////////////////////////////////////
[[nodiscard, gnu::always_inline, gnu::const]] inline constexpr ImColor toImColor(const Color c)
{
    return {static_cast<int>(c.r), static_cast<int>(c.g), static_cast<int>(c.b), static_cast<int>(c.a)};
}


////////////////////////////////////////////////////////////
[[nodiscard, gnu::always_inline, gnu::const]] inline constexpr ImVec2 toImVec2(const Vec2f v)
{
    return {v.x, v.y};
}


////////////////////////////////////////////////////////////
[[nodiscard, gnu::always_inline, gnu::const]] inline constexpr Vec2f toSfVec2f(const ImVec2 v)
{
    return {v.x, v.y};
}


////////////////////////////////////////////////////////////
[[nodiscard, gnu::always_inline]] inline ImVec2 getTopLeftAbsolute(const Rect2f& rect)
{
    return toImVec2(toSfVec2f(::ImGui::GetCursorScreenPos()) + rect.position);
}


////////////////////////////////////////////////////////////
[[nodiscard, gnu::always_inline]] inline ImVec2 getDownRightAbsolute(const Rect2f& rect)
{
    return toImVec2(toSfVec2f(::ImGui::GetCursorScreenPos()) + rect.position + rect.size);
}


////////////////////////////////////////////////////////////
[[nodiscard, gnu::const]] constexpr ImGuiKey keycodeToImGuiKey(const Keyboard::Key code)
{
    // clang-format off
    switch (code)
    {
        case Keyboard::Key::Tab:        return ImGuiKey_Tab;
        case Keyboard::Key::Left:       return ImGuiKey_LeftArrow;
        case Keyboard::Key::Right:      return ImGuiKey_RightArrow;
        case Keyboard::Key::Up:         return ImGuiKey_UpArrow;
        case Keyboard::Key::Down:       return ImGuiKey_DownArrow;
        case Keyboard::Key::PageUp:     return ImGuiKey_PageUp;
        case Keyboard::Key::PageDown:   return ImGuiKey_PageDown;
        case Keyboard::Key::Home:       return ImGuiKey_Home;
        case Keyboard::Key::End:        return ImGuiKey_End;
        case Keyboard::Key::Insert:     return ImGuiKey_Insert;
        case Keyboard::Key::Delete:     return ImGuiKey_Delete;
        case Keyboard::Key::Backspace:  return ImGuiKey_Backspace;
        case Keyboard::Key::Space:      return ImGuiKey_Space;
        case Keyboard::Key::Enter:      return ImGuiKey_Enter;
        case Keyboard::Key::Escape:     return ImGuiKey_Escape;
        case Keyboard::Key::Apostrophe: return ImGuiKey_Apostrophe;
        case Keyboard::Key::Comma:      return ImGuiKey_Comma;
        case Keyboard::Key::Hyphen:     return ImGuiKey_Minus;
        case Keyboard::Key::Period:     return ImGuiKey_Period;
        case Keyboard::Key::Slash:      return ImGuiKey_Slash;
        case Keyboard::Key::Semicolon:  return ImGuiKey_Semicolon;
        case Keyboard::Key::Equal:      return ImGuiKey_Equal;
        case Keyboard::Key::LBracket:   return ImGuiKey_LeftBracket;
        case Keyboard::Key::Backslash:  return ImGuiKey_Backslash;
        case Keyboard::Key::RBracket:   return ImGuiKey_RightBracket;
        case Keyboard::Key::Grave:      return ImGuiKey_GraveAccent;
        case Keyboard::Key::CapsLock:   return ImGuiKey_CapsLock;
        case Keyboard::Key::ScrollLock: return ImGuiKey_ScrollLock;
        case Keyboard::Key::NumLock:    return ImGuiKey_NumLock;
        case Keyboard::Key::PrintScreen: return ImGuiKey_PrintScreen;
        case Keyboard::Key::Pause:      return ImGuiKey_Pause;
        case Keyboard::Key::Numpad0:    return ImGuiKey_Keypad0;
        case Keyboard::Key::Numpad1:    return ImGuiKey_Keypad1;
        case Keyboard::Key::Numpad2:    return ImGuiKey_Keypad2;
        case Keyboard::Key::Numpad3:    return ImGuiKey_Keypad3;
        case Keyboard::Key::Numpad4:    return ImGuiKey_Keypad4;
        case Keyboard::Key::Numpad5:    return ImGuiKey_Keypad5;
        case Keyboard::Key::Numpad6:    return ImGuiKey_Keypad6;
        case Keyboard::Key::Numpad7:    return ImGuiKey_Keypad7;
        case Keyboard::Key::Numpad8:    return ImGuiKey_Keypad8;
        case Keyboard::Key::Numpad9:    return ImGuiKey_Keypad9;
        case Keyboard::Key::NumpadPeriod: return ImGuiKey_KeypadDecimal;
        case Keyboard::Key::Divide:     return ImGuiKey_KeypadDivide;
        case Keyboard::Key::Multiply:   return ImGuiKey_KeypadMultiply;
        case Keyboard::Key::Subtract:   return ImGuiKey_KeypadSubtract;
        case Keyboard::Key::Add:        return ImGuiKey_KeypadAdd;
        case Keyboard::Key::NumpadEnter: return ImGuiKey_KeypadEnter;
        case Keyboard::Key::NumpadEqual: return ImGuiKey_KeypadEqual;
        case Keyboard::Key::LControl:   return ImGuiKey_LeftCtrl;
        case Keyboard::Key::LShift:     return ImGuiKey_LeftShift;
        case Keyboard::Key::LAlt:       return ImGuiKey_LeftAlt;
        case Keyboard::Key::LSystem:    return ImGuiKey_LeftSuper;
        case Keyboard::Key::RControl:   return ImGuiKey_RightCtrl;
        case Keyboard::Key::RShift:     return ImGuiKey_RightShift;
        case Keyboard::Key::RAlt:       return ImGuiKey_RightAlt;
        case Keyboard::Key::RSystem:    return ImGuiKey_RightSuper;
        case Keyboard::Key::Menu:       return ImGuiKey_Menu;
        case Keyboard::Key::Application: return ImGuiKey_Menu;
        case Keyboard::Key::Num0:       return ImGuiKey_0;
        case Keyboard::Key::Num1:       return ImGuiKey_1;
        case Keyboard::Key::Num2:       return ImGuiKey_2;
        case Keyboard::Key::Num3:       return ImGuiKey_3;
        case Keyboard::Key::Num4:       return ImGuiKey_4;
        case Keyboard::Key::Num5:       return ImGuiKey_5;
        case Keyboard::Key::Num6:       return ImGuiKey_6;
        case Keyboard::Key::Num7:       return ImGuiKey_7;
        case Keyboard::Key::Num8:       return ImGuiKey_8;
        case Keyboard::Key::Num9:       return ImGuiKey_9;
        case Keyboard::Key::A:          return ImGuiKey_A;
        case Keyboard::Key::B:          return ImGuiKey_B;
        case Keyboard::Key::C:          return ImGuiKey_C;
        case Keyboard::Key::D:          return ImGuiKey_D;
        case Keyboard::Key::E:          return ImGuiKey_E;
        case Keyboard::Key::F:          return ImGuiKey_F;
        case Keyboard::Key::G:          return ImGuiKey_G;
        case Keyboard::Key::H:          return ImGuiKey_H;
        case Keyboard::Key::I:          return ImGuiKey_I;
        case Keyboard::Key::J:          return ImGuiKey_J;
        case Keyboard::Key::K:          return ImGuiKey_K;
        case Keyboard::Key::L:          return ImGuiKey_L;
        case Keyboard::Key::M:          return ImGuiKey_M;
        case Keyboard::Key::N:          return ImGuiKey_N;
        case Keyboard::Key::O:          return ImGuiKey_O;
        case Keyboard::Key::P:          return ImGuiKey_P;
        case Keyboard::Key::Q:          return ImGuiKey_Q;
        case Keyboard::Key::R:          return ImGuiKey_R;
        case Keyboard::Key::S:          return ImGuiKey_S;
        case Keyboard::Key::T:          return ImGuiKey_T;
        case Keyboard::Key::U:          return ImGuiKey_U;
        case Keyboard::Key::V:          return ImGuiKey_V;
        case Keyboard::Key::W:          return ImGuiKey_W;
        case Keyboard::Key::X:          return ImGuiKey_X;
        case Keyboard::Key::Y:          return ImGuiKey_Y;
        case Keyboard::Key::Z:          return ImGuiKey_Z;
        case Keyboard::Key::F1:         return ImGuiKey_F1;
        case Keyboard::Key::F2:         return ImGuiKey_F2;
        case Keyboard::Key::F3:         return ImGuiKey_F3;
        case Keyboard::Key::F4:         return ImGuiKey_F4;
        case Keyboard::Key::F5:         return ImGuiKey_F5;
        case Keyboard::Key::F6:         return ImGuiKey_F6;
        case Keyboard::Key::F7:         return ImGuiKey_F7;
        case Keyboard::Key::F8:         return ImGuiKey_F8;
        case Keyboard::Key::F9:         return ImGuiKey_F9;
        case Keyboard::Key::F10:        return ImGuiKey_F10;
        case Keyboard::Key::F11:        return ImGuiKey_F11;
        case Keyboard::Key::F12:        return ImGuiKey_F12;
        case Keyboard::Key::F13:        return ImGuiKey_F13;
        case Keyboard::Key::F14:        return ImGuiKey_F14;
        case Keyboard::Key::F15:        return ImGuiKey_F15;
        case Keyboard::Key::F16:        return ImGuiKey_F16;
        case Keyboard::Key::F17:        return ImGuiKey_F17;
        case Keyboard::Key::F18:        return ImGuiKey_F18;
        case Keyboard::Key::F19:        return ImGuiKey_F19;
        case Keyboard::Key::F20:        return ImGuiKey_F20;
        case Keyboard::Key::F21:        return ImGuiKey_F21;
        case Keyboard::Key::F22:        return ImGuiKey_F22;
        case Keyboard::Key::F23:        return ImGuiKey_F23;
        case Keyboard::Key::F24:        return ImGuiKey_F24;
        default:
            break;
    }
    // clang-format on

    return ImGuiKey_None;
}


////////////////////////////////////////////////////////////
[[nodiscard]] ImTextureID convertGLTextureHandleToImTextureID(const unsigned int glTextureHandle)
{
    ImTextureID textureID{};
    ZA_MEMCPY(&textureID, &glTextureHandle, sizeof(unsigned int));
    return textureID;
}


////////////////////////////////////////////////////////////
struct [[nodiscard]] StickInfo
{
    Joystick::Axis xAxis{Joystick::Axis::X};
    Joystick::Axis yAxis{Joystick::Axis::Y};

    bool xInverted{false};
    bool yInverted{false};

    float threshold{15};
};


////////////////////////////////////////////////////////////
struct [[nodiscard]] TriggerInfo
{
    Joystick::Axis axis{Joystick::Axis::Z};
    float          threshold{0};
};


////////////////////////////////////////////////////////////
constexpr unsigned int nullJoystickId = Joystick::MaxCount;


////////////////////////////////////////////////////////////
[[nodiscard]] unsigned int getConnectedJoystickId()
{
    for (unsigned int i = 0; i < static_cast<unsigned int>(Joystick::MaxCount); ++i)
        if (Joystick::query(i).hasValue())
            return i;

    return nullJoystickId;
}

} // namespace


////////////////////////////////////////////////////////////
struct [[nodiscard]] ImGuiContext::Impl
{
    ::ImGuiContext* imContext;

    bool windowHasFocus{false};

    unsigned int mouseButtonsDown{0u}; //!< Bit mask, as `io.MouseDown` does not know about the events of this frame yet

    ImGuiMouseCursor lastCursor{ImGuiMouseCursor_COUNT};

    unsigned int joystickId;
    ImGuiKey     joystickMapping[Joystick::ButtonCount]{ImGuiKey_None};
    StickInfo    dPadInfo;
    StickInfo    lStickInfo;
    StickInfo    rStickInfo;
    TriggerInfo  lTriggerInfo;
    TriggerInfo  rTriggerInfo;

    za::Array<za::Optional<Cursor>, ImGuiMouseCursor_COUNT> mouseCursors;

    bool wantTextInput{false};

    ImFontAtlas* drivenCallerAtlas; //!< Atlas owned by the caller and driven by this context, if any

    ////////////////////////////////////////////////////////////
    using SetClipboardTextFn = void (*)(void*, const char*);
    using GetClipboardTextFn = const char* (*)(void*);

    ////////////////////////////////////////////////////////////
    [[nodiscard]] explicit Impl(const bool               loadDefaultFont,
                                ImFontAtlas* const       sharedFontAtlas,
                                const bool               claimSharedAtlasOwnership,
                                const SetClipboardTextFn setClipboardTextFn,
                                const GetClipboardTextFn getClipboardTextFn) :
        imContext{::ImGui::CreateContext(sharedFontAtlas)},
        joystickId{getConnectedJoystickId()},
        drivenCallerAtlas{claimSharedAtlasOwnership ? sharedFontAtlas : nullptr}
    {
        // `CreateContext` only makes the new context current if there is no other one
        ::ImGui::SetCurrentContext(imContext);

        ImGuiIO& io = ::ImGui::GetIO();

        if (sharedFontAtlas != nullptr)
        {
            // Shared mode: the caller owns the atlas and is expected to have populated it
            // (e.g. `AddFontDefault`) before constructing any context. We never add fonts to
            // the atlas in this mode and never own its storage.
            //
            // The driving context sets `OwnerContext`: ImGui only runs `ImFontAtlasUpdateNewFrame`
            // for the owner; other contexts assert the atlas was already updated this frame.
            if (drivenCallerAtlas != nullptr)
                drivenCallerAtlas->OwnerContext = imContext;
        }
        else if (loadDefaultFont && !io.Fonts->AddFontDefault())
        {
            // Owned mode: optionally seed the freshly-allocated atlas with the default font.
            priv::errMsg("Failed to load default ImGui font");
            za::abort();
        }

        // tell ImGui which features we support
        io.BackendFlags |= ImGuiBackendFlags_HasGamepad | ImGuiBackendFlags_HasMouseCursors |
                           ImGuiBackendFlags_HasSetMousePos;

        io.BackendPlatformName = "imgui_impl_zancle";

        // clipboard
        io.SetClipboardTextFn = setClipboardTextFn;
        io.GetClipboardTextFn = getClipboardTextFn;

        // load mouse cursors
        loadMouseCursor(ImGuiMouseCursor_Arrow, Cursor::Type::Arrow);
        loadMouseCursor(ImGuiMouseCursor_TextInput, Cursor::Type::Text);
        loadMouseCursor(ImGuiMouseCursor_ResizeAll, Cursor::Type::SizeAll);
        loadMouseCursor(ImGuiMouseCursor_ResizeNS, Cursor::Type::SizeVertical);
        loadMouseCursor(ImGuiMouseCursor_ResizeEW, Cursor::Type::SizeHorizontal);
        loadMouseCursor(ImGuiMouseCursor_ResizeNESW, Cursor::Type::SizeBottomLeftTopRight);
        loadMouseCursor(ImGuiMouseCursor_ResizeNWSE, Cursor::Type::SizeTopLeftBottomRight);
        loadMouseCursor(ImGuiMouseCursor_Hand, Cursor::Type::Hand);

        priv::ImGui_ImplOpenGL3_Init(nullptr);
    }

    ////////////////////////////////////////////////////////////
    ~Impl()
    {
        ::ImGui::SetCurrentContext(imContext);
        priv::ImGui_ImplOpenGL3_Shutdown();

        // ImGui must not delete the caller's atlas, and another context can drive it from now on
        if (drivenCallerAtlas != nullptr)
        {
            drivenCallerAtlas->OwnerContext = nullptr;

            // The frame count of the next driving context starts over
            if (drivenCallerAtlas->Builder != nullptr)
                drivenCallerAtlas->Builder->FrameCount = -1;
        }

        ::ImGui::DestroyContext(imContext);
    }

    ////////////////////////////////////////////////////////////
    Impl(const Impl&)            = delete;
    Impl& operator=(const Impl&) = delete;

    ////////////////////////////////////////////////////////////
    Impl(Impl&&)            = delete;
    Impl& operator=(Impl&&) = delete;

    ////////////////////////////////////////////////////////////
    void updateJoystickButtonState(ImGuiIO& io) const
    {
        for (int i = 0; i < static_cast<int>(Joystick::ButtonCount); ++i)
        {
            const ImGuiKey key = joystickMapping[i];

            if (key == ImGuiKey_None)
                continue;

            const bool isPressed = Joystick::query(joystickId)->isButtonPressed(static_cast<unsigned>(i));

            if (windowHasFocus || !isPressed)
                io.AddKeyEvent(key, isPressed);
        }
    }

    ////////////////////////////////////////////////////////////
    void updateJoystickAxis(ImGuiIO& io, ImGuiKey key, Joystick::Axis axis, float threshold, float maxThreshold, bool inverted) const
    {
        float pos = Joystick::query(joystickId)->getAxisPosition(axis);
        if (inverted)
            pos = -pos;

        const bool passedThreshold            = (pos > threshold) == (maxThreshold > threshold);
        const bool passedThresholdAndHasFocus = passedThreshold && windowHasFocus;

        io.AddKeyAnalogEvent(key, passedThresholdAndHasFocus, passedThresholdAndHasFocus ? za::fabs(pos / 100.f) : 0.f);
    }

    ////////////////////////////////////////////////////////////
    void updateJoystickAxisPair(ImGuiIO& io, ImGuiKey key1, ImGuiKey key2, Joystick::Axis axis, float threshold, bool inverted) const
    {
        updateJoystickAxis(io, key1, axis, -threshold, -100, inverted);
        updateJoystickAxis(io, key2, axis, threshold, 100, inverted);
    }

    ////////////////////////////////////////////////////////////
    void updateJoystickDPadState(ImGuiIO& io) const
    {
        updateJoystickAxisPair(io,
                               ImGuiKey_GamepadDpadLeft,
                               ImGuiKey_GamepadDpadRight,
                               dPadInfo.xAxis,
                               dPadInfo.threshold,
                               dPadInfo.xInverted);

        updateJoystickAxisPair(io,
                               ImGuiKey_GamepadDpadUp,
                               ImGuiKey_GamepadDpadDown,
                               dPadInfo.yAxis,
                               dPadInfo.threshold,
                               dPadInfo.yInverted);
    }

    ////////////////////////////////////////////////////////////
    void updateJoystickAxisState(ImGuiIO& io) const
    {
        updateJoystickAxisPair(io,
                               ImGuiKey_GamepadLStickLeft,
                               ImGuiKey_GamepadLStickRight,
                               lStickInfo.xAxis,
                               lStickInfo.threshold,
                               lStickInfo.xInverted);

        updateJoystickAxisPair(io,
                               ImGuiKey_GamepadLStickUp,
                               ImGuiKey_GamepadLStickDown,
                               lStickInfo.yAxis,
                               lStickInfo.threshold,
                               lStickInfo.yInverted);

        updateJoystickAxisPair(io,
                               ImGuiKey_GamepadRStickLeft,
                               ImGuiKey_GamepadRStickRight,
                               rStickInfo.xAxis,
                               rStickInfo.threshold,
                               rStickInfo.xInverted);

        updateJoystickAxisPair(io,
                               ImGuiKey_GamepadRStickUp,
                               ImGuiKey_GamepadRStickDown,
                               rStickInfo.yAxis,
                               rStickInfo.threshold,
                               rStickInfo.yInverted);

        updateJoystickAxis(io, ImGuiKey_GamepadL2, lTriggerInfo.axis, lTriggerInfo.threshold, 100, false);
        updateJoystickAxis(io, ImGuiKey_GamepadR2, rTriggerInfo.axis, rTriggerInfo.threshold, 100, false);
    }

    ////////////////////////////////////////////////////////////
    void loadMouseCursor(ImGuiMouseCursor imguiCursorType, Cursor::Type zancleCursorType)
    {
        mouseCursors[static_cast<za::SizeT>(imguiCursorType)] = Cursor::loadFromSystem(zancleCursorType);
    }

    ////////////////////////////////////////////////////////////
    void processEvent(const Window& window, const Event& event)
    {
        (void)window;

        ImGuiIO& io = ::ImGui::GetIO();

        if (event.is<Event::FocusGained>())
        {
            io.AddFocusEvent(true);
            windowHasFocus = true;
            return;
        }

        if (event.is<Event::FocusLost>())
        {
            io.AddFocusEvent(false);
            windowHasFocus   = false;
            mouseButtonsDown = 0u;
            return;
        }

        // Process input events regardless of focus state. The event that brings the window into
        // focus arrives before `FocusGained`, and dropping it caused first-click drags from (0, 0)
        // (cf. upstream imgui-sfml issues #337/#338/#88).

        if (const auto* resized = event.getIf<Event::Resized>())
        {
            io.DisplaySize = ImVec2(static_cast<float>(resized->size.x), static_cast<float>(resized->size.y));
        }
        else if (const auto* eMouseMoved = event.getIf<Event::MouseMoved>())
        {
            io.AddMouseSourceEvent(ImGuiMouseSource_Mouse);
            io.AddMousePosEvent(static_cast<float>(eMouseMoved->position.x), static_cast<float>(eMouseMoved->position.y));
        }
        else if (event.is<Event::MouseLeft>())
        {
            // Nothing is hovered without a position. A drag that goes on outside the window needs one, though.
            if (mouseButtonsDown == 0u)
                io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
        }
        else if (const auto* mouseButtonPressed = event.getIf<Event::MouseButtonPressed>())
        {
            const int button = static_cast<int>(mouseButtonPressed->button);
            if (button >= 0 && button < ImGuiMouseButton_COUNT)
            {
                io.AddMouseSourceEvent(ImGuiMouseSource_Mouse);
                io.AddMouseButtonEvent(button, true);
                mouseButtonsDown |= 1u << button;
            }
        }
        else if (const auto* mouseButtonReleased = event.getIf<Event::MouseButtonReleased>())
        {
            const int button = static_cast<int>(mouseButtonReleased->button);
            if (button >= 0 && button < ImGuiMouseButton_COUNT)
            {
                io.AddMouseSourceEvent(ImGuiMouseSource_Mouse);
                io.AddMouseButtonEvent(button, false);
                mouseButtonsDown &= ~(1u << button);
            }
        }
        else if (const auto* eTouchMoved = event.getIf<Event::TouchMoved>())
        {
            // ImGui has a single mouse cursor; only the primary finger drives it.
            if (eTouchMoved->finger == 0)
            {
                io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
                io.AddMousePosEvent(static_cast<float>(eTouchMoved->position.x),
                                    static_cast<float>(eTouchMoved->position.y));
            }
        }
        else if (const auto* touchBegan = event.getIf<Event::TouchBegan>())
        {
            if (touchBegan->finger == 0)
            {
                io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
                io.AddMousePosEvent(static_cast<float>(touchBegan->position.x), static_cast<float>(touchBegan->position.y));
                io.AddMouseButtonEvent(0, true);
            }
        }
        else if (const auto* touchEnded = event.getIf<Event::TouchEnded>())
        {
            if (touchEnded->finger == 0)
            {
                io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
                io.AddMousePosEvent(static_cast<float>(touchEnded->position.x), static_cast<float>(touchEnded->position.y));
                io.AddMouseButtonEvent(0, false);
            }
        }
        else if (const auto* mouseWheelScrolled = event.getIf<Event::MouseWheelScrolled>())
        {
            if (mouseWheelScrolled->wheel == Mouse::Wheel::Vertical ||
                (mouseWheelScrolled->wheel == Mouse::Wheel::Horizontal && io.KeyShift))
            {
                io.AddMouseWheelEvent(0, mouseWheelScrolled->delta);
            }
            else if (mouseWheelScrolled->wheel == Mouse::Wheel::Horizontal)
            {
                io.AddMouseWheelEvent(mouseWheelScrolled->delta, 0);
            }
        }

        const auto handleKeyChanged = [&io](const auto& keyChanged, bool down)
        {
            // The booleans include the effect of `keyChanged.code` itself, and stay `true` while the other key
            // of the same modifier is held
            io.AddKeyEvent(ImGuiMod_Ctrl, keyChanged.control);
            io.AddKeyEvent(ImGuiMod_Shift, keyChanged.shift);
            io.AddKeyEvent(ImGuiMod_Alt, keyChanged.alt);
            io.AddKeyEvent(ImGuiMod_Super, keyChanged.system);

            const ImGuiKey key = keycodeToImGuiKey(keyChanged.code);
            io.AddKeyEvent(key, down);
            io.SetKeyEventNativeData(key, static_cast<int>(keyChanged.code), -1);
        };

        if (const auto* keyPressed = event.getIf<Event::KeyPressed>())
        {
            handleKeyChanged(*keyPressed, true);
        }
        else if (const auto* keyReleased = event.getIf<Event::KeyReleased>())
        {
            handleKeyChanged(*keyReleased, false);
        }
        else if (const auto* textEntered = event.getIf<Event::TextEntered>())
        {
            // Don't handle the event for unprintable characters
            if (textEntered->unicode >= ' ' && textEntered->unicode != 127)
                io.AddInputCharacter(textEntered->unicode);
        }
        else if (const auto* joystickConnected = event.getIf<Event::JoystickConnected>())
        {
            if (joystickId == nullJoystickId)
                joystickId = joystickConnected->joystickId;
        }
        else if (const auto* joystickDisconnected = event.getIf<Event::JoystickDisconnected>())
        {
            if (joystickId == joystickDisconnected->joystickId)
            {
                // used gamepad was disconnected
                joystickId = getConnectedJoystickId();
            }
        }
    }

    ////////////////////////////////////////////////////////////
    void updateMouseCursor(Window& theWindow, const ImGuiMouseCursor cursor) const
    {
        const auto& cursorArrow = mouseCursors[ImGuiMouseCursor_Arrow];
        if (cursor == ImGuiMouseCursor_None || !cursorArrow.hasValue())
        {
            theWindow.setMouseCursorVisible(false);
            return;
        }

        const auto& cursorDesired = mouseCursors[static_cast<za::SizeT>(cursor)];

        theWindow.setMouseCursorVisible(true);
        theWindow.setMouseCursor(cursorDesired.hasValue() ? *cursorDesired : *cursorArrow);
    }

    ////////////////////////////////////////////////////////////
    void updateMouseCursor(Window& theWindow)
    {
        const ImGuiIO& io = ::ImGui::GetIO();

        if (io.ConfigFlags & ImGuiConfigFlags_NoMouseCursorChange)
        {
            lastCursor = ImGuiMouseCursor_COUNT; // set the cursor again once the user clears the flag
            return;
        }

        // update OS/hardware mouse cursor if imgui isn't drawing a software cursor
        const ImGuiMouseCursor mouseCursor = io.MouseDrawCursor ? ImGuiMouseCursor_None : ::ImGui::GetMouseCursor();

        if (lastCursor != mouseCursor)
        {
            lastCursor = mouseCursor;
            updateMouseCursor(theWindow, mouseCursor);
        }
    }

    ////////////////////////////////////////////////////////////
    void update(Window& theWindow, RenderTarget& target, Time dt)
    {
        updateMouseCursor(theWindow);

        // Mouse position is fed via events in `processEvent`; nothing to inject here.
        if (const ImGuiIO& io = ::ImGui::GetIO(); windowHasFocus && io.WantSetMousePos)
            Mouse::setPosition({static_cast<int>(io.MousePos.x), static_cast<int>(io.MousePos.y)}, theWindow);

        updateCommon(target.getSize().toVec2f(), dt);
    }

    ////////////////////////////////////////////////////////////
    // The caller-provided `mousePos` overrides the cursor position fed to ImGui this frame.
    // Useful when ImGui is rendered into a `RenderTexture` later drawn transformed elsewhere
    // (e.g. into a 3D scene): the physical OS-window cursor doesn't match where the user
    // perceives it, so the caller computes the cursor in the texture's coordinate system
    // and passes it here. Subsequent `MouseMoved` events in `processEvent` will overwrite
    // this on later frames -- callers using this overload typically suppress those.
    void update(Vec2i mousePos, Vec2f displaySize, Time dt)
    {
        ::ImGui::GetIO().AddMousePosEvent(static_cast<float>(mousePos.x), static_cast<float>(mousePos.y));
        updateCommon(displaySize, dt);
    }

private:
    ////////////////////////////////////////////////////////////
    void updateCommon(Vec2f displaySize, Time dt)
    {
        ImGuiIO& io    = ::ImGui::GetIO();
        io.DisplaySize = toImVec2(displaySize);
        io.DeltaTime   = dt.asSeconds();

        if (io.WantTextInput && !wantTextInput)
        {
            Keyboard::setVirtualKeyboardVisible(true);
            wantTextInput = true;
        }
        else if (!io.WantTextInput && wantTextInput)
        {
            Keyboard::setVirtualKeyboardVisible(false);
            wantTextInput = false;
        }

        // gamepad navigation (`setActiveJoystickId` also accepts the index of a joystick that is not connected)
        if ((io.ConfigFlags & ImGuiConfigFlags_NavEnableGamepad) && joystickId != nullJoystickId &&
            Joystick::query(joystickId).hasValue())
        {
            updateJoystickButtonState(io);
            updateJoystickDPadState(io);
            updateJoystickAxisState(io);
        }

        priv::ImGui_ImplOpenGL3_NewFrame();
        ::ImGui::NewFrame();

        ZA_ASSERT(io.Fonts->Fonts.Size > 0);
    }
};


////////////////////////////////////////////////////////////
void ImGuiContext::setCurrent()
{
    ::ImGui::SetCurrentContext(m_impl->imContext);
}

////////////////////////////////////////////////////////////
bool ImGuiContext::isCurrent() const
{
    return ::ImGui::GetCurrentContext() == m_impl->imContext;
}

////////////////////////////////////////////////////////////
void* ImGuiContext::getNativeImGuiContext()
{
    return m_impl->imContext;
}

////////////////////////////////////////////////////////////
const void* ImGuiContext::getNativeImGuiContext() const
{
    return m_impl->imContext;
}

////////////////////////////////////////////////////////////
void ImGuiContext::setActiveJoystickId(unsigned int newJoystickId)
{
    ZA_ASSERT(newJoystickId < Joystick::MaxCount);
    m_impl->joystickId = newJoystickId;
}

////////////////////////////////////////////////////////////
void ImGuiContext::setJoystickDPadThreshold(float threshold)
{
    ZA_ASSERT(threshold >= 0.f && threshold <= 100.f);
    m_impl->dPadInfo.threshold = threshold;
}

////////////////////////////////////////////////////////////
void ImGuiContext::setJoystickLStickThreshold(float threshold)
{
    ZA_ASSERT(threshold >= 0.f && threshold <= 100.f);
    m_impl->lStickInfo.threshold = threshold;
}

////////////////////////////////////////////////////////////
void ImGuiContext::setJoystickRStickThreshold(float threshold)
{
    ZA_ASSERT(threshold >= 0.f && threshold <= 100.f);
    m_impl->rStickInfo.threshold = threshold;
}

////////////////////////////////////////////////////////////
void ImGuiContext::setJoystickLTriggerThreshold(float threshold)
{
    ZA_ASSERT(threshold >= -100.f && threshold <= 100.f);
    m_impl->lTriggerInfo.threshold = threshold;
}

////////////////////////////////////////////////////////////
void ImGuiContext::setJoystickRTriggerThreshold(float threshold)
{
    ZA_ASSERT(threshold >= -100.f && threshold <= 100.f);
    m_impl->rTriggerInfo.threshold = threshold;
}

////////////////////////////////////////////////////////////
void ImGuiContext::setJoystickMapping(int key, unsigned int joystickButton)
{
    ZA_ASSERT(joystickButton < Joystick::ButtonCount);
    ZA_ASSERT(key >= ImGuiKey_NamedKey_BEGIN && key < ImGuiKey_NamedKey_END);

    m_impl->joystickMapping[joystickButton] = static_cast<ImGuiKey>(key);
}

////////////////////////////////////////////////////////////
void ImGuiContext::setDPadXAxis(Joystick::Axis dPadXAxis, bool inverted)
{
    m_impl->dPadInfo.xAxis     = dPadXAxis;
    m_impl->dPadInfo.xInverted = inverted;
}

////////////////////////////////////////////////////////////
void ImGuiContext::setDPadYAxis(Joystick::Axis dPadYAxis, bool inverted)
{
    m_impl->dPadInfo.yAxis     = dPadYAxis;
    m_impl->dPadInfo.yInverted = inverted;
}

////////////////////////////////////////////////////////////
void ImGuiContext::setLStickXAxis(Joystick::Axis lStickXAxis, bool inverted)
{
    m_impl->lStickInfo.xAxis     = lStickXAxis;
    m_impl->lStickInfo.xInverted = inverted;
}

////////////////////////////////////////////////////////////
void ImGuiContext::setLStickYAxis(Joystick::Axis lStickYAxis, bool inverted)
{
    m_impl->lStickInfo.yAxis     = lStickYAxis;
    m_impl->lStickInfo.yInverted = inverted;
}

////////////////////////////////////////////////////////////
void ImGuiContext::setRStickXAxis(Joystick::Axis rStickXAxis, bool inverted)
{
    m_impl->rStickInfo.xAxis     = rStickXAxis;
    m_impl->rStickInfo.xInverted = inverted;
}

////////////////////////////////////////////////////////////
void ImGuiContext::setRStickYAxis(Joystick::Axis rStickYAxis, bool inverted)
{
    m_impl->rStickInfo.yAxis     = rStickYAxis;
    m_impl->rStickInfo.yInverted = inverted;
}

////////////////////////////////////////////////////////////
void ImGuiContext::setLTriggerAxis(Joystick::Axis lTriggerAxis)
{
    m_impl->lTriggerInfo.axis = lTriggerAxis;
}

////////////////////////////////////////////////////////////
void ImGuiContext::setRTriggerAxis(Joystick::Axis rTriggerAxis)
{
    m_impl->rTriggerInfo.axis = rTriggerAxis;
}


////////////////////////////////////////////////////////////
void ImGuiContext::initDefaultJoystickMapping()
{
    setJoystickMapping(ImGuiKey_GamepadFaceDown, 0);
    setJoystickMapping(ImGuiKey_GamepadFaceRight, 1);
    setJoystickMapping(ImGuiKey_GamepadFaceLeft, 2);
    setJoystickMapping(ImGuiKey_GamepadFaceUp, 3);
    setJoystickMapping(ImGuiKey_GamepadL1, 4);
    setJoystickMapping(ImGuiKey_GamepadR1, 5);
    setJoystickMapping(ImGuiKey_GamepadBack, 6);
    setJoystickMapping(ImGuiKey_GamepadStart, 7);
    setJoystickMapping(ImGuiKey_GamepadL3, 9);
    setJoystickMapping(ImGuiKey_GamepadR3, 10);

    setDPadXAxis(Joystick::Axis::PovX);
    setDPadYAxis(Joystick::Axis::PovY, /* inverted */ true); // Unlike the sticks, positive is up

    setLStickXAxis(Joystick::Axis::X);
    setLStickYAxis(Joystick::Axis::Y);
    setRStickXAxis(Joystick::Axis::U);
    setRStickYAxis(Joystick::Axis::V);
    setLTriggerAxis(Joystick::Axis::Z);
    setRTriggerAxis(Joystick::Axis::R);

    setJoystickDPadThreshold(5.f);
    setJoystickLStickThreshold(5.f);
    setJoystickRStickThreshold(15.f);
    setJoystickLTriggerThreshold(0.f);
    setJoystickRTriggerThreshold(0.f);
}


namespace
{
////////////////////////////////////////////////////////////
struct [[nodiscard]] SpriteTextureData
{
    ImVec2      uv0;
    ImVec2      uv1;
    ImTextureID textureID{};
};


////////////////////////////////////////////////////////////
[[nodiscard]] SpriteTextureData getSpriteTextureData(const Sprite& sprite, const Texture& texture)
{
    const auto textureSize(texture.getSize().toVec2f());
    const auto& [txrPosition, txrSize](sprite.textureRect);

    return {toImVec2(txrPosition.componentWiseDiv(textureSize)),
            toImVec2((txrPosition + txrSize).componentWiseDiv(textureSize)),
            convertGLTextureHandleToImTextureID(texture.getNativeHandle())};
}


////////////////////////////////////////////////////////////
za::Utf8String clipboardText;


////////////////////////////////////////////////////////////
void setClipboardTextFn(void* /* userData */, const char* text)
{
    if (!Clipboard::setString(Utf8String{text}))
        priv::errMsg("Failed to set clipboard text from ImGui");
}

////////////////////////////////////////////////////////////
const char* getClipboardTextFn(void* /* userData */)
{
    // Cache the clipboard string in a static buffer so that the pointer
    // we hand back to ImGui stays valid until the next call.
    clipboardText = Clipboard::getString();
    return clipboardText.cStr();
}

} // namespace


////////////////////////////////////////////////////////////
ImGuiContext::ImGuiContext(const bool loadDefaultFont) :
    m_impl{za::makeUnique<Impl>(loadDefaultFont,
                                /* sharedFontAtlas */ nullptr,
                                /* claimSharedAtlasOwnership */ false,
                                &setClipboardTextFn,
                                &getClipboardTextFn)}
{
    initDefaultJoystickMapping();
}


////////////////////////////////////////////////////////////
ImGuiContext::ImGuiContext(ImFontAtlas& sharedFontAtlas, const bool claimOwnership) :
    m_impl{za::makeUnique<Impl>(/* loadDefaultFont */ false, &sharedFontAtlas, claimOwnership, &setClipboardTextFn, &getClipboardTextFn)}
{
    initDefaultJoystickMapping();
}


////////////////////////////////////////////////////////////
ImGuiContext ImGuiContext::createOwningAtlas(ImFontAtlas& atlas)
{
    ZA_ASSERT(atlas.OwnerContext == nullptr &&
              "ImGuiContext::createOwningAtlas: another context already drives this atlas. "
              "Use ImGuiContext::createSharingAtlas for additional contexts on the same atlas.");

    return ImGuiContext{atlas, /* claimOwnership */ true};
}


////////////////////////////////////////////////////////////
ImGuiContext ImGuiContext::createSharingAtlas(ImFontAtlas& atlas)
{
    ZA_ASSERT(atlas.OwnerContext != nullptr &&
              "ImGuiContext::createSharingAtlas: this atlas has no driver yet. "
              "Construct one via ImGuiContext::createOwningAtlas first.");

    return ImGuiContext{atlas, /* claimOwnership */ false};
}


////////////////////////////////////////////////////////////
ImGuiContext::~ImGuiContext()                                  = default;
ImGuiContext::ImGuiContext(ImGuiContext&&) noexcept            = default;
ImGuiContext& ImGuiContext::operator=(ImGuiContext&&) noexcept = default;


////////////////////////////////////////////////////////////
void ImGuiContext::processEvent(const Window& window, const Event& event)
{
    setCurrent();
    m_impl->processEvent(window, event);
}


////////////////////////////////////////////////////////////
void ImGuiContext::updateMouseCursor(Window& window)
{
    setCurrent();
    m_impl->updateMouseCursor(window);
}


////////////////////////////////////////////////////////////
void ImGuiContext::update(RenderWindow& renderWindow, Time dt)
{
    update(renderWindow, static_cast<RenderTarget&>(renderWindow), dt);
}


////////////////////////////////////////////////////////////
void ImGuiContext::update(Window& window, RenderTarget& renderTarget, Time dt)
{
    setCurrent();
    m_impl->update(window, renderTarget, dt);
}


////////////////////////////////////////////////////////////
void ImGuiContext::update(Vec2i mousePos, Vec2f displaySize, Time dt)
{
    setCurrent();
    m_impl->update(mousePos, displaySize, dt);
}


////////////////////////////////////////////////////////////
void ImGuiContext::render(RenderWindow& window)
{
    render(static_cast<RenderTarget&>(window));
}


////////////////////////////////////////////////////////////
void ImGuiContext::render(RenderTarget& target)
{
    setCurrent();

    // init rendering
    ::ImGui::GetIO().DisplaySize = toImVec2(target.getSize().toVec2f());

    // The first `resetGLStates` puts the GL pipeline in a known Zancle baseline
    // for ImGui to overwrite. The second one, after `RenderDrawData`, re-syncs
    // Zancle's state cache with the GL pipeline (program, texture, blend, view,
    // VAO, scissor enable) -- this lets us strip ImGui's own per-frame state
    // backup/restore in `Backend.cpp`, which in WebGL costs ~25 pipeline-sync
    // queries per frame.
    target.resetGLStates();

    ::ImGui::Render();
    priv::ImGui_ImplOpenGL3_RenderDrawData(::ImGui::GetDrawData());

    target.resetGLStates();
}


////////////////////////////////////////////////////////////
// TODO P1: add DrawTextureSettings overload, use in BubbleByte
void ImGuiContext::image(const Texture& texture, Color tintColor, Color borderColor)
{
    ::ImGui::SetCurrentContext(m_impl->imContext);
    image(texture, texture.getSize().toVec2f(), tintColor, borderColor);
}


////////////////////////////////////////////////////////////
void ImGuiContext::image(const Texture& texture, Vec2f size, Color tintColor, Color borderColor)
{
    ::ImGui::SetCurrentContext(m_impl->imContext);
    ImTextureID textureID = convertGLTextureHandleToImTextureID(texture.getNativeHandle());
    ::ImGui::Image(textureID, toImVec2(size), ImVec2(0, 0), ImVec2(1, 1), toImColor(tintColor), toImColor(borderColor));
}


////////////////////////////////////////////////////////////
void ImGuiContext::image(const RenderTexture& texture, Color tintColor, Color borderColor)
{
    ::ImGui::SetCurrentContext(m_impl->imContext);
    image(texture, texture.getSize().toVec2f(), tintColor, borderColor);
}


////////////////////////////////////////////////////////////
void ImGuiContext::image(const RenderTexture& texture, Vec2f size, Color tintColor, Color borderColor)
{
    ::ImGui::SetCurrentContext(m_impl->imContext);
    ImTextureID textureID = convertGLTextureHandleToImTextureID(texture.getTexture().getNativeHandle());
    ::ImGui::Image(textureID, toImVec2(size), ImVec2(0, 0), ImVec2(1, 1), toImColor(tintColor), toImColor(borderColor));
}


////////////////////////////////////////////////////////////
void ImGuiContext::image(const Sprite& sprite, const Texture& texture, Color tintColor, Color borderColor)
{
    ::ImGui::SetCurrentContext(m_impl->imContext);
    image(sprite, texture, sprite.getGlobalBounds().size, tintColor, borderColor);
}


////////////////////////////////////////////////////////////
void ImGuiContext::image(const Sprite& sprite, const Texture& texture, Vec2f size, Color tintColor, Color borderColor)
{
    ::ImGui::SetCurrentContext(m_impl->imContext);
    const auto [uv0, uv1, textureID] = getSpriteTextureData(sprite, texture);
    ::ImGui::Image(textureID, toImVec2(size), uv0, uv1, toImColor(tintColor), toImColor(borderColor));
}


////////////////////////////////////////////////////////////
bool ImGuiContext::imageButton(const char* id, const Texture& texture, Vec2f size, Color bgColor, Color tintColor)
{
    ::ImGui::SetCurrentContext(m_impl->imContext);
    const ImTextureID textureID = convertGLTextureHandleToImTextureID(texture.getNativeHandle());
    return ::ImGui::ImageButton(id, textureID, toImVec2(size), ImVec2(0, 0), ImVec2(1, 1), toImColor(bgColor), toImColor(tintColor));
}


////////////////////////////////////////////////////////////
bool ImGuiContext::imageButton(const char* id, const RenderTexture& texture, Vec2f size, Color bgColor, Color tintColor)
{
    ::ImGui::SetCurrentContext(m_impl->imContext);
    const ImTextureID textureID = convertGLTextureHandleToImTextureID(texture.getTexture().getNativeHandle());
    return ::ImGui::ImageButton(id, textureID, toImVec2(size), ImVec2(0, 0), ImVec2(1, 1), toImColor(bgColor), toImColor(tintColor));
}


////////////////////////////////////////////////////////////
bool ImGuiContext::imageButton(const char* id, const Sprite& sprite, const Texture& texture, Vec2f size, Color bgColor, Color tintColor)
{
    ::ImGui::SetCurrentContext(m_impl->imContext);
    const auto [uv0, uv1, textureID] = getSpriteTextureData(sprite, texture);
    return ::ImGui::ImageButton(id, textureID, toImVec2(size), uv0, uv1, toImColor(bgColor), toImColor(tintColor));
}


////////////////////////////////////////////////////////////
void ImGuiContext::drawLine(Vec2f a, Vec2f b, Color color, float thickness)
{
    ::ImGui::SetCurrentContext(m_impl->imContext);
    ImDrawList* const drawList = ::ImGui::GetWindowDrawList();
    ZA_ASSERT(drawList != nullptr);

    const ImVec2 pos = ::ImGui::GetCursorScreenPos();

    drawList->AddLine(ImVec2(a.x + pos.x, a.y + pos.y),
                      ImVec2(b.x + pos.x, b.y + pos.y),
                      ::ImGui::ColorConvertFloat4ToU32(toImColor(color)),
                      thickness);
}


////////////////////////////////////////////////////////////
void ImGuiContext::drawRect(const Rect2f& rect, Color color, float rounding, int roundingCorners, float thickness)
{
    ::ImGui::SetCurrentContext(m_impl->imContext);
    ImDrawList* const drawList = ::ImGui::GetWindowDrawList();
    ZA_ASSERT(drawList != nullptr);

    drawList->AddRect(getTopLeftAbsolute(rect),
                      getDownRightAbsolute(rect),
                      ::ImGui::ColorConvertFloat4ToU32(toImColor(color)),
                      rounding,
                      roundingCorners,
                      thickness);
}


////////////////////////////////////////////////////////////
void ImGuiContext::drawRectFilled(const Rect2f& rect, Color color, float rounding, int roundingCorners)
{
    ::ImGui::SetCurrentContext(m_impl->imContext);
    ImDrawList* const drawList = ::ImGui::GetWindowDrawList();
    ZA_ASSERT(drawList != nullptr);

    drawList->AddRectFilled(getTopLeftAbsolute(rect),
                            getDownRightAbsolute(rect),
                            ::ImGui::ColorConvertFloat4ToU32(toImColor(color)),
                            rounding,
                            roundingCorners);
}

} // namespace za
