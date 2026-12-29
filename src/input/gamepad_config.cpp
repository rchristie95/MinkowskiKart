//
//  MinkowskiKart - a fun racing game with go-kart
//  Copyright (C) 2010-2020 MinkowskiKart-Team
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


#include "input/gamepad_config.hpp"

#include "io/xml_node.hpp"
#include "utils/log.hpp"
#include "utils/string_utils.hpp"
#include "utils/translation.hpp"

#include <SKeyMap.h>

#include <algorithm>
#include <assert.h>
#include <cstdlib>

#ifndef SERVER_ONLY
#include "input/sdl_controller.hpp"
#include <array>

enum AxisWithDirection : unsigned
{
    SDL_CONTROLLER_AXIS_LEFTX_RIGHT = SDL_CONTROLLER_BUTTON_MAX,
    SDL_CONTROLLER_AXIS_LEFTX_LEFT,
    SDL_CONTROLLER_AXIS_LEFTY_DOWN,
    SDL_CONTROLLER_AXIS_LEFTY_UP,
    SDL_CONTROLLER_AXIS_RIGHTX_RIGHT,
    SDL_CONTROLLER_AXIS_RIGHTX_LEFT,
    SDL_CONTROLLER_AXIS_RIGHTY_DOWN,
    SDL_CONTROLLER_AXIS_RIGHTY_UP,
    // Triggers only have single direction
    SDL_CONTROLLER_AXIS_TRIGGERLEFT_UP,
    SDL_CONTROLLER_AXIS_TRIGGERRIGHT_UP,
    SDL_CONTROLLER_AXIS_WITH_DIRECTION_AND_BUTTON_MAX,
};

#endif

using namespace irr;

GamepadConfig::GamepadConfig( const std::string &name,
                              const int        axis_count,
                              const int        button_count )
             : DeviceConfig()
{
    setName(name);
    m_axis_count   = axis_count;
    m_button_count = button_count;
    m_hat_count    = 0;
    m_deadzone     = 4096;
    m_desensitize  = false;
    m_use_force_feedback = true;
    m_auto_center = 20;
    m_is_playstation = false;
    setDefaultBinds();
}   // GamepadConfig

//------------------------------------------------------------------------------

GamepadConfig::GamepadConfig() : DeviceConfig()
{
    m_axis_count   = 0;
    m_button_count = 0;
    m_hat_count    = 0;
    m_deadzone     = 4096;
    m_desensitize  = false;
    m_use_force_feedback = true;
    m_auto_center = 20;
    m_is_playstation = false;
    setDefaultBinds();
}   // GamepadConfig

//------------------------------------------------------------------------------
/** Loads this configuration from the given XML node.
 *  \param config The XML tree.
 *  \return False in case of an error.
 */
bool GamepadConfig::load(const XMLNode *config)
{
    config->get("deadzone",     &m_deadzone    );
    config->get("desensitize",  &m_desensitize );
    config->get("force-feedback", &m_use_force_feedback);
    config->get("auto-center",    &m_auto_center);
    bool ok = DeviceConfig::load(config);

    if(getName()=="")
    {
        Log::error("DeviceConfig", "Unnamed joystick in config file.");
        return false;
    }
    return ok;
}   // load

// ----------------------------------------------------------------------------
/** Saves the configuration to a file. It writes the name for a gamepad
 *  config, saves the device specific parameters, and calls
 *  DeviceConfig::save() to save the rest.
 *  \param stream The stream to save to.
 */
void GamepadConfig::save (std::ofstream& stream)
{
    stream << "<gamepad name =\"" << getName()
           << "\" deadzone=\""    << m_deadzone
           << "\" desensitize=\"" << m_desensitize
           << "\" auto-center=\"" << m_auto_center
           << "\" force-feedback=\"" << m_use_force_feedback << "\" ";
    DeviceConfig::save(stream);
    stream << "</gamepad>\n\n";
}   // save

//------------------------------------------------------------------------------

void GamepadConfig::setDefaultBinds ()
{
    setBinding(PA_STEER_LEFT,   Input::IT_STICKMOTION, 0, Input::AD_NEGATIVE);
    setBinding(PA_STEER_RIGHT,  Input::IT_STICKMOTION, 0, Input::AD_POSITIVE);
    setBinding(PA_ACCEL,        Input::IT_STICKMOTION, 1, Input::AD_NEGATIVE);
    setBinding(PA_BRAKE,        Input::IT_STICKMOTION, 1, Input::AD_POSITIVE);
    setBinding(PA_FIRE,         Input::IT_STICKBUTTON, 0);
    setBinding(PA_NITRO,        Input::IT_STICKBUTTON, 1);
    setBinding(PA_DRIFT,        Input::IT_STICKBUTTON, 2);
    setBinding(PA_RESCUE,       Input::IT_STICKBUTTON, 3);
    setBinding(PA_LOOK_BACK,    Input::IT_STICKBUTTON, 4);
    setBinding(PA_PAUSE_RACE,   Input::IT_STICKBUTTON, 5);
    setBinding(PA_HEADLIGHTS,   Input::IT_NONE, 0, Input::AD_NEUTRAL);
    setBinding(PA_TRUE_DOPPLER, Input::IT_NONE, 0, Input::AD_NEUTRAL);
    setBinding(PA_CHANGE_VIEW,  Input::IT_NONE, 0, Input::AD_NEUTRAL);

    setBinding(PA_MENU_UP,      Input::IT_STICKMOTION, 1, Input::AD_NEGATIVE);
    setBinding(PA_MENU_DOWN,    Input::IT_STICKMOTION, 1, Input::AD_POSITIVE);
    setBinding(PA_MENU_LEFT,    Input::IT_STICKMOTION, 0, Input::AD_NEGATIVE);
    setBinding(PA_MENU_RIGHT,   Input::IT_STICKMOTION, 0, Input::AD_POSITIVE);
    setBinding(PA_MENU_SELECT,  Input::IT_STICKBUTTON, 6);
    setBinding(PA_MENU_CANCEL,  Input::IT_STICKBUTTON, 7);
}   // setDefaultBinds

