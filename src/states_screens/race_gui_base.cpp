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


#include "states_screens/race_gui_base.hpp"

#include "audio/music_manager.hpp"
#include "config/user_config.hpp"
#include "config/stk_config.hpp"
#include "graphics/2dutils.hpp"
#include "graphics/camera/camera.hpp"
#include "graphics/central_settings.hpp"
#include "graphics/irr_driver.hpp"
#include "graphics/material.hpp"
#include "graphics/material_manager.hpp"
#include "graphics/referee.hpp"
#include "guiengine/modaldialog.hpp"
#include "guiengine/scalable_font.hpp"
#include "io/file_manager.hpp"
#include "items/attachment_manager.hpp"
#include "items/attachment.hpp"
#include "items/black_hole.hpp"
#include "items/photon.hpp"
#include "items/photon_wave.hpp"
#include "items/powerup.hpp"
#include "karts/abstract_kart.hpp"
#include "karts/abstract_kart_animation.hpp"
#include "karts/controller/controller.hpp"
#include "karts/explosion_animation.hpp"
#include "karts/kart_properties.hpp"
#include "karts/kart_properties_manager.hpp"
#include "karts/rescue_animation.hpp"
#include "modes/capture_the_flag.hpp"
#include "modes/linear_world.hpp"
#include "modes/world.hpp"
#include "network/protocols/client_lobby.hpp"
#include "network/network_config.hpp"
#include "relativity/relativity_math.hpp"
#include "states_screens/race_gui_multitouch.hpp"
#include "physics/triangle_mesh.hpp"
#include "tracks/drive_graph.hpp"
#include "tracks/drive_node.hpp"
#include "tracks/track.hpp"
#include "tracks/track_sector.hpp"
#include "utils/constants.hpp"
#include "utils/string_utils.hpp"
#include "utils/translation.hpp"

#include <GlyphLayout.h>
#include <IrrlichtDevice.h>
#include <ICameraSceneNode.h>
#include <cmath>

namespace irr
{
    namespace video
    {
        extern bool useCoreContext;
    }
}

RaceGUIBase::RaceGUIBase()
{
    m_enabled_network_spectator = false;
    initSize();
    m_ignore_unimportant_messages = false;
    //I18N: as in "ready, set, go", shown at the beginning of the race
    m_string_ready          = _("Ready!");
    //I18N: as in "ready, set, go", shown at the beginning of the race
    m_string_set            = _("Set!");
    //I18N: as in "ready, set, go", shown at the beginning of the race
    m_string_go             = _("Go!");
    //I18N: Shown when a goal is scored
    m_string_goal           = _("GOAL!");
    // I18N: Shown waiting for other players in network to finish loading or
    // waiting
    m_string_waiting_for_others = _("Waiting for others");
    // I18N: Shown waiting for the server in network if live join or spectate
    m_string_waiting_for_the_server = _("Waiting for the server");

    m_music_icon = irr_driver->getTexture("notes.png");
    if (!m_music_icon)
    {
        Log::error("RaceGuiBase", "Can't find 'notes.png' texture, aborting.");
    }

    m_plunger_face = irr_driver->getTexture("plungerface.png");
    if (!m_plunger_face)
    {
        Log::error("RaceGuiBase",
                   "Can't find 'plungerface.png' texture, aborting.");
    }

    //read frame picture for icons in the mini map.
    if (RaceManager::get()->getMinorMode() == RaceManager::MINOR_MODE_SOCCER)
    {   // show the kart direction in soccer
        m_icons_frame = irr_driver->getTexture("icons-frame_arrow.png");
    }
    else
    {
        m_icons_frame = irr_driver->getTexture("icons-frame.png");
    }
    m_icons_kart_list = irr_driver->getTexture("icons-frame.png");
    if (!m_icons_frame)
    {
        Log::error("RaceGuiBase",
                   "Can't find 'icons-frame.png' texture, aborting.");
    }
    if (!m_icons_kart_list)
    {
        Log::error("RaceGuiBase",
                   "Can't find 'icons-frame.png' texture, aborting.");
    }

    m_gauge_full            = irr_driver->getTexture(FileManager::GUI_ICON, "gauge_full.png");
    m_gauge_full_bright     = irr_driver->getTexture(FileManager::GUI_ICON, "gauge_full_bright.png");
    m_gauge_empty           = irr_driver->getTexture(FileManager::GUI_ICON, "gauge_empty.png");
    m_gauge_goal            = irr_driver->getTexture(FileManager::GUI_ICON, "gauge_goal.png");
    m_lap_flag              = irr_driver->getTexture(FileManager::GUI_ICON, "lap_flag.png");
    m_dist_show_overlap     = 2;
    m_icons_inertia         = 2;

    m_referee               = NULL;
    m_multitouch_gui        = NULL;
    m_showing_kart_colors   = false;
}   // RaceGUIBase

// ----------------------------------------------------------------------------
/** Called when loading the race gui or screen resized. */
void RaceGUIBase::initSize()
{
    m_max_font_height       = GUIEngine::getFontHeight() + 10;
    m_small_font_max_height = GUIEngine::getSmallFontHeight() + 5;
}   // initSize

// ----------------------------------------------------------------------------
/** This is a second initialisation call (after the constructor) for the race
 *  gui. This is called after the world has been initialised, e.g. all karts
 *  do exist (while the constructor is called before the karts are created).
 *  In the base gui this is used to initialise the referee data (which needs
 *  the start positions of the karts). Note that this function is (and must
 *  be called only once, after its constructor).
 *  \pre All karts must be created, since this object defines the
 *       positions for the referees based on the karts.
 */
void RaceGUIBase::init()
{
    m_kart_display_infos.resize(RaceManager::get()->getNumberOfKarts());

    // Do everything else required at a race restart as well, esp.
    // resetting the height of the referee.
    m_referee = new Referee();
    m_referee_pos.resize(RaceManager::get()->getNumberOfKarts());
    m_referee_rotation.resize(RaceManager::get()->getNumberOfKarts());
    m_referee_up.resize(RaceManager::get()->getNumberOfKarts());
}   // init

//-----------------------------------------------------------------------------
/** In a race there is one referee for all karts. He floats above the middle of
 *  the road ahead of the first row, and is larger so that the last row can see
 *  him, too.
 *  \return False if the karts don't start on a common road, e.g. in arenas.
 */
bool RaceGUIBase::placeRefereeAheadOfGrid()
{
    const float HEIGHT = 2.4f;

    const World* world = World::getWorld();
    const DriveGraph* graph = DriveGraph::get();
    if (!dynamic_cast<const LinearWorld*>(world) || !graph ||
        world->getNumKarts() == 0)
        return false;

    // Find the first row
    const btTransform& start = world->getKart(0)->getTrans();
    const btVector3 direction = start.getBasis().getColumn(2);
    const AbstractKart* first = world->getKart(0);
    float first_distance = 0.0f;
    float last_distance  = 0.0f;
    for (unsigned int i = 1; i < world->getNumKarts(); i++)
    {
        const AbstractKart* kart = world->getKart(i);
        const float distance = (float)direction.dot(
            kart->getTrans().getOrigin() - start.getOrigin());
        if (distance > first_distance)
        {
            first_distance = distance;
            first = kart;
        }
        last_distance = std::min(last_distance, distance);
    }
    const float grid_length = first_distance - last_distance;
    // The last row must be able to see the lights
    const float scale = std::min(2.0f + 0.09f * grid_length, 4.0f);
    // The first row must be able to see him as a whole
    const float ahead = 6.0f + 1.5f * scale;

    // Follow the road from there
    TrackSector sector;
    sector.update(first->getXYZ());
    int index = sector.getCurrentGraphNode();
    float distance = 0.0f;
    for (unsigned int i = 0; i < graph->getNumNodes(); i++)
    {
        distance += graph->getDistanceToNext(index, 0);
        index = graph->getNode(index)->getSuccessor(0);
        if (distance >= ahead)
            break;
    }

    const DriveNode* node = graph->getNode(index);
    const btVector3 up = node->getNormal().normalized();
    btVector3 forward = node->getUpperCenter() - node->getLowerCenter();
    forward -= up * forward.dot(up);
    if (forward.length2() < 0.0001f)
        return false;
    forward.normalize();
    const btVector3 right = up.cross(forward);
    const btMatrix3x3 basis(right.x(), up.x(), forward.x(),
                            right.y(), up.y(), forward.y(),
                            right.z(), up.z(), forward.z());

    // The driveline can be a bit above or below the road
    btVector3 position = node->getCenter();
    btVector3 hit;
    const Material* material = NULL;
    if (Track::getCurrentTrack()->getTriangleMesh().castRay(
        position + up * 2.0f, position - up * 5.0f, &hit, &material))
        position = hit;
    position += up * HEIGHT;

    btQuaternion rotation;
    basis.getRotation(rotation);
    Vec3 hpr;
    hpr.setHPR(btQuaternion(up,
        Referee::getGridRotation().getY() * DEGREE_TO_RAD) * rotation);
    for (unsigned int i = 0; i < m_referee_pos.size(); i++)
    {
        m_referee_pos[i]      = position;
        m_referee_rotation[i] = hpr.toIrrHPR();
        m_referee_up[i]       = up;
    }
    m_referee->setStartScale(scale);
    return true;
}   // placeRefereeAheadOfGrid

