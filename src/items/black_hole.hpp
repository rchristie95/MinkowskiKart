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

/** The lasers of a kart make a small black hole of light, a kugelblitz. Then
  * their light pushes it along the road to the nearest kart, and makes it larger
  * and heavier, until it hits a kart. At its end it evaporates with a flash. It
  * attracts all karts but its own, and light and clocks are slower near it.
  * Everything only depends on what is saved for a rewind.
  * \ingroup items
  */
class BlackHole : public Flyable
{
private:
    /** If the lasers still push it, i.e. it hasn't hit any kart yet. */
    bool m_is_pushed;

    /** If the driver looked back when it was made. */
    bool m_backwards;

    /** For how long the lasers have pushed it. */
    int  m_push_ticks;

    /** Where on the road it is, only a hint for the next search. */
    int  m_sector;

    /** A sound effect for rolling ball. */
    SFXBase     *m_roll_sfx;
    void removeRollSfx();

    static std::vector<BlackHole*>& getAll();
    bool  isInTrack() const;
    float getRemainder() const;
    float getGrowth() const;
    float getRangeScale() const;
    float getMass() const;
    float getOwnLapse(const btVector3& position, float time) const;
    float getCLight(const btVector3& position, float time) const;
    bool  isCharging() const;
    btVector3 limitVelocity(const btVector3& velocity) const;
    void  carry(float dt);
    void  push(float dt);
    void  updateShape();
    bool  canAffect(const AbstractKart* kart) const;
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
    virtual BareNetworkString* saveState(std::vector<std::string>* ru)
                                                                     OVERRIDE;
    // ------------------------------------------------------------------------
    virtual void restoreState(BareNetworkString* buffer, int count) OVERRIDE;
    // ------------------------------------------------------------------------
    /** A cheap check: without any black hole getLapse is always 1. */
    static bool exists();
    static void   getPositions(std::vector<btVector3>* positions);
    static bool   isNearLine(const btVector3& from, const btVector3& to,
                             float earliest);
    static bool   canReach(const AbstractKart* kart,
                           const AbstractKart* ahead, float distance_ahead,
                           const AbstractKart* behind, float distance_behind,
                           bool* backwards);
    static const BlackHole* getPushed(const AbstractKart* kart);
    Vec3          getSeenOffset() const;
    float         getRadius() const;
    // ------------------------------------------------------------------------
    /** The lapse because of all black holes, see Spacetime::getLapse.
     *  \param without This one is ignored, since it doesn't slow itself down. */
    static float getLapse(const btVector3& position, float time,
                          const BlackHole* without = NULL);

};   // BlackHole

#endif