//------------------------------------------------------------------------------
core::stringw GamepadConfig::getBindingAsString(const PlayerAction action) const
{
#ifndef SERVER_ONLY
    std::map<unsigned, core::stringw> readable =
    {{
        { SDL_CONTROLLER_BUTTON_A, "A" },
        { SDL_CONTROLLER_BUTTON_B, "B" },
        { SDL_CONTROLLER_BUTTON_X, "X" },
        { SDL_CONTROLLER_BUTTON_Y, "Y" },
        // I18N: name of buttons on gamepads
        { SDL_CONTROLLER_BUTTON_BACK, _("Back") },
        // I18N: name of buttons on gamepads
        { SDL_CONTROLLER_BUTTON_GUIDE, _("Guide") },
        // I18N: name of buttons on gamepads
        { SDL_CONTROLLER_BUTTON_START, _("Start") },
        // I18N: name of buttons on gamepads
        { SDL_CONTROLLER_BUTTON_LEFTSTICK, _("Left thumbstick press") },
        // I18N: name of buttons on gamepads
        { SDL_CONTROLLER_BUTTON_RIGHTSTICK, _("Right thumbstick press") },
        // I18N: name of buttons on gamepads
        { SDL_CONTROLLER_BUTTON_LEFTSHOULDER, _("Left shoulder") },
        // I18N: name of buttons on gamepads
        { SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, _("Right shoulder") },
        // I18N: name of buttons on gamepads
        { SDL_CONTROLLER_BUTTON_DPAD_UP, _("DPad up") },
        // I18N: name of buttons on gamepads
        { SDL_CONTROLLER_BUTTON_DPAD_DOWN, _("DPad down") },
        // I18N: name of buttons on gamepads
        { SDL_CONTROLLER_BUTTON_DPAD_LEFT, _("DPad left") },
        // I18N: name of buttons on gamepads
        { SDL_CONTROLLER_BUTTON_DPAD_RIGHT, _("DPad right") },

        // Below are extensions after SDL2 header SDL_CONTROLLER_BUTTON_MAX
        // I18N: name of buttons on gamepads
        { SDL_CONTROLLER_AXIS_LEFTX_RIGHT, _("Left thumbstick right") },
        // I18N: name of buttons on gamepads
        { SDL_CONTROLLER_AXIS_LEFTX_LEFT, _("Left thumbstick left") },
        // I18N: name of buttons on gamepads
        { SDL_CONTROLLER_AXIS_LEFTY_DOWN, _("Left thumbstick down") },
        // I18N: name of buttons on gamepads
        { SDL_CONTROLLER_AXIS_LEFTY_UP, _("Left thumbstick up") },
        // I18N: name of buttons on gamepads
        { SDL_CONTROLLER_AXIS_RIGHTX_RIGHT, _("Right thumbstick right") },
        // I18N: name of buttons on gamepads
        { SDL_CONTROLLER_AXIS_RIGHTX_LEFT, _("Right thumbstick left") },
        // I18N: name of buttons on gamepads
        { SDL_CONTROLLER_AXIS_RIGHTY_DOWN, _("Right thumbstick down") },
        // I18N: name of buttons on gamepads
        { SDL_CONTROLLER_AXIS_RIGHTY_UP, _("Right thumbstick up") },
        // I18N: name of buttons on gamepads
        { SDL_CONTROLLER_AXIS_TRIGGERLEFT_UP, _("Left trigger") },
        // I18N: name of buttons on gamepads
        { SDL_CONTROLLER_AXIS_TRIGGERRIGHT_UP, _("Right trigger") }
    }};
    if (m_is_playstation)
    {
        // I18N: name of the button with this sign on PlayStation gamepads
        readable[SDL_CONTROLLER_BUTTON_A] = _("Cross");
        // I18N: name of the button with this sign on PlayStation gamepads
        readable[SDL_CONTROLLER_BUTTON_B] = _("Circle");
        // I18N: name of the button with this sign on PlayStation gamepads
        readable[SDL_CONTROLLER_BUTTON_X] = _("Square");
        // I18N: name of the button with this sign on PlayStation gamepads
        readable[SDL_CONTROLLER_BUTTON_Y] = _("Triangle");
        // Printed like this on the gamepads, so they are not translated
        readable[SDL_CONTROLLER_BUTTON_LEFTSHOULDER]  = "L1";
        readable[SDL_CONTROLLER_BUTTON_RIGHTSHOULDER] = "R1";
        readable[SDL_CONTROLLER_AXIS_TRIGGERLEFT_UP]  = "L2";
        readable[SDL_CONTROLLER_AXIS_TRIGGERRIGHT_UP] = "R2";
        readable[SDL_CONTROLLER_BUTTON_LEFTSTICK]     = "L3";
        readable[SDL_CONTROLLER_BUTTON_RIGHTSTICK]    = "R3";
    }

    const Binding &b = getBinding(action);
    int id = b.getId();
    Input::AxisDirection ad = b.getDirection();
    Input::InputType it = b.getType();
    if (it == Input::IT_STICKBUTTON)
    {
        auto ret = m_sdl_mapping.find(std::make_tuple(id, ad));
        if (ret != m_sdl_mapping.end())
            return readable[ret->second];
    }
    else if (it == Input::IT_STICKMOTION)
    {
        auto ret = m_sdl_mapping.find(std::make_tuple(id, ad));
        if (ret != m_sdl_mapping.end())
        {
            core::stringw name = readable[ret->second];
            // A trigger has only one direction, so its name says it all
            if (b.getRange() == Input::AR_FULL &&
                m_trigger_axes.find(id) == m_trigger_axes.end())
            {
                if (ad == Input::AD_POSITIVE)
                    name += L" (-+)";
                else if (ad == Input::AD_NEGATIVE)
                    name += L" (+-)";
            }
            return name;
        }
    }
#endif
    return DeviceConfig::getBindingAsString(action);
}   // getBindingAsString

//------------------------------------------------------------------------------
/** Converts the configuration to a string.
 */
irr::core::stringw GamepadConfig::toString()
{
    irr::core::stringw returnString = "";
    returnString += getName().c_str();
    returnString += "\n";
    returnString += DeviceConfig::toString();
    return returnString;
}   // toString

