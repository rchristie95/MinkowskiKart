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

#ifndef HEADER_PHOTON_HPP
#define HEADER_PHOTON_HPP

#include <irrString.h>
using namespace irr;

#include "items/flyable.hpp"

#include <memory>
#include <vector>

class AbstractKart;
class PhysicalObject;
class PhotonWave;
class RubberBand;
class XMLNode;

/**
  * \ingroup items
  */
class Photon : public Flyable
{
private:
    /** The rubber band attached to a plunger. */
    RubberBand  *m_rubber_band;

    /** Draws the photon. It outlives the photon as a shower of sparks. */
    mutable std::unique_ptr<PhotonWave> m_wave;

    /** The kart at which the photon was aimed, or NULL. */
    const AbstractKart *m_target;

    /** Ticks to keep the plunger alive while the rubber band is working. */
    int16_t      m_keep_alive;

    /** Where on the road it is, only a hint for the next search. */
    int          m_sector;

    /** Its frequency for the owner, divided by the one for the track. */
    float        m_launch_doppler;

    /** Where it was, so that it can be drawn there for its owner. */
    std::vector<Vec3> m_path;

    /** Its distance from the owner, measured by the owner. */
    float        m_own_distance;

    /** World time at which it was drawn last, or negative. */
    double       m_drawn_time;

    /** If the owner sees it like everybody else does. */
    bool         m_is_seen_late;

    bool m_reverse_mode, m_has_locally_played_sound, m_moved_to_infinity;

    void rememberHit(const AbstractKart *kart);
    void guide(float dt);
    bool getOwnImage(core::vector3df* start, core::vector3df* end);
    static float getFrequencyForKart(const AbstractKart *kart,
                                     const Vec3& direction);
    float getHitDoppler(const AbstractKart *kart) const;
    float getHitStrength(const AbstractKart *kart) const;
    static float getHitStrength(float doppler);
    static float getLightSpeed(const Vec3& position);

public:
                 Photon(AbstractKart *kart);
                ~Photon();
    static  void init(const XMLNode &node, scene::IMesh* missile);
    virtual bool updateAndDelete(int ticks) OVERRIDE;
    virtual void hitTrack () OVERRIDE;
    virtual bool hit      (AbstractKart *kart, PhysicalObject *obj=NULL)
        OVERRIDE;
    // ------------------------------------------------------------------------
    void         updateGraphics(float dt) OVERRIDE;
    // ------------------------------------------------------------------------
    /** Sets the keep-alive value. Setting it to 0 will remove the plunger
     *  at the next update - which is used if the rubber band snaps.
     */
    void setKeepAlive(int16_t ticks)                  { m_keep_alive = ticks; }
    // ------------------------------------------------------------------------
    int16_t getKeepAlive() const                      { return m_keep_alive; }
    // ------------------------------------------------------------------------
    bool isReverseMode() const                        { return m_reverse_mode; }
    // ------------------------------------------------------------------------
    virtual HitEffect *getHitEffect() const OVERRIDE;
    // ------------------------------------------------------------------------
    static float getHitTime(const AbstractKart* from, const AbstractKart* to);
    // ------------------------------------------------------------------------
    /** Returns the Doppler shift with which a kart was last hit, and if the
     *  photon was fired backwards as a flare. */
    static void getLastHit(const AbstractKart *kart, float *doppler,
                           bool *flare);
    // ------------------------------------------------------------------------
    static float getTimeSinceHit(const AbstractKart *kart);
    // ------------------------------------------------------------------------
    virtual BareNetworkString* saveState(std::vector<std::string>* ru)
        OVERRIDE;
    // ------------------------------------------------------------------------
    virtual void restoreState(BareNetworkString *buffer, int count) OVERRIDE;
    // ------------------------------------------------------------------------
    virtual void onFireFlyable() OVERRIDE;
    // ------------------------------------------------------------------------
    virtual void onDeleteFlyable() OVERRIDE;

};   // Photon

#endif
