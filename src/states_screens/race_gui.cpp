//
//  MinkowskiKart - a fun racing game with go-kart
//  Copyright (C) 2004-2015 Steve Baker <sjbaker1@airmail.net>
//  Copyright (C) 2006-2015 Joerg Henrichs, MinkowskiKart-Team, Steve Baker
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

#include "states_screens/race_gui.hpp"
#include "graphics/relativistic_vfx.hpp"

using namespace irr;

#include <algorithm>
#include <limits>

#include "challenges/unlock_manager.hpp"
#include "config/user_config.hpp"
#include "audio/music_manager.hpp"
#include "font/font_drawer.hpp"
#include "graphics/camera/camera.hpp"
#include "graphics/central_settings.hpp"
#include "graphics/2dutils.hpp"
#ifndef SERVER_ONLY
#include "graphics/glwrap.hpp"
#endif
#include "graphics/irr_driver.hpp"
#include "graphics/material.hpp"
#include "graphics/material_manager.hpp"
#include "guiengine/message_queue.hpp"
#include "guiengine/engine.hpp"
#include "guiengine/modaldialog.hpp"
#include "guiengine/scalable_font.hpp"
#include "io/file_manager.hpp"
#include "items/attachment.hpp"
#include "items/flyable.hpp"
#include "items/powerup_manager.hpp"
#include "items/projectile_manager.hpp"
#include "karts/abstract_kart.hpp"
#include "karts/kart.hpp"
#include "karts/controller/controller.hpp"
#include "karts/controller/spare_tire_ai.hpp"
#include "karts/kart_properties.hpp"
#include "karts/swallowed_animation.hpp"
#include "karts/kart_properties_manager.hpp"
#include "modes/capture_the_flag.hpp"
#include "modes/follow_the_leader.hpp"
#include "modes/linear_world.hpp"
#include "modes/world.hpp"
#include "modes/soccer_world.hpp"
#include "modes/tutorial_world.hpp"
#include "network/protocols/client_lobby.hpp"
#include "race/race_manager.hpp"
#include "relativity/relativity_math.hpp"
#include "states_screens/race_gui_multitouch.hpp"
#include "tracks/track.hpp"
#include "tracks/track_object_manager.hpp"
#include "utils/constants.hpp"
#include "utils/string_utils.hpp"
#include "utils/translation.hpp"

#include <algorithm>
#include <iomanip>
#include <sstream>

#include <IrrlichtDevice.h>

namespace
{

struct RelativisticLapHUDState
{
    int    m_last_finished_lap;
    double m_lap_start_proper_time_s;

    RelativisticLapHUDState()
        : m_last_finished_lap(-1),
          m_lap_start_proper_time_s(0.0)
    {
    }
};

std::map<unsigned int, RelativisticLapHUDState> g_relativistic_lap_hud_state;

void resetRelativisticLapHUDState()
{
    g_relativistic_lap_hud_state.clear();
}   // resetRelativisticLapHUDState

double getCurrentLapProperTime(const AbstractKart* kart, int finished_laps,
                               double total_proper_time_s)
{
    RelativisticLapHUDState &state =
        g_relativistic_lap_hud_state[kart->getWorldKartId()];

    if (finished_laps < state.m_last_finished_lap ||
        total_proper_time_s < state.m_lap_start_proper_time_s)
    {
        state.m_last_finished_lap = finished_laps;
        state.m_lap_start_proper_time_s = 0.0;
    }

    if (finished_laps > state.m_last_finished_lap)
    {
        state.m_last_finished_lap = finished_laps;
        state.m_lap_start_proper_time_s = total_proper_time_s;
    }

    return std::max(0.0, total_proper_time_s - state.m_lap_start_proper_time_s);
}   // getCurrentLapProperTime

core::stringw formatBetaLine(double beta)
{
    std::ostringstream oss;
    oss.setf(std::ios::fixed, std::ios::floatfield);
    oss << "\xce\xb2 " << std::setprecision(3)
        << std::max(0.0, std::min(beta, 0.999));
    return StringUtils::utf8ToWide(oss.str());
}   // formatBetaLine

core::stringw formatActualVLine(double speed)
{
    std::ostringstream oss;
    oss.setf(std::ios::fixed, std::ios::floatfield);
    oss << "v " << std::setprecision(1) << speed;
    return core::stringw(oss.str().c_str());
}   // formatActualVLine

core::stringw formatProperLapTimeLine(double proper_time_s)
{
    std::string time_str = StringUtils::timeToString((float)std::max(0.0, proper_time_s));
    size_t decimal_pos = time_str.find('.');
    if (decimal_pos != std::string::npos)
    {
        time_str = time_str.substr(0, decimal_pos);
    }
    std::string text = "\xcf\x84 " + time_str;
    return StringUtils::utf8ToWide(text);
}   // formatProperLapTimeLine

core::stringw formatCLightLine(float c_light)
{
    std::ostringstream oss;
    oss.setf(std::ios::fixed, std::ios::floatfield);
    oss << "c ";
    if (c_light >= 100.0f)
        oss << std::setprecision(0);
    else if (c_light >= 10.0f)
        oss << std::setprecision(1);
    else
        oss << std::setprecision(2);
    oss << c_light;
    return core::stringw(oss.str().c_str());
}   // formatCLightLine

}   // namespace

/** The constructor is called before anything is attached to the scene node.
 *  So rendering to a texture can be done here. But world is not yet fully
 *  created, so only the race manager can be accessed safely.
 */
RaceGUI::RaceGUI()
{
    m_enabled = true;
    
    if (UserConfigParams::m_artist_debug_mode && UserConfigParams::m_hide_gui)
        m_enabled = false;

    initSize();
    bool multitouch_enabled = (UserConfigParams::m_multitouch_active == 1 &&
                               irr_driver->getDevice()->supportsTouchDevice()) ||
                               UserConfigParams::m_multitouch_active > 1;
    
    if (multitouch_enabled && UserConfigParams::m_multitouch_draw_gui &&
        RaceManager::get()->getNumLocalPlayers() == 1)
    {
        m_multitouch_gui = new RaceGUIMultitouch(this);
    }
    
    calculateMinimapSize();

    m_is_tutorial = RaceManager::get()->isTutorialMode();

    // Load icon textures for later reuse
    m_red_team = irr_driver->getTexture(FileManager::GUI_ICON, "soccer_ball_red.png");
    m_blue_team = irr_driver->getTexture(FileManager::GUI_ICON, "soccer_ball_blue.png");
    m_red_flag = irr_driver->getTexture(FileManager::GUI_ICON, "red_flag.png");
    m_blue_flag = irr_driver->getTexture(FileManager::GUI_ICON, "blue_flag.png");
    m_soccer_ball = irr_driver->getTexture(FileManager::GUI_ICON, "soccer_ball_normal.png");
    m_heart_icon = irr_driver->getTexture(FileManager::GUI_ICON, "heart.png");
    m_wormhole_icon = irr_driver->getTexture(FileManager::GUI_ICON, "wormhole-icon.png");
    m_champion = irr_driver->getTexture(FileManager::GUI_ICON, "cup_gold.png");
}   // RaceGUI

// ----------------------------------------------------------------------------
/** Called when loading the race gui or screen resized. */
void RaceGUI::initSize()
{
    RaceGUIBase::initSize();
    // Determine maximum length of the rank/lap text, in order to
    // align those texts properly on the right side of the viewport.
    gui::ScalableFont* font = GUIEngine::getHighresDigitFont();
    core::dimension2du area = font->getDimension(L"99:99.999");
    m_timer_width = area.Width;
    m_font_height = area.Height;

    area = font->getDimension(L"99.999");
    m_small_precise_timer_width = area.Width;

    area = font->getDimension(L"99:99.999");
    m_big_precise_timer_width = area.Width;

    area = font->getDimension(L"-");
    m_negative_timer_additional_width = area.Width;

    if (RaceManager::get()->getMinorMode()==RaceManager::MINOR_MODE_FOLLOW_LEADER ||
        RaceManager::get()->isBattleMode()     ||
        RaceManager::get()->getNumLaps() > 9)
        m_lap_width = font->getDimension(L"99/99").Width;
    else
        m_lap_width = font->getDimension(L"9/9").Width;
}   // initSize

//-----------------------------------------------------------------------------
RaceGUI::~RaceGUI()
{
    delete m_multitouch_gui;
#ifndef SERVER_ONLY
    MessageQueue::setUsedCorners(0, 0, 0);
#endif
}   // ~Racegui


