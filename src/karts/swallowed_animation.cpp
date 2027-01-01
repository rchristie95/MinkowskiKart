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

#include "karts/swallowed_animation.hpp"

#include "audio/sfx_manager.hpp"
#include "config/stk_config.hpp"
#include "graphics/camera/camera.hpp"
#include "graphics/material.hpp"
#include "guiengine/engine.hpp"
#include "items/attachment.hpp"
#include "items/flyable.hpp"
#include "karts/abstract_kart.hpp"
#include "modes/linear_world.hpp"
#include "network/network_string.hpp"
#include "network/smooth_network_body.hpp"
#include "physics/triangle_mesh.hpp"
#include "relativity/relativity_math.hpp"
#include "tracks/graph.hpp"
#include "tracks/track.hpp"
#include "tracks/track_object_manager.hpp"
#include "tracks/track_sector.hpp"
#include "utils/log.hpp"
#include "mini_glm.hpp"
#include "utils/test_env.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <vector>

namespace
{
// Karts can't be hit for this long after they are free again
const float SAFE_TIME       = 1.5f;
// The free karts stand in rows of this length, with these distances
const int   ROW_LENGTH      = 3;
const float SIDE_DISTANCE   = 2.1f;
const float ROW_DISTANCE    = 3.6f;
const int   NUM_ROWS        = 8;
// Two of them are never closer to each other than this
const float FREE_DISTANCE   = 1.9f;
// From the origin of a kart to its middle
const float MIDDLE_HEIGHT   = 0.4f;

// ---- Seen from the outside ----
// How long it takes until an image doesn't get closer to the horizon any more
const float FREEZE_TIME     = 0.22f;
// How long it takes until it gets red, and the frequency that is left. It should
// be much less, but then nothing could be seen of it.
const float REDSHIFT_TIME   = 0.4f;
const float LAST_COLOUR     = 0.45f;
// The thickness of the frozen image
const float FLATNESS        = 0.12f;
// Light from the back of the horizon is bent, so that all of it can be seen. The
// back is where this part of its real angle is.
const float VISIBLE_PART    = 0.42f;
// Angle per second by which the highest spin drags the images around
const float DRAGGING        = 1.6f;
// Before the end the images look normal again
const float RETURN_TIME     = 0.8f;

// ---- Seen from the inside ----
// Everything in the black hole is drawn close to the camera and small, which looks
// the same. So the road never gets between the karts and the camera.
const float INSIDE_SCALE    = 0.12f;
const float INSIDE_DISTANCE = 14.0f;
// Time until the driver is in the black hole
const float FALL_TIME       = 1.0f;
// How far the camera rises to see something of the track around
const float VIEW_HEIGHT     = 8.0f;
// For the driver, the clock of the track gets faster by this exponent per second. It
// shows about an hour more at the end.
const float OUTSIDE_GROWTH  = 1.8f;
// If other karts make the fall longer, the clock keeps its rate after this time
const float GROWTH_TIME     = 4.0f;
// How long the view needs to change to a longer fall
const float EXTEND_TIME     = 0.8f;

// ----------------------------------------------------------------------------
float smoothStep(float x)
{
    x = std::max(0.0f, std::min(1.0f, x));
    return x * x * (3.0f - 2.0f * x);
}   // smoothStep

// ----------------------------------------------------------------------------
btVector3 normalizedOr(const btVector3& v, const btVector3& other)
{
    const float length = v.length();
    return length > 0.001f ? v / length : other;
}   // normalizedOr

// ----------------------------------------------------------------------------
/** Any direction that is orthogonal to v. */
btVector3 getOrthogonal(const btVector3& v)
{
    const btVector3 axis = std::fabs(v.x()) < 0.7f ?
        btVector3(1.0f, 0.0f, 0.0f) : btVector3(0.0f, 1.0f, 0.0f);
    return v.cross(axis).normalized();
}   // getOrthogonal

// ----------------------------------------------------------------------------
/** The part of v that is orthogonal to up, as a direction. */
btVector3 getLevel(const btVector3& v, const btVector3& up)
{
    return normalizedOr(v - up * up.dot(v), getOrthogonal(up));
}   // getLevel

}   // namespace

// ----------------------------------------------------------------------------
/** The kart falls into a black hole. The caller has to check if it can.
 *  \param centre, up, radius, spin Of the black hole.
 *  \param forward The direction for its karts, see findReleaseDirection.
 *  \param end_ticks World time at which nothing is left of the black hole.
 *  \param owner Who threw it. */