// ----------------------------------------------------------------------------
bool GamepadConfig::getMappingTuple(const std::string& rhs,
                                    std::tuple<int, Input::AxisDirection>& t)
{
#ifndef SERVER_ONLY
    if (rhs[0] == 'b')
    {
        int button = -1;
        if (StringUtils::fromString(&rhs[1], button) && button >= 0)
        {
            std::get<0>(t) = button;
            std::get<1>(t) = Input::AD_NEUTRAL;
            return true;
        }
    }
    if (rhs[0] == 'h')
    {
        int hat = -1;
        if (StringUtils::fromString(&rhs[1], hat) && hat >= 0)
        {
            int direction = -1;
            if (rhs.size() > 3 &&
                StringUtils::fromString(&rhs[3], direction) && direction >= 0)
            {
                if (m_hat_count == 0)
                    return false;
                int hat_start = m_button_count - (m_hat_count * 4);
                switch (direction)
                {
                case 1:
                {
                    std::get<0>(t) = hat_start + (hat * 4);
                    std::get<1>(t) = Input::AD_NEUTRAL;
                    return true;
                }
                case 2:
                {
                    std::get<0>(t) = hat_start + (hat * 4) + 1;
                    std::get<1>(t) = Input::AD_NEUTRAL;
                    return true;
                }
                case 4:
                {
                    std::get<0>(t) = hat_start + (hat * 4) + 2;
                    std::get<1>(t) = Input::AD_NEUTRAL;
                    return true;
                }
                case 8:
                {
                    std::get<0>(t) = hat_start + (hat * 4) + 3;
                    std::get<1>(t) = Input::AD_NEUTRAL;
                    return true;
                }
                default:
                    break;
                }
            }
        }
    }
    if ((rhs[0] == '+' || rhs[0] == '-') && rhs[1] == 'a' && rhs.size() > 2)
    {
        int axis = -1;
        if (StringUtils::fromString(&rhs[2], axis) && axis >= 0)
        {
            std::get<0>(t) = axis;
            bool positive = rhs[0] == '+';
            // Inverted axis
            if (rhs.back() == '~')
                positive = !positive;
            std::get<1>(t) = positive ?
                Input::AD_POSITIVE : Input::AD_NEGATIVE;
            return true;
        }
    }
#endif
    return false;
}   // getMappingTuple

// ----------------------------------------------------------------------------
/** Reads which button and axis has which place on the gamepad.
 *  \param mapping The mapping of SDL, empty if this is not a gamepad for it.
 *  \param is_playstation If the buttons have the names of a PlayStation gamepad.
 */
void GamepadConfig::initSDLController(const std::string& mapping, int buttons,
                                      int axes, int hats, bool is_playstation)
{
    m_is_playstation = is_playstation;
    if (!m_sdl_mapping.empty() ||
        m_axis_count > 0 || m_button_count > 0 || m_hat_count > 0)
        return;

    m_button_count = buttons;
    m_axis_count = axes;
    m_hat_count = hats;
#ifndef SERVER_ONLY
    if (mapping.empty())
        return;

    // We need to maunally parse the mapping as API from SDL2 is not enough
    std::map<std::string, int> lhs_mapping =
    {
        { "a", SDL_CONTROLLER_BUTTON_A },
        { "b", SDL_CONTROLLER_BUTTON_B },
        { "x", SDL_CONTROLLER_BUTTON_X },
        { "y", SDL_CONTROLLER_BUTTON_Y },
        { "back", SDL_CONTROLLER_BUTTON_BACK },
        { "guide", SDL_CONTROLLER_BUTTON_GUIDE },
        { "start", SDL_CONTROLLER_BUTTON_START },
        { "leftstick", SDL_CONTROLLER_BUTTON_LEFTSTICK },
        { "rightstick", SDL_CONTROLLER_BUTTON_RIGHTSTICK },
        { "leftshoulder", SDL_CONTROLLER_BUTTON_LEFTSHOULDER },
        { "rightshoulder", SDL_CONTROLLER_BUTTON_RIGHTSHOULDER },
        { "dpup", SDL_CONTROLLER_BUTTON_DPAD_UP },
        { "dpdown", SDL_CONTROLLER_BUTTON_DPAD_DOWN },
        { "dpleft", SDL_CONTROLLER_BUTTON_DPAD_LEFT },
        { "dpright", SDL_CONTROLLER_BUTTON_DPAD_RIGHT },
        { "+leftx", SDL_CONTROLLER_AXIS_LEFTX_RIGHT },
        { "-leftx", SDL_CONTROLLER_AXIS_LEFTX_LEFT },
        { "+lefty", SDL_CONTROLLER_AXIS_LEFTY_DOWN },
        { "-lefty", SDL_CONTROLLER_AXIS_LEFTY_UP },
        { "+rightx", SDL_CONTROLLER_AXIS_RIGHTX_RIGHT },
        { "-rightx", SDL_CONTROLLER_AXIS_RIGHTX_LEFT },
        { "+righty", SDL_CONTROLLER_AXIS_RIGHTY_DOWN },
        { "-righty", SDL_CONTROLLER_AXIS_RIGHTY_UP },
        { "lefttrigger", SDL_CONTROLLER_AXIS_TRIGGERLEFT_UP },
        { "righttrigger", SDL_CONTROLLER_AXIS_TRIGGERRIGHT_UP }
    };

    std::vector<std::string> m1 = StringUtils::split(mapping, ',');
    for (unsigned i = 2; i < m1.size(); i++)
    {
        std::vector<std::string> m2 = StringUtils::split(m1[i], ':');
        if (m2.size() != 2)
            continue;
        std::string& lhs = m2[0];
        std::string& rhs = m2[1];
        if (lhs.empty() || rhs.size() < 2)
            continue;
        std::tuple<int, Input::AxisDirection> t;
        auto ret = lhs_mapping.find(lhs);
        if (ret != lhs_mapping.end())
        {
            const bool is_trigger = (lhs.compare("lefttrigger") == 0 ||
                lhs.compare("righttrigger") == 0) && rhs[0] == 'a';
            if (is_trigger)
            {
                // If trigger direction is not specified use positive
                rhs.insert(0, "+");
            }
            bool found = getMappingTuple(rhs, t);
            if (found)
            {
                m_sdl_mapping[t] = ret->second;
                // Without a sign the trigger uses the whole axis: it rests at
                // one end and is half pressed at 0
                if (is_trigger)
                    m_trigger_axes[std::get<0>(t)] = std::get<1>(t);
            }
            continue;
        }

        // Combined axes handling, extract them manually
        std::array<const char*, 4> axes =
        {{
            "leftx", "lefty", "rightx", "righty"
        }};
        for (const char* a : axes)
        {
            if (lhs.compare(a) == 0)
            {
                if ((rhs[0] == '+' || rhs[0] == '-') && rhs[1] == 'a')
                {
                    // Single half axis
                    lhs.insert(0, rhs[0] == '+' ? "+" : "-");
                    auto ret = lhs_mapping.find(lhs);
                    if (ret != lhs_mapping.end())
                    {
                        bool found = getMappingTuple(rhs, t);
                        if (found)
                            m_sdl_mapping[t] = ret->second;
                    }
                }
                else if (rhs[0] == 'a')
                {
                    auto ret = lhs_mapping.find(std::string("+") + a);
                    if (ret != lhs_mapping.end())
                    {
                        bool found = getMappingTuple(std::string("+") + rhs, t);
                        if (found)
                            m_sdl_mapping[t] = ret->second;
                    }
                    ret = lhs_mapping.find(std::string("-") + a);
                    if (ret != lhs_mapping.end())
                    {
                        bool found = getMappingTuple(std::string("-") + rhs, t);
                        if (found)
                            m_sdl_mapping[t] = ret->second;
                    }
                }
            }
        }
    }

    // Save axes mapped to digital buttons
    for (int i = 0; i < axes; i++)
    {
        auto a1 = m_sdl_mapping.find(std::make_tuple(i, Input::AD_POSITIVE));
        auto a2 = m_sdl_mapping.find(std::make_tuple(i, Input::AD_NEGATIVE));
        if (a1 != m_sdl_mapping.end() && a2 != m_sdl_mapping.end())
        {
            if (a1->second < SDL_CONTROLLER_BUTTON_MAX &&
                a2->second < SDL_CONTROLLER_BUTTON_MAX)
                m_digital_axes.insert(i);
        }
    }
    bindNewActions();
#endif
}   // initSDLController

