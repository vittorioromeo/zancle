#pragma once
// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md

#include "Zancle/Window/Event.hpp"
#include "Zancle/Window/JoystickCapabilities.hpp"
#include "Zancle/Window/JoystickState.hpp"

#include "Zancle/Math/Fabs.hpp"

namespace za::priv
{
////////////////////////////////////////////////////////////
/// Each window tracks its own last published axis values and device identity.
void publishJoystickChanges(unsigned int                   i,
                            JoystickState&                 previous,
                            const JoystickState&           current,
                            const JoystickCapabilities&    caps,
                            decltype(JoystickState::axes)& axes,
                            float                          threshold,
                            auto&&                         pushEvent)
{
    if (previous.instanceId != current.instanceId)
    {
        if (previous.instanceId != 0u)
            pushEvent(Event::JoystickDisconnected{i});
        if (current.instanceId != 0u)
            pushEvent(Event::JoystickConnected{i});

        previous = {};
        axes.fill(0.f);
    }

    if (current.instanceId == 0u)
        return;


    // Axes
    for (unsigned int j = 0; j < Joystick::AxisCount; ++j)
    {
        const auto axis = static_cast<Joystick::Axis>(j);
        if (!caps.axes[axis])
            continue;

        const float prevPos = axes[axis];
        const float currPos = current.axes[axis];
        if (currPos != prevPos && za::fabs(currPos - prevPos) >= threshold)
        {
            pushEvent(Event::JoystickMoved{i, axis, currPos});
            axes[axis] = currPos;
        }
    }

    // Buttons
    for (unsigned int j = 0; j < caps.buttonCount; ++j)
    {
        const bool prevPressed = previous.buttons[j];
        const bool currPressed = current.buttons[j];

        if (prevPressed != currPressed)
        {
            if (currPressed)
                pushEvent(Event::JoystickButtonPressed{i, j});
            else
                pushEvent(Event::JoystickButtonReleased{i, j});
        }
    }

    previous = current;
}
} // namespace za::priv