SwallowedAnimation::SwallowedAnimation(AbstractKart* kart, const Vec3& centre,
                                       const Vec3& up, const Vec3& forward,
                                       float radius, float spin, int end_ticks,
                                       const AbstractKart* owner)
                  : AbstractKartAnimation(kart, "SwallowedAnimation")
{
    m_centre    = centre;
    m_radius    = radius;
    m_spin      = (int8_t)std::floor(spin * 127.0f + 0.5f);
    m_slot      = 0;
    m_owner_id  = (uint8_t)owner->getWorldKartId();
    m_has_view  = false;
    m_progress_jump = 0.0f;
    m_jump_time = 0.0f;
    m_end_ticks = end_ticks;
    const World* world = World::getWorld();
    for (unsigned int i = 0; i < world->getNumKarts(); i++)
    {
        const SwallowedAnimation* other = get(world->getKart(i));
        if (other && other != this && isTogetherWith(other))
            m_slot = std::max<uint8_t>(m_slot, other->m_slot + 1);
    }

    const btVector3 y = normalizedOr(up, btVector3(0.0f, 1.0f, 0.0f));
    findRelease(y, getLevel(forward, y));
    // The same rounding for everybody in the network
    MiniGLM::compressbtTransform(m_release_transform,
                                 m_release_transform_compressed);

    m_kart->setInvulnerableTicks(stk_config->time2Ticks(
        getTimeLeft() / getTimeScale() + SAFE_TIME));
    m_kart->playCustomSFX(SFXManager::CUSTOM_EXPLODE);
    m_kart->getAttachment()->clear();
    m_kart->getBody()->setLinearVelocity(btVector3(0.0f, 0.0f, 0.0f));
    m_kart->getBody()->setAngularVelocity(btVector3(0.0f, 0.0f, 0.0f));
}   // SwallowedAnimation

// ----------------------------------------------------------------------------
SwallowedAnimation::SwallowedAnimation(AbstractKart* kart, BareNetworkString* b)
                  : AbstractKartAnimation(kart, "SwallowedAnimation")
{
    m_has_view = false;
    m_progress_jump = 0.0f;
    m_jump_time = 0.0f;
    restoreBasicState(b);
    restoreData(b);
    m_kart->getBody()->setLinearVelocity(btVector3(0.0f, 0.0f, 0.0f));
    m_kart->getBody()->setAngularVelocity(btVector3(0.0f, 0.0f, 0.0f));
}   // SwallowedAnimation

// ----------------------------------------------------------------------------
SwallowedAnimation::~SwallowedAnimation()
{
    // Otherwise the world is being deleted
    if (m_end_ticks != std::numeric_limits<int>::max())
    {
        // Forces add up while the body isn't in the physics
        m_kart->getBody()->clearForces();
        m_kart->getBody()->setLinearVelocity(btVector3(0.0f, 0.0f, 0.0f));
        m_kart->getBody()->setAngularVelocity(btVector3(0.0f, 0.0f, 0.0f));
    }
}   // ~SwallowedAnimation

// ----------------------------------------------------------------------------
/** The animation of a kart in a black hole, or NULL. */
SwallowedAnimation* SwallowedAnimation::get(const AbstractKart* kart)
{
    return kart && kart->isSwallowed() ? static_cast<SwallowedAnimation*>(
        const_cast<AbstractKart*>(kart)->getKartAnimation()) : NULL;
}   // get

// ----------------------------------------------------------------------------
void SwallowedAnimation::saveState(BareNetworkString* buffer)
{
    AbstractKartAnimation::saveState(buffer);
    buffer->addUInt32(m_end_ticks).addFloat(m_centre.getX())
        .addFloat(m_centre.getY()).addFloat(m_centre.getZ())
        .addFloat(m_radius).addUInt8((uint8_t)m_spin).addUInt8(m_slot)
        .addUInt8(m_owner_id)
        .addInt24(m_release_transform_compressed[0])
        .addInt24(m_release_transform_compressed[1])
        .addInt24(m_release_transform_compressed[2])
        .addUInt32(m_release_transform_compressed[3]);
}   // saveState

