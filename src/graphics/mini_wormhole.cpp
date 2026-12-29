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

#include "config/user_config.hpp"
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
                                ARMS * 4 * (ARM_POINTS + 1) + 512;
    /** How long it takes to open and to close. */
    const double OPEN_TIME = 0.3, CLOSE_TIME = 0.4;
    /** The light of one that is further away than this isn't waited for. */
    const double MAX_DELAY = 12.0;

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
                           double opened, double closed, float radius,
                           const Vec3& landing, const Vec3& landing_up,
                           double landing_time)
            : m_position(position), m_owner(owner), m_opened(opened),
              m_closed(closed), m_radius(radius), m_landing(landing),
              m_landing_up(landing_up), m_landing_time(landing_time),
              m_time(0.0f), m_mesh(MAX_VERTICES)
{
}   // MiniWormhole

// ----------------------------------------------------------------------------
MiniWormhole::~MiniWormhole()
{
    updateLens(0.0f);
}   // ~MiniWormhole

// ----------------------------------------------------------------------------
/** Returns when the light left a place that arrives now, between two times. Before
 *  the first one it is -1, and after the last one it is the last one. */
double MiniWormhole::getSeenTime(const Vec3& position, double first, double last,
                                 const AbstractKart* owner)
{
    if (!SP::isEventSeen(position, first, owner))
        return -1.0;
    if (SP::isEventSeen(position, last, owner))
        return last;
    // Light arrives in the same order as it was sent
    for (int i = 0; i < 7; i++)
    {
        const double middle = 0.5 * (first + last);
        (SP::isEventSeen(position, middle, owner) ? first : last) = middle;
    }
    return first;
}   // getSeenTime

// ----------------------------------------------------------------------------
/** Its radius when the light left it that arrives now. */
float MiniWormhole::getSize() const
{
    const double seen = getSeenTime(m_position, m_opened, m_closed, m_owner);
    if (seen < 0.0)
        return 0.0f;
    const float f = (float)std::max(0.0, std::min(1.0,
        std::min((seen - m_opened) / OPEN_TIME,
                 (m_closed - seen) / CLOSE_TIME)));
    return m_radius * f * f * (3.0f - 2.0f * f);
}   // getSize

// ----------------------------------------------------------------------------
/** A ring of light on the road around the place where the asteroid lands. It gets
 *  narrower and hotter until then. */
void MiniWormhole::addRoadGlow()
{
    const double seen =
        getSeenTime(m_landing, m_opened, m_landing_time, m_owner);
    if (seen < 0.0 || seen >= m_landing_time)
        return;
    const float f = (float)((seen - m_opened) /
                            std::max(0.01, m_landing_time - m_opened));
    const core::vector3df up = m_landing_up.toIrrVector();
    core::vector3df right = up.crossProduct(core::vector3df(0.0f, 0.0f, 1.0f));
    if (right.getLengthSQ() < 0.01f)
        right = up.crossProduct(core::vector3df(1.0f, 0.0f, 0.0f));
    right.normalize();
    const core::vector3df forward = right.crossProduct(up);
    const core::vector3df centre = m_landing.toIrrVector() + up * 0.3f;
    const video::SColorf BLUE(0.25f, 0.45f, 1.0f);
    const video::SColorf HOT(1.0f, 0.5f, 0.15f);
    const float radius = 6.0f - 4.0f * f;
    const float blink = UserConfigParams::m_reduce_flashing ? 0.85f :
        0.75f + 0.25f * std::sin(m_time * (12.0f + 20.0f * f));
    for (int i = 0; i < 2; i++)
    {
        m_ribbon.clear();
        for (int j = 0; j < RING_POINTS; j++)
        {
            const float angle = 2.0f * core::PI * j / (RING_POINTS - 1);
            GlowMesh::Point p;
            p.m_position = centre + (right * std::cos(angle) +
                forward * std::sin(angle)) * radius;
            p.m_half_width = i == 0 ? 1.4f : 0.25f;
            p.m_color      = GlowMesh::mix(BLUE, HOT, f);
            m_ribbon.push_back(p);
        }
        m_mesh.addRibbon(m_ribbon, (i == 0 ? 0.25f : 0.8f) *
                                   std::min(1.0f, 5.0f * f) * blink);
    }
    m_mesh.addFlare(centre, 3.0f + 3.0f * f, GlowMesh::mix(BLUE, HOT, f),
                    0.6f * f, 0.0f);
}   // addRoadGlow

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
    const double end = std::max(m_closed, m_landing_time);
    if (now > end + MAX_DELAY || now < m_opened - 1.0 ||
        (now > end && SP::isEventSeen(m_position, m_closed, m_owner) &&
         SP::isEventSeen(m_landing, m_landing_time, m_owner)))
        return true;
    m_mesh.begin();
    const float size = getSize();
    addMouth(m_position, size);
    addRoadGlow();
    m_mesh.end();
    updateLens(size);
    return false;
}   // updateAndDelete

#endif
