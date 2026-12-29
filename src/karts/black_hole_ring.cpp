//  SuperTuxKart - a fun racing game with go-kart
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

#include "karts/black_hole_ring.hpp"

#ifndef SERVER_ONLY

#include "config/user_config.hpp"
#include "graphics/irr_driver.hpp"
#include "graphics/sp/sp_base.hpp"
#include "io/file_manager.hpp"
#include "items/black_hole.hpp"
#include "karts/abstract_kart.hpp"
#include "utils/log.hpp"

#include <algorithm>
#include <cmath>
#include <ISceneNode.h>

using namespace irr;

namespace
{
    /** Time until the boom is extended and the ring has its full size, and until the
     *  lasers fire. */
    const float APPEAR_TIME  = 0.2f;
    const float FIRE_TIME    = 0.15f;
    /** How long it waits for a black hole that the server has to confirm. */
    const float WAIT_TIME    = 1.0f;
    /** How long the ring falls into the black hole. Then the boom retracts. */
    const float FALL_TIME    = 0.6f;
    const float RETRACT_TIME = 0.35f;
    /** Until then the ring has caught up with the black hole, which drags it along. */
    const float FOLLOW_TIME  = 0.2f;
    /** How fast it is turned by a black hole with the highest spin, in radians per
     *  second. It gets faster while it falls. */
    const float FALL_TURN    = 5.0f;
    /** Radius of the ring. In the model it is 1, and the lasers end at NOZZLE. */
    const float RADIUS      = 0.62f;
    const float NOZZLE      = 0.72f;
    /** It is tilted by this angle so that the driver can see into it. */
    const float TILT        = 14.0f;
    /** By how much it turns for each unit of the phase of the disk. */
    const float TURN        = 2.0f;
    /** Where the boom starts, from the end of the kart. */
    const float BOOM_HEIGHT = 0.45f;
    const float BOOM_INSIDE = 0.2f;
    /** From the tube of the ring to the end of the boom, and to a pole. The poles are
     *  this far above and below the ring. */
    const float MAGNET_END  = 0.17f;
    const float POLE_FRONT  = 0.095f;
    const float POLE_HEIGHT = 0.085f;
}

// ----------------------------------------------------------------------------
/** Creates the hidden ring, so that nothing is loaded during the race.
 *  \param light If the renderer supports lights. */
BlackHoleRing::BlackHoleRing(const AbstractKart* kart, bool light)
             : m_kart(kart), m_boom(NULL), m_magnet(NULL), m_ring(NULL),
               m_beams{ NULL, NULL }, m_field{ NULL, NULL }, m_light(NULL),
               m_time(-1.0f), m_off_time(0.0f), m_extension(0.0f),
               m_angle(0.0f), m_falls(false), m_waits(false),
               m_backwards(false), m_paused(false)
{
    auto add = [](const char* name, scene::ISceneNode* parent)
        ->scene::ISceneNode*
    {
        const std::string file =
            file_manager->getAsset(FileManager::MODEL, name);
        scene::IMesh* mesh = irr_driver->getMesh(file);
        if (!mesh)
        {
            Log::error("BlackHoleRing", "Cannot load '%s'.", file.c_str());
            return NULL;
        }
        scene::ISceneNode* node = irr_driver->addMesh(mesh, name, parent);
        node->grab();
        node->setVisible(false);
        return node;
    };
    m_boom = add("mk_ring_boom.spm", kart->getNode());
    m_magnet = add("mk_ring_magnet.spm", kart->getNode());
    m_ring = add("mk_ring.spm", kart->getNode());
    for (int i = 0; m_magnet && i < 2; i++)
    {
        m_field[i] = add("mk_ring_beam.spm", m_magnet);
        if (!m_field[i])
            continue;
        const core::vector3df pole(0.0f, i == 0 ? POLE_HEIGHT : -POLE_HEIGHT,
                                   POLE_FRONT);
        m_field[i]->setPosition(pole);
        m_field[i]->setRotation((-pole).getHorizontalAngle());
    }
    if (!m_ring)
        return;
    for (int i = 0; i < 2; i++)
    {
        // The beam of the model goes along +Z
        m_beams[i] = add("mk_ring_beam.spm", m_ring);
        if (!m_beams[i])
            continue;
        m_beams[i]->setPosition(
            core::vector3df(i == 0 ? NOZZLE : -NOZZLE, 0.0f, 0.0f));
        m_beams[i]->setRotation(
            core::vector3df(0.0f, i == 0 ? -90.0f : 90.0f, 0.0f));
    }

    if (light)
    {
        m_light = irr_driver->addLight(core::vector3df(0.0f, 1.0f, 0.0f),
            /*force*/0.15f, /*radius*/5.0f, 0.25f, 0.45f, 1.0f, false,
            kart->getNode());
        m_light->grab();
        m_light->setVisible(false);
    }
}   // BlackHoleRing

