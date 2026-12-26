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

#ifndef HEADER_MINI_WORMHOLE_HPP
#define HEADER_MINI_WORMHOLE_HPP

#ifndef SERVER_ONLY

#include "graphics/glow_mesh.hpp"
#include "graphics/hit_effect.hpp"
#include "utils/cpp2011.hpp"
#include "utils/vec3.hpp"

#include <vector>

class AbstractKart;

/** The mouth of a small wormhole, out of which an asteroid falls. It opens and
 *  closes when its light arrives at the camera. This is only a visual effect.
 *  \ingroup graphics
 */
class MiniWormhole : public HitEffect
{
private:
    const Vec3          m_position;
    const AbstractKart* m_owner;
    /** World time in seconds. */
    const double        m_opened, m_closed;
    float               m_time;
    GlowMesh            m_mesh;
    std::vector<GlowMesh::Point> m_ribbon;
    /** The only one that bends the light behind it. */
    static const MiniWormhole* m_lens;

    float getSize() const;
    void  addMouth(const Vec3& position, float size);
    void  updateLens(float size);
public:
                 MiniWormhole(const Vec3& position,
                              const AbstractKart* owner, double opened,
                              double closed);
    virtual     ~MiniWormhole();
    virtual bool updateAndDelete(int ticks) OVERRIDE;
    static float getRadius();
};   // MiniWormhole

#endif
#endif
