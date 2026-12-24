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

namespace TutorialUtils
{
    static void startTutorialTrack(const std::string& track,
                                   bool from_overworld)
    {
        RaceManager::get()->setNumPlayers(1);
        RaceManager::get()->setMajorMode (RaceManager::MAJOR_MODE_SINGLE);
        RaceManager::get()->setMinorMode (RaceManager::MINOR_MODE_TUTORIAL);
        // The second kart passes by at the end of the relativity lesson
        const bool is_lesson = track == TutorialWorld::LESSON_TRACK;
        RaceManager::get()->setNumKarts( is_lesson ? 2 : 1 );
        RaceManager::get()->setTrack( track );
        RaceManager::get()->setNumLaps(1);
        RaceManager::get()->setDifficulty(RaceManager::DIFFICULTY_EASY);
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
        if (is_lesson && kart_properties_manager->getKart("maxwell"))
            RaceManager::get()->setAIKartList({ "maxwell" });
        RaceManager::get()->startNew(from_overworld);
    }   // startTutorialTrack

    // ------------------------------------------------------------------------
    void startTutorial(bool from_overworld)
    {
        startTutorialTrack(TutorialWorld::DRIVING_TRACK, from_overworld);
    }   // startTutorial

    // ------------------------------------------------------------------------
    /** Starts the last part of the tutorial, see TutorialWorld. */
    void startRelativityLesson(bool from_overworld)
    {
        startTutorialTrack(TutorialWorld::LESSON_TRACK, from_overworld);
    }   // startRelativityLesson
}
