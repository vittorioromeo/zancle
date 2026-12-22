// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Window/Mouse.hpp"

#include "Zancle/Window/SDLLayer.hpp"
#include "Zancle/Window/WindowBase.hpp"
#include "Zancle/Window/WindowContext.hpp"

#include "Zancle/Geometry/Priv/Vec2Base.hpp"

#include <SDL3/SDL_mouse.h>


namespace za
{
////////////////////////////////////////////////////////////
bool Mouse::isButtonPressed(Button button)
{
    return (SDL_GetGlobalMouseState(nullptr, nullptr) & SDL_BUTTON_MASK(priv::getSDLButtonFromZancleButton(button))) != 0;
}


////////////////////////////////////////////////////////////
Vec2i Mouse::getPosition()
{
    return WindowContext::getSDLLayer().getGlobalMousePosition();
}


////////////////////////////////////////////////////////////
Vec2i Mouse::getPosition(const WindowBase& relativeTo)
{
    return getPosition() - relativeTo.getPosition();
}


////////////////////////////////////////////////////////////
void Mouse::setPosition(const Vec2i position)
{
    (void)WindowContext::getSDLLayer().setGlobalMousePosition(position);
}


////////////////////////////////////////////////////////////
void Mouse::setPosition(const Vec2i position, const WindowBase& relativeTo)
{
    setPosition(position + relativeTo.getPosition());
}

} // namespace za