//-----------------------------------------------------------------------------
/** This is called when restarting a race. In the race gui base it resets
 *  height of the referee, so that it can start flying down again.
 */
void RaceGUIBase::reset()
{
    // While we actually only need the positions for local players,
    // we add all karts, since it's easier to get a world kart id from
    // the kart then the local player id (and it avoids problems in
    // profile mode where there might be a camera, but no player).
    for(unsigned int i=0; i<RaceManager::get()->getNumberOfKarts(); i++)
    {
        const AbstractKart *kart = World::getWorld()->getKart(i);
        m_referee_pos[i] = kart->getTrans()(Referee::getStartOffset());
        Vec3 hpr;
        btQuaternion q = btQuaternion(kart->getTrans().getBasis().getColumn(1),
            Referee::getStartRotation().getY() * DEGREE_TO_RAD) *
            kart->getTrans().getRotation();
        hpr.setHPR(q);
        m_referee_rotation[i] = hpr.toIrrHPR();
        m_referee_up[i] = kart->getTrans().getBasis().getColumn(1);
    }
    m_referee->setStartScale(1.0f);
    placeRefereeAheadOfGrid();

    m_referee_height = 10.0f;
    m_referee->attachToSceneNode();
    m_referee->selectReadySetGo(0); // set red color
    m_plunger_move_time = 0;
    m_plunger_offset    = core::vector2di(0,0);
    m_plunger_speed     = core::vector2df(0,0);
    m_plunger_state     = PHOTON_STATE_INIT;
    m_showing_kart_colors = false;
    m_enabled_network_spectator = false;
    clearAllMessages();
    
    if (m_multitouch_gui != NULL)
    {
        m_multitouch_gui->reset();
    }
}   // reset

//-----------------------------------------------------------------------------
/** The destructor removes the marker texture and the referee scene node.
 */
RaceGUIBase::~RaceGUIBase()
{
    //irr_driver->removeTexture(m_marker);

    // If the referee is currently being shown,
    // remove it from the scene graph.
    delete m_referee;
}   // ~RaceGUIBase

//-----------------------------------------------------------------------------
void RaceGUIBase::recreateGUI()
{
    if (m_multitouch_gui)
        m_multitouch_gui->recreate();

    initSize();
    calculateMinimapSize();
    
    Track* track = Track::getCurrentTrack();
    assert(track != NULL);
    track->updateMiniMapScale();
}  // recreateGUI

//-----------------------------------------------------------------------------
/** Creates the 2D vertices for a regular polygon. Adopted from Irrlicht.
 *  \param n Number of vertices to use.
 *  \param radius Radius of the polygon.
 *  \param center The center point of the polygon.
 *  \param v Pointer to the array of vertices.
 */
void RaceGUIBase::createRegularPolygon(unsigned int n, float radius,
                                   const core::vector2df &center,
                                   const video::SColor &color,
                                   video::S3DVertex *v,
                                   unsigned short int *index)
{
    float f = 2*M_PI/(float)n;
    for (unsigned int i=0; i<n; i++)
    {
        float p = i*f;
        core::vector2df X = center + core::vector2df( sinf(p)*radius,
                                                     -cosf(p)*radius);
        v[i].Pos.X = X.X;
        v[i].Pos.Y = X.Y;
        v[i].Color = color;
        index[i]   = i;
    }
}   // createRegularPolygon

//-----------------------------------------------------------------------------
/** Displays all messages in the message queue
 **/
void RaceGUIBase::drawAllMessages(const AbstractKart* kart,
                                  const core::recti &viewport,
                                  const core::vector2df &scaling)
{
    int y = viewport.LowerRightCorner.Y - m_small_font_max_height - 10;
    
    const int x = viewport.getCenter().X;
    const int w = viewport.getWidth();

    // Draw less important messages first, at the very bottom of the screen
    // unimportant messages are skipped in multiplayer, they take too much screen space
    if (RaceManager::get()->getNumLocalPlayers() < 2 &&
        !m_ignore_unimportant_messages)
    {
        for (AllMessageType::const_iterator i = m_messages.begin();
             i != m_messages.end(); ++i)
        {
            TimedMessage const &msg = *i;
            if (!msg.m_important)
            {
                // Display only messages for all karts, or messages for this kart
                if (msg.m_kart && msg.m_kart!=kart) continue;

                core::rect<s32> pos(x - w/2, y, x + w/2, y + m_max_font_height);

                gui::ScalableFont* font = GUIEngine::getSmallFont();

                if (msg.m_outline)
                    font->setBlackBorder(true);

                font->draw(
                    core::stringw(msg.m_message.c_str()).c_str(),
                    pos, msg.m_color, true /* hcenter */, true /* vcenter */);

                if (msg.m_outline)
                    font->setBlackBorder(false);

                y -= m_small_font_max_height;
            }
        }
    }

    // First line of text somewhat under the top of the viewport.
    y = viewport.UpperLeftCorner.Y +
        (viewport.LowerRightCorner.Y - viewport.UpperLeftCorner.Y)/4;

    gui::ScalableFont* font = GUIEngine::getFont();
    gui::ScalableFont* big_font = GUIEngine::getTitleFont();

    int font_height = m_max_font_height;
    if (RaceManager::get()->getNumLocalPlayers() > 2)
    {
        font = GUIEngine::getSmallFont();
    }

    irr_driver->getVideoDriver()->enableMaterial2D(); // seems like we need to remind irrlicht from time to time to use the Material2D

    // The message are displayed in reverse order, so that a multi-line
    // message (addMessage("1", ...); addMessage("2",...) is displayed
    // in the right order: "1" on top of "2"
    for (AllMessageType::const_iterator i = m_messages.begin();
         i != m_messages.end(); ++i)
    {
        TimedMessage const &msg = *i;

        // less important messages were already displayed
        if (!msg.m_important) continue;

        // Display only messages for all karts, or messages for this kart
        if (msg.m_kart && msg.m_kart!=kart) continue;

        core::rect<s32> pos(x - w/2, y, x + w/2, y + font_height);

        if (msg.m_big_font)
        {
            big_font->draw(core::stringw(msg.m_message.c_str()).c_str(),
                           pos, msg.m_color, true /* hcenter */,
                           true /* vcenter */);
            y += GUIEngine::getTitleFontHeight();
        }
        else
        {
            if (msg.m_outline)
                font->setBlackBorder(true);

            font->draw(core::stringw(msg.m_message.c_str()).c_str(),
                       pos, msg.m_color, true /* hcenter */,
                       true /* vcenter */);

            if (msg.m_outline)
                font->setBlackBorder(false);

            y += font_height;
        }
    }   // for i in all messages
}   // drawAllMessages

//-----------------------------------------------------------------------------
/** Removes messages which have been displayed long enough. This function
 *  must be called after drawAllMessages, otherwise messages which are only
 *  displayed once will not be drawn!
 */
void RaceGUIBase::cleanupMessages(const float dt)
{
    AllMessageType::iterator p =m_messages.begin();
    while(p!=m_messages.end())
    {
        if((*p).done(dt))
        {
            p = m_messages.erase(p);
        }
        else
        {
            ++p;
        }
    }
}   // cleanupMessages

//-----------------------------------------------------------------------------
/** Draws the powerup icons on the screen (called once for each player).
 *  \param kart The kart for which to draw the powerup icons.
 *  \param viewport The viewport into which to draw the icons.
 *  \param scaling The scaling to use when drawing the icons.
 */
