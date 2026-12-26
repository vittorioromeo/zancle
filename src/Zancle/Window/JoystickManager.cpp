// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Window/JoystickManager.hpp"

#include "Zancle/Window/JoystickCapabilities.hpp"
#include "Zancle/Window/JoystickIdentification.hpp"
#include "Zancle/Window/JoystickState.hpp"
#include "Zancle/Window/SDLLayer.hpp"
#include "Zancle/Window/WindowContext.hpp"

#include "Zancle/Err/Err.hpp"

#include "Zancle/Algorithm/AnyOf.hpp"

#include "Zancle/Math/MinMax.hpp"

#include "Zancle/Vocabulary/Optional.hpp"

#include "Zancle/Base/Assert.hpp"
#include "Zancle/Base/SizeT.hpp"

// TODO P1: move to SDLLayer
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_joystick.h>
#include <SDL3/SDL_stdinc.h>


namespace
{
////////////////////////////////////////////////////////////
[[nodiscard]] za::priv::JoystickCapabilities getCapabilitiesFromSDL(za::priv::SDLLayer& sdlLayer, SDL_Joystick& handle)
{

    za::priv::JoystickCapabilities caps{
        // Devices can have more buttons than `JoystickState` stores
        .buttonCount = za::min(sdlLayer.getJoystickButtonCount(handle), static_cast<unsigned int>(za::Joystick::ButtonCount)),
    };

    const unsigned int numAxes = sdlLayer.getJoystickAxisCount(handle);

    for (unsigned int i = 0u; i < za::Joystick::AxisCount; ++i)
        caps.axes[static_cast<za::Joystick::Axis>(i)] = (i < numAxes);

    // The last two axes are the first hat, never the seventh and eighth axis of the device
    const bool hasHat = sdlLayer.getJoystickHatCount(handle) > 0u;

    caps.axes[za::Joystick::Axis::PovX] = hasHat;
    caps.axes[za::Joystick::Axis::PovY] = hasHat;

    return caps;
}


////////////////////////////////////////////////////////////
[[nodiscard]] za::priv::JoystickIdentification getIdentificationFromSDL(za::priv::SDLLayer& sdlLayer, SDL_Joystick& handle)
{

    return {
        .name      = sdlLayer.getJoystickName(handle),
        .vendorId  = sdlLayer.getJoystickVendor(handle),
        .productId = sdlLayer.getJoystickProduct(handle),
    };
}


////////////////////////////////////////////////////////////
[[nodiscard]] za::priv::JoystickState getStateFromSDL(za::priv::SDLLayer& sdlLayer, SDL_Joystick& handle)
{

    za::priv::JoystickState state;

    ////////////////////////////////////////////////////////////
    // Update axes
    const unsigned int numAxes = sdlLayer.getJoystickAxisCount(handle);
    const unsigned int numHats = sdlLayer.getJoystickHatCount(handle);

    for (unsigned int j = 0; j < za::Joystick::AxisCount; ++j)
    {
        const auto i = static_cast<za::Joystick::Axis>(j);

        if (i == za::Joystick::Axis::PovX || i == za::Joystick::Axis::PovY)
        {
            if (i == za::Joystick::Axis::PovY)
                continue; // Both components are filled together below

            if (numHats == 0)
            {
                state.axes[i] = 0.f;
                continue;
            }

            const Uint8 hatState = SDL_GetJoystickHat(&handle, 0);

            const float x = (hatState & SDL_HAT_LEFT) ? -1.f : (hatState & SDL_HAT_RIGHT) ? 1.f : 0.f;
            const float y = (hatState & SDL_HAT_UP) ? 1.f : (hatState & SDL_HAT_DOWN) ? -1.f : 0.f;

            const float normalizeDiagonalDiv = (x != 0.f && y != 0.f) ? 1.41421f : 1.f;

            state.axes[za::Joystick::Axis::PovX] = x * 100.f / normalizeDiagonalDiv;
            state.axes[za::Joystick::Axis::PovY] = y * 100.f / normalizeDiagonalDiv;

            continue;
        }

        if (static_cast<unsigned int>(i) >= static_cast<unsigned int>(numAxes))
        {
            state.axes[i] = 0.f;
            continue;
        }

        const Sint16 axisValue = SDL_GetJoystickAxis(&handle, static_cast<int>(i));
        state.axes[i]          = (static_cast<float>(axisValue) / 32768.f) * 100.f;
    }

    ////////////////////////////////////////////////////////////
    // Update buttons
    const int numButtons = SDL_GetNumJoystickButtons(&handle);
    for (unsigned int i = 0; i < za::Joystick::ButtonCount; ++i)
        state.buttons[i] = (i < static_cast<unsigned int>(numButtons))
                               ? SDL_GetJoystickButton(&handle, static_cast<int>(i))
                               : false;

    return state;
}

} // namespace


