//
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
//
//  You should have received a copy of the GNU General Public License
//  along with this program; if not, write to the Free Software
//  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

#ifndef HEADER_LIGHT_REGION_HPP
#define HEADER_LIGHT_REGION_HPP

#include <aabbox3d.h>
#include <SColor.h>

class XMLNode;

/** The light and weather at a place of a track. */
struct TrackLight
{
    irr::video::SColorf m_sun;
    irr::video::SColorf m_ambient;
    irr::video::SColorf m_fog_color;
    /** Brightness of the light that comes from the sky box: 1 is normal. The
     *  picture of the sky itself doesn't change. */
    float m_sky         = 1.0f;
    /** 0 is dry, 1 is rain and wet ground. */
    float m_rain        = 0.0f;
    /** Per metre, 0 is no fog. */
    float m_fog_density = 0.0f;

    TrackLight interpolate(const TrackLight& other, float f) const;
    static float getFogDensity(float fog_start);
};   // TrackLight

// ============================================================================
/** A part of a track with another light than the rest, for example a sunny
 *  valley that is reached through a tunnel from a city at night. Everything
 *  that a camera sees has the light of the place of this camera, so two parts
 *  should only be connected by something like a tunnel. In scene.xml:
 *
 *  <light-region from="-400 -50 -400" to="-60 300 400" fade="50"
 *                sun-diffuse="255 230 190" ambient="90 100 120" sky="1.0"
 *                rain="0" fog-color="200 210 220" fog-start="80"/>
 *
 *  fade is the distance from the box where its effect ends. What isn't given is
 *  as in the rest of the track, or as in the regions before this one. Without
 *  any region, rain is everywhere if there is a weather with rain.
 *  \ingroup tracks
 */
class LightRegion
{
private:
    irr::core::aabbox3df m_box;
    float m_fade;
    TrackLight m_light;
    bool m_has_sun, m_has_ambient, m_has_sky, m_has_rain, m_has_fog;

    float getWeight(const irr::core::vector3df& position) const;
public:
    LightRegion(const XMLNode& node);
    void apply(const irr::core::vector3df& position, TrackLight* light) const;
};   // LightRegion

#endif
