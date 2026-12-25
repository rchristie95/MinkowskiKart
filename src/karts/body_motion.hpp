//  Minkowski Kart - a relativistic racing game based on SuperTuxKart
//  Copyright (C) 2026 Minkowski Kart contributors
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

#ifndef HEADER_BODY_MOTION_HPP
#define HEADER_BODY_MOTION_HPP

#include "LinearMath/btQuaternion.h"
#include "LinearMath/btVector3.h"

class AbstractKart;
class KartModel;

/** Moves the body of a kart on its springs: the nose rises while it gains
 *  speed and dips while it brakes, and the body rolls outwards in a bend. The
 *  wheels stay on the road. This is only graphics, the physics don't see it.
 *  \ingroup karts
 */
class BodyMotion
{
private:
    /** One angle in degrees that follows its target like a damped spring. */
    struct Spring
    {
        float m_angle = 0.0f;
        float m_rate  = 0.0f;
        void  update(float dt, float target);
    };   // struct Spring

    Spring m_pitch;
    Spring m_roll;

    /** Speed at the last update, and the smoothed change of it. */
    float m_last_speed   = 0.0f;
    float m_acceleration = 0.0f;
    bool  m_has_speed    = false;

public:
    void reset();
    void update(float dt, const AbstractKart* kart, float steer, float lean);
    btQuaternion getRotation(float roll = 0.0f) const;
    btVector3    getShift() const;
    void         keepWheels(KartModel* model, float roll) const;
    /** Returns the speed that a kart can reach. A low speed of light keeps it
     *  far below the maximum speed of its engine. */
    static float getReachableSpeed(const AbstractKart* kart);
};   // class BodyMotion

#endif