namespace za::priv
{
////////////////////////////////////////////////////////////
struct JoystickImpl
{
    SDL_JoystickID id{};            //!< ID of the joystick
    SDL_Joystick*  handle{nullptr}; //!< SDL handle to the joystick
};


////////////////////////////////////////////////////////////
struct JoystickManager::Impl
{
    za::Optional<JoystickImpl> impls[Joystick::MaxCount];           //!< Joystick implementations
    JoystickState              states[Joystick::MaxCount];          //!< Joystick states
    JoystickCapabilities       capabilities[Joystick::MaxCount];    //!< Joystick capabilities
    JoystickIdentification     identifications[Joystick::MaxCount]; //!< Joystick identifications
};


////////////////////////////////////////////////////////////
const JoystickCapabilities& JoystickManager::getCapabilities(const unsigned int joystickId) const
{
    ZA_ASSERT(joystickId < Joystick::MaxCount);
    return m_impl->capabilities[joystickId];
}


////////////////////////////////////////////////////////////
const JoystickState& JoystickManager::getState(const unsigned int joystickId) const
{
    ZA_ASSERT(joystickId < Joystick::MaxCount);
    return m_impl->states[joystickId];
}


////////////////////////////////////////////////////////////
const JoystickIdentification& JoystickManager::getIdentification(const unsigned int joystickId) const
{
    ZA_ASSERT(joystickId < Joystick::MaxCount);
    return m_impl->identifications[joystickId];
}


////////////////////////////////////////////////////////////
bool JoystickManager::isConnected(const unsigned int joystickId) const
{
    ZA_ASSERT(joystickId < Joystick::MaxCount);
    return m_impl->impls[joystickId].hasValue();
}


////////////////////////////////////////////////////////////
void JoystickManager::update()
{
    auto& sdlLayer = WindowContext::getSDLLayer();

    ////////////////////////////////////////////////////////////
    SDL_UpdateJoysticks();

    // Manual Joystick::update also works without a window or an SDL event pump.
    SDL_Event event;
    while (SDL_PeepEvents(&event, 1, SDL_GETEVENT, SDL_EVENT_JOYSTICK_ADDED, SDL_EVENT_JOYSTICK_REMOVED) > 0)
        m_needsEnumeration = true;

    if (m_needsEnumeration)
        refreshDevices();

    for (unsigned int i = 0; i < Joystick::MaxCount; ++i)
    {
        auto& [impls, states, capabilities, identifications] = *m_impl;

        if (!impls[i].hasValue())
            continue;

        ZA_ASSERT(impls[i]->handle != nullptr);
        states[i]            = getStateFromSDL(sdlLayer, *impls[i]->handle);
        states[i].instanceId = impls[i]->id;
    }
}


////////////////////////////////////////////////////////////
void JoystickManager::refreshDevices()
{
    auto& sdlLayer = WindowContext::getSDLLayer();

    ////////////////////////////////////////////////////////////
    SDL_JoystickID connectedIds[Joystick::MaxCount];
    za::SizeT      connectedCount = 0u;

    ////////////////////////////////////////////////////////////
    SDL_LockJoysticks();
    {
        int             count = 0;
        SDL_JoystickID* ids   = SDL_GetJoysticks(&count);

        const auto intMaxCount = static_cast<int>(Joystick::MaxCount);

        if (count > intMaxCount)
        {
            priv::errMsg("SDL reported {} joysticks, but Zancle supports a maximum of {}", count, intMaxCount);
            count = intMaxCount;
        }

        for (int i = 0; i < count; ++i)
            connectedIds[connectedCount++] = ids[i];

        SDL_free(ids);
    }
    SDL_UnlockJoysticks();
    m_needsEnumeration = false;

    ////////////////////////////////////////////////////////////
    // Find newly disconnected joysticks
    for (za::SizeT i = 0u; i < Joystick::MaxCount; ++i)
    {
        auto& joyImpl = m_impl->impls[i];

        if (!joyImpl.hasValue())
            continue; // Empty slot

        if (za::anyOf(connectedIds, connectedIds + connectedCount, [&](const SDL_JoystickID id) {
            return id == joyImpl->id;
        }))
            continue; // Not newly disconnected

        ZA_ASSERT(joyImpl->handle != nullptr);
        SDL_CloseJoystick(joyImpl->handle);

        ZA_ASSERT(joyImpl.hasValue());
        joyImpl.reset();

        m_impl->capabilities[i]    = {};
        m_impl->states[i]          = {};
        m_impl->identifications[i] = {};
    }

    ////////////////////////////////////////////////////////////
    // Find newly connected joysticks
    for (za::SizeT iConnected = 0u; iConnected < connectedCount; ++iConnected)
    {
        const SDL_JoystickID id = connectedIds[iConnected];

        if (za::anyOf(m_impl->impls, m_impl->impls + Joystick::MaxCount, [&](const za::Optional<JoystickImpl>& impl) {
            return impl.hasValue() && impl->id == id;
        }))
            continue; // Not newly connected

        // Find an empty slot
        for (za::SizeT iImpl = 0u; iImpl < Joystick::MaxCount; ++iImpl)
        {
            auto& joyImpl = m_impl->impls[iImpl];

            if (joyImpl.hasValue())
                continue; // Used slot

            joyImpl.emplace();
            joyImpl->id     = id;
            joyImpl->handle = SDL_OpenJoystick(id);

            if (joyImpl->handle == nullptr)
            {
                priv::errMsg("Failed to open joystick: {}", SDL_GetError());
                joyImpl.reset();
            }
            else
            {
                m_impl->capabilities[iImpl]    = getCapabilitiesFromSDL(sdlLayer, *joyImpl->handle);
                m_impl->identifications[iImpl] = getIdentificationFromSDL(sdlLayer, *joyImpl->handle);
            }

            break;
        }
    }

    ////////////////////////////////////////////////////////////
    // Update all joysticks
}


////////////////////////////////////////////////////////////
JoystickManager::JoystickManager()
{
    if (!SDL_InitSubSystem(SDL_INIT_JOYSTICK))
        errMsg("Failed to initialize the joystick subsystem: {}", SDL_GetError());

    SDL_SetJoystickEventsEnabled(false);
    SDL_SetEventEnabled(SDL_EVENT_JOYSTICK_ADDED, true);
    SDL_SetEventEnabled(SDL_EVENT_JOYSTICK_REMOVED, true);
}


////////////////////////////////////////////////////////////
JoystickManager::~JoystickManager()
{
    for (auto& joyImpl : m_impl->impls)
        if (joyImpl.hasValue())
            SDL_CloseJoystick(joyImpl->handle);

    SDL_QuitSubSystem(SDL_INIT_JOYSTICK);
}

} // namespace za::priv