void RaceGUIBase::drawPowerupIcons(const AbstractKart* kart,
                                   const core::recti &viewport,
                                   const core::vector2df &scaling)
{
#ifndef SERVER_ONLY
    if (UserConfigParams::m_powerup_display == 2) return;

    // If player doesn't have any powerups or has completed race, do nothing.
    const Powerup* powerup = kart->getPowerup();
    if (powerup->getType() == PowerupManager::POWERUP_NOTHING
        || kart->hasFinishedRace()) return;

    int n = kart->getPowerup()->getNum() ;
    int many_powerups = 0;
    if (n<1) return;    // shouldn't happen, but just in case
    if (n>5)
    {
        many_powerups = n;
        n = 1;
    }

    float scale = (float)(std::min(scaling.X, scaling.Y));

    int nSize = (int)(UserConfigParams::m_powerup_size * scale);

    int itemSpacing = (int)(scale * UserConfigParams::m_powerup_size / 2);

    int x1, y1;

    // When there is not much height or set by user, move items on the side
    if ((UserConfigParams::m_powerup_display == 1) ||
        ((float) viewport.getWidth() / (float) viewport.getHeight() > 2.0f))
    {
        x1 = viewport.UpperLeftCorner.X  + 3*(viewport.getWidth()/4)
           - ((n * itemSpacing)/2);
    }
    else
    {
        x1 = viewport.UpperLeftCorner.X  + (viewport.getWidth()/2)
           - ((n * itemSpacing)/2);
    }

    // When the viewport is smaller in splitscreen, reduce the top margin
    if ((RaceManager::get()->getNumLocalPlayers() == 2    &&
        viewport.getWidth() > viewport.getHeight()) ||
        RaceManager::get()->getNumLocalPlayers() >= 3       )
        y1 = viewport.UpperLeftCorner.Y  + (int)(5 * scaling.Y);
    else
        y1 = viewport.UpperLeftCorner.Y  + (int)(20 * scaling.Y);

    int x2 = 0;

    assert(powerup != NULL);
    assert(powerup->getIcon() != NULL);
    video::ITexture *t=powerup->getIcon()->getTexture();
    assert(t != NULL);
    core::rect<s32> rect(core::position2di(0, 0), t->getSize());

    for ( int i = 0 ; i < n ; i++ )
    {
        x2 = (int)((x1+i*itemSpacing) - (itemSpacing / 2));
        core::rect<s32> pos(x2, y1, x2+nSize, y1+nSize);
        draw2DImage(t, pos, rect, NULL,
                                                  NULL, true);
    }   // for i

    if (many_powerups > 0)
    {
        gui::ScalableFont* font = GUIEngine::getHighresDigitFont();
        core::rect<s32> pos(x2+nSize, y1, x2+nSize+nSize, y1+nSize);
        font->setScale(scale / (float)font->getDimension(L"X").Height * 64.0f);
        font->draw(core::stringw(L"x")+StringUtils::toWString(many_powerups),
            pos, video::SColor(255, 255, 255, 255));
        font->setScale(1.0f);
    }
#endif
}   // drawPowerupIcons

// ----------------------------------------------------------------------------
/** Draws the bar for the spin of the black hole in the ring of the kart: a pointer
 *  swings from left to right, and in the middle there is no spin. */
void RaceGUIBase::drawBlackHoleSpin(const AbstractKart* kart,
                                    const core::recti &viewport,
                                    const core::vector2df &scaling)
{
#ifndef SERVER_ONLY
    float position, middle;
    bool chosen;
    if (!kart || kart->hasFinishedRace() ||
        !BlackHole::getSpinBar(kart, &position, &middle, &chosen))
        return;

    const float scale = std::min(scaling.X, scaling.Y);
    const int half_width = std::min((int)(170.0f * scale),
                                    viewport.getWidth() * 2 / 5);
    const int height = std::max(8, (int)(15.0f * scale));
    const int line = std::max(1, (int)(1.5f * scale));
    const int x = viewport.getCenter().X;
    const int y = viewport.UpperLeftCorner.Y + viewport.getHeight() * 27 / 100;
    auto rectangle = [&](const video::SColor& color, int x0, int y0, int x1,
                         int y1)
    {
        GL32_draw2DRectangle(color, core::rect<s32>(x0, y0, x1, y1));
    };

    rectangle(video::SColor(170, 6, 8, 16), x - half_width - 2 * line,
              y - 2 * line, x + half_width + 2 * line, y + height + 2 * line);
    // Stronger colours for a higher spin, blue to the left and orange to the right
    const int STEPS = 12;
    const int middle_width = (int)(middle * half_width);
    for (int i = 0; i < STEPS; i++)
    {
        const int a = middle_width + (half_width - middle_width) * i / STEPS;
        const int b = middle_width + (half_width - middle_width) * (i + 1) / STEPS;
        const int alpha = 70 + 150 * (i + 1) / STEPS;
        rectangle(video::SColor(alpha, 60, 140, 255), x - b, y, x - a, y + height);
        rectangle(video::SColor(alpha, 255, 140, 40), x + a, y, x + b, y + height);
    }
    const bool no_spin = std::fabs(position) <= middle;
    rectangle(video::SColor(no_spin ? 255 : 150, 235, 240, 255),
              x - middle_width, y, x + middle_width, y + height);

    // The pointer
    const int pointer = x + (int)(position * half_width);
    const int thickness = std::max(2, (int)((chosen ? 5.0f : 3.5f) * scale));
    const int over = (int)(7.0f * scale);
    rectangle(video::SColor(255, 0, 0, 0), pointer - thickness - line,
              y - over - line, pointer + thickness + line,
              y + height + over + line);
    rectangle(chosen ? video::SColor(255, 255, 225, 60) :
                       video::SColor(255, 255, 255, 255),
              pointer - thickness, y - over, pointer + thickness,
              y + height + over);

    gui::ScalableFont* font = GUIEngine::getSmallFont();
    font->setBlackBorder(true);
    const int text_y = y + height + over + 2 * line;
    const int text_height = GUIEngine::getSmallFontHeight() * 5 / 4;
    const video::SColor weak(255, 190, 196, 208);
    const video::SColor strong(255, 255, 255, 255);
    //I18N: Spin of a black hole. Keep it short!
    font->draw(_("Left"), core::rect<s32>(x - half_width, text_y,
        x - half_width / 2, text_y + text_height),
        !no_spin && position < 0.0f ? strong : weak, false, false);
    //I18N: A black hole that doesn't rotate. Keep it short!
    font->draw(_("No spin"), core::rect<s32>(x - half_width / 2, text_y,
        x + half_width / 2, text_y + text_height),
        no_spin ? strong : weak, true, false);
    //I18N: Spin of a black hole. Keep it short!
    const core::stringw right = _("Right");
    font->draw(right, core::rect<s32>(
        x + half_width - (int)font->getDimension(right.c_str()).Width, text_y,
        x + half_width + 1, text_y + text_height),
        !no_spin && position > 0.0f ? strong : weak, false, false);
    font->setBlackBorder(false);
#endif
}   // drawBlackHoleSpin

