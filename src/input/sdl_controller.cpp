//  MinkowskiKart - a fun racing game with go-kart
//  Copyright (C) 2020 MinkowskiKart-Team
//
//  This program is free software; you can redistribute it and/or
//  modify it under the terms of the GNU General Public License
//  as published by the Free Software Foundation; either version 3
//  of the License, or (at your option) any later version.
//
//  This program is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU General Public License for more details.
//
//  You should have received a copy of the GNU General Public License
//  along with this program; if not, write to the Free Software
//  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

#ifndef SERVER_ONLY

#include "input/sdl_controller.hpp"
#include "config/user_config.hpp"
#include "guiengine/message_queue.hpp"
#include "input/device_config.hpp"
#include "input/device_manager.hpp"
#include "input/gamepad_device.hpp"
#include "input/input_manager.hpp"
#include "utils/constants.hpp"
#include "utils/log.hpp"
#include "utils/time.hpp"
#include "utils/string_utils.hpp"
#include "utils/translation.hpp"

#include <SDL_version.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

// ----------------------------------------------------------------------------
SDLController::SDLController(int device_id)
             : m_gamepad(NULL)
{
    m_last_power_level_time = StkTime::getMonoTimeMs();
    m_irr_event = {};
    m_irr_event.EventType = irr::EET_JOYSTICK_INPUT_EVENT;
    memset(m_prev_axes, 0,
        irr::SEvent::SJoystickEvent::NUMBER_OF_AXES * sizeof(int16_t));
    m_game_controller = NULL;
    m_joystick = NULL;
    m_haptic = NULL;
    m_haptic_rumble = false;
    m_auto_center = 0;
    m_id = -1;
    m_look_yaw = 0.0f;
    m_look_pitch = 0.0f;

    if (SDL_IsGameController(device_id))
    {
        m_game_controller = SDL_GameControllerOpen(device_id);
        if (!m_game_controller)
            throw std::runtime_error(SDL_GetError());
        m_joystick = SDL_GameControllerGetJoystick(m_game_controller);
        if (!m_joystick)
        {
            SDL_GameControllerClose(m_game_controller);
            throw std::runtime_error(SDL_GetError());
        }
    }
    else
    {
        m_joystick = SDL_JoystickOpen(device_id);
        if (!m_joystick)
            throw std::runtime_error(SDL_GetError());
    }

    m_id = SDL_JoystickInstanceID(m_joystick);
    if (m_id < 0)
    {
        if (m_game_controller)
            SDL_GameControllerClose(m_game_controller);
        else
            SDL_JoystickClose(m_joystick);
        throw std::runtime_error(SDL_GetError());
    }

    m_irr_event.JoystickEvent.Joystick = m_id;
    const char* name_cstr = SDL_JoystickName(m_joystick);
    if (name_cstr == NULL)
    {
        if (m_game_controller)
            SDL_GameControllerClose(m_game_controller);
        else
            SDL_JoystickClose(m_joystick);
        throw std::runtime_error("missing name for joystick");
    }
    std::string name = name_cstr;
#ifdef WIN32
    // SDL added #number to xinput controller which is its user id, we remove
    // it manually to allow hotplugging to get the same config each time
    // user id ranges from 0-3
    // From GetXInputName(const Uint8 userid, BYTE SubType) in
    // SDL_xinputjoystick.c
    if ((name.size() > 7 &&
        name.compare(0, 7, "XInput ") == 0 && name[name.size() - 2] == '#') ||
        (name.size() > 16 &&
        name.compare(0, 16, "X360 Controller ") == 0 && name[name.size() - 2] == '#'))
        name.erase(name.length() - 3);
#endif

    m_buttons = SDL_JoystickNumButtons(m_joystick);
    if (m_buttons < 0)
    {
        if (m_game_controller)
            SDL_GameControllerClose(m_game_controller);
        else
            SDL_JoystickClose(m_joystick);
        throw std::runtime_error(SDL_GetError());
    }

    m_axes = SDL_JoystickNumAxes(m_joystick);
    if (m_axes < 0)
    {
        if (m_game_controller)
            SDL_GameControllerClose(m_game_controller);
        else
            SDL_JoystickClose(m_joystick);
        throw std::runtime_error(SDL_GetError());
    }

    m_hats = SDL_JoystickNumHats(m_joystick);
    if (m_hats < 0)
    {
        if (m_game_controller)
            SDL_GameControllerClose(m_game_controller);
        else
            SDL_JoystickClose(m_joystick);
        throw std::runtime_error(SDL_GetError());
    }

    Log::info("SDLController",
        "%s plugged in: buttons: %d, axes: %d, hats: %d.", name.c_str(),
        m_buttons, m_axes, m_hats);
    if (m_game_controller && SDL_GameControllerName(m_game_controller))
    {
        Log::info("SDLController", "%s uses game controller mapping %s.",
            name.c_str(), SDL_GameControllerName(m_game_controller));
    }

    if (m_buttons > irr::SEvent::SJoystickEvent::NUMBER_OF_BUTTONS)
        m_buttons = irr::SEvent::SJoystickEvent::NUMBER_OF_BUTTONS;
    if (m_axes > irr::SEvent::SJoystickEvent::NUMBER_OF_AXES)
        m_axes = irr::SEvent::SJoystickEvent::NUMBER_OF_AXES;
    // We store hats event with 4 buttons
    int max_buttons_with_hats =
        irr::SEvent::SJoystickEvent::NUMBER_OF_BUTTONS - (m_hats * 4);
    if (m_buttons > max_buttons_with_hats)
        m_hats = 0;
    else
        m_buttons += m_hats * 4;
    // Save previous axes values for input sensing
    for (int i = 0; i < m_axes; i++)
        m_prev_axes[i] = SDL_JoystickGetAxis(m_joystick, i);

    DeviceManager* dm = input_manager->getDeviceManager();
    GamepadConfig* cfg = NULL;
    bool created = false;

    if (dm->getConfigForGamepad(m_id, name, &cfg) == true)
    {
        Log::info("SDLController", "creating new configuration for %s.",
            name.c_str());
        created = true;
    }

    std::string mapping_string;
    if (m_game_controller)
    {
        char* mapping = SDL_GameControllerMapping(m_game_controller);
        if (mapping)
        {
            mapping_string = mapping;
            SDL_free(mapping);
        }
    }
    bool is_playstation = false;
#if SDL_VERSION_ATLEAST(2, 0, 14)
    if (m_game_controller)
    {
        // Steam Input shows every gamepad as one for the Xbox
        const SDL_GameControllerType type =
            SDL_GameControllerGetType(m_game_controller);
        is_playstation = type == SDL_CONTROLLER_TYPE_PS3 ||
                         type == SDL_CONTROLLER_TYPE_PS4 ||
                         type == SDL_CONTROLLER_TYPE_PS5;
    }
#endif
    cfg->initSDLController(mapping_string, m_buttons, m_axes, m_hats,
                           is_playstation);
    if (created)
        cfg->initSDLMapping();
    cfg->setPlugged();

    for (int i = 0; i < dm->getGamePadAmount(); i++)
    {
        GamePadDevice* d = dm->getGamePad(i);
        if (d->getName() == name && !d->isConnected())
        {
            m_gamepad = d;
            d->setConnected(true);
            d->setIrrIndex(m_id);
            d->setConfiguration(cfg);
            if (created)
                dm->save();
            goto finish;
        }
    }

    m_gamepad = new GamePadDevice(m_id, name, m_axes, m_buttons, cfg);
    dm->addGamepad(m_gamepad);
    if (created)
        dm->save();

finish:
    m_haptic = SDL_HapticOpenFromJoystick(m_joystick);
    if (m_haptic)
    {
        m_haptic_rumble = SDL_HapticRumbleInit(m_haptic) == 0;
        updateAutoCenter(getGamePadDevice()->getAutoCenterStrength());
    }
}   // SDLController

