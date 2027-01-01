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

/** The lasers in a ring at the kart make a small black hole of light, a
  * kugelblitz. The ring carries it while a bar swings to choose its spin, and the
  * second press of the fire key throws it. Then it is a heavy ball that is always
  * slower than light. Without spin it is a Schwarzschild black hole. With spin it is
  * a Kerr black hole: its way is curved, and it drags karts and light around itself.
  * It attracts karts, and light and clocks are slower near it. Everything only
  * depends on what is saved for a rewind.
  * \ingroup items
  */
class BlackHole : public Flyable
{
private:
    static float m_st_max_distance;   // maximum distance for a black hole to be attracted
    static float m_st_max_distance_squared;
    static float m_st_force_to_target;

    /** If it was thrown, i.e. the ring doesn't hold it any more. */
    bool m_is_released;

    /** If the driver looked back when the ring appeared. */
    bool m_backwards;

    /** The spin with which it was thrown, from -127 (left) to 127. */
    int8_t m_spin;

    /** The value of m_ticks_since_thrown when the ring released it. */
    int  m_release_ticks;

    /** The value of m_ticks_since_thrown when the first kart fell into it, or -1.
     *  Then it doesn't move any more, and will evaporate soon. */
    int  m_catch_ticks;

    /** Upwards at the place where it stays then. */
    btVector3 m_catch_up;

    /** The direction in which all its karts will look when they are free. */
    btVector3 m_catch_forward;

    /** How long it is in the ring, in seconds on the clock of the driver. */
    float m_ring_time;

    /** Only for graphics: by how much its disk was turned. */
    float m_disk_phase;

    /** If the sound effect is played. */
    bool m_is_rolling;

    /** A sound effect for rolling ball. */
    SFXBase     *m_roll_sfx;
    void removeRollSfx();

    static std::vector<BlackHole*>& getAll();
    bool  isInTrack() const;
    float getAge() const;
    /** How many karts fell into it. */
    uint8_t m_num_catches;

    float getLifeTime() const;
    float getEvaporationTime() const;
    float getRemainder() const;
    void  setLifespan();
    bool  swallow(AbstractKart* kart);
    btVector3 getUp() const;
    float getMass() const;
    float getOwnLapse(const btVector3& position, float time) const;
    float getCLight(const btVector3& position, float time) const;
    float getCurve() const;
    btVector3 limitVelocity(const btVector3& velocity) const;
    bool  holdInRing(float dt);
    void  carry(float dt);
    void  launch();
    void  limitSpeed(int ticks);
    void  updateShape();
    void  updatePhase();
    bool  canAffect(const AbstractKart* kart) const;
    bool  isSafeOwner(const AbstractKart* kart) const;
    void  curve(float dt);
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
    static BlackHole* getHeld(const AbstractKart* kart);
    static BlackHole* getLastThrown(const AbstractKart* kart, float max_age);
    static bool   getSpinBar(const AbstractKart* kart, float* position,
                             float* middle, bool* chosen);
    static Vec3   getRingCentre(float length, bool backwards);
    void          release();
    bool          isReady() const;
    bool          isAimed() const;
    float         getSwings() const;
    float         getSpin() const;
    // ------------------------------------------------------------------------
    /** Other projectiles can't meet it in the ring. If karts are in it, it has to
     *  stay until they are free. */
    virtual bool  isSolid() const OVERRIDE
                              { return m_is_released && m_catch_ticks < 0; }
    // ------------------------------------------------------------------------
    bool          isBackwards() const { return m_backwards; }
    // ------------------------------------------------------------------------
    float         getDiskPhase() const { return m_disk_phase; }
    // ------------------------------------------------------------------------
    Vec3          getSeenOffset() const;
    float         getRadius() const;
    // ------------------------------------------------------------------------
    /** The lapse because of all black holes, see Spacetime::getLapse.
     *  \param without This one is ignored, since it doesn't slow itself down. */
    static float getLapse(const btVector3& position, float time,
                          const BlackHole* without = NULL);

};   // BlackHole

#endif
