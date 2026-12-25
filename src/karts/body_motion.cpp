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

#include "karts/body_motion.hpp"

#include "karts/abstract_kart.hpp"
#include "karts/kart_model.hpp"
#include "karts/kart_properties.hpp"
#include "relativity/relativity_math.hpp"
#include "utils/constants.hpp"
#include "utils/vec3.hpp"

#include <ISceneNode.h>

#include <algorithm>
#include <cmath>

namespace
{
/** Largest angles in degrees. */
const float MAX_PITCH = 3.5f;
const float MAX_ROLL  = 5.5f;

/** Pitch in degrees when the speed changes by the top speed in a second. */
const float PITCH_PER_ACCELERATION = 5.0f;

/** The body turns around a point at about the height of the axles. */
const float PIVOT_HEIGHT = 0.19f;

/** Angular frequency and damping of the springs: one small overshoot. */
const float SPRING_FREQUENCY = 11.0f;
const float SPRING_DAMPING   = 0.5f;
}   // namespace

// ----------------------------------------------------------------------------
void BodyMotion::Spring::update(float dt, float target)
{
    // Small steps, so that it stays stable at a low frame rate
    const int steps = std::max(1, (int)std::ceil(dt * 120.0f));
    const float step = dt / steps;
    for (int i = 0; i < steps; i++)
    {
        m_rate += step * (SPRING_FREQUENCY * SPRING_FREQUENCY *
            (target - m_angle) -
            2.0f * SPRING_DAMPING * SPRING_FREQUENCY * m_rate);
        m_angle += step * m_rate;
    }
}   // Spring::update

// ----------------------------------------------------------------------------
/** At the start of a race. */
void BodyMotion::reset()
{
    m_pitch = Spring();
    m_roll = Spring();
    m_last_speed = m_acceleration = 0.0f;
    m_has_speed = false;
}   // reset

// ----------------------------------------------------------------------------
float BodyMotion::getReachableSpeed(const AbstractKart* kart)
{
    float speed = kart->getKartProperties()->getEngineMaxSpeed();
    if (Relativity::isEnabled())
    {
        speed = std::min(speed, Relativity::getCurrentCLight(kart) *
            (float)Relativity::getBetaLimit(
                Relativity::getConfiguredMaxBeta(), 0.0, 0.0));
    }
    return std::max(speed, 0.1f);
}   // getReachableSpeed

// ----------------------------------------------------------------------------
/** \param dt Time step size.
 *  \param steer Steering from -1 (left) to 1 (right).
 *  \param lean Angle in radians by which the whole kart leans already. */
void BodyMotion::update(float dt, const AbstractKart* kart, float steer,
                        float lean)
{
    if (dt <= 0.0f)
        return;

    const float speed = kart->getSpeed();
    const float top = getReachableSpeed(kart);
    if (!m_has_speed)
        m_last_speed = speed;
    m_has_speed = true;

    // Rescues and collisions change the speed at once, so limit it
    const float change = std::max(-2.0f, std::min(2.0f,
        (speed - m_last_speed) / (dt * top)));
    m_last_speed = speed;
    m_acceleration += (change - m_acceleration) * std::min(1.0f, dt * 8.0f);

    float pitch = 0.0f, roll = 0.0f;
    if (kart->isOnGround() && !kart->getKartAnimation())
    {
        // A positive pitch lowers the nose
        pitch = -PITCH_PER_ACCELERATION * m_acceleration;
        const float fraction = std::min(1.0f, std::fabs(speed) / top);
        roll = MAX_ROLL * steer * fraction * fraction;
        // At a high speed of light the whole kart leans, that is enough
        roll *= std::max(0.0f, 1.0f - (float)RAD_TO_DEGREE *
                                      std::fabs(lean) / MAX_ROLL);
    }
    m_pitch.update(dt, std::max(-MAX_PITCH, std::min(MAX_PITCH, pitch)));
    m_roll.update(dt, std::max(-MAX_ROLL, std::min(MAX_ROLL, roll)));
}   // update

// ----------------------------------------------------------------------------
/** \param roll Additional roll in radians. */
btQuaternion BodyMotion::getRotation(float roll) const
{
    return btQuaternion(btVector3(1, 0, 0), m_pitch.m_angle * DEGREE_TO_RAD) *
        btQuaternion(btVector3(0, 0, 1),
                     m_roll.m_angle * DEGREE_TO_RAD + roll);
}   // getRotation

// ----------------------------------------------------------------------------
/** How far the kart has to be moved, so that it turns around the pivot. */
btVector3 BodyMotion::getShift() const
{
    const btVector3 pivot(0.0f, PIVOT_HEIGHT, 0.0f);
    return pivot - quatRotate(getRotation(), pivot);
}   // getShift

// ----------------------------------------------------------------------------
/** The wheels are attached to the body. Moves them back to the road.
 *  \param model Its wheels were just updated.
 *  \param roll Roll in radians of the whole kart, including the wheels. */
void BodyMotion::keepWheels(KartModel* model, float roll) const
{
    if (m_pitch.m_angle == 0.0f && m_roll.m_angle == 0.0f)
        return;
    const btQuaternion back = getRotation(roll).inverse();
    const btQuaternion lean(btVector3(0, 0, 1), roll);
    const btVector3 shift = getShift();
    for (unsigned int i = 0; i < 4; i++)
    {
        scene::ISceneNode* wheel = model->getWheelNodes()[i];
        if (!wheel)
            continue;
        const Vec3 position(wheel->getPosition());
        wheel->setPosition(Vec3(quatRotate(back,
            quatRotate(lean, position) - shift)).toIrrVector());
    }
}   // keepWheels