//-----------------------------------------------------------------------------
void RaceGUI::init()
{
    RaceGUIBase::init();
    resetRelativisticLapHUDState();

    m_dashboard.reset();
    m_moving_map.m_active = false;
}   // init

//-----------------------------------------------------------------------------
/** Reset the gui before a race. It initialised all rank animation related
 *  values back to the default.
 */
void RaceGUI::reset()
{
    RaceGUIBase::reset();
    resetRelativisticLapHUDState();

    m_dashboard.reset();
    m_moving_map.m_active = false;
}  // reset

//-----------------------------------------------------------------------------
void RaceGUI::calculateMinimapSize()
{
    float map_size_splitscreen = 1.0f;

    // If there are four players or more in splitscreen
    // and the map is in a player view, scale down the map
    if (RaceManager::get()->getNumLocalPlayers() >= 4 && !RaceManager::get()->getIfEmptyScreenSpaceExists())
    {
        // If the resolution is wider than 4:3, we don't have to scaledown the minimap as much
        // Uses some margin, in case the game's screen is not exactly 4:3
        if ( ((float) irr_driver->getFrameSize().Width / (float) irr_driver->getFrameSize().Height) >
             (4.1f/3.0f))
        {
            if (RaceManager::get()->getNumLocalPlayers() == 4)
                map_size_splitscreen = 0.75f;
            else
                map_size_splitscreen = 0.5f;
        }
        else
            map_size_splitscreen = 0.5f;
    }

    // Originally m_map_height was 100, and we take 480 as minimum res
    float scaling = std::min(irr_driver->getFrameSize().Height,
                             irr_driver->getFrameSize().Width) / 480.0f;
    const float map_size = UserConfigParams::m_minimap_size * map_size_splitscreen;
    const float top_margin = 3.5f * m_font_height;
    
    // Check if we have enough space for minimap when touch steering is enabled
    if (m_multitouch_gui != NULL  && !m_multitouch_gui->isSpectatorMode())
    {
        const float map_bottom = (float)(irr_driver->getActualScreenSize().Height -
                                         m_multitouch_gui->getHeight());
        
        if ((map_size + 20.0f) * scaling > map_bottom - top_margin)
        {
            scaling = (map_bottom - top_margin) / (map_size + 20.0f);
        }
        
        // Use some reasonable minimum scale, because minimap size can be
        // changed during the race
        scaling = std::max(scaling,
                           irr_driver->getActualScreenSize().Height * 0.15f /
                           (map_size + 20.0f));
    }
    
    // Marker texture has to be power-of-two for (old) OpenGL compliance
    //m_marker_rendered_size  =  2 << ((int) ceil(1.0 + log(32.0 * scaling)));
    m_minimap_ai_size       = (int)(UserConfigParams::m_minimap_ai_icon_size * scaling);
    m_minimap_player_size   = (int)(UserConfigParams::m_minimap_player_icon_size * scaling);
    m_map_width             = (int)(map_size * scaling);
    m_map_height            = (int)(map_size * scaling);

    if ((UserConfigParams::m_minimap_display == 1 && /*map on the right side*/
       RaceManager::get()->getNumLocalPlayers() == 1) || m_multitouch_gui)
    {
        m_map_left          = (int)(irr_driver->getActualScreenSize().Width -
                                                        m_map_width - 10.0f*scaling);
        m_map_bottom        = (int)(3*irr_driver->getActualScreenSize().Height/4 -
                                                        m_map_height);
    }
    else if ((UserConfigParams::m_minimap_display == 3 && /*map on the center of the screen*/
       RaceManager::get()->getNumLocalPlayers() == 1) || m_multitouch_gui)
    {
        m_map_left          = (int)(irr_driver->getActualScreenSize().Width / 2);
        if (m_map_left + m_map_width > (int)irr_driver->getActualScreenSize().Width)
          m_map_left        = (int)(irr_driver->getActualScreenSize().Width - m_map_width);
        m_map_bottom        = (int)( 10.0f * scaling);
    }
    else // default, map in the bottom-left corner
    {
        m_map_left          = (int)( 10.0f * scaling);
        m_map_bottom        = (int)( 10.0f * scaling);
    }

    // Minimap is also rendered bigger via OpenGL, so find power-of-two again
    const int map_texture   = 2 << ((int) ceil(1.0 + log(128.0 * scaling)));
    m_map_rendered_width    = map_texture;
    m_map_rendered_height   = map_texture;


    // special case : when 3 players play, use available 4th space for such things
    if (RaceManager::get()->getIfEmptyScreenSpaceExists())
    {
        m_map_left = irr_driver->getActualScreenSize().Width -
                     m_map_width - (int)( 10.0f * scaling);
        m_map_bottom        = (int)( 10.0f * scaling);
    }
    else if (m_multitouch_gui != NULL  && !m_multitouch_gui->isSpectatorMode())
    {
        m_map_left = (int)((irr_driver->getActualScreenSize().Width -
                                                        m_map_width) * 0.95f);
        m_map_bottom = (int)(irr_driver->getActualScreenSize().Height -
                                                    top_margin - m_map_height);
    }
}  // calculateMinimapSize

//-----------------------------------------------------------------------------
/** Render all global parts of the race gui, i.e. things that are only
 *  displayed once even in splitscreen.
 *  \param dt Timestep sized.
 */
void RaceGUI::renderGlobal(float dt)
{
#ifndef SERVER_ONLY
    RaceGUIBase::renderGlobal(dt);
    cleanupMessages(dt);

    // Special case : when 3 players play, use 4th window to display such
    // stuff (but we must clear it)
    if (RaceManager::get()->getIfEmptyScreenSpaceExists() &&
        !GUIEngine::ModalDialog::isADialogActive())
    {
        static video::SColor black = video::SColor(255,0,0,0);

        GL32_draw2DRectangle(black, irr_driver->getSplitscreenWindow(
            RaceManager::get()->getNumLocalPlayers()));
    }

    World *world = World::getWorld();
    assert(world != NULL);
    if(world->getPhase() >= WorldStatus::WAIT_FOR_SERVER_PHASE &&
       world->getPhase() <= WorldStatus::GO_PHASE      )
    {
        drawGlobalReadySetGo();
    }
    else if (world->isGoalPhase())
        drawGlobalGoal();

    updateUsedCorners();
    if (!m_enabled) return;

    // MiniMap is drawn when the players wait for the start countdown to end
    drawGlobalMiniMap(dt);

    // Timer etc. are not displayed unless the game is actually started.
    if(!world->isRacePhase()) return;

    //drawGlobalTimer checks if it should display in the current phase/mode
    FontDrawer::startBatching();
    drawGlobalTimer();

    if (!m_is_tutorial)
    {
        if (RaceManager::get()->isLinearRaceMode() &&
            RaceManager::get()->hasGhostKarts() &&
            RaceManager::get()->getNumberOfKarts() >= 2 )
            drawLiveDifference();

        if(world->getPhase() == WorldStatus::GO_PHASE ||
           world->getPhase() == WorldStatus::MUSIC_PHASE)
        {
            drawGlobalMusicDescription();
        }
    }

    if (!m_is_tutorial)
    {
        if (m_multitouch_gui != NULL)
        {
            drawGlobalPlayerIcons(m_multitouch_gui->getHeight());
        }
        else if (UserConfigParams::m_minimap_display == 0 || /*map in the bottom-left*/
                (UserConfigParams::m_minimap_display == 1 &&
                RaceManager::get()->getNumLocalPlayers() >= 2))
        {
            drawGlobalPlayerIcons(m_map_height + m_map_bottom);
        }
        else // map hidden or on the right side
        {
            drawGlobalPlayerIcons(0);
        }
    }
    FontDrawer::endBatching();
#endif
}   // renderGlobal

//-----------------------------------------------------------------------------
/** Render the details for a single player, i.e. speed, energy,
 *  collectibles, ...
 *  \param kart Pointer to the kart for which to render the view.
 */
