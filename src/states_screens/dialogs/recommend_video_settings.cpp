//  MinkowskiKart - a fun racing game with go-kart
//  Copyright (C) 2009-2015 Marianne Gagnon, 2024 Alayan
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

#include "states_screens/dialogs/recommend_video_settings.hpp"

#include "config/user_config.hpp"
#include "guiengine/widgets/label_widget.hpp"
#include "guiengine/widgets/ribbon_widget.hpp"
#include "states_screens/options/options_screen_video.hpp"
#include "states_screens/state_manager.hpp"
#include "utils/string_utils.hpp"
#include "utils/translation.hpp"

using namespace GUIEngine;
using namespace irr;
using namespace irr::core;
using namespace irr::gui;

// -----------------------------------------------------------------------------

RecommendVideoSettingsDialog::RecommendVideoSettingsDialog(const float w, const float h) :
        ModalDialog(w, h)
{
    loadFromFile("recommend_video_settings.stkgui");
}

// -----------------------------------------------------------------------------

RecommendVideoSettingsDialog::~RecommendVideoSettingsDialog()
{
}

// -----------------------------------------------------------------------------

void RecommendVideoSettingsDialog::beforeAddingWidgets()
{
#ifndef SERVER_ONLY
    m_recommendation = GraphicalPresets::getRecommendation();
    const core::stringw device =
        StringUtils::utf8ToWide(m_recommendation.m_device);
    getWidget<LabelWidget>("device")->setText(
        _("Graphics card: %s", device), false);
    //I18N: the name of a graphics level and the render resolution, e.g. 85%
    getWidget<LabelWidget>("settings")->setText(
        _("Graphics level: %s, render resolution: %s",
        GraphicalPresets::getPresetName(m_recommendation.m_preset),
        GraphicalPresets::getScaleName(m_recommendation.m_scale)), false);
    getWidget<LabelWidget>("info")->setText(
        _("The game measures its speed in the next race and corrects the "
          "settings once after it if needed."), false);
#endif
}   // beforeAddingWidgets

// -----------------------------------------------------------------------------

GUIEngine::EventPropagation RecommendVideoSettingsDialog::processEvent(const std::string& eventSource)
{
#ifndef SERVER_ONLY
    if (eventSource == "buttons")
    {
        const std::string selection = getWidget<RibbonWidget>("buttons")->
                                    getSelectionIDString(PLAYER_ID_GAME_MASTER);
        if (selection == "apply")
        {
            // Dismissing deletes this dialog
            const GraphicalPresets::Recommendation recommendation =
                m_recommendation;
            ModalDialog::dismiss();
            GraphicalPresets::applyRecommendation(recommendation);
            GraphicalPresets::applyToRenderer();
            user_config->saveConfig();
            // Also updates the render scale
            OptionsScreenVideo::getInstance()->updateGfxSlider();
            OptionsScreenVideo::getInstance()->updateBlurSlider();
            return GUIEngine::EVENT_BLOCK;
        }
        else if (selection == "cancel")
        {
            ModalDialog::dismiss();
            return GUIEngine::EVENT_BLOCK;
        }
    }
#endif
    return GUIEngine::EVENT_LET;
}   // processEvent
