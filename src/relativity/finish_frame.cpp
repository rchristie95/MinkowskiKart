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


#include "relativity/finish_frame.hpp"

#include "utils/log.hpp"

#include <cmath>

namespace Relativity
{

namespace
{
double getGamma(const btVector3& v, double c_light)
{
    return 1.0 / std::sqrt(1.0 - (double)v.length2() / (c_light * c_light));
}   // getGamma

// Returns the matrix 1 + a b^T
btMatrix3x3 getDyadic(const btVector3& a, const btVector3& b)
{
    return btMatrix3x3(1.0f + a.x() * b.x(), a.x() * b.y(), a.x() * b.z(),
                       a.y() * b.x(), 1.0f + a.y() * b.y(), a.y() * b.z(),
                       a.z() * b.x(), a.z() * b.y(), 1.0f + a.z() * b.z());
}   // getDyadic
}   // anonymous namespace

// ----------------------------------------------------------------------------
double getFrameTime(const FrameEvent& event, const btVector3& v,
                    double c_light)
{
    return getGamma(v, c_light) * (event.m_time -
        (double)v.dot(event.m_position) / (c_light * c_light));
}   // getFrameTime

// ----------------------------------------------------------------------------
btMatrix3x3 getFrameContraction(const btVector3& v, double c_light,
                                bool expand)
{
    const double speed = v.length();
    if (speed < 1.0e-4)
        return btMatrix3x3::getIdentity();
    const btVector3 direction = v / (float)speed;
    const double gamma = getGamma(v, c_light);
    return getDyadic(direction * (float)((expand ? gamma : 1.0 / gamma) - 1.0),
                     direction);
}   // getFrameContraction

// ----------------------------------------------------------------------------
btMatrix3x3 getSimultaneousShape(const btVector3& u, const btVector3& v,
                                 double c_light)
{
    // A part of the kart at the offset d from its centre at the same time of
    // the track is at x = d + u t. It is simultaneous in the moving frame if
    // t = v.x / c^2, so x = d + u (v.d) / (c^2 - u.v).
    const double c2 = c_light * c_light;
    return getDyadic(u, v / (float)(c2 - (double)u.dot(v))) *
        getFrameContraction(u, c_light);
}   // getSimultaneousShape

// ----------------------------------------------------------------------------
bool findFrameTime(const std::vector<FrameEvent>& path, const btVector3& v,
                   double c_light, double frame_time, size_t* segment,
                   float* fraction)
{
    if (path.size() < 2)
        return false;
    // The recorded positions are not perfectly smooth
    const double TOLERANCE = 0.05;
    bool found = false;
    double after = getFrameTime(path.back(), v, c_light) - frame_time;
    for (size_t i = path.size() - 1; i > 0; i--)
    {
        const double before = getFrameTime(path[i - 1], v, c_light) - frame_time;
        if ((before <= 0.0) != (after <= 0.0))
        {
            if (found)
            {
                if (path[*segment].m_time - path[i - 1].m_time > TOLERANCE)
                    return false;
                after = before;
                continue;
            }
            found = true;
            *segment = i - 1;
            *fraction = (float)(before / (before - after));
        }
        after = before;
    }
    return found;
}   // findFrameTime

// ----------------------------------------------------------------------------
bool isSpacelike(const FrameEvent& a, const FrameEvent& b, double c_light)
{
    const double light = c_light * (b.m_time - a.m_time);
    return (double)(b.m_position - a.m_position).length2() > light * light;
}   // isSpacelike

// ----------------------------------------------------------------------------
bool isOrderReversed(const FrameEvent& a, const FrameEvent& b,
                     const btVector3& v, double c_light)
{
    if (!isSpacelike(a, b, c_light))
        return false;
    const double on_track = b.m_time - a.m_time;
    const double in_frame = getFrameTime(b, v, c_light) -
        getFrameTime(a, v, c_light);
    return on_track * in_frame < 0.0;
}   // isOrderReversed

// ----------------------------------------------------------------------------
void finishFrameUnitTesting()
{
#define MK_CHECK(x) \
    if (!(x)) Log::fatal("FinishFrame", "Unit test failed: %s", #x)

    const double c = 30.0;
    const btVector3 v(0.0f, 0.0f, 24.0f);          // gamma = 5/3
    const auto near = [](double a, double b) { return std::fabs(a - b) < 1e-3; };

    // The clock of the winner is slower by gamma, and the frames agree about
    // the one event at which they were synchronized
    MK_CHECK(near(getFrameTime({ 0.0, btVector3(0, 0, 0) }, v, c), 0.0));
    MK_CHECK(near(getFrameTime({ 1.0, v }, v, c), 0.6));
    // The line stays at its place on the track, for which more time passes
    MK_CHECK(near(getFrameTime({ 0.6, btVector3(0, 0, 0) }, v, c), 1.0));

    // The track is shorter, but not narrower
    const btMatrix3x3 shorter = getFrameContraction(v, c);
    MK_CHECK(near((shorter * btVector3(3, 4, 5)).x(), 3.0));
    MK_CHECK(near((shorter * btVector3(3, 4, 5)).z(), 3.0));
    const btVector3 same = shorter * (getFrameContraction(v, c, true) *
        btVector3(3, 4, 5));
    MK_CHECK(near(same.distance(btVector3(3, 4, 5)), 0.0));

    // The winner has its length at rest in its own frame
    btVector3 kart = shorter * (getSimultaneousShape(v, v, c) *
        btVector3(1, 1, 2));
    MK_CHECK(near(kart.distance(btVector3(1, 1, 2)), 0.0));
    // Something standing on the track is shortened like the track
    kart = shorter * (getSimultaneousShape(btVector3(0, 0, 0), v, c) *
        btVector3(1, 1, 2));
    MK_CHECK(near(kart.distance(btVector3(1, 1, 1.2f)), 0.0));
    // Another kart is shortened for its velocity relative to the winner
    const double u = 15.0;
    const double w = (u - 24.0) / (1.0 - u * 24.0 / (c * c));
    kart = shorter * (getSimultaneousShape(btVector3(0, 0, (float)u), v, c) *
        btVector3(1, 1, 2));
    MK_CHECK(near(kart.z(), 2.0 * std::sqrt(1.0 - w * w / (c * c))));
    MK_CHECK(near(kart.x(), 1.0));

    // A kart 15 m behind the winner with the same speed: it is found at the
    // time of the track that belongs to the time of the winner
    std::vector<FrameEvent> path;
    for (int i = -30; i <= 10; i++)
        path.push_back({ i * 0.1, btVector3(2, 0, -15.0f + 2.4f * i) });
    size_t segment;
    float fraction;
    MK_CHECK(findFrameTime(path, v, c, 0.0, &segment, &fraction));
    const FrameEvent &a = path[segment], &b = path[segment + 1];
    const FrameEvent found = { a.m_time + (b.m_time - a.m_time) * fraction,
        a.m_position.lerp(b.m_position, fraction) };
    MK_CHECK(near(getFrameTime(found, v, c), 0.0));
    // t = v x / c^2 and x = -15 + v t
    MK_CHECK(near(found.m_position.z(), -15.0 / 0.36));
    // In the frame of the winner the gap is longer by gamma: 25 m
    MK_CHECK(near((shorter * found.m_position).z(), -25.0));
    MK_CHECK(!findFrameTime(path, v, c, 5.0, &segment, &fraction));

    // One that is faster than light for a while: 40 m/s from -1 s to 0 s. In the
    // frame of the winner time runs backwards on that part.
    path.clear();
    for (int i = -30; i <= 20; i++)
    {
        const float t = i * 0.1f;
        path.push_back({ t, btVector3(0, 0, t < -1.0f ? 40.0f * -1.0f +
            10.0f * (t + 1.0f) : t < 0.0f ? 40.0f * t : 10.0f * t) });
    }
    MK_CHECK(!findFrameTime(path, v, c, 0.05, &segment, &fraction));
    MK_CHECK(findFrameTime(path, v, c, 1.0, &segment, &fraction));
    MK_CHECK(findFrameTime(path, v, c, -1.0, &segment, &fraction));

    // Karts that cross the line one after the other keep their order in the
    // frame of any kart
    const FrameEvent first = { 0.0, btVector3(-3, 0, 0) };
    const FrameEvent second = { 0.3, btVector3(3, 0, 0) };
    MK_CHECK(!isSpacelike(first, second, c));
    MK_CHECK(!isOrderReversed(first, second, btVector3(29, 0, 0), c));
    // Light can't cross the road in this time. But the order is only different
    // for somebody who moves along the line.
    const FrameEvent close = { 0.05, btVector3(3, 0, 0) };
    MK_CHECK(isSpacelike(first, close, c));
    MK_CHECK(!isOrderReversed(first, close, v, c));
    MK_CHECK(!isOrderReversed(first, close, btVector3(-20, 0, 0), c));
    MK_CHECK(isOrderReversed(first, close, btVector3(20, 0, 0), c));

#undef MK_CHECK
}   // finishFrameUnitTesting

}   // namespace Relativity