// ----------------------------------------------------------------------------
/** Draws the compact receiver-side Maxwell-Boltzmann status package. */
void RaceGUIBase::drawBoltzmannStatus(const AbstractKart* kart,
                                      const core::recti &viewport,
                                      const core::vector2df &scaling)
{
#ifndef SERVER_ONLY
    if (!kart || kart->hasFinishedRace()) return;
    const Attachment* attachment = kart->getAttachment();
    if (!attachment ||
        attachment->getType() != Attachment::ATTACH_MAXWELL_BOLTZMANN) return;

    const float duration = Attachment::getMaxwellBoltzmannDurationSeconds();
    const float time_left = stk_config->ticks2Time(attachment->getTicksLeft());
    const float elapsed = core::clamp(duration - time_left, 0.0f, duration);
    const float remaining_ratio = core::clamp(time_left / duration, 0.0f, 1.0f);
    const int tick = World::getWorld() ? World::getWorld()->getTicksSinceStart()
                                       : 0;
    const float pulse = 0.5f + 0.5f * sinf((float)tick * 0.18f);
    const int flash_ticks = attachment->getMaxwellKickFlashTicks();
    const float flash = flash_ticks > 0
        ? core::clamp(stk_config->ticks2Time(flash_ticks) / 0.45f, 0.0f, 1.0f)
        : 0.0f;

    if (elapsed < 0.60f || flash > 0.0f)
    {
        const int alpha = (int)(70.0f * std::max(1.0f - elapsed / 0.60f,
                                                 flash));
        const video::SColor blue(alpha, 25, 90, 255);
        const video::SColor red(alpha, 255, 70, 30);
        const int edge = std::max(8, (int)(14.0f * scaling.Y));
        GL32_draw2DRectangle(blue, core::rect<s32>(
            viewport.UpperLeftCorner.X, viewport.UpperLeftCorner.Y,
            viewport.LowerRightCorner.X, viewport.UpperLeftCorner.Y + edge));
        GL32_draw2DRectangle(red, core::rect<s32>(
            viewport.UpperLeftCorner.X, viewport.LowerRightCorner.Y - edge,
            viewport.LowerRightCorner.X, viewport.LowerRightCorner.Y));
    }

    video::ITexture *icon = attachment_manager
        ->getIcon(Attachment::ATTACH_MAXWELL_BOLTZMANN)->getTexture();
    const int badge = std::max(56, (int)(70.0f * std::min(scaling.X, scaling.Y)
        * (1.0f + 0.08f * pulse)));
    const int panel_w = badge + 180;
    const int panel_h = badge + 42;
    const int x = viewport.getCenter().X - panel_w / 2;
    const int y = viewport.getCenter().Y - panel_h / 2;

    const video::SColor back(145, 5, 12, 24);
    GL32_draw2DRectangle(back, core::rect<s32>(
        x - 8, y - 8, x + panel_w, y + panel_h));

    if (icon)
    {
        const core::rect<s32> source(core::position2d<s32>(0, 0),
                                     icon->getSize());
        const video::SColor tint(210, 255, 255, 255);
        draw2DImage(icon, core::rect<s32>(x, y, x + badge, y + badge),
                    source, NULL, tint, true);
    }

    gui::ScalableFont* font = GUIEngine::getSmallFont();
    font->setBlackBorder(true);
    font->draw(L"BOLTZMANN!", core::rect<s32>(
        x + badge + 8, y, x + badge + 150, y + badge / 2),
        video::SColor(255, 255, 238, 210), false, true);

    const int segments = 10;
    const int seg_w = std::max(5, badge / 6);
    const int seg_h = std::max(5, badge / 8);
    const int filled = (int)ceilf(remaining_ratio * segments);
    for (int i = 0; i < segments; i++)
    {
        const int sx = x + i * (seg_w + 2);
        const video::SColor color = i < filled
            ? video::SColor(210, 60 + i * 16, 150, 255 - i * 10)
            : video::SColor(95, 40, 45, 60);
        GL32_draw2DRectangle(color, core::rect<s32>(
            sx, y + badge + 8, sx + seg_w, y + badge + 8 + seg_h));
    }

    const Vec3& kick = attachment->getMaxwellLastKickDeltaV();
    if (flash > 0.0f && kick.length2() > 0.0001f)
    {
        const bool horizontal = fabsf(kick.getX()) >= fabsf(kick.getZ());
        const wchar_t *arrow = horizontal
            ? (kick.getX() >= 0.0f ? L">" : L"<")
            : (kick.getZ() >= 0.0f ? L"^" : L"v");
        const int jitter_x = (int)(sinf((float)tick * 1.37f) * 5.0f);
        const int jitter_y = (int)(cosf((float)tick * 1.91f) * 5.0f);
        font->draw(arrow, core::rect<s32>(
            x + badge + 22 + jitter_x, y + badge / 2 + jitter_y,
            x + badge + 72 + jitter_x, y + badge + 22 + jitter_y),
            video::SColor((int)(255.0f * flash), 255, 95, 45), true, true);
    }
    else
    {
        const int jitter_x = (int)(sinf((float)tick * 0.71f) * 3.0f);
        const int jitter_y = (int)(cosf((float)tick * 0.83f) * 3.0f);
        font->draw(L"v", core::rect<s32>(
            x + badge + 28 + jitter_x, y + badge / 2 + jitter_y,
            x + badge + 66 + jitter_x, y + badge + 20 + jitter_y),
            video::SColor(145, 120, 210, 255), true, true);
    }
    font->setBlackBorder(false);
#endif
}   // drawBoltzmannStatus

// ----------------------------------------------------------------------------
/** Updates lightning related information.
 */
void RaceGUIBase::renderGlobal(float dt)
{

}   // renderGlobal

// ----------------------------------------------------------------------------
/** Update, called once per frame. This updates the height of the referee
 *  (to create a flying down animation).
 *  \param dt Time step size.
 */
void RaceGUIBase::update(float dt)
{
    // E.g. a race result gui does not have a referee
    if(m_referee)
    {
        World *world = World::getWorld();
        // During GO move the referee up again
        if(world->getPhase()==World::SETUP_PHASE)
        {
            m_referee_height = 10.0f;
            m_referee->selectReadySetGo(0);   // set red color
        }
        else if(world->getPhase()==World::GO_PHASE)
        {
            m_referee_height += dt*5.0f;
            m_referee->selectReadySetGo(2);
        }
        else if (world->getPhase()==World::WAIT_FOR_SERVER_PHASE ||
            (NetworkConfig::get()->isNetworking() &&
            world->getPhase()==World::TRACK_INTRO_PHASE))
        {
        }
        else if ((!NetworkConfig::get()->isNetworking() &&
            world->getPhase()==World::TRACK_INTRO_PHASE) ||
            (NetworkConfig::get()->isNetworking() &&
            world->getPhase()==World::SERVER_READY_PHASE))
        {
            m_referee->selectReadySetGo(0);   // set red color
            m_referee_height -= dt*5.0f;
            if(m_referee_height<0)
               m_referee_height = 0;
        }
        else if(world->isStartPhase())  // must be ready or set now
        {
            // Finish the descent smoothly instead of snapping to the
            // ground in case the track intro ended before it completed.
            m_referee_height -= dt*5.0f;
            if(m_referee_height<0)
               m_referee_height = 0;
            m_referee->selectReadySetGo(world->getPhase()==World::SET_PHASE
                                        ? 1 : 0);
        }
        else if(world->getPhase()==World::IN_GAME_MENU_PHASE)
        {
            // Don't do anything, without this the next clause
            // would completely remove thunderbird.
        }
        else if(m_referee->isAttached())   // race phase:
        {
            m_referee->removeFromSceneGraph();
        }
    }   // if referee node

    // Check if switching to spectate mode is need
    auto cl = LobbyProtocol::get<ClientLobby>();
    World* w = World::getWorld();
    if (m_enabled_network_spectator || !cl || !w)
        return;

    if (RaceManager::get()->getNumLocalPlayers() != 1 ||
        !RaceManager::get()->modeHasLaps() ||
        !w->isActiveRacePhase())
        return;

    for (unsigned i = 0; i < w->getNumKarts(); i++)
    {
        AbstractKart* k = w->getKart(i);
        if (!k->getController()->isLocalPlayerController()
            || !k->hasFinishedRace())
            continue;
        // Enable spectate mode after 2 seconds which allow the player to
        // release left / right button if they keep pressing it after the
        // finishing line (1 second here because m_network_finish_check_ticks is
        // already 1 second ahead of time when crossing finished line)
        if (k->getNetworkConfirmedFinishTicks() > 0
            && w->getTicksSinceStart() >
            k->getNetworkConfirmedFinishTicks() + stk_config->time2Ticks(1.0f))
        {
            m_enabled_network_spectator = true;
            cl->setSpectator(true);
            static bool msg_shown = false;
            if (getMultitouchGUI() != NULL)
                recreateGUI();
            else if (!msg_shown)
            {
                msg_shown = true;
                cl->addSpectateHelperMessage();
            }
        }
    }

}   // update

// ----------------------------------------------------------------------------
/** This function is called just before rendering the view for each kart. This
 *  is used here to display the referee during the ready-set-go phase.
 *  \param kart The kart whose view is rendered next.
 */
void RaceGUIBase::preRenderCallback(const Camera *camera)
{
    if(m_referee && camera->getKart())
    {
        unsigned int world_id = camera->getKart()->getWorldKartId();
        Vec3 xyz = m_referee_pos[world_id] +
            m_referee_up[world_id] * m_referee_height;
        m_referee->setPosition(xyz);
        m_referee->setRotation(m_referee_rotation[world_id]);
    }
}   // preRenderCallback

// ----------------------------------------------------------------------------
void RaceGUIBase::renderPlayerView(const Camera *camera, float dt)
{
    const core::recti &viewport = camera->getViewport();
    const core::vector2df scaling = camera->getScaling();
    const AbstractKart* kart = camera->getKart();
    if(!kart) return;
    
    if (m_multitouch_gui != NULL && !GUIEngine::ModalDialog::isADialogActive())
    {
        m_multitouch_gui->draw(kart, viewport, scaling);
    }
}   // renderPlayerView


//-----------------------------------------------------------------------------
/** Adds a message to the message queue. The message is displayed for a
 *  certain amount of time (unless time<0, then the message is displayed
 *  once).
 */
void RaceGUIBase::addMessage(const core::stringw &msg,
                             const AbstractKart *kart,
                             float time, const video::SColor &color,
                             bool important, bool big_font, bool outline)
{
    m_messages.push_back(TimedMessage(msg, kart, time, color, important, big_font, outline));
}   // addMessage

