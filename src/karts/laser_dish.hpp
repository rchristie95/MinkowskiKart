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

#ifndef HEADER_LASER_DISH_HPP
#define HEADER_LASER_DISH_HPP

#ifndef SERVER_ONLY

#include "utils/no_copy.hpp"
#include "utils/vec3.hpp"

class AbstractKart;
namespace irr { namespace scene { class ISceneNode; } }

/** The small battle station that appears above a kart that uses the black hole
 *  powerup. The lasers of its dish focus so much light that it becomes a black
 *  hole, a kugelblitz, and push it to the next kart. This is only a visual effect, see
 *  BlackHole.
 *  \ingroup karts
 */
class LaserDish : public NoCopy
{
private:
    const AbstractKart*     m_kart;
    /** Children of the kart. NULL if they can't be loaded. */
    irr::scene::ISceneNode* m_mast;
    irr::scene::ISceneNode* m_dish;
    /** Children of the dish: from its rim to the point where they meet, and from
     *  there to the black hole. */
    irr::scene::ISceneNode* m_beams;
    irr::scene::ISceneNode* m_beam;
    /** Light of the lasers, NULL if lights are not supported. */
    irr::scene::ISceneNode* m_light;

    /** Time since it was used, or < 0 if it is hidden. */
    float m_time;
    /** Time since the lasers have stopped. */
    float m_off_time;
    /** Length of the mast. */
    float m_height;
    /** Whether everything is hidden by setPaused. */
    bool  m_paused;

    void setVisible(bool visible, bool beams);
public:
         LaserDish(const AbstractKart* kart, bool light);
        ~LaserDish();
    void fire();
    void update(float dt);
    void hide();
    void setPaused(bool paused);
};   // LaserDish

#endif
#endif
