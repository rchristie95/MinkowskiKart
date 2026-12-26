//
//  MinkowskiKart - a fun racing game with go-kart
//  Copyright (C) 2007-2015 Joerg Henrichs, Marianne Gagnon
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

#ifndef HEADER_BLACK_HOLE_HPP
#define HEADER_BLACK_HOLE_HPP

namespace irr
{
    namespace scene { class IMesh; }
}
#include <irrString.h>
using namespace irr;

#include "items/flyable.hpp"

#include <vector>

class XMLNode;
class SFXBase;

/** A heavy ball that is always slower than light. It attracts karts, and light
  * and clocks are slower near it. Everything only depends on what is saved for
  * a rewind: the position and velocity of the hole and the karts, and the age of
  * the hole.
  * \ingroup items
  */
class BlackHole : public Flyable
{
private:
    static float m_st_max_distance;   // maximum distance for a black hole to be attracted
    static float m_st_max_distance_squared;
    static float m_st_force_to_target;

    /** If a black hole has hit something, this flag is set to indicate
     *  if a kart was hit or not. The sound effect is only played if a
     *  kart was hit. */
    bool m_has_hit_kart;

    /** World tick at which this black hole expires (used to drive shrink). */
    int m_expiry_ticks;

    /** A sound effect for rolling ball. */
    SFXBase     *m_roll_sfx;
    void removeRollSfx();

    static std::vector<BlackHole*>& getAll();
    bool  isInTrack() const;
    float getMass() const;
    float getOwnLapse(const btVector3& position, float time) const;
    float getCLight(const btVector3& position, float time) const;
    void  launch(const btVector3& gravity, float y_offset);
    void  limitSpeed(int ticks);
    bool  canAffect(const AbstractKart* kart) const;
    bool  isSafeOwner(const AbstractKart* kart) const;
    void  steer(float dt);
    void  keepMomentum(float dt);
    void  attractKarts(float dt);

public:
             BlackHole(AbstractKart* kart);
    virtual ~BlackHole();
    static  void init(const XMLNode &node, scene::IMesh *black_hole);
    virtual bool updateAndDelete(int ticks) OVERRIDE;
    virtual void updateGraphics(float dt) OVERRIDE;
    virtual bool hit(AbstractKart* kart, PhysicalObject* obj=NULL) OVERRIDE;
    virtual HitEffect *getHitEffect() const OVERRIDE;
    // ------------------------------------------------------------------------
    virtual void onFireFlyable() OVERRIDE;
    // ------------------------------------------------------------------------
    /** A cheap check: without any black hole getLapse is always 1. */
    static bool exists();
    static bool   isNearLine(const btVector3& from, const btVector3& to,
                             float earliest);
    static bool canCatchUp(const AbstractKart* from, const AbstractKart* to);
    // ------------------------------------------------------------------------
    /** The lapse because of all black holes, see Spacetime::getLapse.
     *  \param without This one is ignored, since it doesn't slow itself down. */
    static float getLapse(const btVector3& position, float time,
                          const BlackHole* without = NULL);

};   // BlackHole

#endif
