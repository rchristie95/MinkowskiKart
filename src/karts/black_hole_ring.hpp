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

#ifndef HEADER_BLACK_HOLE_RING_HPP
#define HEADER_BLACK_HOLE_RING_HPP

#ifndef SERVER_ONLY

#include "utils/no_copy.hpp"
#include "utils/vec3.hpp"

#include <vector3d.h>

class AbstractKart;
namespace irr { namespace scene { class ISceneNode; } }

/** The ring that floats in front of a kart (or behind it) while it uses the black
 *  hole powerup. A magnet on a short boom holds it without touching it. Two lasers
 *  on opposite sides of the ring focus so much light in its centre that it becomes a
 *  black hole, a kugelblitz. The ring turns with the spin that the black hole would
 *  get now. When that is thrown, the magnet lets the ring go: it falls into the
 *  black hole, and the empty boom retracts. This is only a visual effect, see
 *  BlackHole.
 *  \ingroup karts
 */
class BlackHoleRing : public NoCopy
{
private:
    const AbstractKart*     m_kart;
    /** Children of the kart. NULL if they can't be loaded. */
    irr::scene::ISceneNode* m_boom;
    irr::scene::ISceneNode* m_magnet;
    irr::scene::ISceneNode* m_ring;
    /** Children of the ring, both start at a laser. */
    irr::scene::ISceneNode* m_beams[2];
    /** Children of the magnet: its field, from the poles to the ring. */
    irr::scene::ISceneNode* m_field[2];
    /** Light of the black hole, NULL if lights are not supported. */
    irr::scene::ISceneNode* m_light;

    /** Time since it was used, or < 0 if it is hidden. */
    float m_time;
    /** Time since the black hole was thrown. */
    float m_off_time;
    /** How far the boom is extended, from 0 to 1. */
    float m_extension;
    /** How far the ring has turned, in radians. */
    float m_angle;
    /** Whether the ring falls into the black hole that was thrown. */
    bool  m_falls;
    /** Until the black hole exists. Online the server has to confirm it. */
    bool  m_waits;
    /** If the ring is behind the kart. */
    bool  m_backwards;
    /** Whether everything is hidden by setPaused. */
    bool  m_paused;

    void setVisible(bool boom, bool ring, bool beams);
    void updateBoom(const irr::core::vector3df& centre);
    bool updateFall(float dt, irr::core::vector3df* centre, float* size);
public:
         BlackHoleRing(const AbstractKart* kart, bool light);
        ~BlackHoleRing();
    void fire();
    void update(float dt);
    void hide();
    void setPaused(bool paused);
};   // BlackHoleRing

#endif
#endif
