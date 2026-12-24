//  MinkowskiKart - a fun racing game with go-kart
//  Copyright (C) 2009-2015 Marianne Gagnon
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

// Manages includes common to all help screens
#include "states_screens/help/help_common.hpp"

#include "items/powerup_manager.hpp"
#include "modes/tutorial_utils.hpp"

using namespace GUIEngine;

// -----------------------------------------------------------------------------

HelpScreen3::HelpScreen3() : Screen("help/help3.stkgui")
{
}   // HelpSCreen3

// -----------------------------------------------------------------------------

void HelpScreen3::loadedFromFile()
{
}   // loadedFromFile

// -----------------------------------------------------------------------------

void HelpScreen3::eventCallback(Widget* widget, const std::string& name, const int playerID)
{
    if (name == "category")
    {
        
        std::string selection = ((RibbonWidget*)widget)->getSelectionIDString(PLAYER_ID_GAME_MASTER);

        if (selection != "page3")
            HelpCommon::switchTab(selection);
    }
    else if (name.compare(0, 5, "demo_") == 0)
    {
        TutorialUtils::startDemo(
            powerup_manager->getPowerupType(name.substr(5)));
    }
    else if (name == "back")
    {
        StateManager::get()->escapePressed();
    }
}   // eventCallback

// -----------------------------------------------------------------------------

void HelpScreen3::init()
{
    Screen::init();
    RibbonWidget* w = this->getWidget<RibbonWidget>("category");

    // Not while another race is paused
    const bool can_start = StateManager::get()->getGameState() !=
                           GUIEngine::INGAME_MENU;
    const char* const POWERUPS[] = { "warp-bubble", "zipper", "wormhole",
        "photon", "black-hole", "time-dilation", "super_position", "asteroid",
        "anti-karticle", "maxwell-boltzmann" };
    for (const char* powerup : POWERUPS)
    {
        Widget* demo = getWidget((std::string("demo_") + powerup).c_str());
        if (demo)
            demo->setActive(can_start);
    }

    if (w != NULL)
    {
        w->setFocusForPlayer(PLAYER_ID_GAME_MASTER);
        w->select( "page3", PLAYER_ID_GAME_MASTER );
    }
}   // init

// -----------------------------------------------------------------------------