//-----------------------------------------------------------------------------
/** Displays the description given for the music currently being played.
 *  This is usually the title and composer.
 */
void RaceGUIBase::drawGlobalMusicDescription()
{
#ifndef SERVER_ONLY
     // show no music description when it's off
    if (!UserConfigParams::m_music) return;

    gui::IGUIFont*       font = GUIEngine::getFont();
    
    const int fheight = font->getDimension(L"X").Height;
    
    float race_time =
        stk_config->ticks2Time(World::getWorld()->getMusicDescriptionTicks());

    // ---- Manage pulsing effect
    float timeProgression = (float)(race_time) /
                            (float)(stk_config->m_music_credit_time);

    const int x_pulse = (int)(sinf(race_time*9.0f)*fheight/4);
    const int y_pulse = (int)(cosf(race_time*9.0f)*fheight/4);

    float resize = 1.0f;
    if (timeProgression < 0.1)
    {
        resize = timeProgression/0.1f;
    }
    else if (timeProgression > 0.9)
    {
        resize = 1.0f - (timeProgression - 0.9f)/0.1f;
    }

    const float resize3 = resize*resize*resize;

    // Get song name, and calculate its size, allowing us to position stuff
    const MusicInformation* mi = music_manager->getCurrentMusic();
    if (!mi) return;

    // I18N: string used to show the song title (e.g. "Sunny Song")
    core::stringw thetext = _("\"%s\"", mi->getTitle());

    core::dimension2d< u32 > textSize = font->getDimension(thetext.c_str());
    int textWidth = textSize.Width;

    int textWidth2 = 0;
    core::stringw thetext_composer;
    if (mi->getComposer()!="")
    {
        // I18N: string used to show the author of the music. (e.g. "Sunny Song" by "John Doe")
        // "Made with ..." isn't a person
        if (mi->getComposer().find(L"Made with") != 0)
        {
            thetext_composer = _("by");
            thetext_composer += " ";
        }
        thetext_composer += mi->getComposer().c_str();
        textWidth2 = font->getDimension(thetext_composer.c_str()).Width;
    }
    const int max_text_size = (int)(irr_driver->getActualScreenSize().Width*2.0f/3.0f);
    if (textWidth  > max_text_size) textWidth  = max_text_size;
    if (textWidth2 > max_text_size) textWidth2 = max_text_size;

    const int ICON_SIZE = fheight*2;
    const int y         = irr_driver->getActualScreenSize().Height - fheight*5/2;
    // the fheight/2 is an arbitrary space left between the note icon and the text
    const int noteX     = (irr_driver->getActualScreenSize().Width / 2)
                        - std::max(textWidth, textWidth2)/2 - ICON_SIZE/2 - fheight;
    const int noteY     = y;
    // the fheight is an arbitrary space left between the note icon and the text
    const int textXFrom = (irr_driver->getActualScreenSize().Width / 2)
                        - std::max(textWidth, textWidth2)/2 + fheight;
    const int textXTo   = (irr_driver->getActualScreenSize().Width / 2)
                        + std::max(textWidth, textWidth2)/2 + fheight;

    // ---- Draw "by" text
    const int text_y = (int)(irr_driver->getActualScreenSize().Height
                       - fheight*2*(resize3) + fheight*(1-resize));

    static const video::SColor white = video::SColor(255, 255, 255, 255);
    if(mi->getComposer()!="")
    {
        core::rect<s32> pos_by(textXFrom, text_y+fheight,
                               textXTo,   text_y+fheight);
        std::vector<gui::GlyphLayout> gls;
        font->initGlyphLayouts(thetext_composer, gls);
        gui::removeHighlightedURL(gls);
        font->draw(gls, pos_by, white, true, true);
    }

    // ---- Draw "song name" text
    core::rect<s32> pos(textXFrom, text_y,
                        textXTo,   text_y);

    std::vector<gui::GlyphLayout> gls;
    font->initGlyphLayouts(thetext, gls);
    gui::removeHighlightedURL(gls);
    font->draw(gls, pos, white, true /* hcenter */,
               true /* vcenter */);

    // Draw music icon
    if (m_music_icon != NULL)
    {
        int iconSizeX = (int)(ICON_SIZE*resize + x_pulse*resize*resize);
        int iconSizeY = (int)(ICON_SIZE*resize + y_pulse*resize*resize);
    
        core::rect<s32> dest(noteX-iconSizeX/2+fheight,
                             noteY-iconSizeY/2+ICON_SIZE/2,
                             noteX+iconSizeX/2+fheight,
                             noteY+iconSizeY/2+ICON_SIZE/2);
        const core::rect<s32> source(core::position2d<s32>(0,0),
                                     m_music_icon->getSize());
    
        draw2DImage(m_music_icon, dest, source, NULL, NULL, true);
    }
#endif
}   // drawGlobalMusicDescription

//-----------------------------------------------------------------------------
void RaceGUIBase::drawGlobalGoal()
{
    static video::SColor color = video::SColor(255, 255, 255, 255);
    core::rect<s32> pos(irr_driver->getActualScreenSize().Width/2,
                        irr_driver->getActualScreenSize().Height/2,
                        irr_driver->getActualScreenSize().Width/2,
                        irr_driver->getActualScreenSize().Height/2);
    gui::IGUIFont* font = GUIEngine::getTitleFont();
    font->draw(m_string_goal.c_str(), pos, color, true, true);
}
// ----------------------------------------------------------------------------
/** Draws the ready-set-go message on the screen.
 */
void RaceGUIBase::drawGlobalReadySetGo()
{
    // This function is called only in a relevant phase,
    // So we can put common elements here

    static video::SColor color = video::SColor(255, 255, 255, 255);
    gui::IGUIFont* font = GUIEngine::getTitleFont();
    int x = irr_driver->getActualScreenSize().Width/2;
    int y = irr_driver->getActualScreenSize().Height*2/5;
    core::rect<s32> pos(x,y,x,y);

    switch (World::getWorld()->getPhase())
    {
    case WorldStatus::WAIT_FOR_SERVER_PHASE:
        {
            font->draw(StringUtils::loadingDots(
                World::getWorld()->isLiveJoinWorld() ?
                m_string_waiting_for_the_server.c_str() :
                m_string_waiting_for_others.c_str()
                ), pos, color, true, true);
        }
        break;
    case WorldStatus::READY_PHASE:
        {
            font->draw(m_string_ready.c_str(), pos, color, true, true);
        }
        break;
    case WorldStatus::SET_PHASE:
        {
            font->draw(m_string_set.c_str(), pos, color, true, true);
        }
        break;
    case WorldStatus::GO_PHASE:
        {
            if (RaceManager::get()->getCoinTarget() > 0)
                font->draw(_("Collect nitro!"), pos, color, true, true);
            else if (RaceManager::get()->getMinorMode() == RaceManager::MINOR_MODE_FOLLOW_LEADER)
                font->draw(_("Follow the leader!"), pos, color, true, true);
            else
                font->draw(m_string_go.c_str(), pos, color, true, true);
        }
        break;
    default:
         break;
    }   // switch
}   // drawGlobalReadySetGo

//-----------------------------------------------------------------------------
/** Draw players icons and, depending on the current mode, their time
 *  or their score (battle lives, egg collected, etc.).
 */