// ----------------------------------------------------------------------------
void SwallowedAnimation::restoreData(BareNetworkString* b)
{
    setEndTicks(b->getUInt32());
    const float x = b->getFloat();
    const float y = b->getFloat();
    const float z = b->getFloat();
    m_centre = Vec3(x, y, z);
    m_radius = b->getFloat();
    m_spin   = b->getInt8();
    m_slot   = b->getUInt8();
    m_owner_id = b->getUInt8();
    m_release_transform_compressed[0] = b->getInt24();
    m_release_transform_compressed[1] = b->getInt24();
    m_release_transform_compressed[2] = b->getInt24();
    m_release_transform_compressed[3] = b->getUInt32();
    m_release_transform =
        MiniGLM::decompressbtTransform(m_release_transform_compressed);
}   // restoreData

// ----------------------------------------------------------------------------
void SwallowedAnimation::restoreState(BareNetworkString* buffer)
{
    AbstractKartAnimation::restoreState(buffer);
    restoreData(buffer);
}   // restoreState

// ----------------------------------------------------------------------------
/** The direction of the road for all karts that get out of a black hole.
 *  \param first The first kart that fell into it.
 *  \param up Upwards at the black hole. */
btVector3 SwallowedAnimation::findReleaseDirection(const AbstractKart* first,
                                                   const btVector3& up)
{
    btVector3 forward = first->getTrans().getBasis().getColumn(2);
    LinearWorld* world = dynamic_cast<LinearWorld*>(World::getWorld());
    if (world)
    {
        const int node = world->getTrackSector(first->getWorldKartId())
            ->getCurrentGraphNode();
        if (node != Graph::UNKNOWN_SECTOR)
            forward = world->getRescueTransform(node).getBasis().getColumn(2);
    }
    return getLevel(forward, up);
}   // findReleaseDirection

// ----------------------------------------------------------------------------
/** Finds the closest point of the track or of its objects on a line. */
static bool castRoadRay(const btVector3& from, const btVector3& to,
                        btVector3* hit, const Material** material,
                        btVector3* normal)
{
    const Track* track = Track::getCurrentTrack();
    const bool found = track->getTriangleMesh().castRay(from, to, hit, material,
        normal, /*interpolate_normal*/false);
    TrackObjectManager* objects = track->getTrackObjectManager();
    btVector3 object_hit, object_normal;
    const Material* object_material = NULL;
    if (!objects || !objects->castRay(from, to, &object_hit, &object_material,
        &object_normal, /*interpolate_normal*/false) ||
        (found && object_hit.distance2(from) >= hit->distance2(from)))
        return found;
    *hit      = object_hit;
    *material = object_material;
    *normal   = object_normal;
    return true;
}   // castRoadRay

// ----------------------------------------------------------------------------
/** Finds a place for the kart on the road.
 *  \param place Above the road.
 *  \param middle Above the centre of the black hole. There must be no wall between
 *         both.
 *  \param up, forward The directions for all karts from this black hole.
 *  \param result Set to where the kart stands there.
 *  \return False if there is no road. */
bool SwallowedAnimation::findRoad(const btVector3& place, const btVector3& middle,
                                  const btVector3& up, const btVector3& forward,
                                  btTransform* result) const
{
    btVector3 hit, normal;
    const Material* material = NULL;
    const float distance = (place - middle).length();
    if (distance > 0.1f && castRoadRay(middle, place, &hit, &material, &normal))
        return false;
    if (!castRoadRay(place, place - up * 8.0f, &hit, &material, &normal) ||
        !material || material->isDriveReset())
        return false;
    // Not down from a bridge or up onto something
    btVector3 below, below_normal;
    const Material* below_material = NULL;
    if (!castRoadRay(middle, middle - up * 8.0f, &below, &below_material,
                     &below_normal))
        below = m_centre - up * m_radius;
    if (std::fabs((hit - below).dot(up)) > 0.5f + 0.4f * distance)
        return false;
    const btVector3 y = normalizedOr(normal, up);
    if (y.dot(up) < 0.7f)
        return false;
    const btVector3 z = getLevel(forward, y);
    const btVector3 x = y.cross(z);
    result->setBasis(btMatrix3x3(x.x(), y.x(), z.x(), x.y(), y.y(), z.y(),
                                 x.z(), y.z(), z.z()));
    result->setOrigin(hit + y * (0.5f * m_kart->getKartHeight()));
    return true;
}   // findRoad

// ----------------------------------------------------------------------------
/** Finds a place on the road next to the other karts from the same black hole. The
 *  kart looks along the road there. If there is no free place, it gets back to where
 *  it fell in, but not into another kart. */