void RaceGUI::renderPlayerView(const Camera *camera, float dt)
{
#ifndef SERVER_ONLY
    if (!m_enabled) return;

    RaceGUIBase::renderPlayerView(camera, dt);
    
    const core::recti &viewport = camera->getViewport();

    core::vector2df scaling = camera->getScaling();
    const AbstractKart *kart = camera->getKart();
    if(!kart) return;

    bool isSpectatorCam = Camera::getActiveCamera()->isSpectatorMode();

    if (!isSpectatorCam) drawPhotonInFace(camera, dt);
    if (!isSpectatorCam && RelativisticVFXManager::get())
        RelativisticVFXManager::get()->renderBlackboards();

    // Scale race GUI along screen size
    scaling *= sqrtf(float(viewport.getWidth()) / 800.0f);
    scaling *= sqrtf(float(viewport.getHeight()) / 450.0f);

    // Scale X and Y separately in splitscreen for proper relative positioning
    if (viewport.getWidth() != (int)irr_driver->getActualScreenSize().Width ||
        viewport.getHeight() != (int)irr_driver->getActualScreenSize().Height)
    {
        // This is tuned so that in 2-way splitscreen, the UI elements have a size
        // close to the icons without splitscreen.
        scaling.X *= 1.35f * float(viewport.getWidth()) / float(irr_driver->getActualScreenSize().Width);
        scaling.Y *= 1.35f * float(viewport.getHeight()) / float(irr_driver->getActualScreenSize().Height);
    }

    
    drawAllMessages(kart, viewport, scaling);

    if(!World::getWorld()->isRacePhase()) return;

    FontDrawer::startBatching();
    if (Camera::getActiveCamera()->getMode() != Camera::CM_SPECTATOR_TOP_VIEW)
    {
        if (m_multitouch_gui == NULL || m_multitouch_gui->isSpectatorMode())
        {
            drawPowerupIcons(kart, viewport, scaling);
            const TutorialWorld* lesson = TutorialWorld::isRelativityLesson() ?
                dynamic_cast<TutorialWorld*>(World::getWorld()) : NULL;
            const Kart* sr_kart = dynamic_cast<const Kart*>(kart);
            if (sr_kart)
            {
                const Relativity::RelativisticState& state =
                    sr_kart->getRelativisticState();
                // The time of the race can also be a countdown
                double track_time =
                    World::getWorld()->getClockMode() == WorldStatus::CLOCK_CHRONO
                    ? World::getWorld()->getTime() : state.m_coordinate_time_s;
                track_time = SwallowedAnimation::getOutsideTime(kart, track_time);
                double kart_time = state.m_proper_time_s;
                double track_distance = state.m_track_distance;
                double kart_distance  = state.m_contracted_distance;
                if (lesson)
                {
                    track_time = lesson->getLessonRoadTime();
                    kart_time  = lesson->getLessonKartTime();
                    track_distance = lesson->getLessonRoadDistance();
                    kart_distance  = lesson->getLessonKartDistance();
                }
                m_dashboard.draw(kart, viewport, scaling, dt, track_time,
                                 kart_time, track_distance, kart_distance);
            }
            drawBoltzmannStatus(kart, viewport, scaling);
        }
    }

    if (!isSpectatorCam)
        drawBlackHoleSpin(kart, viewport, scaling);

    if (!m_is_tutorial || TutorialWorld::isRelativityLesson())
        drawLap(kart, viewport, scaling);
    FontDrawer::endBatching();
#endif
}   // renderPlayerView

//-----------------------------------------------------------------------------
/** Tells the message queue where the minimap and the dashboard are, so that
 *  messages don't cover them.
 */
void RaceGUI::updateUsedCorners()
{
#ifndef SERVER_ONLY
    if (!m_enabled || !World::getWorld()->isRacePhase() ||
        (m_multitouch_gui != NULL && !m_multitouch_gui->isSpectatorMode()) ||
        Camera::getNumCameras() == 0 ||
        Camera::getCamera(0)->getMode() == Camera::CM_SPECTATOR_TOP_VIEW)
    {
        MessageQueue::setUsedCorners(0, 0, 0);
        return;
    }

    const int width  = irr_driver->getActualScreenSize().Width;
    const int height = irr_driver->getActualScreenSize().Height;
    const core::vector2df& dashboard = m_dashboard.getOrigin();
    int used_height = height - (int)dashboard.Y;
    if (RaceManager::get()->getNumLocalPlayers() > 1)
    {
        // There can be several dashboards next to each other
        MessageQueue::setUsedCorners(width / 2, width / 2, used_height);
        return;
    }
    const bool map_on_left = m_map_left < width / 3;
    if (map_on_left)
        used_height = std::max(used_height, m_map_bottom + m_map_height);
    MessageQueue::setUsedCorners(map_on_left ? m_map_left + m_map_width : 0,
        width - (int)dashboard.X, used_height);
#endif
}   // updateUsedCorners

//-----------------------------------------------------------------------------
/** Returns if the dashboard shows the time of the race. If it is limited, the
 *  remaining time is also displayed at the top of the screen.
 */
bool RaceGUI::isTimeOnDashboard() const
{
    return (m_multitouch_gui == NULL || m_multitouch_gui->isSpectatorMode()) &&
           World::getWorld()->getClockMode() == WorldStatus::CLOCK_CHRONO    &&
           !RaceManager::get()->hasTimeTarget()                              &&
           Camera::getNumCameras() > 0                                       &&
           Camera::getCamera(0)->getMode() != Camera::CM_SPECTATOR_TOP_VIEW;
}   // isTimeOnDashboard

//-----------------------------------------------------------------------------
/** Displays the racing time on the screen.
 */
void RaceGUI::drawGlobalTimer()
{
    assert(World::getWorld() != NULL);

    if (!World::getWorld()->shouldDrawTimer() || isTimeOnDashboard())
    {
        return;
    }

    core::stringw sw;
    video::SColor time_color = video::SColor(255, 255, 255, 255);
    int dist_from_right = 10 + m_timer_width;

    bool use_digit_font = true;

    float elapsed_time = World::getWorld()->getTime();
    if (TutorialWorld::isRelativityLesson())
    {
        elapsed_time = dynamic_cast<TutorialWorld*>(World::getWorld())
                     ->getLessonRoadTime();
    }
    // How much older the track seems to be for a driver in a black hole. Only the
    // time that is shown changes.
    const float older = Camera::getNumCameras() != 1 ? 0.0f :
        (float)SwallowedAnimation::getOutsideTime(
            Camera::getCamera(0)->getKart(), 0.0);
    bool counts_down =
        World::getWorld()->getClockMode() == WorldStatus::CLOCK_COUNTDOWN;
    // In linear mode with a time target, the internal time
    // still counts up but needs to be displayed down.
    if (RaceManager::get()->hasTimeTarget() &&
        RaceManager::get()->isLinearRaceMode())
    {
        float time_target = RaceManager::get()->getTimeTarget();
        elapsed_time = time_target - elapsed_time;
        counts_down = true;
    }

    float shown_time = elapsed_time;
    if (older > 0.0f)
    {
        shown_time = counts_down ? std::max(0.0f, elapsed_time - older) :
                                   elapsed_time + older;
    }
    elapsed_time *= (float)Relativity::getRaceTimeScale();
    shown_time   *= (float)Relativity::getRaceTimeScale();
    sw = core::stringw (StringUtils::timeToString(shown_time).c_str() );

    // Use colors to draw player attention to countdowns in challenges and FTL
    if (RaceManager::get()->hasTimeTarget())
    {
        // This assumes only challenges have a time target
        // and don't end the race when reaching the target.
        if (elapsed_time < 0)
        {
            sw = _("Challenge Failed"); // We just overwrite the default case
            int string_width = GUIEngine::getFont()->getDimension(sw.c_str()).Width;
            dist_from_right = 10 + string_width;
            time_color = video::SColor(255,255,0,0);
            use_digit_font = false;
        }
        else if (elapsed_time <= 5)
            time_color = video::SColor(255,255,160,0);
        else if (elapsed_time <= 15)
            time_color = video::SColor(255,255,255,0);
    }
    else if(RaceManager::get()->isFollowMode())
    {
        if (elapsed_time <= 3)
            time_color = video::SColor(255,255,160,0);
        else if (elapsed_time <= 8)
            time_color = video::SColor(255,255,255,0);
    }

    core::rect<s32> pos(irr_driver->getActualScreenSize().Width - dist_from_right,
                        irr_driver->getActualScreenSize().Height*2/100,
                        irr_driver->getActualScreenSize().Width,
                        irr_driver->getActualScreenSize().Height*6/100);

    // special case : when 3 players play, use available 4th space for such things
    if (RaceManager::get()->getIfEmptyScreenSpaceExists())
    {
        pos -= core::vector2d<s32>(0, pos.LowerRightCorner.Y / 2);
        pos += core::vector2d<s32>(0, irr_driver->getActualScreenSize().Height - irr_driver->getSplitscreenWindow(0).getHeight());
    }

    gui::ScalableFont* font = (use_digit_font ? GUIEngine::getHighresDigitFont() : GUIEngine::getFont());
    font->setScale(1.0f);
    font->setBlackBorder(true);
    font->draw(sw, pos, time_color, false, false, NULL,
               true /* ignore RTL */);
    font->setBlackBorder(false);

}   // drawGlobalTimer


