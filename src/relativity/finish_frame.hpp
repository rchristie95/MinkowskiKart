//
//  MinkowskiKart - a fun racing game with go-kart
//  Copyright (C) 2026 MinkowskiKart-Team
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


#ifndef HEADER_FINISH_FRAME_HPP
#define HEADER_FINISH_FRAME_HPP

#include "LinearMath/btMatrix3x3.h"
#include "LinearMath/btVector3.h"

#include <vector>

/** The finish of a race in the frame of the player. Everything here compares two
 *  inertial frames: that of the track, and one that moves with a constant
 *  velocity v in it. All positions and times are relative to one event, the
 *  player crossing the line, which has the time and position 0 in both. */
namespace Relativity
{

/** Something that happened at a time and place, measured on the track. */
struct FrameEvent
{
    double    m_time;
    btVector3 m_position;
};   // struct FrameEvent

/** Returns the time of an event in the moving frame:
 *  t' = gamma (t - v.x / c^2). */
double getFrameTime(const FrameEvent& event, const btVector3& v,
                    double c_light);

/** Shortens (or for expand lengthens) offsets along v by the Lorentz factor.
 *  This is how long parts of the track are in the moving frame. */
btMatrix3x3 getFrameContraction(const btVector3& v, double c_light,
                                bool expand = false);

/** The shape of a kart in the moving frame, as places on the track. A kart with
 *  velocity u occupies them at the same time of the moving frame, so not at the
 *  same time of the track. Drawn on the track and then contracted together with
 *  it, the kart has the right length for its velocity in the moving frame. */
btMatrix3x3 getSimultaneousShape(const btVector3& u, const btVector3& v,
                                 double c_light);

/** Finds the event on a path that happens at a time of the moving frame. For a
 *  kart that was faster than light this time can run backwards, so there can be
 *  several such events. Then the kart has no single place, and none is returned.
 *  \param path Events in the order of their time on the track.
 *  \param segment On return the index of the last event before it.
 *  \param fraction On return the part of the way to the next event.
 *  \return False if there is no such event, or more than one. */
bool findFrameTime(const std::vector<FrameEvent>& path, const btVector3& v,
                   double c_light, double frame_time, size_t* segment,
                   float* fraction);

/** If the order of two events depends on the frame because light can't get from
 *  one to the other. */
bool isSpacelike(const FrameEvent& a, const FrameEvent& b, double c_light);

/** If two events happen in the opposite order in the moving frame. */
bool isOrderReversed(const FrameEvent& a, const FrameEvent& b,
                     const btVector3& v, double c_light);

void finishFrameUnitTesting();

}   // namespace Relativity

#endif