void SwallowedAnimation::findRelease(const btVector3& up, const btVector3& forward)
{
    std::vector<btVector3> taken;
    const World* world = World::getWorld();
    for (unsigned int i = 0; i < world->getNumKarts(); i++)
    {
        const SwallowedAnimation* other = get(world->getKart(i));
        if (other && other != this && isTogetherWith(other))
            taken.push_back(other->m_release_transform.getOrigin());
    }
    auto is_free = [&](const btVector3& place)
    {
        for (const btVector3& other : taken)
        {
            if (other.distance2(place) <
                FREE_DISTANCE * FREE_DISTANCE)
                return false;
        }
        return true;
    };

    const btVector3 right = up.cross(forward);
    const btVector3 middle = m_centre + up * 0.3f;
    // The first one in the middle, then to the right, then to the left, and then
    // the next row
    for (int i = 0; i < ROW_LENGTH * NUM_ROWS; i++)
    {
        const int column = i % ROW_LENGTH;
        const float side = (column % 2 == 0 ? -1.0f : 1.0f) * ((column + 1) / 2);
        // The rows are behind each other, then in front of the first one
        const int row = i / ROW_LENGTH;
        const float back = row <= NUM_ROWS / 2 ? (float)row :
                                                 (float)(NUM_ROWS / 2 - row);
        const btVector3 place = middle + right * (side * SIDE_DISTANCE) -
            forward * (back * ROW_DISTANCE);
        btTransform road;
        if (findRoad(place, middle, up, forward, &road) &&
            is_free(road.getOrigin()))
        {
            m_release_transform = road;
            return;
        }
    }

    const btVector3 z = forward, x = up.cross(z);
    m_release_transform.setBasis(btMatrix3x3(x.x(), up.x(), z.x(),
                                             x.y(), up.y(), z.y(),
                                             x.z(), up.z(), z.z()));
    btVector3 place = m_created_transform.getOrigin();
    for (int i = 0; i < 32 && !is_free(place); i++)
        place += up * (0.5f * FREE_DISTANCE);
    m_release_transform.setOrigin(place);
}   // findRelease

// ----------------------------------------------------------------------------
/** How many seconds are shown for each second of the simulation. Offline, the
 *  simulation is played slower for a driver at rest, see
 *  Relativity::getRaceTimeScale. All times here are shown seconds, so nobody has to
 *  wait longer than that. This is the same during a whole race. */
float SwallowedAnimation::getTimeScale()
{
    return std::max(1.0f, (float)Relativity::getRaceTimeScale());
}   // getTimeScale

// ----------------------------------------------------------------------------
/** Since the kart fell in, in shown seconds. */
float SwallowedAnimation::getTime() const
{
    return std::max(0.0f, getTimeScale() * stk_config->ticks2Time(
        World::getWorld()->getTicksSinceStart() - m_created_ticks));
}   // getTime

// ----------------------------------------------------------------------------
float SwallowedAnimation::getTimeLeft() const
{
    return std::max(0.0f, getTimeScale() * stk_config->ticks2Time(
        m_end_ticks - World::getWorld()->getTicksSinceStart()));
}   // getTimeLeft

// ----------------------------------------------------------------------------
/** Another kart fell into the same black hole, which now evaporates later. */
void SwallowedAnimation::extend(int end_ticks)
{
    if (end_ticks <= m_end_ticks)
        return;
    setEndTicks(end_ticks);
    m_kart->setInvulnerableTicks(stk_config->time2Ticks(
        getTimeLeft() / getTimeScale() + SAFE_TIME));
}   // extend

// ----------------------------------------------------------------------------
void SwallowedAnimation::setEndTicks(int end_ticks)
{
    if (!m_has_view || end_ticks == m_end_ticks)
    {
        m_end_ticks = end_ticks;
        return;
    }
    const float time = getTime();
    const float before = getProgress(time, getTimeLeft());
    m_end_ticks = end_ticks;
    m_progress_jump = 0.0f;
    m_progress_jump = before - getProgress(time, getTimeLeft());
    m_jump_time = time;
}   // setEndTicks

// ----------------------------------------------------------------------------
/** The part of the fall that is over, from 0 to 1. It doesn't jump if the fall gets
 *  longer. */
float SwallowedAnimation::getProgress(float time, float left) const
{
    return time / std::max(0.1f, time + left) + m_progress_jump *
        (1.0f - smoothStep((time - m_jump_time) / EXTEND_TIME));
}   // getProgress