// ----------------------------------------------------------------------------
SDLController::~SDLController()
{
    Log::info("SDLController", "%s unplugged.", SDL_JoystickName(m_joystick));
    if (m_game_controller)
        SDL_GameControllerClose(m_game_controller);
    else
        SDL_JoystickClose(m_joystick);
    if (m_haptic)
        SDL_HapticClose(m_haptic);
    m_gamepad->getConfiguration()->unPlugged();
    m_gamepad->setIrrIndex(-1);
    m_gamepad->setConnected(false);
}   // ~SDLController

// ----------------------------------------------------------------------------
/** SDL only sends event when axis moves, so we need to send previously saved
 *  event for correct input sensing. */
void SDLController::handleAxisInputSense(const SDL_Event& event)
{
    int axis_idx = event.jaxis.axis;
    if (axis_idx >= m_axes)
        return;
    if (event.jaxis.value == m_prev_axes[axis_idx])
        return;
    input_manager->dispatchInput(Input::IT_STICKMOTION,
        m_irr_event.JoystickEvent.Joystick, axis_idx, Input::AD_NEUTRAL,
        m_prev_axes[axis_idx]);
}   // handleAxisInputSense

// ----------------------------------------------------------------------------
void SDLController::checkPowerLevel()
{
#if SDL_VERSION_ATLEAST(2, 0, 4)
    const uint64_t time_now = StkTime::getMonoTimeMs();
    if (time_now > m_last_power_level_time + 60000)
    {
        m_last_power_level_time = time_now;
        SDL_JoystickPowerLevel pl = SDL_JoystickCurrentPowerLevel(m_joystick);
        if (pl == SDL_JOYSTICK_POWER_EMPTY || pl == SDL_JOYSTICK_POWER_LOW)
        {
            core::stringw msg =
                _("%s has low battery level.", SDL_JoystickName(m_joystick));
            MessageQueue::add(MessageQueue::MT_ERROR, msg);
            // Check 5 min later
            m_last_power_level_time += 240000;
        }
    }
#endif
}   // checkPowerLevel