// ----------------------------------------------------------------------------
/** A loaded configuration may be older than some actions. They get the button
 *  they have in a new configuration, if the player doesn't use it yet. */
void GamepadConfig::bindNewActions()
{
#ifndef SERVER_ONLY
    if (m_new_actions.empty())
        return;
    const std::map<PlayerAction, int> buttons =
    {
        { PA_HEADLIGHTS,   SDL_CONTROLLER_BUTTON_RIGHTSTICK },
#ifndef __SWITCH__
        { PA_TRUE_DOPPLER, SDL_CONTROLLER_BUTTON_LEFTSTICK },
#endif
        { PA_CHANGE_VIEW,  SDL_CONTROLLER_BUTTON_DPAD_UP }
    };
    for (PlayerAction action : m_new_actions)
    {
        auto button = buttons.find(action);
        if (button == buttons.end() ||
            getBinding(action).getType() != Input::IT_NONE)
            continue;
        for (auto& p : m_sdl_mapping)
        {
            std::tuple<int, Input::AxisDirection> t = p.first;
            if (p.second == button->second)
                setBindingFromTuple(action, t);
        }
    }
    removeNewConflicts(*this);
#endif
}   // bindNewActions

// ----------------------------------------------------------------------------
/** Goes back to the bindings that this gamepad gets when it is new. */
void GamepadConfig::restoreDefaults()
{
    setDefaultBinds();
    initSDLMapping();
}   // restoreDefaults

// ----------------------------------------------------------------------------
/** Like in the base class. But if the player has not bound this button for the
 *  menus, then the D-pad, the left stick and the buttons A and B do what they do
 *  in every game: there is only one binding per action, and a player who changed
 *  one must still be able to use the menus.
 */
bool GamepadConfig::getMenuAction(Input::InputType type, const int id,
                                  int* value, PlayerAction* action /* out */)
{
    if (DeviceConfig::getMenuAction(type, id, value, action))
        return true;
#ifndef SERVER_ONLY
    if (!isEnabled())
        return false;
    Input::AxisDirection direction = Input::AD_NEUTRAL;
    if (type == Input::IT_STICKMOTION)
        direction = *value > 0 ? Input::AD_POSITIVE : Input::AD_NEGATIVE;
    else if (type != Input::IT_STICKBUTTON)
        return false;
    auto it = m_sdl_mapping.find(std::make_tuple(id, direction));
    if (it == m_sdl_mapping.end())
        return false;
    switch (it->second)
    {
    case SDL_CONTROLLER_BUTTON_DPAD_UP:
    case SDL_CONTROLLER_AXIS_LEFTY_UP:
        *action = PA_MENU_UP;
        return true;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
    case SDL_CONTROLLER_AXIS_LEFTY_DOWN:
        *action = PA_MENU_DOWN;
        return true;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
    case SDL_CONTROLLER_AXIS_LEFTX_LEFT:
        *action = PA_MENU_LEFT;
        return true;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
    case SDL_CONTROLLER_AXIS_LEFTX_RIGHT:
        *action = PA_MENU_RIGHT;
        return true;
    case SDL_CONTROLLER_BUTTON_A:
        *action = PA_MENU_SELECT;
        return true;
    case SDL_CONTROLLER_BUTTON_B:
        *action = PA_MENU_CANCEL;
        return true;
    default:
        break;
    }
#endif
    return false;
}   // getMenuAction

// ----------------------------------------------------------------------------
/** Returns if an action uses the whole range of this axis, like for a trigger or
 *  a pedal, which rest at one end and not in the middle.
 *  \param in_menu If the actions for the menus are meant, or those for driving.
 */