//-----------------------------------------------------------------------------
/** Displays the live difference with a ghost on screen.
 */
void RaceGUI::drawLiveDifference()
{
    assert(World::getWorld() != NULL);

    if (!World::getWorld()->shouldDrawTimer())
    {
        return;
    }

    const LinearWorld *linearworld = dynamic_cast<LinearWorld*>(World::getWorld());
    assert(linearworld != NULL);

    // Don't display the live difference timer if its time is wrong
    // (before crossing the start line at start or after crossing it at end)
    if (!linearworld->hasValidTimeDifference())
        return;

    float live_difference = linearworld->getLiveTimeDifference() *
                            (float)Relativity::getRaceTimeScale();

    int timer_width = m_small_precise_timer_width;
    
    // 59.9995 is the smallest number of seconds that could get rounded to 1 minute
    // when rounding at the closest ms
    if (fabsf(live_difference) >= 59.9995f)
        timer_width = m_big_precise_timer_width;

    if (live_difference < 0.0f)
        timer_width += m_negative_timer_additional_width;

    core::stringw sw;
    video::SColor time_color;

    // Change color depending on value
    if (live_difference > 2.5f)
        time_color = video::SColor(255, 255, 0, 0);
    else if (live_difference > 1.0f)
        time_color = video::SColor(255, 255, 60, 0);
    else if (live_difference > 0.3f)
        time_color = video::SColor(255, 255, 120, 0);
    else if (live_difference > 0.0f)
        time_color = video::SColor(255, 255, 180, 0);
    else if (live_difference > -0.3f)
        time_color = video::SColor(255, 210, 230, 0);
    else if (live_difference > -1.0f)
        time_color = video::SColor(255, 105, 255, 0);
    else if (live_difference > -2.5f)
        time_color = video::SColor(255, 0, 210, 30);
    else
        time_color = video::SColor(255, 0, 160, 60);

    int dist_from_right = 10 + timer_width;

    sw = core::stringw (StringUtils::timeToString(live_difference,3,
                        /* display_minutes_if_zero */ false).c_str() );

    core::rect<s32> pos(irr_driver->getActualScreenSize().Width - dist_from_right,
                        irr_driver->getActualScreenSize().Height*7/100,
                        irr_driver->getActualScreenSize().Width,
                        irr_driver->getActualScreenSize().Height*11/100);

    gui::ScalableFont* font = GUIEngine::getHighresDigitFont();
    font->setScale(1.0f);
    font->setBlackBorder(true);
    font->draw(sw.c_str(), pos, time_color, false, false, NULL,
               true /* ignore RTL */);
    font->setBlackBorder(false);
}   // drawLiveDifference

//-----------------------------------------------------------------------------
/** Updates the view of the minimap that shows the track in the frame of the
 *  kart: the direction of travel is up, and all distances in this direction
 *  are contracted by the Lorentz factor.
 */
void RaceGUI::updateMovingMiniMap(float dt)
{
#ifndef SERVER_ONLY
    MovingMiniMap& map = m_moving_map;
    const bool was_active = map.m_active;
    map.m_active = false;
    if (!UserConfigParams::m_minimap_relativistic ||
        RaceManager::get()->getNumLocalPlayers() != 1 ||
        Camera::getNumCameras() == 0)
        return;
    const Kart* kart = dynamic_cast<Kart*>(Camera::getCamera(0)->getKart());
    Track* track = Track::getCurrentTrack();
    if (!kart || !track->getMiniMapTexture())
        return;

    // The nose of the kart if it is slow, otherwise the direction of travel.
    // Driving backwards doesn't turn the map.
    const btTransform& trans = kart->getSmoothedTrans();
    const Vec3 forward(trans.getBasis().getColumn(2));
    const btVector3& velocity =
        kart->getRelativisticState().m_coordinate_velocity;
    Vec3 direction = forward +
        velocity * (velocity.dot(forward) < 0.0f ? -0.4f : 0.4f);
    if (direction.length2() < 0.0001f)
        direction = forward;
    direction.normalize();

    // Let the map project the direction, since it can be mirrored or bent
    const Vec3 xyz = trans.getOrigin();
    Vec3 center, ahead;
    track->mapPoint2MiniMap(xyz, &center);
    track->mapPoint2MiniMap(xyz + direction * 2.0f, &ahead);
    core::vector2df up(ahead.getX() - center.getX(),
                       ahead.getY() - center.getY());
    const float pixels_per_meter = up.getLength() / 2.0f;

    // Visible distance if the kart does not move
    const float RADIUS = 320.0f;
    const float zoom = pixels_per_meter > 0.0f ? core::clamp(
        0.5f * m_map_width / (RADIUS * pixels_per_meter), 1.0f, 5.0f) : 1.0f;
    const float speed = velocity.length();
    const float contraction = 1.0f / (float)Relativity::gammaForSpeed(speed,
        Relativity::getCurrentCLight(kart));

    map.m_center = core::vector2df(center.getX(), center.getY());
    // Smooth, so that bumps and drifting do not shake the map
    const float f = was_active ? 1.0f - expf(-9.0f * dt) : 1.0f;
    if (pixels_per_meter > 0.0f)
    {
        up.normalize();
        const core::vector2df turned = map.m_up * (1.0f - f) + up * f;
        map.m_up = turned.getLength() > 0.05f ? turned : up;
        map.m_up.normalize();
    }
    map.m_zoom        += (was_active ? 0.15f * f : 1.0f) * (zoom - map.m_zoom);
    map.m_contraction += f * (contraction - map.m_contraction);
    map.m_active = true;
#endif
}   // updateMovingMiniMap

//-----------------------------------------------------------------------------
/** Returns the position of a point on the displayed minimap in pixels, from
 *  the lower left corner of the map.
 *  \param limit Points outside of the moving map are moved to its border.
 */
void RaceGUI::mapPointToScreenMap(const Vec3& xyz, Vec3* draw_at,
                                  bool limit) const
{
    Track::getCurrentTrack()->mapPoint2MiniMap(xyz, draw_at);
    const MovingMiniMap& map = m_moving_map;
    if (!map.m_active)
        return;

    const core::vector2df d = core::vector2df(draw_at->getX(),
        draw_at->getY()) - map.m_center;
    core::vector2df p(d.X * map.m_up.Y - d.Y * map.m_up.X,
                      d.X * map.m_up.X + d.Y * map.m_up.Y);
    p *= map.m_zoom;
    p.Y *= map.m_contraction;
    const float radius = 0.5f * m_map_width - 0.35f * m_minimap_ai_size;
    if (limit && p.getLength() > radius)
        p *= radius / p.getLength();
    draw_at->setX(p.X + 0.5f * m_map_width);
    draw_at->setY(p.Y + 0.5f * m_map_height);
}   // mapPointToScreenMap

//-----------------------------------------------------------------------------
/** Draws the visible part of the track, see updateMovingMiniMap. */
void RaceGUI::drawMovingMiniMap(int lower_y)
{
#ifndef SERVER_ONLY
    using namespace HUDShapes;
    const MovingMiniMap& map = m_moving_map;
    const core::vector2df center(m_map_left + 0.5f * m_map_width,
                                 lower_y - 0.5f * m_map_height);
    const float radius = 0.5f * m_map_width;
    prepareDrawing();
    const Points window = ellipse(center, radius, radius, 64);
    drawPolygon(window, video::SColor(150, 8, 13, 24));

    // Find the part of the image that is visible in the window
    Points image;
    for (const core::vector2df& point : window)
    {
        const float x = (point.X - center.X) / map.m_zoom;
        const float y = (center.Y - point.Y) / map.m_zoom / map.m_contraction;
        image.push_back(core::vector2df(
            (map.m_center.X + x * map.m_up.Y + y * map.m_up.X) / m_map_width,
            1.0f - (map.m_center.Y - x * map.m_up.X + y * map.m_up.Y)
                 / m_map_height));
    }
    image = HUDShapes::clip(image, core::rectf(0.0f, 0.0f, 1.0f, 1.0f));

    Points points;
    video::ITexture* texture = Track::getCurrentTrack()->getMiniMapTexture();
    const bool upside_down = CVS->isGLSL() && texture->isRenderTarget();
    for (core::vector2df& uv : image)
    {
        const core::vector2df d(uv.X * m_map_width - map.m_center.X,
                                (1.0f - uv.Y) * m_map_height - map.m_center.Y);
        const float x = d.X * map.m_up.Y - d.Y * map.m_up.X;
        const float y = d.X * map.m_up.X + d.Y * map.m_up.Y;
        points.push_back(core::vector2df(center.X + x * map.m_zoom,
            center.Y - y * map.m_zoom * map.m_contraction));
        if (upside_down)
            uv.Y = 1.0f - uv.Y;
    }
    // The other map is half transparent already
    drawTexturedPolygon(texture, points, image,
        video::SColor(upside_down ? 150 : 215, 255, 255, 255));

    // Circles on the track, which become ellipses for a moving kart
    const float line = std::max(1.0f, m_map_width / 170.0f);
    for (int i = 1; i <= 2; i++)
    {
        const float r = radius * i / 3.0f;
        drawOutline(ellipse(center, r, r * map.m_contraction), line,
                    video::SColor(110, 90, 225, 255));
    }
    drawOutline(window, 2.0f * line, video::SColor(255, 52, 84, 116));
#endif
}   // drawMovingMiniMap

