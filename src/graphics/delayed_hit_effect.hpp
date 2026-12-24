//  Minkowski Kart - a relativistic kart racing game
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

#ifndef HEADER_DELAYED_HIT_EFFECT_HPP
#define HEADER_DELAYED_HIT_EFFECT_HPP

#include "config/stk_config.hpp"
#include "graphics/hit_effect.hpp"
#ifndef SERVER_ONLY
#include "graphics/sp/sp_base.hpp"
#endif
#include "modes/world.hpp"
#include "utils/cpp2011.hpp"
#include "utils/vec3.hpp"

#include <functional>
#include <memory>

class AbstractKart;

/** Starts another hit effect when its light arrives at a camera, i.e. when the
 *  image of the projectile or kart is seen at the place where it happened.
 *  \ingroup graphics
 */
class DelayedHitEffect : public HitEffect
{
private:
    const Vec3                  m_position;
    const AbstractKart*         m_owner;
    const double                m_time;
    std::function<HitEffect*()> m_create;
    std::unique_ptr<HitEffect>  m_effect;

public:
    /** \param position Where it happened.
     *  \param owner The kart that it belongs to, or NULL.
     *  \param create Creates the effect. */
    DelayedHitEffect(const Vec3& position, const AbstractKart* owner,
                     const std::function<HitEffect*()>& create)
        : m_position(position), m_owner(owner),
          m_time(stk_config->ticks2Time(
                 World::getWorld()->getTicksSinceStart())),
          m_create(create)
    {
    }   // DelayedHitEffect
    // ------------------------------------------------------------------------
    virtual bool updateAndDelete(int ticks) OVERRIDE
    {
        if (!m_effect)
        {
#ifndef SERVER_ONLY
            if (!SP::isEventSeen(m_position, m_time, m_owner))
                return false;
#endif
            m_effect.reset(m_create());
            if (getLocalPlayerKartHit())
                m_effect->setLocalPlayerKartHit();
        }
        return m_effect->updateAndDelete(ticks);
    }   // updateAndDelete
};   // DelayedHitEffect

#endif
