//
//  MinkowskiKart - a fun racing game with go-kart
//
//  This program is free software; you can redistribute it and/or
//  modify it under the terms of the GNU General Public License
//  as published by the Free Software Foundation; either version 3
//  of the License, or (at your option) any later version.

#ifndef HEADER_SPACETIME_FIELD_HPP
#define HEADER_SPACETIME_FIELD_HPP

#include "LinearMath/btTransform.h"

#include <vector>

class BlackHole;

/** The spacetime of the race, which is the same for all karts, power-ups and
 *  observers. Track time is the global time t. The metric is
 *
 *    ds^2 = -a(x,t)^2 c^2 dt^2 + dx^2
 *
 *  with the speed of light c of the race and the lapse a. Where a < 1, light
 *  is slower for the track and clocks at rest run slower by the same factor,
 *  so that everybody there still measures c. Wormholes are shortcuts between
 *  two places at the same track time. So everything moves forward in track
 *  time, and there are no time machines.
 *
 *  All functions only depend on the state of the race that is saved for a
 *  rewind, so that clients and the server agree.
 */
namespace Spacetime
{
    /** The product of all lapses is never less than this. */
    const float MIN_LAPSE = 0.4f;

    /** A way through a wormhole. */
    struct Shortcut
    {
        /** The centers of both mouths, and their radius. */
        btVector3   m_entry, m_exit;
        float       m_radius;
        /** Turns directions at the entry to those at the exit. */
        btQuaternion m_rotation;
        /** World time in seconds when the wormhole opened. */
        float       m_opened;
    };

    /** The lapse a at a place. \param time World time in seconds. */
    float getLapse(const btVector3& position, float time);
    /** The coordinate speed of light a * c at a place. */
    float getLocalCLight(const btVector3& position, float time);
    /** All ways through wormholes at a time, one for each direction. */
    void  getShortcuts(float time, std::vector<Shortcut>* shortcuts);
    /** If something that moves from one point to another in a physics step
     *  enters a wormhole.
     *  \param[out] change Moves it from the entry to the exit.
     *  \param radius Its size. If it is larger than the mouth, it doesn't get
     *         through and the wormhole closes. */
    bool  entersShortcut(const btVector3& from, const btVector3& to,
                         btTransform* change, float radius = 0.0f);
    /** The lapse for a black hole, which is not slowed down by itself. */
    float getLapseForBlackHole(const btVector3& position, float time,
                               const BlackHole* hole);
    /** Warp bubbles carry the space in them along. The velocity of that space,
     *  or zero outside of all bubbles. So light in a bubble has the velocity
     *
     *    direction * getLocalCLight(position, time) +
     *        getCarrierVelocity(position, time)
     *
     *  At the front wall of a bubble that is faster than light, there is a place
     *  where this is the velocity of the bubble itself. Light from inside waits
     *  there until the bubble is slower than light or ends. Light from outside
     *  can't catch up with such a bubble. */
    btVector3 getCarrierVelocity(const btVector3& position, float time);
    /** Adds two parallel velocities as in special relativity. */
    float addVelocities(float v, float u, float c_light);
    /** The frequency of light for somebody who moves, divided by the one for
     *  the track.
     *  \param beta Velocity in units of the speed of light.
     *  \param direction Where the light goes to (with length 1). */
    float getFrequency(btVector3 beta, const btVector3& direction);
    void  unitTesting();
}   // namespace Spacetime

#endif
