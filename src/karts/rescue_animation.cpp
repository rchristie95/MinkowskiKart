//
//  MinkowskiKart - a fun racing game with go-kart
//  Copyright (C) 2010-2015 Joerg Henrichs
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

#include "karts/rescue_animation.hpp"

#include "audio/sfx_base.hpp"
#include "audio/sfx_manager.hpp"
#include "config/stk_config.hpp"
#include "config/user_config.hpp"
#include "graphics/material.hpp"
#include "graphics/referee.hpp"
#include "items/attachment.hpp"
#include "karts/abstract_kart.hpp"
#include "karts/kart_properties.hpp"
#include "modes/follow_the_leader.hpp"
#include "modes/three_strikes_battle.hpp"
#include "network/network_config.hpp"
#include "network/network_string.hpp"
#include "physics/triangle_mesh.hpp"
#include "tracks/track.hpp"
#include "mini_glm.hpp"

#include <IAnimatedMeshSceneNode.h>

#include <algorithm>
#include <cmath>

RescueAnimation* RescueAnimation::create(AbstractKart* kart,
                                         bool is_auto_rescue)
{
    // When goal phase is happening karts is made stationary, so no animation
    // will be created
    if (World::getWorld()->isGoalPhase())
        return NULL;
    return new RescueAnimation(kart, is_auto_rescue);
}   // create

/** The speed before the rescue is reduced to 1/e in this time (in seconds). */
const float STOP_DURATION = 0.15f;

/** Part of the rescue in which the referee flies to the kart. Then the kart is
 *  carried. */
const float ARRIVAL_FRACTION = 0.22f;

/** Where the referee comes from: to the right, above and ahead of the kart, so
 *  that he flies into the view of the player. */
const float ARRIVAL_RIGHT   = 7.0f;
const float ARRIVAL_UP      = 13.0f;
const float ARRIVAL_FORWARD = 16.0f;

//-----------------------------------------------------------------------------
/** The constructor stores a pointer to the kart this object is animating,
 *  and initialised the timer.
 *  \param kart Pointer to the kart which is animated.
 */
RescueAnimation::RescueAnimation(AbstractKart* kart, bool is_auto_rescue)
               : AbstractKartAnimation(kart, "RescueAnimation")
{
    m_referee = NULL;
    m_helicopter_sound = NULL;
    m_drift = Vec3(0.0f, 0.0f, 0.0f);
    m_graphics_time = 0.0f;
    btTransform prev_trans = kart->getTrans();
    // Get the required final physical transform for network, then reset back
    // to the original transform
    World::getWorld()->moveKartAfterRescue(kart);

    btTransform rescue_transform = kart->getTrans();
    MiniGLM::compressbtTransform(rescue_transform,
        m_rescue_transform_compressed);
    kart->getBody()->setCenterOfMassTransform(prev_trans);
    kart->setTrans(prev_trans);

    // Determine maximum rescue height with up-raycast
    float max_height = m_kart->getKartProperties()->getRescueHeight();
    Vec3 up_vector = m_kart->getTrans().getBasis().getColumn(1);
    float hit_dest = getMaximumHeight(up_vector, Referee::getHeight());

    max_height = std::min(hit_dest, max_height);
    float timer = m_kart->getKartProperties()->getRescueDuration();
    float velocity = max_height / timer;

    init(rescue_transform, velocity);
    startHelicopterSound();
    m_kart->getAttachment()->clear();

    // Add a hit unless it was auto-rescue
    if (RaceManager::get()->isBattleMode() &&
        !is_auto_rescue)
    {
        World::getWorld()->kartHit(m_kart->getWorldKartId());
        if (UserConfigParams::m_arena_ai_stats)
        {
            ThreeStrikesBattle* tsb = dynamic_cast<ThreeStrikesBattle*>
                (World::getWorld());
            if (tsb)
                tsb->increaseRescueCount();
        }
    }

    // Allow FTL mode to apply special action when the leader is rescued
    if (RaceManager::get()->isFollowMode())
    {
        FollowTheLeaderRace *ftl_world =
            dynamic_cast<FollowTheLeaderRace*>(World::getWorld());
        if(ftl_world->isLeader(kart->getWorldKartId()))
            ftl_world->leaderRescued();
    }

    // Clear powerups when rescue in CTF
    if (RaceManager::get()->getMinorMode() ==
        RaceManager::MINOR_MODE_CAPTURE_THE_FLAG)
        resetPowerUp();
}   // RescueAnimation