bool GamepadConfig::hasWholeAxisBinding(int axis, bool in_menu) const
{
    const int first = in_menu ? PA_FIRST_MENU_ACTION : PA_FIRST_GAME_ACTION;
    const int last  = in_menu ? PA_LAST_MENU_ACTION  : PA_LAST_GAME_ACTION;
    for (int i = first; i <= last; i++)
    {
        const Binding& b = getBinding(i);
        if (b.getType() == Input::IT_STICKMOTION && b.getId() == axis &&
            b.getRange() == Input::AR_FULL)
            return true;
    }
    return false;
}   // hasWholeAxisBinding

// ----------------------------------------------------------------------------
/** Returns if a stick or trigger is moved by more than half of its way, with the
 *  value of its axis as SDL reports it. */
bool GamepadConfig::isPressed(int axis, int value) const
{
    Input::AxisDirection direction;
    if (isTriggerAxis(axis, &direction))
        return direction == Input::AD_NEGATIVE ? value < 0 : value > 0;
    return std::abs(value) > Input::MAX_VALUE / 2;
}   // isPressed

// ----------------------------------------------------------------------------
/** Returns if the right stick has no action, so that the player can look around
 *  with it. */
bool GamepadConfig::isRightStickFree() const
{
#ifndef SERVER_ONLY
    for (auto& p : m_sdl_mapping)
    {
        if (p.second < SDL_CONTROLLER_AXIS_RIGHTX_RIGHT ||
            p.second > SDL_CONTROLLER_AXIS_RIGHTY_UP)
            continue;
        const Input::InputType type =
            std::get<1>(p.first) == Input::AD_NEUTRAL ? Input::IT_STICKBUTTON :
                                                        Input::IT_STICKMOTION;
        for (int i = PA_FIRST_GAME_ACTION; i <= PA_LAST_GAME_ACTION; i++)
        {
            if (getBinding(i).getType() == type &&
                getBinding(i).getId() == std::get<0>(p.first))
                return false;
        }
    }
#endif
    return true;
}   // isRightStickFree

// ----------------------------------------------------------------------------
/** How far a trigger or pedal is pressed, without the play at both ends: a worn
 *  one doesn't rest exactly at 0 and doesn't reach the end.
 *  \param value From 0 to 32767.
 *  \param deadzone Up to this value it counts as released.
 *  \return From 0 (released) to 32767 (fully pressed).
 */
int GamepadConfig::getPressure(int value, int deadzone)
{
    const int full = Input::MAX_VALUE * 95 / 100;
    deadzone = std::max(0, std::min(deadzone, Input::MAX_VALUE / 2));
    if (value <= deadzone)
        return 0;
    if (value >= full)
        return Input::MAX_VALUE - 1;
    return 1 + (int)((Input::MAX_VALUE - 2) *
                     ((float)(value - deadzone) / (full - deadzone)));
}   // getPressure

// ----------------------------------------------------------------------------
void GamepadConfig::setBindingFromTuple(const PlayerAction action,
                                      std::tuple<int, Input::AxisDirection>& t)
{
#ifndef SERVER_ONLY
    int id = std::get<0>(t);
    Input::AxisDirection ad = std::get<1>(t);
    Input::InputType type = ad ==
        Input::AD_NEUTRAL ? Input::IT_STICKBUTTON : Input::IT_STICKMOTION;
    const bool is_whole = type == Input::IT_STICKMOTION &&
        m_trigger_axes.find(id) != m_trigger_axes.end();
    setBinding(action, type, id, ad,
               is_whole ? Input::AR_FULL : Input::AR_HALF);
#endif
}   // setBindingFromTuple

