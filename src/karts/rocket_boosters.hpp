//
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

#ifndef HEADER_ROCKET_BOOSTERS_HPP
#define HEADER_ROCKET_BOOSTERS_HPP

#ifndef SERVER_ONLY

#include "utils/no_copy.hpp"
#include "tracks/terrain_info.hpp"
#include "utils/vec3.hpp"

#include <memory>

class AbstractKart;
class ParticleEmitter;

namespace irr { namespace scene { class ISceneNode; } }

/** The two solid rocket boosters at the sides of a kart that uses the rocket
 *  boost powerup. They burn as long as the boost lasts. The spent boosters
 *  are dropped, fall on the road and stay behind. This is only a visual effect.
 *  \ingroup karts
 */
class RocketBoosters : public NoCopy
{
private:
    enum State { RB_HIDDEN, RB_BURNING, RB_DROPPED };

    /** One booster, 0: right, 1: left. */
    struct Booster
    {
        irr::scene::ISceneNode*          m_node = nullptr;
        /** Child of m_node. */
        irr::scene::ISceneNode*          m_flame_node = nullptr;
        std::unique_ptr<ParticleEmitter> m_flame;
        std::unique_ptr<ParticleEmitter> m_smoke;
        /** Position at the kart. */
        Vec3                             m_position;
        /** Motion in the world of a booster that was dropped. */
        Vec3                             m_xyz;
        Vec3                             m_velocity;
        Vec3                             m_spin;
        btQuaternion                     m_rotation;
        /** The road below a dropped booster. */
        TerrainInfo                      m_terrain;
    };

    Booster m_boosters[2];

    /** Glow of the flames on the road, NULL if lights are not supported. */
    irr::scene::ISceneNode* m_light;

    const AbstractKart* m_kart;

    /** Away from the road when the boosters were dropped. */
    Vec3 m_up;
    /** The dropped boosters are simulated where they are seen, not where they
     *  are now. */
    bool m_as_seen = false;

    /** Orientation of the kart when the boosters were dropped. */
    btMatrix3x3 m_basis;

    State m_state;

    /** Time since the current state began. */
    float m_time;

    /** How long the boosters burn. */
    float m_burn_time;

    /** Whether everything is hidden by setPaused. */
    bool m_paused = false;

    void setBurning(bool burning);
    void setParticlesVisible(bool visible);
    void drop();
    void logState(const char* state) const;
    void updateDropped(float dt);
public:
         RocketBoosters(const AbstractKart* kart, bool light);
        ~RocketBoosters();
    void fire(float duration);
    void update(float dt);
    void hide();
    void setPaused(bool paused);
};   // RocketBoosters

#endif
#endif
