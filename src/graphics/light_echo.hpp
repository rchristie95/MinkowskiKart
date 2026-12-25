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

#ifndef HEADER_LIGHT_ECHO_HPP
#define HEADER_LIGHT_ECHO_HPP

#include "utils/no_copy.hpp"
#include "utils/vec3.hpp"

namespace irr
{
    namespace scene { class ISceneNode; }
}

/** The flash of an explosion, which spreads at the speed of light. An observer
 *  sees a surface light up after the light went there and then to the eye, so
 *  a bright front moves over everything around the explosion. Astronomers see
 *  the same around exploding stars. This doesn't affect the game.
 *  \ingroup graphics
 */
class LightEcho : public NoCopy
{
private:
    const Vec3 m_origin;
    /** World time of the last update. */
    double     m_time;
    /** How far the light got since the explosion. */
    float      m_path;
    irr::scene::ISceneNode *m_light;

public:
         LightEcho(const Vec3& origin);
        ~LightEcho();
    bool update();
};   // LightEcho

#endif