// ----------------------------------------------------------------------------
/** The nodes are removed together with the kart. */
BlackHoleRing::~BlackHoleRing()
{
    if (m_beams[0])
        SP::setBlackHoleLaser(m_beams[0], NULL, 0.0f);
    for (scene::ISceneNode* node :
         { m_beams[0], m_beams[1], m_field[0], m_field[1], m_ring, m_magnet,
           m_boom, m_light })
    {
        if (node)
            node->drop();
    }
}   // ~BlackHoleRing

// ----------------------------------------------------------------------------
void BlackHoleRing::setVisible(bool boom, bool ring, bool beams)
{
    auto show = [](scene::ISceneNode* node, bool visible)
    {
        if (node)
            node->setVisible(visible);
    };
    show(m_boom, boom);
    show(m_magnet, boom);
    show(m_ring, ring);
    for (scene::ISceneNode* node :
         { m_beams[0], m_beams[1], m_field[0], m_field[1], m_light })
        show(node, beams);
    if (m_beams[0] && !beams)
        SP::setBlackHoleLaser(m_beams[0], NULL, 0.0f);
}   // setVisible

// ----------------------------------------------------------------------------
/** Called when the kart starts to make a black hole. */
void BlackHoleRing::fire()
{
    // The boom can still be there if it has just thrown another one
    m_time = 0.0f;
    m_off_time = 0.0f;
    m_falls = false;
    m_waits = true;
    update(0.0f);
}   // fire

// ----------------------------------------------------------------------------
void BlackHoleRing::hide()
{
    m_time = -1.0f;
    m_extension = 0.0f;
    m_paused = false;
    setVisible(false, false, false);
}   // hide

// ----------------------------------------------------------------------------
/** Hides it while the race stands still, and shows it again as it was. */
void BlackHoleRing::setPaused(bool paused)
{
    m_paused = paused;
    if (paused)
        setVisible(false, false, false);
    else
        update(0.0f);
}   // setPaused

// ----------------------------------------------------------------------------
/** Puts the magnet around the tube of the ring next to the kart, and the boom
 *  between them. If it is not extended, they are closer to the kart.
 *  \param centre Of the ring if the magnet holds it. */
void BlackHoleRing::updateBoom(const core::vector3df& centre)
{
    const float sign = m_backwards ? -1.0f : 1.0f;
    const float tilt = TILT * core::DEGTORAD;
    const core::vector3df to_centre(0.0f, std::sin(tilt), sign * std::cos(tilt));
    const core::vector3df start(0.0f, BOOM_HEIGHT,
        sign * (0.5f * m_kart->getKartLength() - BOOM_INSIDE));
    // Starts and stops smoothly
    const float extension =
        m_extension * m_extension * (3.0f - 2.0f * m_extension);
    const core::vector3df way =
        (centre - to_centre * (RADIUS + MAGNET_END) - start) * extension;
    if (m_boom)
    {
        // It goes along +Z
        m_boom->setPosition(start);
        m_boom->setRotation(way.getHorizontalAngle());
        m_boom->setScale(core::vector3df(1.0f, 1.0f,
                                         std::max(0.01f, way.getLength())));
    }
    if (m_magnet)
    {
        m_magnet->setPosition(start + way + to_centre * MAGNET_END);
        m_magnet->setRotation(to_centre.getHorizontalAngle());
        // It doesn't fit into the kart
        m_magnet->setScale(core::vector3df(
            std::max(0.05f, std::min(1.0f, 2.5f * extension))));
    }
}   // updateBoom

// ----------------------------------------------------------------------------
/** The ring after the throw. The black hole drags it along and swallows it.
 *  \param centre Of the ring if the magnet still held it. Set to where it is.
 *  \param size Set to its size, from 0 to 1.
 *  \return False if it doesn't exist any more. */