// ----------------------------------------------------------------------------
/** Lets the gamepad vibrate, as strong as the player wants it.
 *  \param strength_low, strength_high Strength of the slow and of the fast motor.
 *         Values outside of 0 to 1 are clamped.
 */
void SDLController::doRumble(float strength_low, float strength_high, uint32_t duration_ms)
{
    const float strength =
        std::max(0, std::min((int)UserConfigParams::m_rumble_strength, 100)) /
        100.0f;
    strength_low  = std::max(0.0f, std::min(strength_low,  1.0f)) * strength;
    strength_high = std::max(0.0f, std::min(strength_high, 1.0f)) * strength;
    if (strength_low <= 0.0f && strength_high <= 0.0f)
        return;

    if (m_haptic && m_haptic_rumble)
    {
        SDL_HapticRumblePlay(m_haptic, (strength_low + strength_high) / 2, duration_ms);
    }
    else
    {
#if SDL_VERSION_ATLEAST(2,0,9)
        // Not every joystick is a game controller for SDL
        SDL_JoystickRumble(m_joystick, (uint16_t)(strength_low * 65535.0f),
                           (uint16_t)(strength_high * 65535.0f), duration_ms);
#endif
    }
}   // doRumble

// ----------------------------------------------------------------------------
/** The right stick turns the view while it is held, unless the player uses it for
 *  something else. Called once per frame.
 *  \param[out] yaw, pitch How far the view is turned to the right and up
 *              (radians), both 0 once when the player looks ahead again.
 *  \return False if the stick is not used. The view may then be turned with the
 *          mouse and must stay like it is.
 */
bool SDLController::updateLook(float dt, float* yaw, float* pitch)
{
    const float DEADZONE  = 0.2f;
    const float MAX_YAW   = 110.0f * DEGREE_TO_RAD;
    const float MAX_PITCH = 40.0f * DEGREE_TO_RAD;
    // How fast the view follows the stick (1/s)
    const float SPEED     = 15.0f;

    float target_yaw = 0.0f, target_pitch = 0.0f;
    const GamepadConfig* config =
        static_cast<GamepadConfig*>(m_gamepad->getConfiguration());
    if (m_game_controller && config->isEnabled() && config->isRightStickFree())
    {
        const float x = SDL_GameControllerGetAxis(m_game_controller,
            SDL_CONTROLLER_AXIS_RIGHTX) / 32767.0f;
        const float y = SDL_GameControllerGetAxis(m_game_controller,
            SDL_CONTROLLER_AXIS_RIGHTY) / 32767.0f;
        const float length = sqrtf(x * x + y * y);
        if (length > DEADZONE)
        {
            const float scale = (std::min(length, 1.0f) - DEADZONE) /
                                ((1.0f - DEADZONE) * length);
            target_yaw   =  x * scale * MAX_YAW;
            target_pitch = -y * scale * MAX_PITCH;
        }
    }
    const bool is_released = target_yaw == 0.0f && target_pitch == 0.0f;
    if (is_released && m_look_yaw == 0.0f && m_look_pitch == 0.0f)
        return false;

    const float f = 1.0f - expf(-SPEED * std::max(dt, 0.0f));
    m_look_yaw   += (target_yaw   - m_look_yaw)   * f;
    m_look_pitch += (target_pitch - m_look_pitch) * f;
    if (is_released && fabsf(m_look_yaw) + fabsf(m_look_pitch) < 0.005f)
        m_look_yaw = m_look_pitch = 0.0f;
    *yaw   = m_look_yaw;
    *pitch = m_look_pitch;
    return true;
}   // updateLook

// ----------------------------------------------------------------------------
void SDLController::updateAutoCenter(int state)
{
    m_auto_center = state;
    SDL_HapticSetAutocenter(m_haptic, m_auto_center);
}

// ----------------------------------------------------------------------------
#ifdef ANDROID
void SDLController::handleDirectScanCode(const SDL_Event& event)
{
    // Android MK has custom changes in SDL2 to allow gamepad with unknown
    // button to use scan code directly
    input_manager->dispatchInput(Input::IT_STICKBUTTON,
        m_irr_event.JoystickEvent.Joystick, event.jbutton.button,
        Input::AD_POSITIVE,
        event.jbutton.state == SDL_PRESSED ? Input::MAX_VALUE : 0);
}   // handleDirectScanCode
#endif

#endif
