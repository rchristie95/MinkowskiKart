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
#include "graphics/mini_wormhole.hpp"

#include "config/stk_config.hpp"
#include "graphics/sp/sp_base.hpp"
#include "items/projectile_manager.hpp"
#include "modes/world.hpp"

#include <algorithm>
#include <cmath>

using namespace irr;

namespace
{
    const int    RING_POINTS = 33, ARMS = 7, ARM_POINTS = 9;
    const int    MAX_VERTICES = 2 * 4 * (RING_POINTS + 1) +
                                ARMS * 4 * (ARM_POINTS + 1) + 16;
    const float  RADIUS = 1.8f;
    /** How long it takes to open and to close. */
    const double OPEN_TIME = 0.12, CLOSE_TIME = 0.2;
    /** The light of one that is further away than this isn't waited for. */
    const double MAX_DELAY = 6.0;

    double getNow()
    {
        return stk_config->ticks2Time(
            World::getWorld()->getTicksSinceStart());
    }   // getNow
}   // namespace

const MiniWormhole* MiniWormhole::m_lens = NULL;

// ----------------------------------------------------------------------------
/** \param opened, closed World times in seconds. */
MiniWormhole::MiniWormhole(const Vec3& position, const AbstractKart* owner,
                           double opened, double closed)
            : m_position(position), m_owner(owner), m_opened(opened),
              m_closed(closed), m_time(0.0f), m_mesh(MAX_VERTICES)
{
}   // MiniWormhole

// ----------------------------------------------------------------------------
MiniWormhole::~MiniWormhole()
{
    updateLens(0.0f);
}   // ~MiniWormhole

// ----------------------------------------------------------------------------
float MiniWormhole::getRadius()
{
    return RADIUS;
}   // getRadius

// ----------------------------------------------------------------------------
/** Its radius when the light left it that arrives now. */
float MiniWormhole::getSize() const
{
    if (!SP::isEventSeen(m_position, m_opened, m_owner))
        return 0.0f;
    // Light arrives in the same order as it was sent
    double first = m_opened, last = m_closed;
    if (SP::isEventSeen(m_position, last, m_owner))
        return 0.0f;
    for (int i = 0; i < 7; i++)
    {
        const double middle = 0.5 * (first + last);
        (SP::isEventSeen(m_position, middle, m_owner) ? first : last) =
            middle;
    }
    const float f = (float)std::max(0.0, std::min(1.0,
        std::min((first - m_opened) / OPEN_TIME,
                 (m_closed - first) / CLOSE_TIME)));
    return RADIUS * f * f * (3.0f - 2.0f * f);
}   // getSize

// ----------------------------------------------------------------------------
/** A bright ring that faces the camera, and light that spirals into it. */
void MiniWormhole::addMouth(const Vec3& position, float size)
{
    if (size < 0.02f)
        return;
    const core::vector3df centre = position.toIrrVector();
    core::vector3df view = m_mesh.getEye() - centre;
    if (view.getLengthSQ() < 0.01f)
        return;
    view.normalize();
    core::vector3df right =
        view.crossProduct(core::vector3df(0.0f, 1.0f, 0.0f));
    if (right.getLengthSQ() < 1.0e-4f)
        right = core::vector3df(1.0f, 0.0f, 0.0f);
    right.normalize();
    const core::vector3df up = right.crossProduct(view);
    auto get = [&](float radius, float angle)
    {
        return centre + (right * std::cos(angle) + up * std::sin(angle)) *
            (radius * size);
    };
    const video::SColorf BLUE(0.25f, 0.45f, 1.0f);
    const video::SColorf WHITE(0.9f, 0.95f, 1.0f);

    // The light that goes around it
    for (int i = 0; i < 2; i++)
    {
        m_ribbon.clear();
        for (int j = 0; j < RING_POINTS; j++)
        {
            const float angle = 2.0f * core::PI * j / (RING_POINTS - 1);
            GlowMesh::Point p;
            p.m_position   = get(1.0f, angle);
            p.m_half_width = (i == 0 ? 0.30f : 0.07f) * size;
            p.m_color      = i == 0 ? BLUE : WHITE;
            m_ribbon.push_back(p);
        }
        m_mesh.addRibbon(m_ribbon, i == 0 ? 0.5f : 1.0f);
    }
    for (int i = 0; i < ARMS; i++)
    {
        m_ribbon.clear();
        for (int j = 0; j < ARM_POINTS; j++)
        {
            const float f = (float)j / (ARM_POINTS - 1);
            GlowMesh::Point p;
            p.m_position = get(1.0f - 0.8f * f, 2.0f * core::PI * i / ARMS +
                               2.2f * f + 7.0f * m_time);
            p.m_half_width = (0.09f - 0.06f * f) * size;
            p.m_color = GlowMesh::mix(WHITE, BLUE, f);
            p.m_color.r *= 1.0f - f;
            p.m_color.g *= 1.0f - f;
            p.m_color.b *= 1.0f - f;
            m_ribbon.push_back(p);
        }
        m_mesh.addRibbon(m_ribbon, 0.5f);
    }
}   // addMouth

// ----------------------------------------------------------------------------
/** There is only one lens for wormholes, and large ones need it more.
 *  \param size Radius of the exit, 0 to give the lens back. */
void MiniWormhole::updateLens(float size)
{
    std::vector<Wormhole*> wormholes;
    if (ProjectileManager::get())
        ProjectileManager::get()->getWormholes(&wormholes);
    if (!wormholes.empty() || size <= 0.0f)
    {
        if (m_lens != this)
            return;
        m_lens = NULL;
        if (wormholes.empty())
        {
            SP::sp_wormhole_active = false;
            SP::sp_wormhole_radius = 0.0f;
        }
        return;
    }
    if (m_lens && m_lens != this)
        return;
    m_lens = this;
    SP::sp_wormhole_world_pos = m_position.toIrrVector();
    SP::sp_wormhole_radius    = size;
    SP::sp_wormhole_active    = true;
}   // updateLens

// ----------------------------------------------------------------------------
bool MiniWormhole::updateAndDelete(int ticks)
{
    m_time += stk_config->ticks2Time(ticks);
    const double now = getNow();
    if (now > m_closed + MAX_DELAY || now < m_opened - 1.0 ||
        (now > m_closed && SP::isEventSeen(m_position, m_closed, m_owner)))
        return true;
    m_mesh.begin();
    const float size = getSize();
    addMouth(m_position, size);
    m_mesh.end();
    updateLens(size);
    return false;
}   // updateAndDelete

#endif