// ----------------------------------------------------------------------------
/** The same as getTime, but only for the picture: offline there are fewer steps of
 *  the simulation than pictures, so this also counts the time since the last
 *  step. */
float SwallowedAnimation::getDrawnTime() const
{
    return std::min(getTime() + getTimeLeft(), getTime() +
        getTimeScale() * SmoothNetworkBody::getExtrapolationTime());
}   // getDrawnTime

// ----------------------------------------------------------------------------
float SwallowedAnimation::getDrawnTimeLeft() const
{
    return std::max(0.0f, getTime() + getTimeLeft() - getDrawnTime());
}   // getDrawnTimeLeft

// ----------------------------------------------------------------------------
btVector3 SwallowedAnimation::getUp() const
{
    return m_release_transform.getBasis().getColumn(1);
}   // getUp

// ----------------------------------------------------------------------------
/** The direction from the centre to where the kart fell in. */
btVector3 SwallowedAnimation::FrozenKart::getEntry() const
{
    const btVector3 up = m_up;
    btVector3 entry = m_start.getOrigin() +
        m_start.getBasis().getColumn(1) * MIDDLE_HEIGHT - m_centre;
    // Not into the road
    entry -= up * std::min(0.0f, (float)entry.dot(up));
    return normalizedOr(entry, getLevel(entry, up));
}   // getEntry

// ----------------------------------------------------------------------------
/** By how much space near the horizon was turned around the axis that points up.
 *  A spin to the right is positive, like in BlackHole::curve. */
float SwallowedAnimation::FrozenKart::getDraggedAngle(float time) const
{
    return m_spin * DRAGGING * time;
}   // getDraggedAngle

// ----------------------------------------------------------------------------
SwallowedAnimation::FrozenKart SwallowedAnimation::getFrozenKart() const
{
    FrozenKart kart;
    kart.m_start       = m_created_transform;
    kart.m_centre      = m_centre;
    kart.m_up          = getUp();
    kart.m_radius      = m_radius;
    kart.m_spin        = m_spin / 127.0f;
    kart.m_kart_length = m_kart->getKartLength();
    kart.m_slot        = m_slot;
    kart.m_owner       = m_owner_id < World::getWorld()->getNumKarts() ?
        World::getWorld()->getKart(m_owner_id) : NULL;
    kart.m_start_time  = stk_config->ticks2Time(m_created_ticks);
    kart.m_end_time    = stk_config->ticks2Time(m_end_ticks);
    return kart;
}   // getFrozenKart

// ----------------------------------------------------------------------------
bool SwallowedAnimation::isTogetherWith(const SwallowedAnimation* other) const
{
    return std::abs(m_end_ticks - other->m_end_ticks) <= 2 &&
        isInHoleAt(other->m_centre);
}   // isTogetherWith

// ----------------------------------------------------------------------------
bool SwallowedAnimation::isInHoleAt(const btVector3& position) const
{
    return btVector3(m_centre).distance2(position) < 1.0f;
}   // isInHoleAt

// ----------------------------------------------------------------------------
/** Everybody else has to wait for a kart at the horizon for ever. So for its driver
 *  the clocks of the track run faster and faster. It is only shown, and the race
 *  goes on normally: in the end the right time is shown again.
 *  \param time Of the race.
 *  \return What the driver of this kart sees on a clock of the track. */
double SwallowedAnimation::getOutsideTime(const AbstractKart* kart, double time)
{
    const SwallowedAnimation* swallowed = get(kart);
    if (!swallowed)
        return time;
    // The caller converts it to shown seconds
    const double fall = swallowed->getDrawnTime();
    const double growing = std::min(fall, (double)GROWTH_TIME);
    const double factor = std::exp(OUTSIDE_GROWTH * growing);
    return time + 3.0 / getTimeScale() *
        (factor * (1.0 + OUTSIDE_GROWTH * (fall - growing)) - 1.0);
}   // getOutsideTime

