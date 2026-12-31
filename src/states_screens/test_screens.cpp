//  MinkowskiKart - a fun racing game with go-kart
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

#include "states_screens/test_screens.hpp"

#ifndef SERVER_ONLY

#include "config/player_manager.hpp"
#include "graphics/irr_driver.hpp"
#include "guiengine/modaldialog.hpp"
#include "guiengine/screen.hpp"
#include "input/device_manager.hpp"
#include "input/input_manager.hpp"
#include "input/keyboard_device.hpp"
#include "main_loop.hpp"
#include "modes/world.hpp"
#include "race/race_manager.hpp"
#include "states_screens/arenas_screen.hpp"
#include "states_screens/credits.hpp"
#include "states_screens/easter_egg_screen.hpp"
#include "states_screens/ghost_replay_selection.hpp"
#include "states_screens/grand_prix_editor_screen.hpp"
#include "states_screens/help/help_screen_1.hpp"
#include "states_screens/help/help_screen_2.hpp"
#include "states_screens/help/help_screen_3.hpp"
#include "states_screens/help/help_screen_4.hpp"
#include "states_screens/help/help_screen_6.hpp"
#include "states_screens/help/help_screen_7.hpp"
#include "states_screens/help/help_screen_8.hpp"
#include "states_screens/high_score_selection.hpp"
#include "states_screens/main_menu_screen.hpp"
#include "states_screens/offline_kart_selection.hpp"
#include "states_screens/online/online_lan.hpp"
#include "states_screens/online/online_screen.hpp"
#include "states_screens/online/register_screen.hpp"
#include "states_screens/options/options_screen_accessibility.hpp"
#include "states_screens/options/options_screen_audio.hpp"
#include "states_screens/options/options_screen_display.hpp"
#include "states_screens/options/options_screen_general.hpp"
#include "states_screens/options/options_screen_input.hpp"
#include "states_screens/options/options_screen_language.hpp"
#include "states_screens/options/options_screen_relativity.hpp"
#include "states_screens/options/options_screen_ui.hpp"
#include "states_screens/options/options_screen_video.hpp"
#include "states_screens/options/user_screen.hpp"
#include "states_screens/race_setup_screen.hpp"
#include "states_screens/state_manager.hpp"
#include "states_screens/tracks_and_gp_screen.hpp"
#include "utils/log.hpp"
#include "utils/string_utils.hpp"
#include "utils/test_env.hpp"
#include "utils/time.hpp"

#include <map>
#include <string>
#include <vector>

namespace
{
    template<typename T> GUIEngine::Screen* get() { return T::getInstance(); }
    /** The track selection with our tracks, or with those of SuperTuxKart. */
    template<bool SHOW_STK> GUIEngine::Screen* getTracks()
    {
        TracksAndGPScreen::getInstance()->setShowStk(SHOW_STK);
        return TracksAndGPScreen::getInstance();
    }   // getTracks
    typedef GUIEngine::Screen* (*GetScreen)();
    const std::map<std::string, GetScreen> SCREENS =
    {
        { "main_menu",             get<MainMenuScreen>             },
        { "register",              get<RegisterScreen>             },
        { "users",                 get<UserScreen>                 },
        { "kart_selection",        get<OfflineKartSelectionScreen> },
        { "race_setup",            get<RaceSetupScreen>            },
        { "tracks",                getTracks<false>                },
        { "tracks_stk",            getTracks<true>                 },
        { "arenas",                get<ArenasScreen>               },
        { "easter_egg",            get<EasterEggScreen>            },
        { "ghosts",                get<GhostReplaySelection>       },
        { "high_scores",           get<HighScoreSelection>         },
        { "gp_editor",             get<GrandPrixEditorScreen>      },
        { "credits",               get<CreditsScreen>              },
        { "network",               get<OnlineScreen>               },
        { "lan",                   get<OnlineLanScreen>            },
        { "help1",                 get<HelpScreen1>                },
        { "help2",                 get<HelpScreen2>                },
        { "help3",                 get<HelpScreen3>                },
        { "help4",                 get<HelpScreen4>                },
        { "help6",                 get<HelpScreen6>                },
        { "help7",                 get<HelpScreen7>                },
        { "help8",                 get<HelpScreen8>                },
        { "options_general",       get<OptionsScreenGeneral>       },
        { "options_display",       get<OptionsScreenDisplay>       },
        { "options_video",         get<OptionsScreenVideo>         },
        { "options_audio",         get<OptionsScreenAudio>         },
        { "options_ui",            get<OptionsScreenUI>            },
        { "options_accessibility", get<OptionsScreenAccessibility> },
        { "options_relativity",    get<OptionsScreenRelativity>    },
        { "options_input",         get<OptionsScreenInput>         },
        { "options_language",      get<OptionsScreenLanguage>      }
    };
}   // namespace

// ----------------------------------------------------------------------------
void updateTestScreens()
{
    static const char* list = testEnv("MK_TEST_SCREENS");
    if (!list || World::getWorld())
        return;
    static const std::vector<std::string> names =
        StringUtils::split(std::string(list), ',');
    static const double start = StkTime::getRealTime() + 2.0;
    const double SHOWN = 1.8, PICTURE = 1.2;
    static int opened = -1, taken = -1;

    const double time = StkTime::getRealTime() - start;
    const int current = (int)(time / SHOWN);
    if (time < 0.0)
        return;
    if (current >= (int)names.size())
    {
        main_loop->requestAbort();
        return;
    }
    if (opened != current)
    {
        opened = current;
        auto it = SCREENS.find(names[current]);
        if (it == SCREENS.end())
        {
            Log::error("TestScreens", "Unknown screen '%s'.",
                       names[current].c_str());
            return;
        }
        GUIEngine::ModalDialog::dismiss();
        // A new profile has no player yet
        if (!PlayerManager::getCurrentPlayer())
        {
            PlayerManager::get()->addDefaultPlayer();
            PlayerManager::get()->setCurrentPlayer(
                PlayerManager::get()->getPlayer(0));
        }
        // Screens for races expect a player
        if (StateManager::get()->activePlayerCount() == 0)
        {
            DeviceManager* devices = input_manager->getDeviceManager();
            InputDevice* device = devices->getLatestUsedDevice();
            if (!device && devices->getKeyboardAmount() > 0)
                device = devices->getKeyboard(0);
            RaceManager::get()->setNumPlayers(1);
            RaceManager::get()->setMajorMode(RaceManager::MAJOR_MODE_SINGLE);
            RaceManager::get()->setMinorMode(
                RaceManager::MINOR_MODE_NORMAL_RACE);
            StateManager::get()->createActivePlayer(
                PlayerManager::getCurrentPlayer(), device);
        }
        Log::info("TestScreens", "Opening %s.", names[current].c_str());
        OfflineKartSelectionScreen::getInstance()->setMultiplayer(false);
        OfflineKartSelectionScreen::getInstance()->setFromOverworld(false);
        StateManager::get()->resetAndGoToScreen(it->second());
    }
    else if (taken != current && time - current * SHOWN > PICTURE)
    {
        taken = current;
        irr_driver->requestScreenshot();
    }
}   // updateTestScreens

#else

void updateTestScreens() {}

#endif
