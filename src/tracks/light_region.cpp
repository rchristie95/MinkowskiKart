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

#include "tracks/light_region.hpp"

#include "io/xml_node.hpp"

#include <algorithm>
#include <cmath>

using namespace irr;

// ----------------------------------------------------------------------------
/** The light between this one (f = 0) and another one (f = 1). */
TrackLight TrackLight::interpolate(const TrackLight& other, float f) const
{
    TrackLight r;
    // SColorf::getInterpolated has the factor of the first colour
    r.m_sun = m_sun.getInterpolated(other.m_sun, 1.0f - f);
    r.m_ambient = m_ambient.getInterpolated(other.m_ambient, 1.0f - f);
    // Thin fog doesn't take the colour of no fog
    r.m_fog_color = m_fog_density <= 0.0f ? other.m_fog_color :
        other.m_fog_density <= 0.0f ? m_fog_color :
        m_fog_color.getInterpolated(other.m_fog_color, 1.0f - f);
    r.m_sky = m_sky + (other.m_sky - m_sky) * f;
    r.m_rain = m_rain + (other.m_rain - m_rain) * f;
    r.m_fog_density = m_fog_density + (other.m_fog_density - m_fog_density) * f;
    return r;
}   // interpolate

// ----------------------------------------------------------------------------
/** The same as for fog-start of the sun, see Track::loadTrackModel. */
float TrackLight::getFogDensity(float fog_start)
{
    return 1.0f / (40.0f * (fog_start + 0.001f));
}   // getFogDensity

// ============================================================================
LightRegion::LightRegion(const XMLNode& node)
{
    core::vector3df from, to;
    node.get("from", &from);
    node.get("to", &to);
    m_box.reset(from);
    m_box.addInternalPoint(to);
    m_fade = 0.0f;
    node.get("fade", &m_fade);

    video::SColor color;
    m_has_sun = node.get("sun-diffuse", &color) == 1;
    if (m_has_sun)
        m_light.m_sun = video::SColorf(color);
    m_has_ambient = node.get("ambient", &color) == 1;
    if (m_has_ambient)
        m_light.m_ambient = video::SColorf(color);
    m_has_sky = node.get("sky", &m_light.m_sky) == 1;
    m_has_rain = node.get("rain", &m_light.m_rain) == 1;

    m_has_fog = node.get("fog-color", &color) == 1;
    if (m_has_fog)
    {
        // 0 is no fog
        float start = 0.0f;
        node.get("fog-start", &start);
        m_light.m_fog_color = video::SColorf(color);
        m_light.m_fog_density =
            start > 0.0f ? TrackLight::getFogDensity(start) : 0.0f;
    }
}   // LightRegion

// ----------------------------------------------------------------------------
/** 1 in the region, down to 0 at a distance of m_fade. */
float LightRegion::getWeight(const core::vector3df& p) const
{
    const core::vector3df& a = m_box.MinEdge;
    const core::vector3df& b = m_box.MaxEdge;
    const core::vector3df d(std::max({ a.X - p.X, p.X - b.X, 0.0f }),
                            std::max({ a.Y - p.Y, p.Y - b.Y, 0.0f }),
                            std::max({ a.Z - p.Z, p.Z - b.Z, 0.0f }));
    const float distance = d.getLength();
    if (distance <= 0.0f)
        return 1.0f;
    if (distance >= m_fade)
        return 0.0f;
    const float w = 1.0f - distance / m_fade;
    return w * w * (3.0f - 2.0f * w);
}   // getWeight

// ----------------------------------------------------------------------------
/** Changes light to the one of this region, if position is in or near it. */
void LightRegion::apply(const core::vector3df& position,
                        TrackLight* light) const
{
    const float weight = getWeight(position);
    if (weight <= 0.0f)
        return;
    TrackLight target = *light;
    if (m_has_sun)
        target.m_sun = m_light.m_sun;
    if (m_has_ambient)
        target.m_ambient = m_light.m_ambient;
    if (m_has_sky)
        target.m_sky = m_light.m_sky;
    if (m_has_rain)
        target.m_rain = m_light.m_rain;
    if (m_has_fog)
    {
        target.m_fog_color = m_light.m_fog_color;
        target.m_fog_density = m_light.m_fog_density;
    }
    *light = light->interpolate(target, weight);
}   // apply