//-----------------------------------------------------------------------------
/** Draws the mini map and the position of all karts on it.
 */
void RaceGUI::drawGlobalMiniMap(float dt)
{
#ifndef SERVER_ONLY
    //TODO : exception for some game modes ? Another option "Hidden in race, shown in battle ?"
    if (UserConfigParams::m_minimap_display == 2) /*map hidden*/
        return;
    
    if (m_multitouch_gui != NULL && !m_multitouch_gui->isSpectatorMode())
    {
        float max_scale = 1.3f;
                                                      
        if (UserConfigParams::m_multitouch_scale > max_scale)
            return;
    }

    // draw a map when arena has a navigation mesh.
    Track *track = Track::getCurrentTrack();
    if ( (track->isArena() || track->isSoccer()) && !(track->hasNavMesh()) )
        return;

    int upper_y = irr_driver->getActualScreenSize().Height - m_map_bottom - m_map_height;
    int lower_y = irr_driver->getActualScreenSize().Height - m_map_bottom;

    core::rect<s32> dest(m_map_left, upper_y,
                         m_map_left + m_map_width, lower_y);

    updateMovingMiniMap(dt);
    if (m_moving_map.m_active)
        drawMovingMiniMap(lower_y);
    else
        track->drawMiniMap(dest);

    World* world = World::getWorld();
    CaptureTheFlag *ctf_world = dynamic_cast<CaptureTheFlag*>(World::getWorld());
    SoccerWorld *soccer_world = dynamic_cast<SoccerWorld*>(World::getWorld());

    if (ctf_world)
    {
        Vec3 draw_at;
        video::SColor translucence((unsigned)-1);
        translucence.setAlpha(128);
        if (!ctf_world->isRedFlagInBase())
        {
            mapPointToScreenMap(Track::getCurrentTrack()->getRedFlag().getOrigin(),
                &draw_at);
            core::rect<s32> rs(core::position2di(0, 0), m_red_flag->getSize());
            core::rect<s32> rp(m_map_left+(int)(draw_at.getX()-(m_minimap_player_size/1.4f)),
                lower_y   -(int)(draw_at.getY()+(m_minimap_player_size/2.2f)),
                m_map_left+(int)(draw_at.getX()+(m_minimap_player_size/1.4f)),
                lower_y   -(int)(draw_at.getY()-(m_minimap_player_size/2.2f)));
            draw2DImage(m_red_flag, rp, rs, NULL, translucence, true);
        }
        Vec3 pos = ctf_world->getRedHolder() == -1 ? ctf_world->getRedFlag() :
            ctf_world->getKart(ctf_world->getRedHolder())->getSmoothedTrans().getOrigin();

        mapPointToScreenMap(pos, &draw_at);
        core::rect<s32> rs(core::position2di(0, 0), m_red_flag->getSize());
        core::rect<s32> rp(m_map_left+(int)(draw_at.getX()-(m_minimap_player_size/1.4f)),
                                 lower_y   -(int)(draw_at.getY()+(m_minimap_player_size/2.2f)),
                                 m_map_left+(int)(draw_at.getX()+(m_minimap_player_size/1.4f)),
                                 lower_y   -(int)(draw_at.getY()-(m_minimap_player_size/2.2f)));
        draw2DImage(m_red_flag, rp, rs, NULL, NULL, true);

        if (!ctf_world->isBlueFlagInBase())
        {
            mapPointToScreenMap(Track::getCurrentTrack()->getBlueFlag().getOrigin(),
                &draw_at);
            core::rect<s32> rs(core::position2di(0, 0), m_blue_flag->getSize());
            core::rect<s32> rp(m_map_left+(int)(draw_at.getX()-(m_minimap_player_size/1.4f)),
                lower_y   -(int)(draw_at.getY()+(m_minimap_player_size/2.2f)),
                m_map_left+(int)(draw_at.getX()+(m_minimap_player_size/1.4f)),
                lower_y   -(int)(draw_at.getY()-(m_minimap_player_size/2.2f)));
            draw2DImage(m_blue_flag, rp, rs, NULL, translucence, true);
        }

        pos = ctf_world->getBlueHolder() == -1 ? ctf_world->getBlueFlag() :
            ctf_world->getKart(ctf_world->getBlueHolder())->getSmoothedTrans().getOrigin();

        mapPointToScreenMap(pos, &draw_at);
        core::rect<s32> bs(core::position2di(0, 0), m_blue_flag->getSize());
        core::rect<s32> bp(m_map_left+(int)(draw_at.getX()-(m_minimap_player_size/1.4f)),
                                 lower_y   -(int)(draw_at.getY()+(m_minimap_player_size/2.2f)),
                                 m_map_left+(int)(draw_at.getX()+(m_minimap_player_size/1.4f)),
                                 lower_y   -(int)(draw_at.getY()-(m_minimap_player_size/2.2f)));
        draw2DImage(m_blue_flag, bp, bs, NULL, NULL, true);
    }

    AbstractKart* target_kart = NULL;
    Camera* cam = Camera::getActiveCamera();
    auto cl = LobbyProtocol::get<ClientLobby>();
    bool is_nw_spectate = cl && cl->isSpectator();
    // For network spectator highlight
    if (RaceManager::get()->getNumLocalPlayers() == 1 && cam && is_nw_spectate)
        target_kart = cam->getKart();

    // Move AI/remote players to the beginning, so that local players icons
    // are drawn above them
    World::KartList karts = world->getKarts();
    std::partition(karts.begin(), karts.end(), [target_kart, is_nw_spectate]
        (const std::shared_ptr<AbstractKart>& k)->bool
    {
        if (is_nw_spectate)
            return k.get() != target_kart;
        else
            return !k->getController()->isLocalPlayerController();
    });

    for (unsigned int i = 0; i < karts.size(); i++)
    {
        const AbstractKart *kart = karts[i].get();
        const SpareTireAI* sta =
            dynamic_cast<const SpareTireAI*>(kart->getController());
        const bool is_local = is_nw_spectate ? kart == target_kart :
            kart->getController()->isLocalPlayerController();

        // don't draw eliminated kart
        if (kart->isEliminated() && !(sta && sta->isMoving()))
            continue;
        if (!kart->isVisible() && !is_local)
            continue;
        const Vec3& xyz = kart->getSmoothedTrans().getOrigin();
        Vec3 draw_at;
        mapPointToScreenMap(xyz, &draw_at);

        video::ITexture* icon = sta ? m_heart_icon :
            kart->getKartProperties()->getMinimapIcon();
        if (icon == NULL)
        {
            continue;
        }
        // int marker_height = m_marker->getSize().Height;
        core::rect<s32> source(core::position2di(0, 0), icon->getSize());
        int marker_half_size = (is_local
                                ? m_minimap_player_size
                                : m_minimap_ai_size                        )>>1;
        core::rect<s32> position(m_map_left+(int)(draw_at.getX()-marker_half_size),
                                 lower_y   -(int)(draw_at.getY()+marker_half_size),
                                 m_map_left+(int)(draw_at.getX()+marker_half_size),
                                 lower_y   -(int)(draw_at.getY()-marker_half_size));

        bool has_teams = (ctf_world || soccer_world);
        
        // Highlight the player icons with some background image.
        if ((has_teams || is_local) && m_icons_frame != NULL)
        {
            video::SColor color = kart->getKartProperties()->getColor();
            
            if (has_teams)
            {
                KartTeam team = world->getKartTeam(kart->getWorldKartId());
                
                if (team == KART_TEAM_RED)
                {
                    color = video::SColor(255, 200, 0, 0);
                }
                else if (team == KART_TEAM_BLUE)
                {
                    color = video::SColor(255, 0, 0, 200);
                }
            }
                                  
            video::SColor colors[4] = {color, color, color, color};

            const core::rect<s32> rect(core::position2d<s32>(0,0),
                                        m_icons_frame->getSize());

            // show kart direction in soccer
            if (soccer_world)
            {
                // Find the direction a kart is moving in
                btTransform trans = kart->getTrans();
                Vec3 direction(trans.getBasis().getColumn(2));
                // Get the rotation to rotate the icon frame
                float rotation = atan2f(direction.getZ(),direction.getX());
                if (m_moving_map.m_active)
                {
                    Vec3 from, to;
                    mapPointToScreenMap(xyz, &from, /*limit*/false);
                    mapPointToScreenMap(xyz + direction, &to, /*limit*/false);
                    rotation = atan2f(to.getY() - from.getY(),
                                      to.getX() - from.getX());
                }
                else if (track->getMinimapInvert())
                {   // correct the direction due to invert minimap for blue
                    rotation = rotation + M_PI;
                }
                rotation = -1.0f * rotation + 0.25f * M_PI; // icons-frame_arrow.png was rotated by 45 degrees
                draw2DImageRotationColor(m_icons_frame, position, rect, NULL, rotation, color);
            }
            else
            {
                draw2DImage(m_icons_frame, position, rect, NULL, colors, true);
            }
        }   // if isPlayerController

        draw2DImage(icon, position, source, NULL, NULL, true);

    }   // for i<getNumKarts

    // Antikarts of a double slit: the pale icon of their kart in a frame with
    // the inverted colour. Drivers can't see their own one, it is beside them.
    std::vector<const Flyable*> antikarts;
    ProjectileManager::get()->getSlitAntiKarticles(&antikarts);
    for (const Flyable* antikart : antikarts)
    {
        const AbstractKart* kart = antikart->getOwner();
        video::ITexture* icon = kart->getKartProperties()->getMinimapIcon();
        if (!icon || !m_icons_frame)
            continue;
        Vec3 draw_at;
        mapPointToScreenMap(antikart->getXYZ(), &draw_at);
        const int half = (kart->getController()->isLocalPlayerController() ?
            m_minimap_player_size : m_minimap_ai_size) >> 1;
        const core::rect<s32> position(
            m_map_left + (int)(draw_at.getX() - half),
            lower_y    - (int)(draw_at.getY() + half),
            m_map_left + (int)(draw_at.getX() + half),
            lower_y    - (int)(draw_at.getY() - half));
        const video::SColor& own = kart->getKartProperties()->getColor();
        const video::SColor inverted(255, 255 - own.getRed(),
            255 - own.getGreen(), 255 - own.getBlue());
        const video::SColor frame[4] = {inverted, inverted, inverted, inverted};
        const video::SColor pale(150, 255, 255, 255);
        const video::SColor pales[4] = {pale, pale, pale, pale};
        const core::position2di zero(0, 0);
        draw2DImage(m_icons_frame, position,
            core::rect<s32>(zero, m_icons_frame->getSize()), NULL, frame, true);
        draw2DImage(icon, position, core::rect<s32>(zero, icon->getSize()),
            NULL, pales, true);
    }

    // Draw wormhole endpoints on the minimap.
    std::vector<Vec3> wormholes = ProjectileManager::get()->getWormholePositions();
    for(unsigned int i = 0; i != wormholes.size(); i++)
    {
        Vec3 draw_at;
        mapPointToScreenMap(wormholes[i], &draw_at);

        video::ITexture* icon = m_wormhole_icon;

        core::rect<s32> source(core::position2di(0, 0), icon->getSize());
        int marker_half_size = m_minimap_player_size / 2;
        core::rect<s32> position(m_map_left+(int)(draw_at.getX()-marker_half_size),
                                 lower_y   -(int)(draw_at.getY()+marker_half_size),
                                 m_map_left+(int)(draw_at.getX()+marker_half_size),
                                 lower_y   -(int)(draw_at.getY()-marker_half_size));

        draw2DImage(icon, position, source, NULL, NULL, true);
    }

    // Draw the soccer ball icon
    if (soccer_world)
    {
        Vec3 draw_at;
        mapPointToScreenMap(soccer_world->getBallPosition(), &draw_at);

        core::rect<s32> source(core::position2di(0, 0), m_soccer_ball->getSize());
        core::rect<s32> position(m_map_left+(int)(draw_at.getX()-(m_minimap_player_size/2.5f)),
                                 lower_y   -(int)(draw_at.getY()+(m_minimap_player_size/2.5f)),
                                 m_map_left+(int)(draw_at.getX()+(m_minimap_player_size/2.5f)),
                                 lower_y   -(int)(draw_at.getY()-(m_minimap_player_size/2.5f)));
        draw2DImage(m_soccer_ball, position, source, NULL, NULL, true);
    }
#endif
}   // drawGlobalMiniMap