// ----------------------------------------------------------------------------
void GamepadConfig::initSDLMapping()
{
#ifndef SERVER_ONLY
    if (m_sdl_mapping.empty())
        return;
    std::map<int, std::tuple<int, Input::AxisDirection> > actions_map;
    for (auto& p : m_sdl_mapping)
        actions_map[p.second] = p.first;

    bool has_direction = false;
    // Some old gamepad map axes to DPad, handle it too
    bool use_axes_direction = false;
    if (actions_map.find(SDL_CONTROLLER_AXIS_LEFTX_RIGHT) != actions_map.end() &&
        actions_map.find(SDL_CONTROLLER_AXIS_LEFTX_LEFT) != actions_map.end() &&
        actions_map.find(SDL_CONTROLLER_AXIS_LEFTY_DOWN) != actions_map.end() &&
        actions_map.find(SDL_CONTROLLER_AXIS_LEFTY_UP) != actions_map.end())
    {
        has_direction = true;
        use_axes_direction = true;
    }
    if (actions_map.find(SDL_CONTROLLER_BUTTON_DPAD_UP) != actions_map.end() &&
        actions_map.find(SDL_CONTROLLER_BUTTON_DPAD_DOWN) != actions_map.end() &&
        actions_map.find(SDL_CONTROLLER_BUTTON_DPAD_LEFT) != actions_map.end() &&
        actions_map.find(SDL_CONTROLLER_BUTTON_DPAD_RIGHT) != actions_map.end())
    {
        has_direction = true;
    }
    if (!has_direction)
        return;
    if (use_axes_direction)
    {
        setBindingFromTuple(PA_STEER_LEFT, actions_map.at(SDL_CONTROLLER_AXIS_LEFTX_LEFT));
        setBindingFromTuple(PA_STEER_RIGHT, actions_map.at(SDL_CONTROLLER_AXIS_LEFTX_RIGHT));
        setBindingFromTuple(PA_ACCEL, actions_map.at(SDL_CONTROLLER_AXIS_LEFTY_UP));
        setBindingFromTuple(PA_BRAKE, actions_map.at(SDL_CONTROLLER_AXIS_LEFTY_DOWN));
        setBindingFromTuple(PA_MENU_UP, actions_map.at(SDL_CONTROLLER_AXIS_LEFTY_UP));
        setBindingFromTuple(PA_MENU_DOWN, actions_map.at(SDL_CONTROLLER_AXIS_LEFTY_DOWN));
        setBindingFromTuple(PA_MENU_LEFT, actions_map.at(SDL_CONTROLLER_AXIS_LEFTX_LEFT));
        setBindingFromTuple(PA_MENU_RIGHT, actions_map.at(SDL_CONTROLLER_AXIS_LEFTX_RIGHT));
    }
    else
    {
        setBindingFromTuple(PA_STEER_LEFT, actions_map.at(SDL_CONTROLLER_BUTTON_DPAD_LEFT));
        setBindingFromTuple(PA_STEER_RIGHT, actions_map.at(SDL_CONTROLLER_BUTTON_DPAD_RIGHT));
        setBindingFromTuple(PA_ACCEL, actions_map.at(SDL_CONTROLLER_BUTTON_DPAD_UP));
        setBindingFromTuple(PA_BRAKE, actions_map.at(SDL_CONTROLLER_BUTTON_DPAD_DOWN));
        setBindingFromTuple(PA_MENU_UP, actions_map.at(SDL_CONTROLLER_BUTTON_DPAD_UP));
        setBindingFromTuple(PA_MENU_DOWN, actions_map.at(SDL_CONTROLLER_BUTTON_DPAD_DOWN));
        setBindingFromTuple(PA_MENU_LEFT, actions_map.at(SDL_CONTROLLER_BUTTON_DPAD_LEFT));
        setBindingFromTuple(PA_MENU_RIGHT, actions_map.at(SDL_CONTROLLER_BUTTON_DPAD_RIGHT));
    }
    // Goto fallback if not all required bindings are found
    if (actions_map.find(SDL_CONTROLLER_BUTTON_A) == actions_map.end())
        goto fallback;
    if (actions_map.find(SDL_CONTROLLER_BUTTON_B) == actions_map.end())
        goto fallback;
    if (actions_map.find(SDL_CONTROLLER_BUTTON_X) == actions_map.end())
        goto fallback;
    if (actions_map.find(SDL_CONTROLLER_BUTTON_Y) == actions_map.end())
        goto fallback;
    if (actions_map.find(SDL_CONTROLLER_BUTTON_BACK) == actions_map.end())
        goto fallback;
    if (actions_map.find(SDL_CONTROLLER_BUTTON_START) == actions_map.end())
        goto fallback;
    // Optional, not every gamepad has a button for it
    if (actions_map.find(SDL_CONTROLLER_BUTTON_RIGHTSTICK) != actions_map.end())
        setBindingFromTuple(PA_HEADLIGHTS, actions_map.at(SDL_CONTROLLER_BUTTON_RIGHTSTICK));
#ifndef __SWITCH__
    if (actions_map.find(SDL_CONTROLLER_BUTTON_LEFTSTICK) != actions_map.end())
        setBindingFromTuple(PA_TRUE_DOPPLER, actions_map.at(SDL_CONTROLLER_BUTTON_LEFTSTICK));
#endif
    // The DPad is only free if the left stick steers
    if (use_axes_direction &&
        actions_map.find(SDL_CONTROLLER_BUTTON_DPAD_UP) != actions_map.end())
        setBindingFromTuple(PA_CHANGE_VIEW, actions_map.at(SDL_CONTROLLER_BUTTON_DPAD_UP));
    // If shoulder buttons are found change acceleration handling because some
    // stick may not handle acceleration and steering good together
    if (actions_map.find(SDL_CONTROLLER_BUTTON_LEFTSHOULDER) != actions_map.end() &&
        actions_map.find(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) != actions_map.end())
    {
#ifdef __SWITCH__
        setBindingFromTuple(PA_ACCEL, actions_map.at(SDL_CONTROLLER_BUTTON_A));
        setBindingFromTuple(PA_BRAKE, actions_map.at(SDL_CONTROLLER_BUTTON_B));
        setBindingFromTuple(PA_FIRE, actions_map.at(SDL_CONTROLLER_BUTTON_X));
        setBindingFromTuple(PA_LOOK_BACK, actions_map.at(SDL_CONTROLLER_BUTTON_Y));
        // Split joycons will only have one minus button (left joycon)
        setBindingFromTuple(PA_RESCUE, actions_map.at(SDL_CONTROLLER_BUTTON_LEFTSTICK));
#else
        if (actions_map.find(SDL_CONTROLLER_AXIS_TRIGGERLEFT_UP) != actions_map.end() &&
            actions_map.find(SDL_CONTROLLER_AXIS_TRIGGERRIGHT_UP) != actions_map.end())
        {
            // What players know from other racing games
            setBindingFromTuple(PA_ACCEL, actions_map.at(SDL_CONTROLLER_AXIS_TRIGGERRIGHT_UP));
            setBindingFromTuple(PA_BRAKE, actions_map.at(SDL_CONTROLLER_AXIS_TRIGGERLEFT_UP));
            setBindingFromTuple(PA_FIRE, actions_map.at(SDL_CONTROLLER_BUTTON_A));
            setBindingFromTuple(PA_LOOK_BACK, actions_map.at(SDL_CONTROLLER_BUTTON_B));
        }
        else
        {
            setBindingFromTuple(PA_ACCEL, actions_map.at(SDL_CONTROLLER_BUTTON_Y));
            setBindingFromTuple(PA_BRAKE, actions_map.at(SDL_CONTROLLER_BUTTON_X));
            setBindingFromTuple(PA_FIRE, actions_map.at(SDL_CONTROLLER_BUTTON_B));
            setBindingFromTuple(PA_LOOK_BACK, actions_map.at(SDL_CONTROLLER_BUTTON_A));
        }
        setBindingFromTuple(PA_RESCUE, actions_map.at(SDL_CONTROLLER_BUTTON_BACK));
#endif
        setBindingFromTuple(PA_NITRO, actions_map.at(SDL_CONTROLLER_BUTTON_LEFTSHOULDER));
        setBindingFromTuple(PA_DRIFT, actions_map.at(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER));
        setBindingFromTuple(PA_PAUSE_RACE, actions_map.at(SDL_CONTROLLER_BUTTON_START));
        setBindingFromTuple(PA_MENU_SELECT, actions_map.at(SDL_CONTROLLER_BUTTON_A));
        setBindingFromTuple(PA_MENU_CANCEL, actions_map.at(SDL_CONTROLLER_BUTTON_B));
    }
    else
    {
        setBindingFromTuple(PA_FIRE, actions_map.at(SDL_CONTROLLER_BUTTON_B));
        setBindingFromTuple(PA_NITRO, actions_map.at(SDL_CONTROLLER_BUTTON_A));
        setBindingFromTuple(PA_DRIFT, actions_map.at(SDL_CONTROLLER_BUTTON_X));
        setBindingFromTuple(PA_LOOK_BACK, actions_map.at(SDL_CONTROLLER_BUTTON_Y));
        setBindingFromTuple(PA_RESCUE, actions_map.at(SDL_CONTROLLER_BUTTON_BACK));
        setBindingFromTuple(PA_PAUSE_RACE, actions_map.at(SDL_CONTROLLER_BUTTON_START));
        setBindingFromTuple(PA_MENU_SELECT, actions_map.at(SDL_CONTROLLER_BUTTON_A));
        setBindingFromTuple(PA_MENU_CANCEL, actions_map.at(SDL_CONTROLLER_BUTTON_B));
    }
    return;

fallback:
    // Bind at least select and cancel so the player can at least toggle menu
    // without any binding in the beginning
    // This usually happens for android auto-detect controller mapping
    setBinding(PA_FIRE, Input::IT_NONE, 0, Input::AD_NEUTRAL);
    setBinding(PA_NITRO, Input::IT_NONE, 0, Input::AD_NEUTRAL);
    setBinding(PA_DRIFT, Input::IT_NONE, 0, Input::AD_NEUTRAL);
    setBinding(PA_LOOK_BACK, Input::IT_NONE, 0, Input::AD_NEUTRAL);
    setBinding(PA_RESCUE, Input::IT_NONE, 0, Input::AD_NEUTRAL);
    setBinding(PA_PAUSE_RACE, Input::IT_NONE, 0, Input::AD_NEUTRAL);
    setBinding(PA_MENU_SELECT, Input::IT_NONE, 0, Input::AD_NEUTRAL);
    setBinding(PA_MENU_CANCEL, Input::IT_NONE, 0, Input::AD_NEUTRAL);

    actions_map.clear();
    for (auto& p : m_sdl_mapping)
    {
        if (p.second >= SDL_CONTROLLER_BUTTON_MAX)
            continue;
        actions_map[p.second] = p.first;
    }
    auto it = actions_map.begin();
    if (it != actions_map.end())
    {
        // Prefer start and back button if exist
#ifdef ANDROID
        auto start_bind = actions_map.find(SDL_CONTROLLER_BUTTON_A);
#else
        auto start_bind = actions_map.find(SDL_CONTROLLER_BUTTON_START);
#endif
        if (start_bind != actions_map.end())
            it = start_bind;
        setBindingFromTuple(PA_MENU_SELECT, it->second);
        actions_map.erase(it);
        it = actions_map.begin();
        if (it != actions_map.end())
        {
#ifdef ANDROID
            auto back_bind = actions_map.find(SDL_CONTROLLER_BUTTON_B);
#else
            auto back_bind = actions_map.find(SDL_CONTROLLER_BUTTON_BACK);
#endif
            if (back_bind != actions_map.end())
                it = back_bind;
            setBindingFromTuple(PA_MENU_CANCEL, it->second);
            setBindingFromTuple(PA_PAUSE_RACE, it->second);
        }
        return;
    }
    // Last fallback, bind without mapping
    setBinding(PA_MENU_SELECT, Input::IT_STICKBUTTON, 0);
    setBinding(PA_MENU_CANCEL, Input::IT_STICKBUTTON, 1);
    setBinding(PA_PAUSE_RACE, Input::IT_STICKBUTTON, 1);
#endif
}   // initSDLMapping

