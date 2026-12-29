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

#include "graphics/hawking_flash.hpp"

#include "config/stk_config.hpp"
#include "graphics/flash_scale.hpp"

#include <algorithm>
#include <cmath>

using namespace irr;

namespace
{
    const float DURATION     = 0.7f;
    const int   RING_POINTS  = 41, RAYS = 14;
    const int   MAX_VERTICES = 800;
}   // namespace

// ----------------------------------------------------------------------------
HawkingFlash::HawkingFlash(const Vec3& position)
            : HitSFX(position, "photon_fire"), m_position(position),
              m_time(0.0f), m_mesh(MAX_VERTICES)
{
}   // HawkingFlash

// ----------------------------------------------------------------------------
bool HawkingFlash::updateAndDelete(int ticks)
{
    HitSFX::updateAndDelete(ticks);
    m_time += stk_config->ticks2Time(ticks);
    if (m_time >= DURATION)
    {
        m_mesh.hide();
        return true;
    }
    const float f = m_time / DURATION;
    // Very bright at once, then it fades. With reduced flashing it gets bright slowly.
    const float rise = UserConfigParams::m_reduce_flashing ? 0.25f : 0.04f;
    const float light = getFlashScale() * std::min(1.0f, m_time / rise) *
        (1.0f - f) * (1.0f - f);
    const float spread = 1.0f - (1.0f - f) * (1.0f - f) * (1.0f - f);
    const video::SColorf BLUE(0.08f, 0.25f, 1.0f);
    const video::SColorf CYAN(0.35f, 0.7f, 1.0f);
    const video::SColorf WHITE(0.85f, 0.93f, 1.0f);

    m_mesh.begin();
    const core::vector3df centre = m_position.toIrrVector();
    core::vector3df view = m_mesh.getEye() - centre;
    if (view.getLengthSQ() < 0.01f)
        view = core::vector3df(0.0f, 0.0f, 1.0f);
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
            radius;
    };

    m_mesh.addFlare(centre, 1.2f + 1.6f * spread, BLUE, 0.8f * light, 0.0f);
    m_mesh.addFlare(centre, 0.9f + 0.6f * spread, CYAN, 0.7f * light, 0.6f);
    m_mesh.addFlare(centre, 0.7f * (1.0f - f), WHITE, 1.0f * light, 1.2f);

    // Rays in all directions
    for (int i = 0; i < RAYS; i++)
    {
        const float angle = 2.0f * core::PI * (i + 0.3f * std::sin(i * 7.0f)) /
            RAYS;
        const float length = (1.6f + 0.8f * std::sin(i * 5.0f)) * spread;
        m_ribbon.clear();
        for (int j = 0; j < 2; j++)
        {
            GlowMesh::Point p;
            p.m_position   = get(j == 0 ? 0.2f + 0.5f * length : length + 0.4f,
                                 angle);
            p.m_half_width = j == 0 ? 0.05f : 0.01f;
            p.m_color      = j == 0 ? CYAN : BLUE;
            m_ribbon.push_back(p);
        }
        m_mesh.addRibbon(m_ribbon, light);
    }

    // The shell of light that goes away
    m_ribbon.clear();
    for (int i = 0; i < RING_POINTS; i++)
    {
        GlowMesh::Point p;
        p.m_position   = get(0.3f + 2.4f * spread,
                             2.0f * core::PI * i / (RING_POINTS - 1));
        p.m_half_width = 0.2f * (1.0f - 0.6f * f);
        p.m_color      = BLUE;
        m_ribbon.push_back(p);
    }
    m_mesh.addRibbon(m_ribbon, light);
    m_mesh.end();
    return false;
}   // updateAndDelete

#endif
