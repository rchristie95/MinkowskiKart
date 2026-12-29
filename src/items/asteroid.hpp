//
//  MinkowskiKart - a fun racing game with go-kart
//  Copyright (C) 2007-2015 Joerg Henrichs
//
//  Physics improvements and linear intersection algorithm by
//  Copyright (C) 2009-2015 David Mikos.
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

#ifndef HEADER_ASTEROID_HPP
#define HEADER_ASTEROID_HPP

namespace irr
{
    namespace scene { class IMesh; }
}
#include <irrString.h>

#include "items/flyable.hpp"

class XMLNode;
#ifndef SERVER_ONLY
class ParticleEmitter;
#endif

/**
  * \ingroup items
  */
class Asteroid : public Flyable
{
private:
    /** Maximum distance for a missile to be attracted. */
    static float m_st_max_distance_squared;
    static float m_gravity;

    btVector3    m_initial_velocity;

    /** Which kart is targeted by this projectile (NULL if none). */
    Moveable*    m_target;

    /** Applies the asteroid's oversized area stun on landing (see .cpp). */
    void applyBigBlast(const AbstractKart* direct_hit);
    static float getLaunchSpeed(const AbstractKart* kart, bool backwards);
    void limitLaunchSpeed(float c_light);
    void search();
    void open();
    void findExit(const AbstractKart* target);
    void findRandomExit(bool backwards);
    void setExit(const btVector3& landing, const btVector3& up,
                 float fall_time);
    void followTarget();
    btVector3 limitFall(const btVector3& velocity, float max_speed) const;
    void waitInWormhole();
    void updateContact();
    void comeOut();

    /** It comes out of a small wormhole above the road ahead of the target, or
     *  ahead of its owner if there is no target. Until then nobody can see or
     *  hit it. */
    bool         m_is_out;
    /** Where it was fired, and how long after that the wormhole opens, in ticks,
     *  or -1 if this isn't known yet. No signal is faster than light, so this
     *  is when light from the shot arrives at the exit. */
    btVector3    m_start;
    int          m_open_ticks;
    /** Where it comes out, and its velocity and gravity there. */
    btVector3    m_mouth;
    btVector3    m_exit_velocity;
    btVector3    m_exit_gravity;
    /** If the visual effect of the wormhole was already added. */
    bool         m_has_wormhole_effect;

    /** If the plasma tail was already added. */
    bool m_has_trail;

public:
                 Asteroid (AbstractKart *kart);
    virtual     ~Asteroid ();
    static  void init     (const XMLNode &node, scene::IMesh *asteroid_model);
    virtual void updateGraphics(float dt) OVERRIDE;
    virtual bool updateAndDelete(int ticks) OVERRIDE;
    virtual bool hit(AbstractKart* kart, PhysicalObject* obj=NULL) OVERRIDE;
    virtual HitEffect* getHitEffect() const OVERRIDE;
    // ------------------------------------------------------------------------
    virtual void hitTrack () OVERRIDE
    {
        if (!m_has_server_state)
            return;
        hit(NULL);
    }
    // ------------------------------------------------------------------------
    virtual bool isSolid() const OVERRIDE                  { return m_is_out; }
    // ------------------------------------------------------------------------
    /** It is hidden in the wormhole until it comes out. */
    virtual bool isEmittingLight() const OVERRIDE          { return m_is_out; }
    // ------------------------------------------------------------------------
    virtual bool hasGravityInState() const OVERRIDE;
    // ------------------------------------------------------------------------
    /** Kinematic objects are not allowed to have a velocity (assertion in
     *  bullet), so we have to do our own velocity handling here. This
     *  function returns the velocity of this object. */
    virtual const btVector3 &getVelocity() const OVERRIDE
                                                 { return m_initial_velocity; }
    // ------------------------------------------------------------------------
    /** Kinematic objects are not allowed to have a velocity (assertion in
     *  bullet), so we have to do our own velocity handling here. This
     *  function sets the velocity of this object.
     *  \param v Linear velocity of this object.
     */
    virtual void setVelocity(const btVector3& v) OVERRIDE
                                                    { m_initial_velocity = v; }
    // ------------------------------------------------------------------------
    virtual void onFireFlyable() OVERRIDE;
    // ------------------------------------------------------------------------
    static bool canReach(const AbstractKart* from, const AbstractKart* to);
    // ------------------------------------------------------------------------
    virtual BareNetworkString* saveState(std::vector<std::string>* ru)
                                                                     OVERRIDE;
    // ------------------------------------------------------------------------
    virtual void restoreState(BareNetworkString *buffer, int count) OVERRIDE;
};   // Asteroid

#endif