//-----------------------------------------------------------------------------
RescueAnimation::RescueAnimation(AbstractKart* kart, BareNetworkString* b)
               : AbstractKartAnimation(kart, "RescueAnimation")
{
    m_referee = NULL;
    m_helicopter_sound = NULL;
    m_drift = Vec3(0.0f, 0.0f, 0.0f);
    m_graphics_time = 0.0f;
    restoreBasicState(b);
    restoreData(b);
    startHelicopterSound();
}   // RescueAnimation

//-----------------------------------------------------------------------------
void RescueAnimation::startHelicopterSound()
{
    if (m_helicopter_sound != NULL || SFXManager::get() == NULL)
        return;

    m_helicopter_sound =
        SFXManager::get()->createSoundSource("helicopter_rescue");
    if (m_helicopter_sound != NULL)
        m_helicopter_sound->play(m_kart->getXYZ());
}   // startHelicopterSound

//-----------------------------------------------------------------------------
void RescueAnimation::stopHelicopterSound()
{
    if (m_helicopter_sound == NULL)
        return;

    m_helicopter_sound->stop();
    m_helicopter_sound->deleteSFX();
    m_helicopter_sound = NULL;
}   // stopHelicopterSound

//-----------------------------------------------------------------------------
void RescueAnimation::restoreData(BareNetworkString* b)
{
    m_rescue_transform_compressed[0] = b->getInt24();
    m_rescue_transform_compressed[1] = b->getInt24();
    m_rescue_transform_compressed[2] = b->getInt24();
    m_rescue_transform_compressed[3] = b->getUInt32();
    btTransform rescue_transform =
        MiniGLM::decompressbtTransform(m_rescue_transform_compressed);
    float velocity = b->getFloat();
    init(rescue_transform, velocity);
}   // restoreData

//-----------------------------------------------------------------------------
/* When rescue transform and velocity is known, setting up the rest of data.
 * It is also used for each restoreState to make sure animation end in correct
 * time.
 */
void RescueAnimation::init(const btTransform& rescue_transform,
                           float velocity)
{
    m_rescue_transform = rescue_transform;
    float timer = m_kart->getKartProperties()->getRescueDuration();
    m_end_ticks = m_created_ticks + stk_config->time2Ticks(timer);
    m_rescue_moment = m_created_ticks + stk_config->time2Ticks(timer *
        (ARRIVAL_FRACTION + 0.4f * (1.0f - ARRIVAL_FRACTION)));
    m_velocity = velocity;
    findPath(velocity * timer);

    // The referee arrives from above the road, even if the kart is upside down.
    // The kart may face either way, but the camera is always behind it.
    const btMatrix3x3& basis = m_created_transform.getBasis();
    const btVector3 up = m_rescue_transform.getBasis().getColumn(1);
    btVector3 forward = basis.getColumn(2);
    forward -= up * forward.dot(up);
    if (forward.length2() < 0.01f)
        forward = m_rescue_transform.getBasis().getColumn(2);
    forward.normalize();
    const btVector3 offset = up.cross(forward) * ARRIVAL_RIGHT +
        up * ARRIVAL_UP + forward * ARRIVAL_FORWARD;
    // Multiplied from the left, i.e. with the inverse rotation
    m_arrival_offset = Vec3(offset * basis);
}   // init

