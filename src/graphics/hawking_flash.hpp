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

#ifndef HEADER_HAWKING_FLASH_HPP
#define HEADER_HAWKING_FLASH_HPP

#ifndef SERVER_ONLY

#include "graphics/glow_mesh.hpp"
#include "graphics/hit_sfx.hpp"
#include "utils/vec3.hpp"

#include <vector>

/** The blue flash of a black hole that evaporates: the smaller it is, the
 *  hotter is its Hawking radiation.
 *  \ingroup graphics
 */
class HawkingFlash : public HitSFX
{
private:
    const Vec3 m_position;
    float      m_time;
    GlowMesh   m_mesh;
    std::vector<GlowMesh::Point> m_ribbon;

public:
                 HawkingFlash(const Vec3& position);
    virtual bool updateAndDelete(int ticks) OVERRIDE;
};   // HawkingFlash

#endif
#endif