//-----------------------------------------------------------------------------
/** Energy meter that gets filled with nitro. This function is called from
 *  drawSpeedEnergyRank, which defines the correct position of the energy
 *  meter.
 *  \param x X position of the meter.
 *  \param y Y position of the meter.
 *  \param kart Kart to display the data for.
 *  \param scaling Scaling applied (in case of split screen)
 */
void RaceGUI::drawEnergyMeter(int x, int y, const AbstractKart *kart,
                              const core::recti &viewport,
                              const core::vector2df &scaling)
{
#ifndef SERVER_ONLY
    float min_ratio        = std::min(scaling.X, scaling.Y);
    const int GAUGEWIDTH   = 94;//same inner radius as the inner speedometer circle
    int gauge_width        = (int)(GAUGEWIDTH*min_ratio);
    int gauge_height       = (int)(GAUGEWIDTH*min_ratio);

    float state = (float)(kart->getEnergy())
                / kart->getKartProperties()->getNitroMax();
    if (state < 0.0f) state = 0.0f;
    else if (state > 1.0f) state = 1.0f;

    core::vector2df offset;
    offset.X = (float)(x-gauge_width) - 9.5f*scaling.X;
    offset.Y = (float)y-11.5f*scaling.Y;


    // Background
    draw2DImage(m_gauge_empty, core::rect<s32>((int)offset.X,
                                               (int)offset.Y-gauge_height,
                                               (int)offset.X + gauge_width,
                                               (int)offset.Y) /* dest rect */,
                core::rect<s32>(core::position2d<s32>(0,0),
                                m_gauge_empty->getSize()) /* source rect */,
                NULL /* clip rect */, NULL /* colors */,
                true /* alpha */);

    // The positions for A to G are defined here.
    // They are calculated from gauge_full.png
    // They are further than the nitrometer farther position because
    // the lines between them would otherwise cut through the outside circle.
    
    const int vertices_count = 9;

    core::vector2df position[vertices_count];
    position[0].X = 0.324f;//A
    position[0].Y = 0.35f;//A
    position[1].X = 0.01f;//B1 (margin for gauge goal)
    position[1].Y = 0.88f;//B1
    position[2].X = 0.029f;//B2
    position[2].Y = 0.918f;//B2
    position[3].X = 0.307f;//C
    position[3].Y = 0.99f;//C
    position[4].X = 0.589f;//D
    position[4].Y = 0.932f;//D
    position[5].X = 0.818f;//E
    position[5].Y = 0.755f;//E
    position[6].X = 0.945f;//F
    position[6].Y = 0.497f;//F
    position[7].X = 0.948f;//G1
    position[7].Y = 0.211f;//G1
    position[8].X = 0.94f;//G2 (margin for gauge goal)
    position[8].Y = 0.17f;//G2

    // The states at which different polygons must be used.

    float threshold[vertices_count-2];
    threshold[0] = 0.0001f; //for gauge drawing
    threshold[1] = 0.2f;
    threshold[2] = 0.4f;
    threshold[3] = 0.6f;
    threshold[4] = 0.8f;
    threshold[5] = 0.9999f;
    threshold[6] = 1.0f;

    // Filling (current state)

    if (state > 0.0f)
    {
        video::S3DVertex vertices[vertices_count];

        //3D effect : wait for the full border to appear before drawing
        for (int i=0;i<5;i++)
        {
            if ((state-0.2f*i < 0.006f && state-0.2f*i >= 0.0f) || (0.2f*i-state < 0.003f && 0.2f*i-state >= 0.0f) )
            {
                state = 0.2f*i-0.003f;
                break;
            }
        }

        unsigned int count = computeVerticesForMeter(position, threshold, vertices, vertices_count,
                                                     state, gauge_width, gauge_height, offset);

        if(kart->getControls().getNitro() || kart->isOnMinNitroTime())
            drawMeterTexture(m_gauge_full_bright, vertices, count, true);
        else
            drawMeterTexture(m_gauge_full, vertices, count, true);
    }

    // Target

    if (RaceManager::get()->getCoinTarget() > 0)
    {
        float coin_target = (float)RaceManager::get()->getCoinTarget()
                          / kart->getKartProperties()->getNitroMax();

        video::S3DVertex vertices[vertices_count];

        unsigned int count = computeVerticesForMeter(position, threshold, vertices, vertices_count,
                                                     coin_target, gauge_width, gauge_height, offset);

        drawMeterTexture(m_gauge_goal, vertices, count, true);
    }
#endif
}   // drawEnergyMeter