//-----------------------------------------------------------------------------
/** The kart is lifted, carried in an arc and lowered onto the road, without any
 *  jump. It always arrives from above the road.
 *  \param height How high the kart is lifted at least.
 */
void RescueAnimation::findPath(float height)
{
    const Vec3 start = Vec3(m_created_transform.getOrigin());
    const Vec3 end   = Vec3(m_rescue_transform.getOrigin());
    const Vec3 start_up = Vec3(m_created_transform.getBasis().getColumn(1));
    const Vec3 right    = Vec3(m_rescue_transform.getBasis().getColumn(0));
    const Vec3 up       = Vec3(m_rescue_transform.getBasis().getColumn(1));
    // The curve only reaches 3/4 of the height of its control points
    const float length = std::max(height / 0.75f,
        std::min(0.6f * (end - start).length(), 25.0f));
    m_path[0] = start;
    m_path[3] = end;
    // A kart below the road is carried around it if this is possible
    const Vec3 directions[] = { start_up, up, up + right * 2.0f,
        up - right * 2.0f, right * 2.0f - up, right * -2.0f - up };
    for (float size : { length, length + 6.0f })
    {
        m_path[2] = end + up * size;
        for (const Vec3& direction : directions)
        {
            m_path[1] = start + direction * size;
            if (isPathFree())
                return;
        }
    }
    m_path[1] = start + start_up * length;
    m_path[2] = end + up * length;
}   // findPath

//-----------------------------------------------------------------------------
/** \param t Between 0 (start) and 1 (end). */
Vec3 RescueAnimation::getPathPosition(float t) const
{
    const float s = 1.0f - t;
    return m_path[0] * (s * s * s) + m_path[1] * (3.0f * s * s * t) +
           m_path[2] * (3.0f * s * t * t) + m_path[3] * (t * t * t);
}   // getPathPosition

//-----------------------------------------------------------------------------
/** Returns true if the road isn't in the way. */
bool RescueAnimation::isPathFree() const
{
    const int STEPS = 12;
    const TriangleMesh& mesh = Track::getCurrentTrack()->getTriangleMesh();
    // The kart stands on the road at the end, and often at the start
    Vec3 previous = getPathPosition(0.5f / STEPS);
    for (int i = 1; i < STEPS; i++)
    {
        const Vec3 next = getPathPosition((i + 0.5f) / STEPS);
        btVector3 hit;
        const Material* material = NULL;
        if (mesh.castRay(previous, next, &hit, &material) && material &&
            !material->isDriveReset())
            return false;
        previous = next;
    }
    return true;
}   // isPathFree

//-----------------------------------------------------------------------------
/** The kart doesn't stop at once. It keeps moving, but not through walls. */
void RescueAnimation::updateDrift(float dt)
{
    // The speed at the start isn't sent to other computers
    if (NetworkConfig::get()->isNetworking())
        return;
    const Vec3 step = Vec3(m_kart->getBody()->getLinearVelocity() * dt);
    const float length = step.length();
    if (length < 0.0001f)
        return;
    // Look ahead, since the kart isn't a point
    const Vec3 from = Vec3(m_created_transform.getOrigin()) + m_drift +
        Vec3(m_created_transform.getBasis().getColumn(1)) * 0.5f;
    const Vec3 to = from + step * ((length + m_kart->getKartLength()) / length);
    btVector3 hit;
    const Material* material = NULL;
    if (Track::getCurrentTrack()->getTriangleMesh().castRay(from, to, &hit,
        &material) && material && !material->isDriveReset())
        return;
    m_drift += step;
}   // updateDrift

//-----------------------------------------------------------------------------
/** This object is automatically destroyed when the timer expires.
 */
RescueAnimation::~RescueAnimation()
{
    stopHelicopterSound();
    m_kart->getBody()->setLinearVelocity(btVector3(0, 0, 0));
    m_kart->getBody()->setAngularVelocity(btVector3(0, 0, 0));
    if (m_referee && m_kart->getNode())
    {
        m_kart->getNode()->removeChild(m_referee->getSceneNode());
        delete m_referee;
    }
}   // ~RescueAnimation

