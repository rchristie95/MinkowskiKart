//  MinkowskiKart - a fun racing game with go-kart
//
//  Copyright (C) 2024 Alayan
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

#include "modes/tutorial_utils.hpp"
#include "modes/tutorial_world.hpp"

#include "config/player_manager.hpp"
#include "config/user_config.hpp"
#include "karts/kart_properties_manager.hpp"
#include "input/device_manager.hpp"
#include "input/input_manager.hpp"
#include "race/race_manager.hpp"
#include "states_screens/help/help_screen_3.hpp"
#include "states_screens/main_menu_screen.hpp"

namespace TutorialUtils
{
    static void startTutorialTrack(const std::string& track,
                                   bool from_overworld)
    {
        RaceManager::get()->setNumPlayers(1);
        RaceManager::get()->setMajorMode (RaceManager::MAJOR_MODE_SINGLE);
        RaceManager::get()->setMinorMode (RaceManager::MINOR_MODE_TUTORIAL);
        // Most demonstrations of power-ups need a second kart
        const bool is_demo = TutorialWorld::isDemo();
        RaceManager::get()->setNumKarts( is_demo ? 2 : 1 );
        RaceManager::get()->setTrack( track );
        RaceManager::get()->setNumLaps(1);
        // Karts drive like in the races of the player. The difficulty also
        // changes the displayed speed of light, see Relativity::getTimeScale
        RaceManager::Difficulty difficulty =
            (RaceManager::Difficulty)(int)UserConfigParams::m_difficulty;
        if (difficulty == RaceManager::DIFFICULTY_BEST &&
            PlayerManager::getCurrentPlayer()->isLocked("difficulty_best"))
            difficulty = RaceManager::DIFFICULTY_HARD;
        RaceManager::get()->setDifficulty(difficulty);
        RaceManager::get()->setReverseTrack(false);

        // Use the last used device
        InputDevice* device = input_manager->getDeviceManager()->getLatestUsedDevice();

        // Create player and associate player with device
        StateManager::get()->createActivePlayer(PlayerManager::getCurrentPlayer(), device);

        std::string tutorial_kart = "minkowski";
        if (kart_properties_manager->getKart(tutorial_kart) == NULL)
        {
            Log::info("TutorialUtils", "Cannot find tutorial kart 'minkowski', reverting to default player kart '%s'",
                      UserConfigParams::m_default_kart.c_str());
            tutorial_kart = UserConfigParams::m_default_kart;
            if (kart_properties_manager->getKart(tutorial_kart) == NULL)
            {
                Log::warn("TutorialUtils", "Cannot find default kart '%s', will revert to default",
                          tutorial_kart.c_str());
                UserConfigParams::m_default_kart.revertToDefaults();
                tutorial_kart = UserConfigParams::m_default_kart;
            }
        }
        RaceManager::get()->setPlayerKart(0, tutorial_kart);

        // ASSIGN should make sure that only input from assigned devices is read.
        input_manager->getDeviceManager()->setAssignMode(ASSIGN);
        input_manager->getDeviceManager()->setSinglePlayer( StateManager::get()->getActivePlayer(0) );

        StateManager::get()->enterGameState();
        RaceManager::get()->setupPlayerKartInfo();
        if (is_demo && kart_properties_manager->getKart("maxwell"))
            RaceManager::get()->setAIKartList({ "maxwell" });
        RaceManager::get()->startNew(from_overworld);
    }   // startTutorialTrack

    // ------------------------------------------------------------------------
    void startTutorial(bool from_overworld)
    {
        TutorialWorld::setDemo(PowerupManager::POWERUP_NOTHING);
        startTutorialTrack(TutorialWorld::DRIVING_TRACK, from_overworld);
    }   // startTutorial

    // ------------------------------------------------------------------------
    /** Starts the last part of the tutorial, see TutorialWorld. */
    void startRelativityLesson(bool from_overworld)
    {
        TutorialWorld::setDemo(PowerupManager::POWERUP_NOTHING);
        startTutorialTrack(TutorialWorld::LESSON_TRACK, from_overworld);
    }   // startRelativityLesson

    // ------------------------------------------------------------------------
    /** Shows what a power-up does, on the track of the relativity lesson. */
    void startDemo(PowerupManager::PowerupType powerup)
    {
        TutorialWorld::setDemo(powerup);
        startTutorialTrack(TutorialWorld::LESSON_TRACK, false);
    }   // startDemo

    // ------------------------------------------------------------------------
    /** After a demo, goes back to the help screen from which it was started.
     *  \return False if this was not a demo. */
    bool returnFromDemo()
    {
        if (!TutorialWorld::isDemo())
            return false;
        TutorialWorld::setDemo(PowerupManager::POWERUP_NOTHING);
        GUIEngine::Screen* screens[] = { MainMenuScreen::getInstance(),
                                         HelpScreen3::getInstance(), NULL };
        StateManager::get()->resetAndSetStack(screens);
        return true;
    }   // returnFromDemo
}