//-----------------------------------------------------------------------------
void RaceGUI::drawMeterTexture(video::ITexture *meter_texture, video::S3DVertex vertices[], unsigned int count, bool reverse)
{
#ifndef SERVER_ONLY
    //Should be greater or equal than the greatest vertices_count used by the meter functions
    if (count < 2)
        return;
    short int index[12];
    for(unsigned int i=0; i<count; i++)
    {
        index[i]=i;
        vertices[i].Color = video::SColor(255, 255, 255, 255);
    }

    if (reverse)
        std::reverse(vertices + 1, vertices + count);

    video::SMaterial m;
    m.setTexture(0, meter_texture);
    m.MaterialType = video::EMT_TRANSPARENT_ALPHA_CHANNEL;
    irr_driver->getVideoDriver()->setMaterial(m);

    if (CVS->isGLSL())
    {
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    }
    draw2DVertexPrimitiveList(m.getTexture(0), vertices, count,
        index, count-2, video::EVT_STANDARD, scene::EPT_TRIANGLE_FAN);

    if (CVS->isGLSL())
        glDisable(GL_BLEND);
#endif
}   // drawMeterTexture



//-----------------------------------------------------------------------------
/** This function computes a polygon used for drawing the measure for a meter (speedometer, etc.)
 *  The variable measured by the meter is compared to the thresholds, and is then used to
 *  compute a point between the two points associated with the lower and upper threshold
 *  Then, a polygon is calculated linking all the previous points and the variable point
 *  which link back to the first point. This polygon is used for drawing.
 *
 *  Consider the following example :
 *
 *      A                E
 *                      -|
 *                      x
 *                      |
 *                   -D-|
 *                -w-|
 *           |-C--|
 *     -B--v-|
 *
 *  If the measure is inferior to the first threshold, the function will create a triangle ABv
 *  with the position of v varying proportionally on a line between B and C ;
 *  at B with 0 and at C when it reaches the first threshold.
 *  If the measure is between the first and second thresholds, the function will create a quad ABCw,
 *  with w varying in the same way than v.
 *  If the measure exceds the higher threshold, the function will return the poly ABCDE.
 *
 *  \param position The relative positions of the vertices.
 *  \param threshold The thresholds at which the variable point switch from a segment to the next.
 *                   The size of this array should be smaller by two than the position array.
 *                   The last threshold determines the measure over which the meter is full
 *  \param vertices Where the results of the computation are put, for use by the calling function.
 *  \param vertices_count The maximum number of vertices to use. Should be superior or equal to the
 *                       size of the arrays.
 *  \param measure The value of the variable measured by the meter.
 *  \param gauge_width The width of the meter
 *  \param gauge_height The height of the meter
 *  \param offset The offset to position the meter
 */
unsigned int RaceGUI::computeVerticesForMeter(core::vector2df position[], float threshold[], video::S3DVertex vertices[], unsigned int vertices_count,
                                     float measure, int gauge_width, int gauge_height, core::vector2df offset)
{
    //Nothing to draw ; we need at least three points to draw a triangle
    if (vertices_count <= 2 || measure < 0)
    {
        return 0;
    }

    unsigned int count=2;
    float f = 1.0f;

    for (unsigned int i=2 ; i < vertices_count ; i++)
    {
        count++;

        //Stop when we have found between which thresholds the measure is
        if (measure < threshold[i-2])
        {
            if (i-2 == 0)
            {
                f = measure/threshold[i-2];
            }
            else
            {
                f = (measure - threshold[i-3])/(threshold[i-2]-threshold[i-3]);
            }

            break;
        }
    }

    for (unsigned int i=0 ; i < count ; i++)
    {
        //if the measure don't fall in this segment, use the next predefined point
        if (i<count-1 || (count == vertices_count && f == 1.0f))
        {
            vertices[i].TCoords = core::vector2df(position[i].X, position[i].Y);
            vertices[i].Pos     = core::vector3df(offset.X+position[i].X*gauge_width,
                                  offset.Y-(1-position[i].Y)*gauge_height, 0);
        }
        //if the measure fall in this segment, compute the variable position
        else
        {
            //f : the proportion of the next point. 1-f : the proportion of the previous point
            vertices[i].TCoords = core::vector2df(position[i].X*(f)+position[i-1].X*(1.0f-f),
                                                  position[i].Y*(f)+position[i-1].Y*(1.0f-f));
            vertices[i].Pos = core::vector3df(offset.X+ ((position[i].X*(f)+position[i-1].X*(1.0f-f))*gauge_width),
                                              offset.Y-(((1-position[i].Y)*(f)+(1-position[i-1].Y)*(1.0f-f))*gauge_height),0);
        }
    }

    //the count is used in the drawing functions
    return count;
} //computeVerticesForMeter

