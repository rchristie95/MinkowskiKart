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
#include "states_screens/options/options_screen_relativity.hpp"

#include "config/stk_config.hpp"
#include "config/user_config.hpp"
#include "modes/world.hpp"
#include "network/network_config.hpp"
#include "race/race_manager.hpp"
#include "relativity/relativity_math.hpp"
#include "guiengine/widgets/check_box_widget.hpp"
#include "utils/log.hpp"

#include <cmath>
#include <iomanip>
#include <sstream>

using namespace GUIEngine;

// -----------------------------------------------------------------------------

static const int C_LIGHT_MIN = 15;
static const int C_LIGHT_MAX = 1000;
static const int C_LIGHT_STEP = 5;

// max_beta stored as an integer percentage (10 = 0.10 .. 99 = 0.99)
static const int MAX_BETA_MIN_PCT  = 10;
static const int MAX_BETA_MAX_PCT  = 99;

static void populateMaxBetaSpinner(SpinnerWidget* w)
{
    w->clearLabels();
    for (int pct = MAX_BETA_MIN_PCT; pct <= MAX_BETA_MAX_PCT; pct++)
    {
        std::ostringstream oss;
        oss << "0." << (pct < 10 ? "0" : "") << pct << "c";
        w->addLabel(core::stringw(oss.str().c_str()));
    }
}

static int maxBetaToIndex(float beta)
{
    int pct = (int)std::round((double)beta * 100.0);
    pct = std::max(MAX_BETA_MIN_PCT, std::min(MAX_BETA_MAX_PCT, pct));
    return pct - MAX_BETA_MIN_PCT;
}

static float indexToMaxBeta(int index)
{
    return (float)(MAX_BETA_MIN_PCT + index) / 100.0f;
}

static void populateCLightSpinner(SpinnerWidget* w)
{
    w->clearLabels();
    for (int c_light = C_LIGHT_MIN; c_light <= C_LIGHT_MAX;
         c_light += C_LIGHT_STEP)
    {
        // The speed that is shown in a race, see getRaceTimeScale
        // (it depends on how fast karts are with the last used difficulty)
        const double time_scale = NetworkConfig::get()->isNetworking() ? 1.0 :
            Relativity::getTimeScale(World::getWorld() ?
            (int)RaceManager::get()->getDifficulty() :
            (int)UserConfigParams::m_difficulty, c_light,
            Relativity::getConfiguredMaxBeta());
        const double shown = c_light / time_scale;
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(shown < 100.0 ? 1 : 0) << shown;
        //I18N: In the relativity options: the speed of light in meters per
        //I18N: second
        const core::stringw label = _("%s m/s", oss.str().c_str());
        w->addLabel(label);
    }
}

static int cLightToIndex(int c_light)
{
    c_light = std::max(C_LIGHT_MIN,
        std::min(C_LIGHT_MAX, (c_light / C_LIGHT_STEP) * C_LIGHT_STEP));
    return (c_light - C_LIGHT_MIN) / C_LIGHT_STEP;
}

static int indexToCLight(int index)
{
    return C_LIGHT_MIN + index * C_LIGHT_STEP;
}

/** Updates how fast light is, which depends on other settings. */
static void updateCLightSpinner(SpinnerWidget* w)
{
    const int value = w->getValue();
    populateCLightSpinner(w);
    w->setValue(value);
}

// -----------------------------------------------------------------------------
/** The named combinations of settings. A lower speed of light makes all
 *  effects stronger, and also limits how fast karts can go. */
struct RelativityPreset
{
    int   m_c_light;
    float m_max_beta;
};
static const RelativityPreset PRESETS[] =
{
    { 100, 0.99f },   // Gentle
    {  35, 0.99f },   // Standard
    {  20, 0.99f }    // Extreme, must match the defaults in user_config.hpp
};
static const int NUM_PRESETS = 3;

/** Returns the index of the preset with the current settings, or NUM_PRESETS
 *  if they were customised. */
static int getCurrentPreset()
{
    const int c_light = (int)std::round(Relativity::getConfiguredNormalCLight());
    const float max_beta = Relativity::getConfiguredMaxBeta();
    for (int i = 0; i < NUM_PRESETS; i++)
    {
        if (PRESETS[i].m_c_light == c_light &&
            std::fabs(PRESETS[i].m_max_beta - max_beta) < 0.005f)
            return i;
    }
    return NUM_PRESETS;
}   // getCurrentPreset

OptionsScreenRelativity::OptionsScreenRelativity()
    : Screen("options/options_relativity.stkgui")
{
}   // OptionsScreenRelativity

// -----------------------------------------------------------------------------

void OptionsScreenRelativity::loadedFromFile()
{
}   // loadedFromFile

// -----------------------------------------------------------------------------