// ----------------------------------------------------------------------------
void SwallowedAnimation::update(int ticks)
{
    const int now = World::getWorld()->getTicksSinceStart();
    // The base class only compares if they are equal
    if (now > m_end_ticks)
        m_end_ticks = now;
    if (now + ticks >= m_end_ticks)
    {
        m_kart->setXYZ(m_release_transform.getOrigin());
        m_kart->setRotation(m_release_transform.getRotation());
        // Once for all karts in it, as they get out at the same time
        if (m_slot == 0 && now == m_end_ticks)
        {
            Flyable::playDelayedSound("black_hole_release", m_centre,
                m_owner_id < World::getWorld()->getNumKarts() ?
                World::getWorld()->getKart(m_owner_id) : NULL);
        }
        // Debug: see Powerup::use
        static const bool log_release = testEnv("MK_GIVE_POWERUP") != NULL;
        if (log_release)
        {
            const Vec3 xyz = m_kart->getXYZ();
            Log::info("SwallowedAnimation", "Kart %d (slot %d) is free at tick %d "
                "after %.2f s at %.2f %.2f %.2f, %.2f from the black hole.",
                m_kart->getWorldKartId(), (int)m_slot, now, getTime(),
                xyz.getX(), xyz.getY(), xyz.getZ(), xyz.distance(m_centre));
        }
    }
    else
    {
        // At the horizon. If there are no relativistic effects, this is also where
        // it is drawn.
        const float part = 1.0f - std::exp(-getTime() / FREEZE_TIME);
        const FrozenKart frozen = getFrozenKart();
        const btVector3 entry = quatRotate(btQuaternion(frozen.m_up,
            frozen.getDraggedAngle(getTime())), frozen.getEntry());
        const btVector3 up = m_created_transform.getBasis().getColumn(1);
        m_kart->setXYZ(m_created_transform.getOrigin().lerp(
            m_centre + entry * m_radius - up * MIDDLE_HEIGHT, part));
        m_kart->setRotation(m_created_transform.getRotation());
    }
    AbstractKartAnimation::update(ticks);
}   // update

// ----------------------------------------------------------------------------
void SwallowedAnimation::Pose::blend(const Pose& other, float part)
{
    m_position = m_position.lerp(other.m_position, part);
    btQuaternion to = other.m_rotation;
    if (m_rotation.dot(to) < 0.0f)
        to = -to;
    m_rotation = m_rotation.slerp(to, part);
    m_scale    = m_scale.lerp(other.m_scale, part);
    m_colour  += (other.m_colour - m_colour) * part;
}   // Pose::blend

// ----------------------------------------------------------------------------
/** The transformation of the scene node of the kart. */
core::matrix4 SwallowedAnimation::Pose::getMatrix() const
{
    const btMatrix3x3 basis = btMatrix3x3(m_rotation).scaled(m_scale);
    const btVector3 origin =
        m_position - basis.getColumn(1) * MIDDLE_HEIGHT;
    core::matrix4 result;
    for (int i = 0; i < 3; i++)
    {
        const btVector3 axis = basis.getColumn(i);
        result[i * 4 + 0] = axis.x();
        result[i * 4 + 1] = axis.y();
        result[i * 4 + 2] = axis.z();
    }
    result.setTranslation(Vec3(origin).toIrrVector());
    return result;
}   // Pose::getMatrix

// ----------------------------------------------------------------------------
/** What is seen from the outside: the kart gets slower and slower and never crosses
 *  the horizon. One of its sides lies flat on the horizon.
 *  \param eye Position of the observer.
 *  \param time Since it fell in, when the light was emitted. */
SwallowedAnimation::Pose SwallowedAnimation::FrozenKart::getPose(
    const btVector3& eye, float time) const
{
    const btVector3 up = m_up;
    const btQuaternion dragged(up, getDraggedAngle(time));
    const btVector3 entry = getEntry();
    const btVector3 now = quatRotate(dragged, entry);

    // Bent light shows the whole horizon at once
    const btVector3 to_eye = normalizedOr(eye - m_centre, up);
    const float cosine =
        std::max(-1.0f, std::min(1.0f, (float)now.dot(to_eye)));
    const float angle = std::acos(cosine) * VISIBLE_PART;
    const btVector3 aside =
        normalizedOr(now - to_eye * cosine, getOrthogonal(to_eye));
    const btVector3 normal =
        to_eye * std::cos(angle) + aside * std::sin(angle);

    Pose first, last;
    const btMatrix3x3 basis = m_start.getBasis();
    first.m_rotation = m_start.getRotation();
    first.m_position = m_start.getOrigin() +
        basis.getColumn(1) * MIDDLE_HEIGHT;
    first.m_scale    = btVector3(1.0f, 1.0f, 1.0f);
    first.m_colour   = 1.0f;

    // The side of the kart that is most parallel to the horizon
    int side = 0;
    for (int i = 1; i < 3; i++)
    {
        if (std::fabs(basis.getColumn(i).dot(entry)) >
            std::fabs(basis.getColumn(side).dot(entry)))
            side = i;
    }
    btVector3 axis = basis.getColumn(side);
    if (axis.dot(entry) < 0.0f)
        axis = -axis;
    last.m_rotation = shortestArcQuat(quatRotate(dragged, axis), normal) *
        dragged * first.m_rotation;
    // The flat images are above each other
    last.m_position = m_centre + normal * (m_radius * (1.05f + 0.03f * m_slot));
    const float size =
        std::min(1.0f, 1.5f * m_radius / m_kart_length);
    last.m_scale = btVector3(size, size, size);
    last.m_scale[side] = FLATNESS;
    last.m_colour = 1.0f;

    first.blend(last, 1.0f - std::exp(-time / FREEZE_TIME));
    const float left =
        (float)(m_end_time - m_start_time) * getTimeScale() - time;
    const float redshift = LAST_COLOUR +
        (1.0f - LAST_COLOUR) * std::exp(-time / REDSHIFT_TIME);
    first.m_colour = redshift + (1.0f - redshift) *
        smoothStep(1.0f - left / RETURN_TIME);
    return first;
}   // FrozenKart::getPose

