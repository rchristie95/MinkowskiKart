//  MinkowskiKart - a fun racing game with go-kart
//  Copyright (C) 2026 MinkowskiKart-Team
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

#include "states_screens/options/options_common.hpp"
#include "states_screens/options/options_screen_accessibility.hpp"

#include "graphics/central_settings.hpp"
#include "graphics/graphical_presets.hpp"
#include "graphics/irr_driver.hpp"

#include <IVideoDriver.h>

#include <algorithm>
#include <cassert>

using namespace GUIEngine;

namespace
{
    /** A strength from 0 to 100 can be changed in steps of this size. */
    const int STRENGTH_STEP = 10;

    /** The checkboxes and the sliders with the settings that they change. */
    struct Switch
    {
        const char*          m_name;
        BoolUserConfigParam* m_param;
    };
    const Switch SWITCHES[] =
    {
        { "reduce_flashing",   &UserConfigParams::m_reduce_flashing        },
        { "steady_camera",     &UserConfigParams::m_steady_camera          },
        { "black_hole_inside", &UserConfigParams::m_black_hole_inside_view },
        { "motionblur",        &UserConfigParams::m_motionblur             }
    };
    struct Strength
    {
        const char*         m_name;
        IntUserConfigParam* m_param;
    };
    const Strength STRENGTHS[] =
    {
        { "camera_shake",    &UserConfigParams::m_camera_shake    },
        { "lens_strength",   &UserConfigParams::m_lens_strength   },
        { "rumble_strength", &UserConfigParams::m_rumble_strength }
    };

    // ------------------------------------------------------------------------
    /** If the current renderer can draw motion blur, see
     *  CustomVideoSettingsDialog::updateActivation. */
    bool hasMotionBlur()
    {
        if (!UserConfigParams::m_dynamic_lights)
            return false;
        const irr::video::E_DRIVER_TYPE type =
            irr_driver->getVideoDriver()->getDriverType();
        return CVS->isGLSL() || type == irr::video::EDT_VULKAN ||
            type == irr::video::EDT_METAL;
    }   // hasMotionBlur
}   // namespace

// -----------------------------------------------------------------------------
OptionsScreenAccessibility::OptionsScreenAccessibility()
    : Screen("options/options_accessibility.stkgui")
{
}   // OptionsScreenAccessibility

// -----------------------------------------------------------------------------
void OptionsScreenAccessibility::loadedFromFile()
{
    for (const Strength& strength : STRENGTHS)
    {
        SpinnerWidget* w = getWidget<SpinnerWidget>(strength.m_name);
        assert(w != NULL);
        w->clearLabels();
        //I18N: In the accessibility options, e.g. no camera shake at all
        w->addLabel(_("Off"));
        for (int i = STRENGTH_STEP; i <= 100; i += STRENGTH_STEP)
            w->addLabel(core::stringw(i) + L"%");
    }
}   // loadedFromFile

// -----------------------------------------------------------------------------
void OptionsScreenAccessibility::init()
{
    Screen::init();
    OptionsCommon::setTabStatus();

    RibbonWidget* ribbon = getWidget<RibbonWidget>("options_choice");
    assert(ribbon != NULL);
    ribbon->setFocusForPlayer(PLAYER_ID_GAME_MASTER);
    ribbon->select("tab_accessibility", PLAYER_ID_GAME_MASTER);

    for (const Switch& option : SWITCHES)
    {
        CheckBoxWidget* w = getWidget<CheckBoxWidget>(option.m_name);
        assert(w != NULL);
        w->setState(*option.m_param);
    }
    for (const Strength& strength : STRENGTHS)
    {
        // The value in the configuration file can be between two steps
        const int value = std::max(0, std::min((int)*strength.m_param, 100));
        getWidget<SpinnerWidget>(strength.m_name)->setValue(
            (value + STRENGTH_STEP / 2) / STRENGTH_STEP);
    }

    getWidget("reduce_flashing")->setTooltip(
        _("Makes lightning, explosions and other bright flashes weaker."));
    getWidget("camera_shake")->setTooltip(
        _("How much the view shakes after a big impact."));
    getWidget("lens_strength")->setTooltip(
        _("How much black holes, wormholes, warp bubbles and waves distort the "
          "picture. Black holes stay visible."));
    getWidget("steady_camera")->setTooltip(
        _("Bumps and rolls of the kart move the view less."));
    getWidget("black_hole_inside")->setTooltip(
        _("Otherwise the camera waits outside until your kart is free again."));
    getWidget("rumble_strength")->setTooltip(
        _("You can also switch off the force feedback of each gamepad in the "
          "Controls options."));

    CheckBoxWidget* blur = getWidget<CheckBoxWidget>("motionblur");
    const bool has_blur = hasMotionBlur();
    blur->setActive(has_blur);
    if (has_blur)
        blur->setTooltip(_("Blurs the picture when you drive fast."));
    else
    {
        blur->setTooltip(
            _("Needs dynamic lights and effects, see the Graphics options."));
    }
}   // init

// -----------------------------------------------------------------------------
void OptionsScreenAccessibility::tearDown()
{
    Screen::tearDown();
    // save changes when leaving screen
    user_config->saveConfig();
}   // tearDown

// -----------------------------------------------------------------------------
void OptionsScreenAccessibility::eventCallback(Widget* widget,
                                               const std::string& name,
                                               const int playerID)
{
    if (name == "options_choice")
    {
        const std::string selection = ((RibbonWidget*)widget)
            ->getSelectionIDString(PLAYER_ID_GAME_MASTER);
        if (selection != "tab_accessibility")
            OptionsCommon::switchTab(selection);
        return;
    }
    if (name == "back")
    {
        StateManager::get()->escapePressed();
        return;
    }
    // All of them are read when they are used, so they also change a running race
    for (const Switch& option : SWITCHES)
    {
        if (name == option.m_name)
            *option.m_param = getWidget<CheckBoxWidget>(option.m_name)->getState();
    }
    // It belongs to the graphics level too, which must not switch it on again
    if (name == "motionblur")
        GraphicalPresets::setChosenByPlayer(false/*scale_chosen*/);
    for (const Strength& strength : STRENGTHS)
    {
        if (name == strength.m_name)
        {
            *strength.m_param = STRENGTH_STEP *
                getWidget<SpinnerWidget>(strength.m_name)->getValue();
        }
    }
}   // eventCallback

#endif // ifndef SERVER_ONLY