void RaceGUIBase::drawGlobalPlayerIcons(int bottom_margin)
{
#ifndef SERVER_ONLY
    const RaceManager::MinorRaceModeType  minor_mode = RaceManager::get()->getMinorMode();
    if (!UserConfigParams::m_soccer_player_list &&
        minor_mode == RaceManager::MINOR_MODE_SOCCER)
        return;

    int x_base = 10;
    if (irr_driver->getDevice()->getLeftPadding() > 0)
        x_base += irr_driver->getDevice()->getLeftPadding();
    int y_base = 25;
    unsigned int y_space = irr_driver->getActualScreenSize().Height - bottom_margin - y_base;
    // Special case : when 3 players play, use 4th window to display such stuff
    if (RaceManager::get()->getIfEmptyScreenSpaceExists())
    {
        irr::core::recti Last_Space = irr_driver->getSplitscreenWindow(RaceManager::get()->getNumLocalPlayers());
        x_base = Last_Space.UpperLeftCorner.X;
        y_base = Last_Space.UpperLeftCorner.Y;
        y_space = irr_driver->getActualScreenSize().Height - y_base;
    }

    unsigned int sta = RaceManager::get()->getNumSpareTireKarts();
    unsigned int total_karts = RaceManager::get()->getNumberOfKarts() - sta;
    unsigned int num_karts = 0;
    num_karts = World::getWorld()->getCurrentNumKarts();

    // May happen in spectate mode if all players disconnected before server
    // reset
    if (num_karts == 0)
        return;

    // -2 because that's the spacing further on
    int ICON_PLAYER_WIDTH = y_space / num_karts - 2;

    int icon_width_max = (int)(60*(irr_driver->getActualScreenSize().Width/1024.0f));
    int icon_width_min = GUIEngine::getFontHeight();
    if (icon_width_min < 35) icon_width_min = 35;
    if (icon_width_min > icon_width_max)
    {
        int icon_width_tmp = icon_width_max;
        icon_width_max = icon_width_min;
        icon_width_min = icon_width_tmp;
    }

    // Make sure it fits within our boundaries
    if (ICON_PLAYER_WIDTH > icon_width_max) ICON_PLAYER_WIDTH = icon_width_max;
    if (ICON_PLAYER_WIDTH < icon_width_min) ICON_PLAYER_WIDTH = icon_width_min;

    // Icon width for the AI karts
    int ICON_WIDTH = ICON_PLAYER_WIDTH * 5 / 6;

    WorldWithRank* world = dynamic_cast<WorldWithRank*>(World::getWorld());

    //initialize m_previous_icons_position
    if(m_previous_icons_position.size()==0)
    {
        for(unsigned int i=0; i<total_karts; i++)
        {
            const AbstractKart *kart = world->getKart(i);
            int position = kart->getPosition();
            core::vector2d<s32> pos(x_base,y_base+(position-1)*(ICON_PLAYER_WIDTH+2));
            m_previous_icons_position.push_back(pos);
        }
    }

    int x;
    int y;
    float previous_distance=0.0;//no need to be far ahead, first kart won't try to overlap



    int previous_x=x_base;
    int previous_y=y_base-ICON_PLAYER_WIDTH-2;

    gui::ScalableFont* font = GUIEngine::getFont();
    const unsigned int kart_amount = world->getNumKarts() - sta;

    //where is the limit to hide last icons
    int y_icons_limit = irr_driver->getActualScreenSize().Height -
                                            bottom_margin - ICON_PLAYER_WIDTH;
    if (RaceManager::get()->getIfEmptyScreenSpaceExists())
    {
        y_icons_limit = irr_driver->getActualScreenSize().Height - ICON_WIDTH;
    }

    world->getKartsDisplayInfo(&m_kart_display_infos);

    // Icons intentionally bunch together for nearby racers. Text cannot use
    // that overlap: keep the highest-ranked label when label bounds collide.
    std::vector<core::rect<s32> > label_bounds;
    auto reserve_label = [&label_bounds](const core::rect<s32>& bounds)
    {
        core::rect<s32> padded = bounds;
        padded.UpperLeftCorner -= core::vector2d<s32>(2, 2);
        padded.LowerRightCorner += core::vector2d<s32>(2, 2);
        for (const auto& occupied : label_bounds)
            if (padded.isRectCollided(occupied))
                return false;
        label_bounds.push_back(padded);
        return true;
    };

    for(int position = 1; position <= (int)kart_amount ; position++)
    {
        AbstractKart *kart = world->getKartAtDrawingPosition(position);

        if (kart->getPosition() == -1)//if position is not set
        {
            //we use karts ordered by id only
            //(needed for beginning of battle mode)
            kart= world->getKart(position-1);
        }

        if (kart->isEliminated() || !kart->isVisible()) continue;
        unsigned int kart_id = kart->getWorldKartId();

        KartIconDisplayInfo &info = m_kart_display_infos[kart_id];
        //x,y is the target position
        int lap = info.lap;

        // In battle mode mode there is no distance along track etc.
        if (minor_mode==RaceManager::MINOR_MODE_3_STRIKES ||
            minor_mode==RaceManager::MINOR_MODE_FREE_FOR_ALL ||
            minor_mode==RaceManager::MINOR_MODE_CAPTURE_THE_FLAG ||
            minor_mode==RaceManager::MINOR_MODE_EASTER_EGG ||
            minor_mode==RaceManager::MINOR_MODE_SOCCER)
        {
            x = x_base;
            y = previous_y+ICON_PLAYER_WIDTH+2;
        }
        else
        {
            LinearWorld *linear_world = (LinearWorld*)(World::getWorld());

            float distance = linear_world->getDistanceDownTrackForKart(kart_id, true)
                           + Track::getCurrentTrack()->getTrackLength()*lap;

            if ((position>1) &&
                (previous_distance-distance<m_dist_show_overlap) &&
                (!kart->hasFinishedRace()) && lap >= 0 )
            {
                //linear translation : form (0,ICON_PLAYER_WIDTH+2) to
                // (previous_x-x_base+(ICON_PLAYER_WIDTH+2)/2,0)
                x=(int)(x_base+(1-(previous_distance-distance)
                                /m_dist_show_overlap)
                        *(previous_x-x_base+(ICON_PLAYER_WIDTH+2)/2));
                y=(int)(previous_y+(previous_distance-distance)
                        /m_dist_show_overlap*(ICON_PLAYER_WIDTH+2));
            }
            else
            {
                x=x_base;
                y=previous_y+ICON_PLAYER_WIDTH+2;
            }
            previous_distance=distance;
        }   // not three-strike-battle


        previous_x=x;//save coord of the previous kart in list
        previous_y=y;

        //soft movement using previous position:
        x=(int)((x+m_previous_icons_position[kart_id].X*m_icons_inertia)
                /(m_icons_inertia+1));
        y=(int)((y+m_previous_icons_position[kart_id].Y*m_icons_inertia)
                /(m_icons_inertia+1));

        //save position for next time
        m_previous_icons_position[kart_id].X=x;
        m_previous_icons_position[kart_id].Y=y;

        if (y>y_icons_limit)
        {
            //there are too many icons, write "Top 9", to express that
            //there is not everybody shown
            core::recti pos_top;
            pos_top.UpperLeftCorner.Y  = y_base-22;
            pos_top.UpperLeftCorner.X  = x_base;

            static video::SColor color = video::SColor(255, 255, 255, 255);
            //I18N: When some GlobalPlayerIcons are hidden, write "Top 10" to show it
            core::stringw top_text = _("Top %i", position - 1);
            core::dimension2du dim = font->getDimension(top_text.c_str());
            pos_top.LowerRightCorner   = pos_top.UpperLeftCorner;
            pos_top.LowerRightCorner.X += dim.Width;
            pos_top.LowerRightCorner.Y += dim.Height;
            font->setBlackBorder(true);
            font->setThinBorder(true);
            font->draw(top_text, pos_top, color);
            font->setThinBorder(false);
            font->setBlackBorder(false);

            break;
        }

        // If player number is large (small icon), rescale font size
        int font_height = font->getDimension(L"X").Height;
        if ((float)ICON_PLAYER_WIDTH*0.7f < (float)font_height)
            font->setScale(0.7f*(float)ICON_PLAYER_WIDTH / (float)font_height);

        if (info.m_text.size() > 0 && info.special_title.size() == 0)
        {
            core::dimension2du dim = font->getDimension(info.m_text.c_str());

            core::rect<s32> pos(x + ICON_PLAYER_WIDTH, y + 5,
                                x + ICON_PLAYER_WIDTH + dim.Width, y + 5 + dim.Height);
            if (!reserve_label(pos))
            {
                // Keep drawing the icon below, but omit this colliding label.
            }
            else if (info.m_outlined_font)
            {

                GUIEngine::getOutlineFont()->draw(info.m_text, pos,
                    info.m_color, false, false, NULL, true/*ignore RTL*/);
            }
            else
            {
                font->setBlackBorder(true);
                font->setThinBorder(true);
                font->draw(info.m_text, pos, info.m_color, false, false, NULL,
                    true/*ignore RTL*/);
                font->setThinBorder(false);
                font->setBlackBorder(false);
            }
        }

        if (info.special_title.size() > 0)
        {
            core::dimension2du dim = font->getDimension(info.special_title.c_str());

            core::rect<s32> pos(x + ICON_PLAYER_WIDTH, y + 5,
                x + ICON_PLAYER_WIDTH + dim.Width, y + 5 + dim.Height);
            core::stringw s(info.special_title.c_str());
            if (reserve_label(pos))
            {
                font->setBlackBorder(true);
                font->setThinBorder(true);
                font->draw(s.c_str(), pos, info.m_color, false, false, NULL,
                           true /* ignore RTL */);
                font->setThinBorder(false);
                font->setBlackBorder(false);
            }
        }
        font->setScale(1.0f);


        AbstractKart* target_kart = NULL;
        Camera* cam = Camera::getActiveCamera();
        auto cl = LobbyProtocol::get<ClientLobby>();
        bool is_nw_spectate = cl && cl->isSpectator();
        // For network spectator highlight
        if (RaceManager::get()->getNumLocalPlayers() == 1 && cam && is_nw_spectate)
            target_kart = cam->getKart();
        bool is_local = is_nw_spectate ? kart == target_kart :
            kart->getController()->isLocalPlayerController();

        int w = is_local ? ICON_PLAYER_WIDTH : ICON_WIDTH;
        drawPlayerIcon(kart, x, y, w, is_local);
    } //next position
#endif
}   // drawGlobalPlayerIcons

