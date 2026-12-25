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

#ifndef HEADER_CHERENKOV_GLOW_HPP
#define HEADER_CHERENKOV_GLOW_HPP

#include "graphics/glow_mesh.hpp"

#include <vector>

namespace irr
{
    namespace scene { class ISceneNode; }
}
namespace SP { struct FastKart; }

/** Karts in a warp bubble can be faster than light. Then their light can't get
 *  ahead of them and piles up on a cone behind them, like the shock wave of a
 *  supersonic aircraft: the blue Cherenkov glow of nuclear reactors. The cone
 *  gets narrower with speed. This doesn't affect the game.
 *  \ingroup graphics
 */
class CherenkovGlow : public NoCopy
{
private:
    /** For the waves that run along the cones. */
    float     m_time;
    GlowMesh  m_mesh;
    irr::scene::ISceneNode *m_light;
    std::vector<GlowMesh::Point> m_ribbon;

    void addCone(const SP::FastKart& kart);
    void updateLight(const SP::FastKart* kart);

public:
         CherenkovGlow();
        ~CherenkovGlow();
    void update(float dt);
};   // CherenkovGlow

#endif
