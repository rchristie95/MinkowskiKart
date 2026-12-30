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

#include "guiengine/widgets/button_widget.hpp"
#include "input/device_manager.hpp"
#include "input/input_device.hpp"
#include "input/input_manager.hpp"
#include "modes/tutorial_utils.hpp"
#include "utils/string_utils.hpp"
#include "utils/translation.hpp"

#ifdef ANDROID
#include <SDL_system.h>
#endif

using namespace GUIEngine;

// -----------------------------------------------------------------------------

HelpScreen1::HelpScreen1() : Screen("help/help1.stkgui")
{
}   // HelpScreen1

// -----------------------------------------------------------------------------

void HelpScreen1::loadedFromFile()
{
}   // loadedFromFile

// -----------------------------------------------------------------------------

void HelpScreen1::beforeAddingWidget()
{
#ifdef ANDROID
    if (SDL_IsAndroidTV())
    {
        Widget* tutorial = getWidget("startTutorial");
        if (tutorial)
            tutorial->setVisible(false);

        Widget* tutorial_icon = getWidget("tutorialIcon");
        if (tutorial_icon)
            tutorial_icon->setVisible(false);
    }
#endif
}

void HelpScreen1::eventCallback(Widget* widget, const std::string& name, const int playerID)
{
    if (name == "startTutorial")
    {
        TutorialUtils::startTutorial();
    }
    else if (name == "category")
    {
        std::string selection = ((RibbonWidget*)widget)->getSelectionIDString(PLAYER_ID_GAME_MASTER);

        if (selection != "page1")
            HelpCommon::switchTab(selection);
    }
    else if (name == "back")
    {
        StateManager::get()->escapePressed();
    }
}   // eventCallback

// -----------------------------------------------------------------------------

void HelpScreen1::init()
{
    Screen::init();
    RibbonWidget* w = this->getWidget<RibbonWidget>("category");
    ButtonWidget* tutorial = getWidget<ButtonWidget>("startTutorial");

    tutorial->setActive(StateManager::get()->getGameState() !=
                                                       GUIEngine::INGAME_MENU);

    // Displays the key that is currently used
    Widget* rescue = getWidget("rescue");
    InputDevice* device =
        input_manager->getDeviceManager()->getLatestUsedDevice();
    if (rescue && device && device->getConfiguration())
    {
        rescue->setText(_("Stephen Hawking rescues you if you fall off the "
            "track: he lifts your kart, carries it back and sets it down on the "
            "road. You can also call him with <%s> if you are stuck, but this "
            "costs some time.",
            device->getConfiguration()->getBindingAsString(PA_RESCUE)));
    }

    Widget* keys = getWidget("keys");
    if (keys && device && device->getConfiguration())
    {
        const DeviceConfig* config = device->getConfiguration();
        // Not all devices have a key for each of them
        if (config->getMappingIdString(PA_CHANGE_VIEW)  != L"none" &&
            config->getMappingIdString(PA_HEADLIGHTS)   != L"none" &&
            config->getMappingIdString(PA_TRUE_DOPPLER) != L"none")
        {
            keys->setText(_("<%s> switches between the cameras, <%s> switches "
                "the headlights on and off, and <%s> shows the true redshift "
                "and blueshift.",
                config->getBindingAsString(PA_CHANGE_VIEW),
                config->getBindingAsString(PA_HEADLIGHTS),
                config->getBindingAsString(PA_TRUE_DOPPLER)));
        }
        else
        {
            // The text could still be that of another device
            keys->setText(_("There are also keys for the camera, the headlights "
                "and the true redshift and blueshift, see Options > Controls."));
        }
    }

    if (w != NULL)
    {
        w->setFocusForPlayer(PLAYER_ID_GAME_MASTER);
        w->select( "page1", PLAYER_ID_GAME_MASTER );
    }
}   //init

// -----------------------------------------------------------------------------