//-----------------------------------------------------------------------------
/** Draw one player icon
 *  Takes care of icon looking different due to plumber, squashing, ...
 */
void RaceGUIBase::drawPlayerIcon(AbstractKart *kart, int x, int y, int w,
                                 bool is_local)
{
#ifndef SERVER_ONLY
    video::ITexture *icon = kart->getKartProperties()->getIconMaterial()->getTexture();

    CaptureTheFlag* ctf = dynamic_cast<CaptureTheFlag*>(World::getWorld());
    unsigned int kart_id = kart->getWorldKartId();

    // CTF
    if (ctf && (ctf->getRedHolder()  == (int)kart_id ||
                ctf->getBlueHolder() == (int)kart_id))
    {
        video::ITexture* flag = irr_driver->getTexture(FileManager::GUI_ICON,
            (ctf->getRedHolder() == (int)kart_id) ? "red_flag.png" : "blue_flag.png");

        const core::rect<s32> rect(core::position2d<s32>(0, 0), flag->getSize());
        const core::rect<s32> pos1(x - 20, y - 10, x + w - 20, y + w - 30);
        draw2DImage(flag, pos1, rect, NULL, NULL, true);
    }

    const core::rect<s32> pos(x, y, x+w, y+w);

    // Get color of kart
    // Since kart->getKartProperties()->getColor() only gets the
    // standard color of a kart of same type, we have to check if the user
    // (or network manager) changed it. In that case we have to use
    // hue value instead.
    video::SColor kart_color = kart->getKartProperties()->getColor();
    const float kart_hue = RaceManager::get()->getKartColor(kart->getWorldKartId());
    if (kart_hue > 0.0)
    {
        // convert Hue to SColor
        const video::SColorHSL kart_colorHSL(kart_hue * 360.0, 80.0, 50.0);
        video::SColorf kart_colorf;
        kart_colorHSL.toRGB(kart_colorf);
        kart_color = kart_colorf.toSColor();
    }

    //to bring to light the player's icon: add a background
    const RaceManager::MinorRaceModeType  minor_mode = RaceManager::get()->getMinorMode();
    if (is_local && m_icons_kart_list != NULL)
    {
        video::SColor colors[4];
        for (unsigned int i=0;i<4;i++)
        {
            colors[i]=kart_color;
            colors[i].setAlpha(
                               120+(int)(120*cosf(M_PI/2*i+World::getWorld()->getTime()*2)));
        }
        core::rect<s32> icon_pos;
        if (m_showing_kart_colors)
        {
            // we are showing other kart's colors, so draw bigger circle
            icon_pos = core::rect<s32>(x-9, y-7, x+w+7, y+w+2);
        }
        else
        {
            icon_pos = pos;
        }
        const core::rect<s32> rect(core::position2d<s32>(0,0),
                                   m_icons_kart_list->getSize());
        draw2DImage(m_icons_kart_list, icon_pos, rect,NULL, colors, true);
    }
    else if (kart_hue > 0.0 && (minor_mode == RaceManager::MINOR_MODE_NORMAL_RACE
            || minor_mode == RaceManager::MINOR_MODE_TIME_TRIAL))
    {
        // in normal mode or time trial draw kart color circles for karts with custom color
        // draw a little bigger in case an addon kart uses the full icon size
        const core::rect<s32> color_pos(x-7, y+2, x+w, y+w+2);
        video::SColor colors[4] = {kart_color, kart_color, kart_color, kart_color};
        colors[0].setAlpha(240);    // higher alpha for left part
        colors[1].setAlpha(240);
        colors[2].setAlpha(125);    // lower alpha for right part
        colors[3].setAlpha(125);
        const core::rect<s32> rect(core::position2d<s32>(0,0), m_icons_frame->getSize());
        draw2DImage(m_icons_frame, color_pos, rect, NULL, colors, true);
        m_showing_kart_colors = true;
    }

    // Fixes crash bug, why are certain icons not showing up?
    if (icon  && !kart->getKartAnimation() && !kart->isSquashed())
    {
        const core::rect<s32> rect(core::position2d<s32>(0,0),
                                   icon->getSize());
        video::SColor translucence((unsigned)-1);
        translucence.setAlpha(128);
        if (kart->isGhostKart())
            draw2DImage(icon, pos, rect, NULL, translucence, true);
        else
            draw2DImage(icon, pos, rect, NULL, NULL, true);
    }

    //draw status info - icon fade out in case of rescue/explode

    if (icon  && kart->isInRescueAnimation())
    {
        //icon fades to the left
        float t = kart->getKartAnimation()->getAnimationTimer();
        float t_anim=100*sinf(0.5f*M_PI*t);
        const core::rect<s32> rect1(core::position2d<s32>(0,0),
                                    icon->getSize());
        const core::rect<s32> pos1((int)(x-t_anim), y,
                                   (int)(x+w-t_anim), y+w);
        draw2DImage(icon, pos1, rect1,
                                                  NULL, NULL, true);
    }

    if (icon  && !kart->getKartAnimation() && kart->isSquashed() )
    {
        //syncs icon squash with kart squash
        const core::rect<s32> destRect(core::position2d<s32>(x,y+w/4),
                                       core::position2d<s32>(x+w,y+w*3/4));
        const core::rect<s32> sourceRect(core::position2d<s32>(0,0),
                                         icon->getSize());
        draw2DImage(icon, destRect,
                                                  sourceRect, NULL, NULL,
                                                  true);
    }

    if (icon  && kart->isSwallowed())
    {
        // Small and red like its image at the horizon
        const core::rect<s32> source(core::position2d<s32>(0,0),
                                     icon->getSize());
        const core::rect<s32> small_pos(x + w / 6, y + w / 6,
                                        x + w * 5 / 6, y + w * 5 / 6);
        draw2DImage(icon, small_pos, source, NULL,
                    video::SColor(255, 190, 60, 40), true);
    }

    if (icon  && kart->isInExplosionAnimation())
    {
        //exploses into 4 parts
        float t = kart->getKartAnimation()->getAnimationTimer();
        float t_anim=50.0f*sinf(0.5f*M_PI*t);
        u16 icon_size_x=icon->getSize().Width;
        u16 icon_size_y=icon->getSize().Height;

        const core::rect<s32> rect1(0, 0, icon_size_x/2,icon_size_y/2);
        const core::rect<s32> pos1((int)(x-t_anim), (int)(y-t_anim),
                                   (int)(x+w/2-t_anim),
                                   (int)(y+w/2-t_anim));
        draw2DImage(icon, pos1, rect1,
                                                  NULL, NULL, true);

        const core::rect<s32> rect2(icon_size_x/2,0,
                                    icon_size_x,icon_size_y/2);
        const core::rect<s32> pos2((int)(x+w/2+t_anim),
                                   (int)(y-t_anim),
                                   (int)(x+w+t_anim),
                                   (int)(y+w/2-t_anim));
        draw2DImage(icon, pos2, rect2,
                                                  NULL, NULL, true);

        const core::rect<s32> rect3(0, icon_size_y/2, icon_size_x/2,icon_size_y);
        const core::rect<s32> pos3((int)(x-t_anim), (int)(y+w/2+t_anim),
                                   (int)(x+w/2-t_anim), (int)(y+w+t_anim));
        draw2DImage(icon, pos3, rect3, NULL, NULL, true);

        const core::rect<s32> rect4(icon_size_x/2,icon_size_y/2,icon_size_x,icon_size_y);
        const core::rect<s32> pos4((int)(x+w/2+t_anim), (int)(y+w/2+t_anim),
                                   (int)(x+w+t_anim), (int)(y+w+t_anim));
        draw2DImage(icon, pos4, rect4, NULL, NULL, true);
    }

    // Current item(s) and how many if > 1
    const Powerup* powerup = kart->getPowerup();
    if (UserConfigParams::m_karts_powerup_gui &&
        powerup->getType() != PowerupManager::POWERUP_NOTHING && !kart->hasFinishedRace())
    {
        int numberItems = kart->getPowerup()->getNum();
        video::ITexture *iconItem = powerup->getIcon()->getTexture();
        assert(iconItem);

        const core::rect<s32> rect(core::position2d<s32>(0,0), iconItem->getSize());
        const core::rect<s32> posItem(x + w/2, y + w/2, x + 5*w/4, y + 5*w/4);
        draw2DImage(iconItem, posItem, rect, NULL, NULL, true);

        if (numberItems > 1)
        {
            gui::ScalableFont* font = GUIEngine::getHighresDigitFont();
            const core::rect<s32> posNumber(x + w, y + w/4, x + 7*w/4, y + w);
            font->setScale(3.f*((float) w)/(4.f*(float)font->getDimension(L"X").Height));
            font->draw(StringUtils::toWString(numberItems), posNumber, video::SColor(255, 255, 255, 255));
            font->setScale(1.0f);
        }
    }

    //Photon
    if (kart->getBlockedByPhotonTicks()>0)
    {
        video::ITexture *icon_plunger =
        powerup_manager->getIcon(PowerupManager::POWERUP_PHOTON)->getTexture();
        if (icon_plunger != NULL)
        {
            const core::rect<s32> rect(core::position2d<s32>(0,0),
                                       icon_plunger->getSize());
            const core::rect<s32> pos1(x+10, y-10, x+w+10, y+w-10);
            draw2DImage(icon_plunger, pos1,
                                                      rect, NULL, NULL,
                                                      true);
        }
    }
    //attachment
    Attachment::AttachmentType attachment = kart->getAttachment()->getType();
    // Nothing is attached to karts in a region of slow time, but it is shown
    // like that
    if (attachment == Attachment::ATTACH_NOTHING && kart->getLapse() < 0.98f)
        attachment = Attachment::ATTACH_TIME_DILATION;
    if (attachment != Attachment::ATTACH_NOTHING)
    {
        video::ITexture *icon_attachment =
        attachment_manager->getIcon(attachment)
        ->getTexture();
        if (icon_attachment != NULL)
        {
            const core::rect<s32> rect(core::position2d<s32>(0,0),
                                       icon_attachment->getSize());
            const core::rect<s32> pos1(x-20, y-10, x+w-20, y+w-10);
            draw2DImage(icon_attachment,
                                                      pos1, rect, NULL,
                                                      NULL, true);
        }
    }

    //lap flag for finished karts
    if (kart->hasFinishedRace())
    {
        if (m_lap_flag != NULL)
        {
            const core::rect<s32> rect(core::position2d<s32>(0, 0),
                m_lap_flag->getSize());
            const core::rect<s32> pos1(x - 20, y - 10, x + w - 20, y + w - 10);
            draw2DImage(m_lap_flag, pos1, rect, NULL, NULL, true);
        }
    }
#endif
}   // drawPlayerIcon