// ----------------------------------------------------------------------------
/** Updates the kart animation.
 *  \param ticks Number of time steps - should be 1.
 */
void RescueAnimation::update(int ticks)
{
    const float progress = std::max(0.0f, std::min(1.0f,
        (float)(World::getWorld()->getTicksSinceStart() - m_created_ticks) /
        (float)std::max(1, m_end_ticks - m_created_ticks)));
    // The kart waits until the referee has arrived. It starts and stops slowly.
    const float carried =
        std::max(0.0f, progress - ARRIVAL_FRACTION) / (1.0f - ARRIVAL_FRACTION);
    const float t = carried * carried * (3.0f - 2.0f * carried);
    updateDrift(stk_config->ticks2Time(ticks));
    m_kart->setXYZ(getPathPosition(t) + m_drift * (1.0f - t));
    m_kart->setRotation(slerpRotation(m_created_transform.getRotation(),
        m_rescue_transform.getRotation(), t));
    // The picture depends on the speed of the kart, which must not change
    // suddenly at the start or the end of the rescue
    btRigidBody* body = m_kart->getBody();
    body->setLinearVelocity(body->getLinearVelocity() *
        std::max(0.0f, 1.0f - stk_config->ticks2Time(ticks) / STOP_DURATION));
    AbstractKartAnimation::update(ticks);
}   // update

// ----------------------------------------------------------------------------
void RescueAnimation::updateGraphics(float dt)
{
    if (m_referee == NULL && m_kart->getNode())
    {
        m_referee = new Referee(*m_kart);
        m_kart->getNode()->addChild(m_referee->getSceneNode());
    }
    // Time steps can be longer than frames, but the referee has to fly smoothly
    const float time = stk_config->ticks2Time(
        World::getWorld()->getTicksSinceStart() - m_created_ticks);
    m_graphics_time += dt;
    if (std::fabs(m_graphics_time - time) > 0.05f)
        m_graphics_time = time;
    const float arrival = ARRIVAL_FRACTION *
        stk_config->ticks2Time(std::max(1, m_end_ticks - m_created_ticks));
    // He is fast at first, and slows down when he reaches the kart
    const float left = std::max(0.0f, 1.0f - m_graphics_time / arrival);
    m_referee->updateRescueVisuals(m_created_ticks,
                                   m_arrival_offset * (left * left));
    if (m_helicopter_sound != NULL)
        m_helicopter_sound->setPosition(m_kart->getSmoothedXYZ());
    AbstractKartAnimation::updateGraphics(dt);
}   // updateGraphics

// ----------------------------------------------------------------------------
float RescueAnimation::getDropOffProgress() const
{
    const int ticks = World::getWorld()->getTicksSinceStart();
    if (ticks <= m_rescue_moment)
        return 0.0f;

    const int drop_ticks = std::max(1, m_end_ticks - m_rescue_moment);
    const float progress = (float)(ticks - m_rescue_moment) /
                           (float)drop_ticks;
    return std::max(0.0f, std::min(progress, 1.0f));
}   // getDropOffProgress

// ----------------------------------------------------------------------------
void RescueAnimation::saveState(BareNetworkString* buffer)
{
    AbstractKartAnimation::saveState(buffer);
    buffer->addInt24(m_rescue_transform_compressed[0])
        .addInt24(m_rescue_transform_compressed[1])
        .addInt24(m_rescue_transform_compressed[2])
        .addUInt32(m_rescue_transform_compressed[3]);
    buffer->addFloat(m_velocity);
}   // saveState

// ----------------------------------------------------------------------------
void RescueAnimation::restoreState(BareNetworkString* buffer)
{
    AbstractKartAnimation::restoreState(buffer);
    restoreData(buffer);
}   // restoreState
