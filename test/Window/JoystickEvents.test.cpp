// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md

#include "Tst/Tst.hpp"

#include "Zancle/Window/JoystickEvents.hpp"


TEST_CASE("[Window] Joystick motion threshold and same-slot replacement")
{
    za::priv::JoystickState        previous, current;
    za::priv::JoystickCapabilities caps;
    caps.axes[za::Joystick::Axis::X] = true;
    caps.buttonCount                 = 1u;
    decltype(previous.axes) published{};
    int                     motion      = 0;
    int                     pressed     = 0;
    int                     transitions = 0;
    const auto              poll        = [&](float threshold)
    {
        za::priv::publishJoystickChanges(0,
                                         previous,
                                         current,
                                         caps,
                                         published,
                                         threshold,
                                         [&](const za::Event& e)
        {
            if (e.is<za::Event::JoystickConnected>())
                transitions = transitions * 10 + 1;
            if (e.is<za::Event::JoystickDisconnected>())
                transitions = transitions * 10 + 2;
            if (e.is<za::Event::JoystickMoved>())
                ++motion;
            if (e.is<za::Event::JoystickButtonPressed>())
                ++pressed;
        });
    };
    current.instanceId = 4;
    current.buttons[0] = true;
    for (int i = 0; i < 256; ++i)
        poll(0.f);
    CHECK(transitions == 1);
    CHECK(motion == 0);
    CHECK(pressed == 1);
    current.axes[za::Joystick::Axis::X] = 0.5f;
    poll(0.5f);
    CHECK(motion == 1);
    current.axes[za::Joystick::Axis::X] = 0.75f;
    poll(0.5f);
    CHECK(motion == 1);
    poll(0.f);
    CHECK(motion == 2);
    current.instanceId = 5;
    poll(0.f);
    CHECK(transitions == 121);
    CHECK(motion == 3);
    CHECK(pressed == 2);
    current = {};
    poll(0.f);
    CHECK(transitions == 1212);
}
