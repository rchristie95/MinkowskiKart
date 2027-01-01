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

#include "tracks/wormhole_passage.hpp"

#include "io/xml_node.hpp"
#include "utils/log.hpp"

#include <cmath>

namespace
{
    /** How far behind an end something is still moved. It is faster than this per
     *  time step only if it was put there. */
    const float REACH = 15.0f;
    /** The same to the side and upwards, more than the walls. */
    const float WIDTH = 4.0f;
}   // namespace

// ----------------------------------------------------------------------------
WormholePassage::WormholePassage(const XMLNode& node)
               : m_half_length(30.0f), m_radius(10.0f)
{
    core::vector3df from, to, middle;
    float length = 2.0f * m_half_length;
    node.get("from",   &from);
    node.get("to",     &to);
    node.get("middle", &middle);
    node.get("length", &length);
    node.get("radius", &m_radius);
    m_from   = Vec3(from);
    m_to     = Vec3(to);
    m_middle = Vec3(middle);
    m_half_length = 0.5f * length;
    m_axis = m_to - m_from;
    m_axis.setY(0.0f);
    if (m_axis.length() < 1.0f || length <= 0.0f || m_radius <= 0.0f)
        Log::fatal("WormholePassage", "Wrong places or sizes.");
    m_axis.normalize();
}   // WormholePassage

// ----------------------------------------------------------------------------
/** How far a position is on the way, which starts at the front of the first sphere.
 *  \param place Where the position is.
 *  \param beside Set to how far it is beside the way. */
float WormholePassage::getWay(const Vec3& position, Place place,
                              Vec3* beside) const
{
    const Vec3 offset = position - (place == WORLD_FROM ? m_from :
        place == WORLD_TO ? m_to : m_middle);
    const float along = offset.dot(m_axis);
    *beside = offset - m_axis * along;
    if (place == WORLD_FROM)
        return along + m_radius;
    if (place == WORLD_TO)
        return along + getLength() - m_radius;
    return along + 0.5f * getLength();
}   // getWay

// ----------------------------------------------------------------------------
/** If something at this position has to be moved, and by how much. */
bool WormholePassage::getShift(const Vec3& position, Vec3* shift) const
{
    // Where the passage begins and ends on the way
    const float begin = 2.0f * m_radius;
    const float end   = getLength() - begin;
    // From the centre of the passage to the mouths, where it is connected
    const Vec3 to_first  = m_from - m_middle +
        m_axis * (m_half_length + m_radius);
    const Vec3 to_second = m_to - m_middle -
        m_axis * (m_half_length + m_radius);
    for (int i = WORLD_FROM; i <= WORLD_TO; i++)
    {
        Vec3 beside;
        const float way = getWay(position, (Place)i, &beside);
        if (beside.length() > m_radius + WIDTH)
            continue;
        if (i == WORLD_FROM && way > begin && way < begin + REACH)
        {
            *shift = to_first * -1.0f;
            return true;
        }
        if (i == PASSAGE && way < begin && way > begin - REACH)
        {
            *shift = to_first;
            return true;
        }
        if (i == PASSAGE && way > end && way < end + REACH)
        {
            *shift = to_second;
            return true;
        }
        if (i == WORLD_TO && way < end && way > end - REACH)
        {
            *shift = to_second * -1.0f;
            return true;
        }
    }
    return false;
}   // getShift