//-----------------------------------------------------------------------------
/** Displays the lap of the kart.
 *  \param info Info object c
*/
void RaceGUI::drawLap(const AbstractKart* kart,
                      const core::recti &viewport,
                      const core::vector2df &scaling)
{
#ifndef SERVER_ONLY
    // Don't display laps if the kart has already finished the race.
    if (kart->hasFinishedRace()) return;

    World *world = World::getWorld();

    core::recti pos;
    
    pos.UpperLeftCorner.Y = viewport.UpperLeftCorner.Y + m_font_height;

    // If the time display in the top right is in this viewport,
    // move the lap/rank display down a little bit so that it is
    // displayed under the time.
    if (viewport.UpperLeftCorner.Y == 0 &&
        viewport.LowerRightCorner.X == (int)(irr_driver->getActualScreenSize().Width) &&
        !RaceManager::get()->getIfEmptyScreenSpaceExists())
    {
        // There is a time difference below the timer in races with ghosts
        const int y = isTimeOnDashboard() &&
                      !RaceManager::get()->hasGhostKarts() ? 3 : 12;
        pos.UpperLeftCorner.Y = irr_driver->getActualScreenSize().Height*y/100;
    }
    pos.LowerRightCorner.Y  = viewport.LowerRightCorner.Y+20;
    pos.UpperLeftCorner.X   = viewport.LowerRightCorner.X
                            - m_lap_width - 10;
    pos.LowerRightCorner.X  = viewport.LowerRightCorner.X;

    // Draw CTF / soccer scores with red score - blue score (score limit)
    CaptureTheFlag* ctf = dynamic_cast<CaptureTheFlag*>(World::getWorld());
    SoccerWorld* sw = dynamic_cast<SoccerWorld*>(World::getWorld());
    FreeForAll* ffa = dynamic_cast<FreeForAll*>(World::getWorld());

    static video::SColor color = video::SColor(255, 255, 255, 255);
    int hit_capture_limit =
        (RaceManager::get()->getHitCaptureLimit() != std::numeric_limits<int>::max()
         && RaceManager::get()->getHitCaptureLimit() != 0)
        ? RaceManager::get()->getHitCaptureLimit() : -1;
    int score_limit = sw && !RaceManager::get()->hasTimeTarget() ?
        RaceManager::get()->getMaxGoal() : ctf ? hit_capture_limit : -1;
    if (!ctf && ffa && hit_capture_limit != -1)
    {
        int icon_width = irr_driver->getActualScreenSize().Height/19;
        core::rect<s32> indicator_pos(viewport.LowerRightCorner.X - (icon_width+10),
                                    pos.UpperLeftCorner.Y,
                                    viewport.LowerRightCorner.X - 10,
                                    pos.UpperLeftCorner.Y + icon_width);
        core::rect<s32> source_rect(core::position2d<s32>(0,0),
                                                m_champion->getSize());
        draw2DImage(m_champion, indicator_pos, source_rect,
            NULL, NULL, true);

        gui::ScalableFont* font = GUIEngine::getHighresDigitFont();
        font->setBlackBorder(true);
        pos.UpperLeftCorner.X += 30;
        font->draw(StringUtils::toWString(hit_capture_limit).c_str(), pos, color);
        font->setBlackBorder(false);
        font->setScale(1.0f);
        return;
    }

    if (ctf || sw)
    {
        int red_score = ctf ? ctf->getRedScore() : sw->getScore(KART_TEAM_RED);
        int blue_score = ctf ? ctf->getBlueScore() : sw->getScore(KART_TEAM_BLUE);
        gui::ScalableFont* font = GUIEngine::getHighresDigitFont();
        font->setBlackBorder(true);
        font->setScale(1.0f);
        core::dimension2du d;
        if (score_limit != -1)
        {
            d = font->getDimension(
                (StringUtils::toWString(red_score) + L"-"
                + StringUtils::toWString(blue_score) + L"00" // space between score and score limit (=width of two 0)
                + StringUtils::toWString(score_limit)).c_str());
            pos.UpperLeftCorner.X -= d.Width / 2;
            int icon_width = irr_driver->getActualScreenSize().Height/19;
            core::rect<s32> indicator_pos(viewport.LowerRightCorner.X - (icon_width+10),
                                        pos.UpperLeftCorner.Y,
                                        viewport.LowerRightCorner.X - 10,
                                        pos.UpperLeftCorner.Y + icon_width);
            core::rect<s32> source_rect(core::position2d<s32>(0,0),
                                                    m_champion->getSize());
            draw2DImage(m_champion, indicator_pos, source_rect,
                NULL, NULL, true);
        }

        core::stringw text = StringUtils::toWString(red_score);
        font->draw(text, pos, video::SColor(255, 255, 0, 0));
        d = font->getDimension(text.c_str());
        pos += core::position2di(d.Width, 0);
        text = L"-";
        font->draw(text, pos, video::SColor(255, 255, 255, 255));
        d = font->getDimension(text.c_str());
        pos += core::position2di(d.Width, 0);
        text = StringUtils::toWString(blue_score);
        font->draw(text, pos, video::SColor(255, 0, 0, 255));
        pos += core::position2di(d.Width, 0);
        if (score_limit != -1)
        {
            text = L"00";
            d = font->getDimension(text.c_str());
            pos += core::position2di(d.Width, 0);
            // skip the space equal to the width of two zeros, then draw the score limit
            text = StringUtils::toWString(score_limit);
            font->draw(text, pos, video::SColor(255, 255, 255, 255));
        }
        font->setBlackBorder(false);
        return;
    }

    if (!world->raceHasLaps()) return;
    int lap = world->getFinishedLapsOfKart(kart->getWorldKartId());
    // Network race has larger lap than getNumLaps near finish line
    // due to waiting for final race result from server
    if (lap + 1> RaceManager::get()->getNumLaps())
        lap--;
    const TutorialWorld* lesson = TutorialWorld::isRelativityLesson() ?
        dynamic_cast<TutorialWorld*>(world) : NULL;
    const bool show_lap_counter = lap >= 0 && !lesson;

    int icon_width = irr_driver->getActualScreenSize().Height/19;
    if (show_lap_counter)
    {
        core::rect<s32> indicator_pos(viewport.LowerRightCorner.X - (icon_width+10),
                                      pos.UpperLeftCorner.Y,
                                      viewport.LowerRightCorner.X - 10,
                                      pos.UpperLeftCorner.Y + icon_width);
        core::rect<s32> source_rect(core::position2d<s32>(0,0),
                                                   m_lap_flag->getSize());
        draw2DImage(m_lap_flag,indicator_pos,source_rect,
            NULL,NULL,true);

        pos.UpperLeftCorner.X -= icon_width;
        pos.LowerRightCorner.X -= icon_width;

        std::ostringstream out;
        if (world->showLapsTarget())
            out << lap + 1 << "/" << RaceManager::get()->getNumLaps();
        else
            out << lap;

        gui::ScalableFont* font = GUIEngine::getHighresDigitFont();
        font->setBlackBorder(true);
        font->draw(out.str().c_str(), pos, color);
        font->setBlackBorder(false);
        font->setScale(1.0f);
    }

    // Otherwise these values are on the dashboard
    if (Relativity::isEnabled() && m_multitouch_gui != NULL &&
        !m_multitouch_gui->isSpectatorMode())
    {
        const Kart* sr_kart = dynamic_cast<const Kart*>(kart);
        if (sr_kart)
        {
            const Relativity::RelativisticState& state =
                sr_kart->getRelativisticState();

            gui::ScalableFont* info_font = GUIEngine::getFont();
            info_font->setBlackBorder(true);

            const float c_light = Relativity::getCurrentCLight(kart);

            // Recompute β against the currently-displayed c so the v/c line
            // tracks the powerup slider. state.m_beta is evaluated against
            // the baseline c only, which would otherwise leave v/c stale
            // whenever a powerup is active.
            const double display_beta = Relativity::betaForSpeed(
                (double)state.m_speed, (double)c_light);
            const core::stringw v_line = formatActualVLine(
                state.m_speed / Relativity::getRaceTimeScale());
            const core::stringw beta_line = formatBetaLine(display_beta);
            // In the lesson it can be compared with the timer above
            const core::stringw proper_time_line = lesson ?
                StringUtils::utf8ToWide("\xcf\x84 " + StringUtils::timeToString(
                    (float)(lesson->getLessonKartTime() *
                            Relativity::getRaceTimeScale()))) :
                formatProperLapTimeLine(state.m_proper_time_s *
                                        Relativity::getRaceTimeScale());
            const core::stringw c_light_line =
                formatCLightLine((float)(
                    c_light / Relativity::getRaceTimeScale()));

            const core::dimension2du v_dim =
                info_font->getDimension(v_line.c_str());
            const core::dimension2du beta_dim =
                info_font->getDimension(beta_line.c_str());
            const core::dimension2du proper_time_dim =
                info_font->getDimension(proper_time_line.c_str());
            const core::dimension2du c_light_dim =
                info_font->getDimension(c_light_line.c_str());
            const s32 vertical_gap = std::max(1, (int)(2.0f * scaling.Y));
            const s32 info_width = std::max((s32)v_dim.Width,
                std::max((s32)beta_dim.Width,
                    std::max((s32)proper_time_dim.Width,
                             (s32)c_light_dim.Width)));
            const s32 info_right = viewport.LowerRightCorner.X - 10
                - (show_lap_counter ? icon_width : 0);
            const s32 info_top = show_lap_counter
                ? pos.UpperLeftCorner.Y + m_font_height + vertical_gap
                : pos.UpperLeftCorner.Y;

            core::rect<s32> v_pos(info_right - info_width,
                                     info_top,
                                     info_right,
                                     info_top + (s32)v_dim.Height);
            const s32 beta_top = info_top + (s32)v_dim.Height + vertical_gap;
            core::rect<s32> beta_pos(info_right - info_width,
                                     beta_top,
                                     info_right,
                                     beta_top + (s32)beta_dim.Height);
            const s32 proper_top = beta_top + (s32)beta_dim.Height + vertical_gap;
            core::rect<s32> proper_time_pos(info_right - info_width,
                                            proper_top,
                                            info_right,
                                            proper_top +
                                                (s32)proper_time_dim.Height);
            const s32 c_light_top =
                proper_top + (s32)proper_time_dim.Height + vertical_gap;
            core::rect<s32> c_light_pos(info_right - info_width,
                                               c_light_top,
                                               info_right,
                                               c_light_top +
                                                   (s32)c_light_dim.Height);

            info_font->draw(v_line.c_str(), v_pos, color);
            info_font->draw(beta_line.c_str(), beta_pos, color);
            info_font->draw(proper_time_line.c_str(), proper_time_pos, color);
            info_font->draw(c_light_line.c_str(), c_light_pos,
                            color);
            info_font->setBlackBorder(false);
        }
    }
#endif
} // drawLap