bool BlackHoleRing::updateFall(float dt, core::vector3df* centre, float* size)
{
    if (!m_falls || m_off_time >= FALL_TIME)
        return false;
    // The age is measured by the clock of the track, so it is only a limit
    const BlackHole* hole = BlackHole::getLastThrown(m_kart, 10.0f * FALL_TIME);
    if (!hole)
        return false;
    // As something that falls freely from rest
    const float part = m_off_time / FALL_TIME;
    *size = std::pow(1.0f - part * part, 2.0f / 3.0f);
    if (*size < 0.05f)
        return false;
    // The angular momentum stays the same, and the spin drags it around
    m_angle += hole->getSpin() * FALL_TURN / std::max(0.1f, *size * *size) * dt;
    const btMatrix3x3& basis = m_kart->getSmoothedTrans().getBasis();
    const Vec3 seen = basis.transpose() * hole->getSeenOffset();
    const float follow = std::min(1.0f, m_off_time / FOLLOW_TIME);
    *centre += (seen.toIrrVector() - *centre) *
               (follow * follow * (3.0f - 2.0f * follow));
    return true;
}   // updateFall

// ----------------------------------------------------------------------------
void BlackHoleRing::update(float dt)
{
    if (m_time < 0.0f || m_paused || !m_ring)
        return;
    m_time += dt;
    const BlackHole* hole = BlackHole::getHeld(m_kart);
    if (hole)
    {
        m_off_time  = 0.0f;
        m_falls     = true;
        m_waits     = false;
        m_backwards = hole->isBackwards();
        m_angle     = hole->getDiskPhase() * TURN;
        m_extension = std::min(1.0f, m_extension + dt / APPEAR_TIME);
    }
    else if (m_waits && m_time < WAIT_TIME)
        m_extension = std::min(1.0f, m_extension + dt / APPEAR_TIME);
    else
    {
        // If it was not thrown but evaporated, there is nothing to fall into
        if (m_off_time == 0.0f && !BlackHole::getLastThrown(m_kart, 0.5f))
            m_falls = false;
        m_off_time += dt;
        if (!m_falls || m_off_time >= FALL_TIME)
            m_extension -= dt / RETRACT_TIME;
        if (m_extension <= 0.0f)
        {
            hide();
            return;
        }
    }

    core::vector3df centre = BlackHole::getRingCentre(m_kart->getKartLength(),
                                                      m_backwards).toIrrVector();
    // The boom doesn't follow the black hole, but the ring does
    updateBoom(centre);
    float size = std::max(0.05f, std::min(1.0f, m_time / APPEAR_TIME));
    bool ring = true;
    if (hole)
    {
        // It is around the black hole, wherever that is seen
        const btMatrix3x3& basis = m_kart->getSmoothedTrans().getBasis();
        const Vec3 seen = basis.transpose() * hole->getSeenOffset();
        const core::vector3df lag = seen.toIrrVector() - centre;
        if (lag.getLength() < 0.5f)
        {
            centre += lag;
            updateBoom(centre);
        }
        // It floats
        centre.Y += 0.012f * std::sin(m_time * 7.0f);
    }
    else if (!m_waits || m_time >= WAIT_TIME)
        ring = updateFall(dt, &centre, &size);
    m_ring->setPosition(centre);
    m_ring->setRotation(core::vector3df(m_backwards ? TILT : -TILT,
                                        m_angle * core::RADTODEG, 0.0f));
    m_ring->setScale(core::vector3df(RADIUS * size));

    const bool beams = hole && m_time > FIRE_TIME;
    // The lasers flicker about 25 times per second, which some people can't stand
    const bool steady = UserConfigParams::m_reduce_flashing;
    const float flicker = steady ? 0.0f : std::sin(m_time * 160.0f);
    if (beams)
    {
        for (scene::ISceneNode* beam : m_beams)
        {
            if (!beam)
                continue;
            const float width = 1.0f + 0.2f * flicker;
            beam->setScale(core::vector3df(width, width, std::max(0.01f,
                NOZZLE - hole->getRadius() / (RADIUS * size))));
        }
        for (int i = 0; i < 2; i++)
        {
            if (!m_field[i])
                continue;
            const float width = steady ? 0.7f :
                0.7f + 0.2f * std::sin(m_time * 23.0f + 2.0f * i);
            m_field[i]->setScale(core::vector3df(width, width,
                m_field[i]->getPosition().getLength()));
        }
        if (m_light)
            m_light->setPosition(centre);
    }
    setVisible(true, ring, beams);
    // The beams can also be drawn with their redshift near the horizon. The shader
    // adds the one from the opposite side.
    if (beams && m_beams[0] && SP::setBlackHoleLaser(m_beams[0],
        hole->getNode(), 0.9f + 0.1f * flicker))
    {
        for (scene::ISceneNode* beam : m_beams)
        {
            if (beam)
                beam->setVisible(false);
        }
    }
}   // update

#endif