// ----------------------------------------------------------------------------
/** How the kart is seen by somebody who is not in the same black hole.
 *  \param emitted World time when the light that is seen now was emitted.
 *  \param transform Set to the transformation of its scene node.
 *  \param colour Set to the frequency of its light, compared to the emitted one.
 *  \return False if the kart wasn't in the black hole then. */
bool SwallowedAnimation::FrozenKart::getImage(const btVector3& eye,
                                              double emitted,
                                              core::matrix4* transform,
                                              float* colour) const
{
    if (emitted < m_start_time || emitted >= m_end_time)
        return false;
    const Pose pose =
        getPose(eye, (float)(emitted - m_start_time) * getTimeScale());
    *transform = pose.getMatrix();
    *colour = pose.m_colour;
    return true;
}   // FrozenKart::getImage

// ----------------------------------------------------------------------------
/** How the kart is seen by a driver in the same black hole. Who fell in first is
 *  ahead, which is below, since a black hole is always down. */
void SwallowedAnimation::getInsideImage(const SwallowedAnimation* observer,
                                        core::matrix4* transform,
                                        float* colour) const
{
    const btVector3& eye = observer->m_eye;
    const btVector3& forward = observer->m_forward;
    const btVector3 up = observer->getUp();
    const btVector3 right = up.cross(forward);
    const float time = observer->getDrawnTime();
    const float progress =
        observer->getProgress(time, observer->getDrawnTimeLeft());
    const float later = getTimeScale() * stk_config->ticks2Time(
        m_created_ticks - observer->m_created_ticks);
    const FrozenKart frozen = getFrozenKart();
    const bool is_own = this == observer;

    // The own kart in front of the camera, and the others around it
    btVector3 position = forward * 5.0f - up * 0.5f;
    if (!is_own)
    {
        const float side = (m_slot % 2 == 0 ? -1.0f : 1.0f) *
            (1.9f + 0.5f * (m_slot / 2));
        btVector3 offset = right * side + forward * 1.2f;
        // The spin turns everything around the way down
        offset = quatRotate(btQuaternion(up, 0.35f * frozen.getDraggedAngle(time)),
                            offset);
        const bool is_ahead = m_slot < observer->m_slot;
        const float distance = 1.0f + std::min(1.6f, 0.8f * std::fabs(later));
        // The tide pulls all of them apart
        offset += up * ((is_ahead ? -distance : distance) *
                        (0.7f + 0.6f * progress));
        if (!is_ahead)
            offset += up * (5.0f * std::exp(-getDrawnTime() / 0.45f));
        position += offset;
    }

    // The tide makes it longer and thinner
    const float stretch = 1.0f + 1.3f * progress * progress;
    const float thin = 1.0f / std::sqrt(stretch);
    const float turn = is_own ? 0.0f :
        (m_slot % 2 == 0 ? 1.0f : -1.0f) * (0.5f + 0.35f * time);
    const float pitch = 0.95f * smoothStep(1.4f * progress);
    Pose inside;
    btMatrix3x3 level(right.x(), up.x(), forward.x(),
                      right.y(), up.y(), forward.y(),
                      right.z(), up.z(), forward.z());
    btQuaternion level_rotation;
    level.getRotation(level_rotation);
    // Its front points up, so that the camera sees the driver
    inside.m_rotation = level_rotation *
        btQuaternion(btVector3(0.0f, 1.0f, 0.0f), turn) *
        btQuaternion(btVector3(1.0f, 0.0f, 0.0f), -pitch);
    inside.m_position = eye + position;
    inside.m_scale    = btVector3(thin, thin, stretch);
    inside.m_colour   = is_own ? 1.0f : 0.85f;

    Pose pose = inside;
    if (is_own || later <= 0.0f)
    {
        // Until the observer has crossed the horizon, those ahead are still frozen
        pose = frozen.getPose(eye, getDrawnTime());
        if (is_own)
        {
            pose.m_position = m_created_transform.getOrigin() +
                m_created_transform.getBasis().getColumn(1) * MIDDLE_HEIGHT;
            pose.m_rotation = m_created_transform.getRotation();
            pose.m_scale    = btVector3(1.0f, 1.0f, 1.0f);
            pose.m_colour   = 1.0f;
        }
        pose.blend(inside, smoothStep(time / (0.8f * FALL_TIME)));
    }
    pose.m_position = eye + (pose.m_position - eye) * INSIDE_SCALE;
    pose.m_scale   *= INSIDE_SCALE;
    *transform = pose.getMatrix();
    *colour = pose.m_colour;
}   // getInsideImage

