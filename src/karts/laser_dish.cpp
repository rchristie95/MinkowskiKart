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

#ifndef SERVER_ONLY
#include "karts/laser_dish.hpp"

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
    /** The mast is behind the driver, and the ball above his head. */
    const float MAST_Z      = -0.28f;
    const float MAST_FOOT   = 0.35f;
    const float ABOVE_HEAD  = 0.7f;
    /** Time until it has its full size, until the lasers fire, and how long it
     *  stays after them and takes to vanish. */
    const float APPEAR_TIME = 0.15f;
    const float FIRE_TIME   = 0.12f;
    const float STAY_TIME   = 0.25f;
    const float VANISH_TIME = 0.2f;
    /** The beams of the dish meet at this distance and become one. */
    const float MEET        = 0.7f;
    /** Small enough that the driver can see the black hole below it. */
    const float DISH_SIZE   = 0.7f;
}

// ----------------------------------------------------------------------------
/** Creates the hidden dish, so that nothing is loaded during the race.
 *  \param light If the renderer supports lights. */
LaserDish::LaserDish(const AbstractKart* kart, bool light)
         : m_kart(kart), m_mast(NULL), m_dish(NULL), m_beams(NULL),
           m_beam(NULL), m_light(NULL), m_time(-1.0f), m_off_time(0.0f),
           m_height(1.0f), m_paused(false)
{
    auto add = [](const char* name, scene::ISceneNode* parent)
        ->scene::ISceneNode*
    {
        const std::string file =
            file_manager->getAsset(FileManager::MODEL, name);
        scene::IMesh* mesh = irr_driver->getMesh(file);
        if (!mesh)
        {
            Log::error("LaserDish", "Cannot load '%s'.", file.c_str());
            return NULL;
        }
        scene::ISceneNode* node = irr_driver->addMesh(mesh, name, parent);
        node->grab();
        node->setVisible(false);
        return node;
    };
    m_mast = add("mk_dish_mast.spm", kart->getNode());
    m_dish = add("mk_dish.spm", kart->getNode());
    if (!m_dish)
        return;
    m_beams = add("mk_dish_beams.spm", m_dish);

    m_beam = add("mk_dish_beam.spm", m_dish);

    const float top = std::max(0.9f, kart->getHighestPoint()) + ABOVE_HEAD;
    m_height = top - MAST_FOOT;
    const Vec3 position(0.0f, top, MAST_Z);
    m_dish->setPosition(position.toIrrVector());
    if (m_mast)
        m_mast->setPosition(position.toIrrVector());

    if (light)
    {
        m_light = irr_driver->addLight(position.toIrrVector(), /*force*/0.15f,
            /*radius*/5.0f, 0.25f, 0.45f, 1.0f, false, kart->getNode());
        m_light->grab();
        m_light->setVisible(false);
    }
}   // LaserDish

// ----------------------------------------------------------------------------
/** The nodes are removed together with the kart. */
LaserDish::~LaserDish()
{
    if (m_beam)
        SP::setBlackHoleLaser(m_beam, NULL, 0.0f);
    for (scene::ISceneNode* node : { m_beam, m_beams, m_dish, m_mast, m_light })
    {
        if (node)
            node->drop();
    }
}   // ~LaserDish

// ----------------------------------------------------------------------------
void LaserDish::setVisible(bool visible, bool beams)
{
    for (scene::ISceneNode* node : { m_mast, m_dish })
    {
        if (node)
            node->setVisible(visible);
    }
    for (scene::ISceneNode* node : { m_beam, m_beams, m_light })
    {
        if (node)
            node->setVisible(visible && beams);
    }
    if (m_beam && !(visible && beams))
        SP::setBlackHoleLaser(m_beam, NULL, 0.0f);
}   // setVisible

// ----------------------------------------------------------------------------
/** Called when the kart starts to make a black hole. */
void LaserDish::fire()
{
    // It is still there if it has just made another one
    m_time = std::max(0.0f, m_time);
    m_off_time = 0.0f;
    update(0.0f);
}   // fire

// ----------------------------------------------------------------------------
void LaserDish::hide()
{
    m_time = -1.0f;
    m_paused = false;
    setVisible(false, false);
}   // hide

// ----------------------------------------------------------------------------
/** Hides it while the race stands still, and shows it again as it was. */
void LaserDish::setPaused(bool paused)
{
    m_paused = paused;
    if (paused)
        setVisible(false, false);
    else
        update(0.0f);
}   // setPaused

// ----------------------------------------------------------------------------
void LaserDish::update(float dt)
{
    if (m_time < 0.0f || m_paused || !m_dish)
        return;
    m_time += dt;
    const BlackHole* hole = BlackHole::getPushed(m_kart);
    m_off_time = hole ? 0.0f : m_off_time + dt;
    if (m_off_time >= STAY_TIME + VANISH_TIME)
    {
        hide();
        return;
    }
    const float size = std::max(0.05f, std::min(1.0f, std::min(
        m_time / APPEAR_TIME,
        (STAY_TIME + VANISH_TIME - m_off_time) / VANISH_TIME)));
    const float dish_size = DISH_SIZE * size;
    m_dish->setScale(core::vector3df(dish_size, dish_size, dish_size));
    if (m_mast)
        m_mast->setScale(core::vector3df(size, m_height * size, size));

    const bool beams = hole && m_time > FIRE_TIME;
    if (hole)
    {
        // It looks at the black hole, wherever that is seen
        const btMatrix3x3& basis = m_kart->getSmoothedTrans().getBasis();
        const Vec3 local = basis.transpose() * hole->getSeenOffset();
        const Vec3 way = local - Vec3(m_dish->getPosition());
        const float distance = std::max(0.2f, way.length());
        // A positive rotation around X lifts what is at -Z
        m_dish->setRotation(core::vector3df(
            std::atan2(way.getY(), way.length_2d()) * core::RADTODEG,
            std::atan2(-way.getX(), -way.getZ()) * core::RADTODEG, 0.0f));
        const float meet = std::min(MEET, 0.6f * distance);
        // They start at the rim, so their thickness can't change
        if (m_beams)
            m_beams->setScale(core::vector3df(1.0f, 1.0f, meet / dish_size));
        if (m_beam)
        {
            const float width = 1.0f + 0.2f * std::sin(m_time * 160.0f);
            m_beam->setPosition(core::vector3df(0.0f, 0.0f, -meet / dish_size));
            m_beam->setScale(core::vector3df(width, width,
                std::max(0.01f, distance - meet - hole->getRadius()) /
                dish_size));
        }
        if (m_light)
            m_light->setPosition(local.toIrrVector());
    }
    setVisible(true, beams);
    // The beam can also be drawn with its redshift near the horizon
    if (beams && m_beam && SP::setBlackHoleLaser(m_beam, hole->getNode(),
        0.9f + 0.1f * std::sin(m_time * 160.0f)))
        m_beam->setVisible(false);
}   // update

#endif
