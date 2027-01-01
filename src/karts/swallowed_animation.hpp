//
//  MinkowskiKart - a fun racing game with go-kart
//  Copyright (C) 2007-2015 Joerg Henrichs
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

#ifndef HEADER_SWALLOWED_ANIMATION_HPP
#define HEADER_SWALLOWED_ANIMATION_HPP

#include "karts/abstract_kart_animation.hpp"
#include "utils/cpp2011.hpp"
#include "utils/vec3.hpp"

#include "LinearMath/btTransform.h"

#include <matrix4.h>

/** A kart that fell into a black hole. Until the black hole evaporates, the kart is
 *  neither in the physics nor on the road. What is seen of it depends on the
 *  observer:
 *  - From the outside it never crosses the horizon. Its image gets flat, red and
 *    dark there, and a spinning black hole drags it around.
 *  - The driver notices nothing special at the horizon. The kart falls on together
 *    with all others that are in the same black hole.
 *  In the end all of them are next to each other on the road, at rest.
 *  Everything that matters for the race only depends on what is saved for a rewind.
 *  \ingroup karts
 */
class SwallowedAnimation : public AbstractKartAnimation
{
public:
    /** What the camera of a driver in a black hole sees. */
    struct FallView
    {
        /** Direction to the centre of the shadow, and its angular radius. */
        btVector3 m_direction;
        float     m_angle;
        /** How strong the light from the outside is bent, from 0 to 1. */
        float     m_strength;
        /** By how much the picture is turned around the shadow next to it. */
        float     m_swirl;
        /** Brightness of the Hawking radiation at the end. */
        float     m_flash;
        /** Everything closer than this is in the black hole. */
        float     m_inner_distance;
    };

    /** Position, rotation and size of a kart. */
    struct Pose
    {
        /** The middle of the kart. */
        btVector3    m_position;
        btQuaternion m_rotation;
        btVector3    m_scale;
        /** The frequency of its light when it is seen, compared to before. */
        float        m_colour;
        void blend(const Pose& other, float part);
        irr::core::matrix4 getMatrix() const;
    };

    /** All that is needed to draw a kart at the horizon. Its light can still be on
     *  its way when the kart is free again, so this can be kept. Times are shown
     *  seconds since the kart fell in, see getTimeScale. */
    struct FrozenKart
    {
        btTransform m_start;
        btVector3   m_centre, m_up;
        float       m_radius, m_spin, m_kart_length;
        int         m_slot;
        /** Who threw the black hole. */
        const AbstractKart* m_owner;
        /** World time in seconds. */
        double      m_start_time, m_end_time;
        float       getDraggedAngle(float time) const;
        btVector3   getEntry() const;
        Pose        getPose(const btVector3& eye, float time) const;
        bool        getImage(const btVector3& eye, double emitted,
                             irr::core::matrix4* transform, float* colour) const;
    };

private:
    /** The place, the radius and the spin of the black hole. */
    Vec3        m_centre;
    float       m_radius;
    int8_t      m_spin;

    /** How many karts were in it before. */
    uint8_t     m_slot;

    /** World id of the kart that threw the black hole. */
    uint8_t     m_owner_id;

    /** Where the kart is when it is free again. */
    btTransform m_release_transform;
    int         m_release_transform_compressed[4];

    /** Only for graphics: where the camera was at the start. */
    bool        m_has_view;
    btVector3   m_first_eye;
    btVector3   m_first_direction;
    /** Only for graphics: where the camera is now, and the direction to the front
     *  which is orthogonal to the fall. */
    btVector3   m_eye;

    /** Where the camera stays. */
    btVector3   m_last_eye;
    btVector3   m_forward;

    /** Only for graphics: another kart makes the fall longer. By how much its
     *  progress jumped back then, and when, see getProgress. */
    float       m_progress_jump;
    float       m_jump_time;

    void  setEndTicks(int end_ticks);
    float getProgress(float time, float left) const;
    void  restoreData(BareNetworkString* b);
    void  findRelease(const btVector3& up, const btVector3& forward);
    bool  findRoad(const btVector3& place, const btVector3& middle,
                   const btVector3& up, const btVector3& forward,
                   btTransform* result) const;
    float getTime() const;
    float getTimeLeft() const;
    float getDrawnTime() const;
    float getDrawnTimeLeft() const;
    btVector3 getUp() const;

public:
    SwallowedAnimation(AbstractKart* kart, const Vec3& centre, const Vec3& up,
                       const Vec3& forward, float radius, float spin,
                       int end_ticks, const AbstractKart* owner);
    SwallowedAnimation(AbstractKart* kart, BareNetworkString* buffer);
    virtual ~SwallowedAnimation();
    static SwallowedAnimation* get(const AbstractKart* kart);
    static btVector3 findReleaseDirection(const AbstractKart* first,
                                          const btVector3& up);
    static float  getTimeScale();
    void extend(int end_ticks);
    static double getOutsideTime(const AbstractKart* kart, double time);
    // ------------------------------------------------------------------------
    virtual void update(int ticks) OVERRIDE;
    virtual void saveState(BareNetworkString* buffer) OVERRIDE;
    virtual void restoreState(BareNetworkString* buffer) OVERRIDE;
    // ------------------------------------------------------------------------
    virtual KartAnimationType getAnimationType() const OVERRIDE
                                                      { return KAT_SWALLOWED; }
    // ------------------------------------------------------------------------
    bool isTogetherWith(const SwallowedAnimation* other) const;
    bool isInHoleAt(const btVector3& position) const;
    // ------------------------------------------------------------------------
    /** If updateCamera was called, so that there is a view from the inside. */
    bool hasView() const                                 { return m_has_view; }
    // ------------------------------------------------------------------------
    const Vec3& getCentre() const                          { return m_centre; }
    // ------------------------------------------------------------------------
    void updateCamera(btVector3* eye, btVector3* target, btVector3* up,
                      float* near_value);
    FallView getFallView() const;
    FrozenKart getFrozenKart() const;
    void  getInsideImage(const SwallowedAnimation* observer,
                         irr::core::matrix4* transform, float* colour) const;
};   // SwallowedAnimation

#endif