// ----------------------------------------------------------------------------
bool GamepadConfig::isAnalog(Input::InputType type, int id) const
{
    if (type == Input::IT_STICKBUTTON)
        return false;
    // If axis is mapped to button type, than it's digital too
    return m_digital_axes.find(id) == m_digital_axes.end();
}   // isAnalog

// ----------------------------------------------------------------------------
/** Tests the default bindings and the triggers with mappings of real gamepads.
 */
void GamepadConfig::unitTesting()
{
#if !defined(SERVER_ONLY) && !defined(__SWITCH__)
    auto require = [](bool condition, const char* message)
    {
        if (!condition)
            Log::fatal("GamepadConfig", "%s", message);
    };
    auto isBound = [](const GamepadConfig& c, PlayerAction action,
                      Input::InputType type, int id,
                      Input::AxisDirection direction = Input::AD_NEUTRAL,
                      Input::AxisRange range = Input::AR_HALF)
    {
        const Binding& b = c.getBinding(action);
        return b.getType() == type && b.getId() == id &&
            (type == Input::IT_STICKBUTTON ||
             (b.getDirection() == direction && b.getRange() == range));
    };
    auto getMenu = [](GamepadConfig& c, Input::InputType type, int id, int value)
    {
        PlayerAction action = PA_BEFORE_FIRST;
        return c.getMenuAction(type, id, &value, &action) ? action :
                                                            PA_BEFORE_FIRST;
    };
    const Input::InputType BUTTON = Input::IT_STICKBUTTON;
    const Input::InputType AXIS   = Input::IT_STICKMOTION;
    const int FULL = Input::MAX_VALUE;

    // An Xbox gamepad with XInput: the DPad is a hat, so it follows the buttons
    const std::string face = "a:b0,b:b1,x:b2,y:b3,back:b6,start:b7,"
        "leftstick:b8,rightstick:b9,leftshoulder:b4,rightshoulder:b5,"
        "dpup:h0.1,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,"
        "leftx:a0,lefty:a1,rightx:a2,righty:a3,";
    const std::string xbox = "none,XInput Controller," + face +
        "lefttrigger:a4,righttrigger:a5,";
    GamepadConfig pad("XInput Controller");
    pad.initSDLController(xbox, 15, 6, 1);
    pad.initSDLMapping();
    require(isBound(pad, PA_ACCEL, AXIS, 5, Input::AD_POSITIVE, Input::AR_FULL),
            "The right trigger does not accelerate.");
    require(isBound(pad, PA_BRAKE, AXIS, 4, Input::AD_POSITIVE, Input::AR_FULL),
            "The left trigger does not brake.");
    require(isBound(pad, PA_STEER_LEFT, AXIS, 0, Input::AD_NEGATIVE),
            "The left stick does not steer.");
    require(isBound(pad, PA_FIRE, BUTTON, 0) &&
            isBound(pad, PA_LOOK_BACK, BUTTON, 1) &&
            isBound(pad, PA_NITRO, BUTTON, 4) &&
            isBound(pad, PA_DRIFT, BUTTON, 5) &&
            isBound(pad, PA_CHANGE_VIEW, BUTTON, 11),
            "Wrong default buttons.");
    require(pad.hasWholeAxisBinding(5, /*in_menu*/false) &&
            !pad.hasWholeAxisBinding(5, /*in_menu*/true) &&
            !pad.hasWholeAxisBinding(0, /*in_menu*/false),
            "Wrong axes are triggers.");
    require(pad.isRightStickFree(), "The right stick should be free.");
    require(!pad.isPressed(5, -FULL) && pad.isPressed(5, FULL - 1) &&
            !pad.isPressed(0, 0) && pad.isPressed(0, -FULL),
            "A trigger at rest counts as pressed.");

    // The DPad and the stick work in the menus, also if the player changed them
    require(getMenu(pad, BUTTON, 11, FULL) == PA_MENU_UP &&
            getMenu(pad, BUTTON, 12, FULL) == PA_MENU_RIGHT &&
            getMenu(pad, BUTTON, 13, FULL) == PA_MENU_DOWN &&
            getMenu(pad, BUTTON, 14, FULL) == PA_MENU_LEFT &&
            getMenu(pad, AXIS, 1, -FULL + 1) == PA_MENU_UP &&
            getMenu(pad, BUTTON, 2, FULL) == PA_BEFORE_FIRST &&
            getMenu(pad, AXIS, 5, -FULL + 1) == PA_BEFORE_FIRST,
            "Wrong menu actions.");
    pad.setBinding(PA_MENU_SELECT, BUTTON, 11);
    pad.setBinding(PA_MENU_UP, BUTTON, 3);
    require(getMenu(pad, BUTTON, 11, FULL) == PA_MENU_SELECT &&
            getMenu(pad, BUTTON, 0, FULL) == PA_MENU_SELECT &&
            getMenu(pad, AXIS, 1, -FULL + 1) == PA_MENU_UP,
            "A menu binding of the player is ignored.");
    pad.setBinding(PA_LOOK_BACK, AXIS, 2, Input::AD_POSITIVE);
    require(!pad.isRightStickFree(), "The right stick should not be free.");
    pad.restoreDefaults();
    require(isBound(pad, PA_MENU_SELECT, BUTTON, 0) && pad.isRightStickFree(),
            "The default bindings are not restored.");

    // Without triggers the face buttons drive
    GamepadConfig simple("No triggers");
    simple.initSDLController("none,No triggers," + face, 15, 4, 1);
    simple.initSDLMapping();
    require(isBound(simple, PA_ACCEL, BUTTON, 3) &&
            isBound(simple, PA_BRAKE, BUTTON, 2) &&
            isBound(simple, PA_FIRE, BUTTON, 1),
            "Wrong default buttons without triggers.");

    // Both triggers can also share one axis, or be buttons
    GamepadConfig shared("Shared axis");
    shared.initSDLController("none,Shared axis," + face +
        "lefttrigger:+a4,righttrigger:-a4,", 15, 5, 1);
    shared.initSDLMapping();
    require(isBound(shared, PA_ACCEL, AXIS, 4, Input::AD_NEGATIVE) &&
            isBound(shared, PA_BRAKE, AXIS, 4, Input::AD_POSITIVE),
            "Wrong triggers on a shared axis.");
    GamepadConfig digital("Digital triggers");
    digital.initSDLController("none,Digital triggers," + face +
        "lefttrigger:b10,righttrigger:b11,", 16, 4, 1);
    digital.initSDLMapping();
    require(isBound(digital, PA_ACCEL, BUTTON, 11) &&
            isBound(digital, PA_BRAKE, BUTTON, 10),
            "Wrong digital triggers.");

    // A saved configuration keeps its bindings and only gets the new actions
    GamepadConfig old("Old");
    old.setBinding(PA_ACCEL, BUTTON, 3);
    old.setBinding(PA_FIRE, BUTTON, 9);
    old.m_new_actions = { PA_HEADLIGHTS, PA_CHANGE_VIEW };
    old.initSDLController(xbox, 15, 6, 1);
    require(isBound(old, PA_ACCEL, BUTTON, 3) &&
            isBound(old, PA_FIRE, BUTTON, 9) &&
            isBound(old, PA_CHANGE_VIEW, BUTTON, 11) &&
            old.getBinding(PA_HEADLIGHTS).getType() == Input::IT_NONE,
            "The bindings of an old configuration changed.");

    // A trigger from its rest to its end
    const int deadzone = pad.getDeadzone();
    int previous = 0;
    for (int raw = -FULL; raw < FULL; raw += 257)
    {
        int value = std::max(raw, -FULL + 1);
        PlayerAction action = PA_BEFORE_FIRST;
        require(pad.getGameAction(AXIS, 5, &value, &action) &&
                action == PA_ACCEL, "The trigger is not found.");
        const int pressure = getPressure(value, deadzone);
        require(pressure >= previous && pressure < FULL,
                "The trigger is not monotonic.");
        previous = pressure;
    }
    require(getPressure(0, deadzone) == 0 && getPressure(deadzone, deadzone) == 0 &&
            getPressure(deadzone + 1, deadzone) > 0 && previous == FULL - 1 &&
            std::abs(getPressure(FULL / 2, deadzone) - FULL / 2) < FULL / 10,
            "Wrong pressure of a trigger.");
#endif
}   // unitTesting