// ----------------------------------------------------------------------------
/** Moves the camera of the driver in the black hole. It looks to the side, so that
 *  the shadow below and the light from above are seen.
 *  \param eye, target, up Of the camera, changed to the new ones.
 *  \param near_value Set to the distance of its near plane. */
void SwallowedAnimation::updateCamera(btVector3* eye, btVector3* target,
                                      btVector3* up, float* near_value)
{
    const btVector3 kart_up = getUp();
    if (!m_has_view)
    {
        m_has_view = true;
        m_first_eye = *eye;
        m_first_direction =
            normalizedOr(*target - *eye, getOrthogonal(kart_up));
        m_forward = getLevel(m_first_direction, kart_up);
        // Not through a ceiling or a wall
        const btVector3 from = m_centre + kart_up * 0.5f;
        btVector3 way = kart_up * (VIEW_HEIGHT - 0.5f) - m_forward * 5.0f;
        btVector3 hit, normal;
        const Material* material = NULL;
        if (castRoadRay(from, from + way * 1.1f, &hit, &material, &normal))
        {
            way *= std::min(1.0f, 0.8f * (float)(hit - from).length() /
                                  (float)way.length());
        }
        m_last_eye = from + way;
    }
    const float part = smoothStep(getDrawnTime() / FALL_TIME);
    m_eye = m_first_eye.lerp(m_last_eye, part);
    const btVector3 direction = normalizedOr(m_first_direction.lerp(
        m_forward - kart_up * 0.06f, part), m_forward);
    *eye = m_eye;
    *target = m_eye + direction * 10.0f;
    *up = kart_up;
    // The karts are closer than usual, see INSIDE_SCALE
    *near_value = 0.1f;
}   // updateCamera

// ----------------------------------------------------------------------------
/** What the driver sees of the black hole and the light from the outside. First the
 *  shadow is where the black hole was. Then it grows and moves down, until it is
 *  nearly half of the sky. */
SwallowedAnimation::FallView SwallowedAnimation::getFallView() const
{
    FallView view;
    const btVector3 up = getUp();
    const btVector3 to_hole = m_centre - m_eye;
    const float distance = std::max(0.1f, (float)to_hole.length());
    const float time = getDrawnTime();
    const float left = getDrawnTimeLeft();
    const float progress = getProgress(time, left);
    const float part = smoothStep(time / FALL_TIME);
    view.m_direction = normalizedOr((to_hole / distance).lerp(-up, part), -up);
    const float first = std::asin(std::min(0.95f, m_radius / distance));
    // It gets to 90 degrees only at the singularity
    const float last = 1.36f + 0.2f * progress;
    view.m_angle    = first + (last - first) * part;
    view.m_strength = part;
    view.m_swirl    = 0.45f * getFrozenKart().getDraggedAngle(time);
    const float flash = std::max(0.0f, 1.0f - left / 0.3f);
    view.m_flash    = flash * flash;
    view.m_inner_distance = INSIDE_SCALE * INSIDE_DISTANCE;
    return view;
}   // getFallView