// ----------------------------------------------------------------------------

/** Draws the plunger-in-face if necessary. Does nothing if there is no
 *  plunger in face atm.
 */
void RaceGUIBase::drawPhotonInFace(const Camera *camera, float dt)
{
#ifndef SERVER_ONLY
    (void)dt;
    const AbstractKart *kart = camera->getKart();
    if (kart->getBlockedByPhotonTicks()<=0)
    {
        m_plunger_state = PHOTON_STATE_INIT;
        return;
    }
    m_plunger_state = PHOTON_STATE_INIT;

    // How long ago the kart was hit
    const float t = Photon::getTimeSinceHit(kart);
    // The realistic Doppler view follows, see buildObserverVisualState
    const float duration = 1.2f;
    if (t > duration)
        return;

    float doppler = 1.0f;
    bool flare = false;
    Photon::getLastHit(kart, &doppler, &flare);
    // The color in which the photon arrives, without exaggeration
    const video::SColorf color = PhotonWave::getSpectralColor(doppler);
    const bool reduce = UserConfigParams::m_reduce_flashing;
    const float fade = 1.0f - t / duration;

    video::ITexture* texture =
        irr_driver->getTexture(FileManager::GUI_ICON, "hud_white.png");
    if (!texture)
        return;

    std::vector<video::S3DVertex> vertices;
    std::vector<u16> indices;
    auto add_vertex = [&vertices](float x, float y, const video::SColorf& c,
                                  float alpha)
    {
        video::SColorf with_alpha(c.r, c.g, c.b,
            std::min(1.0f, std::max(0.0f, alpha)));
        vertices.push_back(video::S3DVertex(x, y, 0.0f, 0.0f, 0.0f, 1.0f,
            with_alpha.toSColor(), 0.5f, 0.5f));
        return (u16)(vertices.size() - 1);
    };
    // Only triangles that are clockwise on the screen are visible
    auto add_triangle = [&vertices, &indices](u16 a, u16 b, u16 c)
    {
        const core::vector3df& p = vertices[a].Pos;
        const core::vector3df u = vertices[b].Pos - p;
        const core::vector3df v = vertices[c].Pos - p;
        const bool clockwise = u.X * v.Y - u.Y * v.X > 0.0f;
        indices.push_back(a);
        indices.push_back(clockwise ? b : c);
        indices.push_back(clockwise ? c : b);
    };

    const core::recti& view = camera->getViewport();
    const float x0 = (float)view.UpperLeftCorner.X;
    const float y0 = (float)view.UpperLeftCorner.Y;
    const float x1 = (float)view.LowerRightCorner.X;
    const float y1 = (float)view.LowerRightCorner.Y;

    // The flash is strong at the edges, but road and kart are always visible
    // through its middle. The reduced one rises and falls slowly, and is dim.
    const float rise = std::min(1.0f, t / 0.4f);
    const float flash_middle = reduce ? 0.05f * rise * fade :
        0.75f * std::exp(-t / (flare ? 0.18f : 0.14f));
    const float flash_edge = reduce ? 0.20f * rise * fade :
        (flare ? 0.90f : 0.80f) * std::exp(-t / (flare ? 0.50f : 0.35f));
    const int side_parts = 8, bands = 6;
    const float middle_x = (x0 + x1) * 0.5f, middle_y = (y0 + y1) * 0.5f;
    const float half_width = (x1 - x0) * 0.5f, half_height = (y1 - y0) * 0.5f;
    const u16 flash_centre = add_vertex(middle_x, middle_y, color,
                                        flash_middle);
    for (int i = 1; i <= bands; i++)
    {
        for (int j = 0; j < 4 * side_parts; j++)
        {
            // Along the border of a rectangle, from -1 to 1
            const float p = 2.0f * (j % side_parts) / side_parts - 1.0f;
            const int side = j / side_parts;
            const float size_part = (float)i / bands;
            const float x = size_part *
                (side == 0 ? p : side == 1 ? 1.0f : side == 2 ? -p : -1.0f);
            const float y = size_part *
                (side == 0 ? -1.0f : side == 1 ? p : side == 2 ? 1.0f : -p);
            // Round, and unchanged in the inner third
            const float r = std::min(1.0f, std::max(0.0f,
                (std::sqrt(x * x + y * y) - 0.35f) / 0.75f));
            add_vertex(middle_x + x * half_width, middle_y + y * half_height,
                color, flash_middle + (flash_edge - flash_middle) *
                r * r * (3.0f - 2.0f * r));
        }
    }
    for (int j = 0; j < 4 * side_parts; j++)
    {
        const int next = (j + 1) % (4 * side_parts);
        const u16 inner = flash_centre + 1;
        add_triangle(flash_centre, inner + j, inner + next);
        for (int i = 0; i + 1 < bands; i++)
        {
            const u16 p = inner + i * 4 * side_parts;
            const u16 q = p + 4 * side_parts;
            add_triangle(p + j, q + j, p + next);
            add_triangle(p + next, q + j, q + next);
        }
    }

    video::SMaterial material;
    material.setTexture(0, texture);
    material.MaterialType = video::EMT_TRANSPARENT_ALPHA_CHANNEL;
    irr_driver->getVideoDriver()->setMaterial(material);
    if (CVS->isGLSL())
    {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }
    draw2DVertexPrimitiveList(texture, vertices.data(), (u32)vertices.size(),
        indices.data(), (u32)indices.size() / 3);
    if (CVS->isGLSL())
        glDisable(GL_BLEND);
#endif   // !SERVER_ONLY
}   // drawPhotonInFace

// ----------------------------------------------------------------------------
void RaceGUIBase::removeReferee()
{
    if (m_referee->isAttached())   // race phase:
    {
        m_referee->removeFromSceneGraph();
    }
}   // removeReferee

