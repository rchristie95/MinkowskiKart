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

#ifndef HEADER_WORMHOLE_PASSAGE_HPP
#define HEADER_WORMHOLE_PASSAGE_HPP

#include "utils/vec3.hpp"

class XMLNode;

/** The way through a wormhole that is a part of a track. It connects two worlds that
 *  are far apart, and leads through a third place, where the road goes straight on:
 *
 *  <wormhole from="-60 3 -45" to="60 1003 -45" middle="0 -297 -45"
 *            length="60" radius="10" .../>
 *
 *  from and to are the centres of the mouths, middle is that of the passage. The road
 *  through all of them is straight and level, from from to to as seen on the map. The
 *  length is the one of the passage, without the two spheres of this radius.
 *
 *  What leaves the first sphere at its back is moved to the start of the passage, and
 *  from its end to the front of the second sphere, and the same in the other direction.
 *  This is only a shift, and only depends on the position, so nothing has to be saved
 *  for a rewind. The scenery has to look the same around both places.
 * \ingroup tracks
 */
class WormholePassage
{
public:
    enum Place { WORLD_FROM, PASSAGE, WORLD_TO };
private:
    /** Centres of the mouths and of the passage. */
    Vec3  m_from, m_to, m_middle;
    /** Direction from the first mouth to the second one. */
    Vec3  m_axis;
    float m_half_length, m_radius;
public:
          WormholePassage(const XMLNode& node);
    bool  getShift(const Vec3& position, Vec3* shift) const;
    float getWay(const Vec3& position, Place place, Vec3* beside) const;
    // ------------------------------------------------------------------------
    /** From the front of the first sphere to the front of the second one. */
    float getLength() const   { return 2.0f * m_half_length + 4.0f * m_radius; }
    // ------------------------------------------------------------------------
    float getRadius() const                                { return m_radius; }
    // ------------------------------------------------------------------------
    const Vec3& getAxis() const                              { return m_axis; }
    // ------------------------------------------------------------------------
    /** The mouth in one of the worlds. */
    const Vec3& getMouth(bool is_to) const   { return is_to ? m_to : m_from; }
};   // WormholePassage

#endif