void OptionsScreenRelativity::init()
{
    Screen::init();
    OptionsCommon::setTabStatus();

    RibbonWidget* ribbon = getWidget<RibbonWidget>("options_choice");
    if (ribbon == NULL)
    {
        Log::error("OptionsScreenRelativity",
            "Missing options_choice widget in options_relativity.stkgui.");
        return;
    }
    ribbon->setFocusForPlayer(PLAYER_ID_GAME_MASTER);
    ribbon->select("tab_relativity", PLAYER_ID_GAME_MASTER);

    SpinnerWidget* normal_w = getWidget<SpinnerWidget>("normal_c_light");
    if (normal_w == NULL)
    {
        Log::error("OptionsScreenRelativity",
            "Missing normal_c_light widget in options_relativity.stkgui.");
        return;
    }
    populateCLightSpinner(normal_w);
    normal_w->setValue(cLightToIndex(
        (int)std::round(Relativity::getConfiguredNormalCLight())));

    SpinnerWidget* beta_w = getWidget<SpinnerWidget>("max_beta");
    if (beta_w == NULL)
    {
        Log::error("OptionsScreenRelativity",
            "Missing max_beta widget in options_relativity.stkgui.");
        return;
    }
    populateMaxBetaSpinner(beta_w);
    beta_w->setValue(maxBetaToIndex(
        Relativity::getConfiguredMaxBeta()));

    SpinnerWidget* preset_w = getWidget<SpinnerWidget>("preset");
    if (preset_w == NULL)
    {
        Log::error("OptionsScreenRelativity",
            "Missing preset widget in options_relativity.stkgui.");
        return;
    }
    preset_w->clearLabels();
    //I18N: In the relativity options, weak relativistic effects
    preset_w->addLabel(_("Gentle"));
    //I18N: In the relativity options, medium relativistic effects
    preset_w->addLabel(_("Standard"));
    //I18N: In the relativity options, very strong relativistic effects
    preset_w->addLabel(_("Extreme"));
    //I18N: In the relativity options, if no preset matches the settings
    preset_w->addLabel(_("Custom"));
    updatePreset();

    // Only changes the picture, so it is available in every race
    CheckBoxWidget* doppler_w = getWidget<CheckBoxWidget>("true_doppler");
    if (doppler_w == NULL)
    {
        Log::error("OptionsScreenRelativity",
            "Missing true_doppler widget in options_relativity.stkgui.");
        return;
    }
    doppler_w->setState(UserConfigParams::m_relativity_true_doppler);

    const bool active = !Relativity::areRulesLocked();
    normal_w->setActive(active);
    beta_w->setActive(active);
    preset_w->setActive(active);
    updateRulesInfo();

    Relativity::getCurrentCLight();
}   // init

// -----------------------------------------------------------------------------
/** Displays the preset that matches the other settings. */
void OptionsScreenRelativity::updatePreset()
{
    const int preset = getCurrentPreset();
    getWidget<SpinnerWidget>("preset")->setValue(preset);
    core::stringw info;
    switch (preset)
    {
    case 0:  info = _("Light is fast: only a hint of relativity"); break;
    case 1:  info = _("Clocks slow down and the track bends at racing speed"); break;
    case 2:  info = _("Light is barely faster than a kart"); break;
    default: info = _("Your own laws of physics"); break;
    }
    getWidget<LabelWidget>("preset-info")->setText(info, false);
}   // updatePreset

// -----------------------------------------------------------------------------
/** Explains how the settings affect high scores. */
void OptionsScreenRelativity::updateRulesInfo()
{
    core::stringw info = _("High scores are kept separately for each speed of light.");
    if (Relativity::areRulesLocked())
        info = _("These settings can't be changed in this race.");
    else if (World::getWorld() && RaceManager::get()->modeHasHighscores())
    {
        info = Relativity::haveRulesChangedInRace()
             ? _("This race no longer counts for the high scores.")
             : _("A race with changed settings doesn't count for the high scores.");
    }
    getWidget<LabelWidget>("rules-info")->setText(info, false);
}   // updateRulesInfo

// -----------------------------------------------------------------------------

void OptionsScreenRelativity::tearDown()
{
    Screen::tearDown();
    user_config->saveConfig();
}   // tearDown

// -----------------------------------------------------------------------------

void OptionsScreenRelativity::eventCallback(Widget* widget,
                                             const std::string& name,
                                             const int playerID)
{
    if (name == "options_choice")
    {
        std::string selection =
            ((RibbonWidget*)widget)->getSelectionIDString(PLAYER_ID_GAME_MASTER);
        if (selection != "tab_relativity")
            OptionsCommon::switchTab(selection);
    }
    else if (name == "back")
    {
        StateManager::get()->escapePressed();
    }
    else if (name == "normal_c_light")
    {
        SpinnerWidget* w = dynamic_cast<SpinnerWidget*>(widget);
        assert(w != NULL);
        const int c_light = indexToCLight(w->getValue());
        Relativity::setCurrentCLight((float)c_light);
        updatePreset();
        updateRulesInfo();
    }
    else if (name == "preset")
    {
        SpinnerWidget* w = dynamic_cast<SpinnerWidget*>(widget);
        assert(w != NULL);
        const int preset = w->getValue();
        // Selecting "Custom" keeps the current values as a starting point
        if (preset >= 0 && preset < NUM_PRESETS)
        {
            Relativity::setCurrentCLight((float)PRESETS[preset].m_c_light);
            Relativity::setConfiguredMaxBeta(PRESETS[preset].m_max_beta);
            getWidget<SpinnerWidget>("normal_c_light")->setValue(
                cLightToIndex(PRESETS[preset].m_c_light));
            getWidget<SpinnerWidget>("max_beta")->setValue(
                maxBetaToIndex(PRESETS[preset].m_max_beta));
            updatePreset();
        }
        updateCLightSpinner(getWidget<SpinnerWidget>("normal_c_light"));
        updateRulesInfo();
    }
    else if (name == "true_doppler")
    {
        CheckBoxWidget* w = dynamic_cast<CheckBoxWidget*>(widget);
        assert(w != NULL);
        UserConfigParams::m_relativity_true_doppler = w->getState();
    }
    else if (name == "max_beta")
    {
        SpinnerWidget* w = dynamic_cast<SpinnerWidget*>(widget);
        assert(w != NULL);
        Relativity::setConfiguredMaxBeta(indexToMaxBeta(w->getValue()));
        updateCLightSpinner(getWidget<SpinnerWidget>("normal_c_light"));
        updatePreset();
        updateRulesInfo();
    }
}   // eventCallback

// -----------------------------------------------------------------------------

void OptionsScreenRelativity::unloaded()
{
}   // unloaded

// -----------------------------------------------------------------------------

#endif // ifndef SERVER_ONLY
