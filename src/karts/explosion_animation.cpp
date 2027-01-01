//
//  MinkowskiKart - a fun racing game with go-kart
//  Copyright (C) 2012-2015 Joerg Henrichs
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

#include "graphics/material.hpp"
#include "physics/triangle_mesh.hpp"
#include "karts/explosion_animation.hpp"

#include "audio/sfx_manager.hpp"
#include "graphics/camera/camera.hpp"
#include "graphics/stars.hpp"
#include "guiengine/engine.hpp"
#include "items/attachment.hpp"
#include "karts/abstract_kart.hpp"
#include "karts/kart_properties.hpp"
#include "modes/follow_the_leader.hpp"
#include "network/network_string.hpp"
#include "network/protocols/client_lobby.hpp"
#include "race/race_manager.hpp"
#include "tracks/track.hpp"
#include "mini_glm.hpp"

#include "tracks/drive_graph.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

/** An impact from ahead throws a kart back by up to so many steps of this length.
 *  The number of steps is saved in three bits. */
static const int   MAX_LANDING_STEPS = 4;
static const float LANDING_STEP      = 2.0f;

/** A kart that was hit by another kart recovers faster than from an explosion: this
 *  is the part of its explosion duration for each ExplosionAnimation::Impact. */
static const float IMPACT_DURATION[] = { 1.0f, 0.5f, 0.8f };

/** A static create function that does only create an explosion if
 *  the explosion happens to be close enough to affect the kart.
 *  Otherwise, NULL is returned.
 *  \param kart The kart that is exploded.
 *  \param pos The position where the explosion happened.
 *  \param direct_hit If the kart was hit directly.
 *  \param impact If it was hit by another kart, how heavy that is.
 */
ExplosionAnimation *ExplosionAnimation::create(AbstractKart *kart,
                                               const Vec3 &pos,
                                               bool direct_hit,
                                               Impact impact)
{
    // When goal phase is happening karts is made stationary, so no animation
    // will be created
    if (kart->isInvulnerable() || kart->isEliminated() ||
        World::getWorld()->isGoalPhase())
        return NULL;

    float r = kart->getKartProperties()->getExplosionRadius();

    // Ignore explosion that are too far away.
    if(!direct_hit && pos.distance2(kart->getXYZ())>r*r) return NULL;

    if(kart->isShielded())
    {
        kart->decreaseShieldTime();
        return NULL;
    }

    if (RaceManager::get()->isFollowMode())
    {
        FollowTheLeaderRace *ftl_world =
            dynamic_cast<FollowTheLeaderRace*>(World::getWorld());
        if(ftl_world->isLeader(kart->getWorldKartId()))
            ftl_world->leaderHit();
    }

    return new ExplosionAnimation(kart, direct_hit, impact);
}   // create

// ----------------------------------------------------------------------------
/** A static create function that does only create an explosion if
 *  the explosion happens to be close enough to affect the kart.
 *  Otherwise, NULL is returned. */
ExplosionAnimation *ExplosionAnimation::create(AbstractKart *kart)
{
    if (kart->isInvulnerable() || World::getWorld()->isGoalPhase())
        return NULL;
    else if (kart->isShielded())
    {
        kart->decreaseShieldTime();
        return NULL;
    }
    return new ExplosionAnimation(kart, /*direct hit*/true);
}   // create

// ----------------------------------------------------------------------------
ExplosionAnimation::ExplosionAnimation(AbstractKart* kart, bool direct_hit,
                                       Impact impact)
                  : AbstractKartAnimation(kart, "ExplosionAnimation")
{
    m_impact = impact;
    memset(m_reset_trans_compressed, 0, 16);
    Vec3 normal = m_created_transform.getBasis().getColumn(1).normalized();
    // Put the kart back to its own flag base like rescue if direct hit in CTF
    bool reset = RaceManager::get()->getMinorMode() ==
        RaceManager::MINOR_MODE_CAPTURE_THE_FLAG && direct_hit;
    if (reset)
    {
        btTransform prev_trans = m_kart->getTrans();
        World::getWorld()->moveKartAfterRescue(m_kart);
        btTransform reset_trans = m_kart->getTrans();
        m_kart->getBody()->setCenterOfMassTransform(prev_trans);
        m_kart->setTrans(prev_trans);
        MiniGLM::compressbtTransform(reset_trans,
            m_reset_trans_compressed);
        init(direct_hit, normal, reset_trans);
    }
    else
    {
        init(direct_hit, normal,
             btTransform(btQuaternion(0.0f, 0.0f, 0.0f, 1.0f)));
    }

    float t = m_kart->getKartProperties()->getExplosionInvulnerabilityTime();
    m_kart->setInvulnerableTicks(stk_config->time2Ticks(t));
    m_kart->playCustomSFX(SFXManager::CUSTOM_EXPLODE);
    m_kart->getAttachment()->clear();
    // Clear powerups when direct hit in CTF
    if (reset)
        resetPowerUp();
}   // ExplosionAnimation

//-----------------------------------------------------------------------------
ExplosionAnimation::ExplosionAnimation(AbstractKart* kart, BareNetworkString* b)
                  : AbstractKartAnimation(kart, "ExplosionAnimation")
{
    restoreBasicState(b);
    restoreData(b);
}   // RescueAnimation

//-----------------------------------------------------------------------------
void ExplosionAnimation::restoreData(BareNetworkString* b)
{
    const uint8_t flags = b->getUInt8();
    const bool direct_hit = (flags & 1) != 0;
    m_impact = (Impact)std::min((flags >> 5) & 3, (int)IMPACT_HEAVY);
    Vec3 normal = m_created_transform.getBasis().getColumn(1).normalized();
    btTransform reset_transform =
        btTransform(btQuaternion(0.0f, 0.0f, 0.0f, 1.0f));

    if (RaceManager::get()->getMinorMode() ==
        RaceManager::MINOR_MODE_CAPTURE_THE_FLAG && direct_hit)
    {
        m_reset_trans_compressed[0] = b->getInt24();
        m_reset_trans_compressed[1] = b->getInt24();
        m_reset_trans_compressed[2] = b->getInt24();
        m_reset_trans_compressed[3] = b->getUInt32();
        reset_transform =
            MiniGLM::decompressbtTransform(m_reset_trans_compressed);
    }
    init(direct_hit, normal, reset_transform);
    if ((flags & 2) != 0 && m_reset_ticks == -1)
    {
        m_thrown_back   = true;
        m_landing_steps = (flags >> 2) & 7;
        if (m_landing_steps == 0 || !findRoad(m_landing_steps, &m_landing))
            m_landing = m_created_transform.getOrigin();
    }
}   // restoreData

// ----------------------------------------------------------------------------
/** An impact from ahead throws the kart back along the road while it is in the
 *  air. */
void ExplosionAnimation::throwBack()
{
    // It is already on its way to the base
    if (m_reset_ticks != -1)
        return;
    m_thrown_back = true;
    findLanding();
}   // throwBack

// ----------------------------------------------------------------------------
/** Finds the road behind the kart.
 *  \param step How far behind it.
 *  \return False if there is none, or if it is steep or resets karts. */
bool ExplosionAnimation::findRoad(int step, Vec3* road) const
{
    const Vec3 back = Vec3(m_created_transform.getBasis().getColumn(2)) * -1.0f;
    const Vec3 above = Vec3(m_created_transform.getOrigin()) + m_normal +
        back * (LANDING_STEP * step);
    btVector3 hit, normal;
    const Material* material = NULL;
    Track::getCurrentTrack()->getTriangleMesh().castRay(above,
        above - m_normal * 2.5f, &hit, &material, &normal);
    if (!material || normal.dot(m_normal) < 0.8f || material->isDriveReset())
        return false;
    *road = Vec3(hit) + m_normal * 0.05f;
    return true;
}   // findRoad

// ----------------------------------------------------------------------------
/** Finds a place behind the kart where it can land. It is not thrown through
 *  walls or off the road. */
void ExplosionAnimation::findLanding()
{
    const Vec3 start = m_created_transform.getOrigin();
    const Vec3 back  = Vec3(m_created_transform.getBasis().getColumn(2)) * -1.0f;
    const Vec3 right = m_created_transform.getBasis().getColumn(0);
    const TriangleMesh& mesh = Track::getCurrentTrack()->getTriangleMesh();
    const float half_width  = 0.5f * m_kart->getKartWidth() + 0.1f;
    const float half_length = 0.5f * m_kart->getKartLength();
    const DriveGraph* graph = DriveGraph::get();
    auto is_on_road = [graph](const Vec3& place)
    {
        int sector = Graph::UNKNOWN_SECTOR;
        graph->findRoadSector(place, &sector);
        return sector != Graph::UNKNOWN_SECTOR;
    };
    const bool stay_on_road = graph && is_on_road(start);
    m_landing = start;
    m_landing_steps = 0;
    for (int step = 1; step <= MAX_LANDING_STEPS; step++)
    {
        // Not through a wall, also if it is low or at the side
        const float length = LANDING_STEP * step + half_length;
        for (int i = 0; i < 6; i++)
        {
            const Vec3 from = start + m_normal * (i < 3 ? 1.0f : 0.35f) +
                right * (half_width * (i % 3 - 1));
            btVector3 hit, normal;
            const Material* material = NULL;
            mesh.castRay(from, from + back * length, &hit, &material, &normal);
            // The road can also go up there
            if (material && std::fabs(normal.dot(m_normal)) < 0.8f)
                return;
        }
        Vec3 road;
        if (!findRoad(step, &road) || (stay_on_road && !is_on_road(road)))
            return;
        m_landing = road;
        m_landing_steps = step;
    }
}   // findLanding

// ----------------------------------------------------------------------------
Vec3 ExplosionAnimation::getThrownOffset() const
{
    if (!m_thrown_back)
        return Vec3(0.0f, 0.0f, 0.0f);
    const Vec3 thrown = m_landing - Vec3(m_created_transform.getOrigin());
    const float length2 = thrown.length2();
    if (length2 < 0.01f)
        return Vec3(0.0f, 0.0f, 0.0f);
    // Without the flight upwards
    const Vec3 along = m_kart->getSmoothedXYZ() -
        Vec3(m_created_transform.getOrigin());
    const float f = (along - m_normal * along.dot(m_normal)).dot(thrown) / length2;
    return thrown * std::max(0.0f, std::min(1.0f, f));
}   // getThrownOffset

//-----------------------------------------------------------------------------
ExplosionAnimation::~ExplosionAnimation()
{
    // Only play with physics and camera if the object is getting destroyed
    // because its time is up. If there is still time left when this gets
    // called, it means that the world is getting destroyed so we don't touch
    // these settings.
    if (m_end_ticks != std::numeric_limits<int>::max())
    {
        m_kart->getBody()->setLinearVelocity(btVector3(0,0,0));
        m_kart->getBody()->setAngularVelocity(btVector3(0,0,0));
        // Don't reset spectate camera
        auto cl = LobbyProtocol::get<ClientLobby>();
        if (!GUIEngine::isNoGraphics() && (!cl || !cl->isSpectator()))
        {
            for (unsigned i = 0; i < Camera::getNumCameras(); i++)
            {
                Camera *camera = Camera::getCamera(i);
                if (camera->getType() != Camera::CM_TYPE_END)
                    camera->setMode(Camera::CM_NORMAL);
            }
        }
    }
}   // ~ExplosionAnimation

// ----------------------------------------------------------------------------
void ExplosionAnimation::init(bool direct_hit, const Vec3& normal,
                              const btTransform& reset_trans)
{
    m_direct_hit = direct_hit;
    m_thrown_back = false;
    m_landing_steps = 0;
    m_reset_ticks = -1;
    float timer = m_kart->getKartProperties()->getExplosionDuration();
    m_normal = normal;

    // Non-direct hits will be only affected half as much.
    if (m_impact != IMPACT_NONE)
    {
        timer *= IMPACT_DURATION[m_impact];
    }
    else if (!direct_hit)
    {
        timer *= 0.5f;
    }

    // Put the kart back to its own flag base like rescue if direct hit in CTF
    if (RaceManager::get()->getMinorMode() ==
        RaceManager::MINOR_MODE_CAPTURE_THE_FLAG && direct_hit)
    {
        m_reset_ticks = m_created_ticks +
            stk_config->time2Ticks(timer * 0.8f);
    }
    m_end_ticks = m_created_ticks + stk_config->time2Ticks(timer);

    if (m_reset_ticks != -1)
        m_reset_trans = reset_trans;
    else
        m_reset_trans = btTransform(btQuaternion(0.0f, 0.0f, 0.0f, 1.0f));

    // Half of the overall time is spent in raising, so only use
    // half of the explosion time here.
    // Velocity after t seconds is:
    // v(t) = m_velocity + t*gravity
    // Since v(explosion_time*0.5) = 0, the following forumla computes
    // the right initial velocity for a kart to land back after
    // the specified time.
    m_velocity = 0.5f * timer * Track::getCurrentTrack()->getGravity();

    // From moveable::updatePosition
    Vec3 forw_vec = m_created_transform.getBasis().getColumn(2);
    float heading = atan2f(forw_vec.getX(), forw_vec.getZ());
    Vec3 up = m_created_transform.getBasis().getColumn(1);
    float pitch = atan2(up.getZ(), fabsf(up.getY()));
    float roll = atan2(up.getX(), up.getY());

    m_curr_rotation.setHeading(heading);
    m_curr_rotation.setPitch(pitch);
    m_curr_rotation.setRoll(roll);

    const int max_rotation = direct_hit && m_impact != IMPACT_LIGHT ? 2 : 1;
    // To get rotations in both directions for each axis we determine a
    // number calculated by world created ticks between
    // -(max_rotation-1) and +(max_rotation-1)
    float f = 2.0f * M_PI / timer;
    m_add_rotation.setHeading(
        ((m_created_ticks / 9) % (2 * max_rotation + 1) - max_rotation) * f);
    m_add_rotation.setPitch(
        ((m_created_ticks / 10) % (2 * max_rotation + 1) - max_rotation) * f);
    m_add_rotation.setRoll(
        ((m_created_ticks / 11) % (2 * max_rotation + 1) - max_rotation) * f);
}   // init

// ----------------------------------------------------------------------------
/** Updates the kart animation.
 *  \param ticks Number of time steps - should be 1.
 */
void ExplosionAnimation::update(int ticks)
{
    float dur = stk_config->ticks2Time(
        World::getWorld()->getTicksSinceStart() - m_created_ticks);

    float velocity = m_velocity -
        dur * 0.5f * Track::getCurrentTrack()->getGravity();
    Vec3 start = m_created_transform.getOrigin();
    if (m_thrown_back)
    {
        const float duration = stk_config->ticks2Time(
            m_end_ticks == std::numeric_limits<int>::max() ? 1 :
            std::max(1, m_end_ticks - m_created_ticks));
        const float f = std::min(1.0f, dur / duration);
        start += (m_landing - start) * f;
    }
    Vec3 xyz = start + dur * velocity * m_normal;
    btQuaternion q = m_created_transform.getRotation();

    // Make sure the kart does not end up under the track
    if ((xyz - start).dot(m_normal) < 0.0f)
    {
        xyz = start;
        m_end_ticks = World::getWorld()->getTicksSinceStart();
    }
    else if (getAnimationTimer() != 0.0f)
    {
        Vec3 curr_rotation = m_curr_rotation + dur * m_add_rotation;
        q = btQuaternion(curr_rotation.getHeading(), curr_rotation.getPitch(),
            curr_rotation.getRoll());
    }

    if (m_reset_ticks != -1 &&
        World::getWorld()->getTicksSinceStart() > m_reset_ticks)
    {
        Vec3 reset_xyz;
        const Vec3 reset_up = m_reset_trans.getBasis().getColumn(1);
        reset_xyz = m_reset_trans.getOrigin() + dur * velocity * reset_up;
        if ((reset_xyz - m_reset_trans.getOrigin()).dot(reset_up) < 0.0f)
            reset_xyz = m_reset_trans.getOrigin();
        m_kart->setXYZ(reset_xyz);
        m_kart->setRotation(m_reset_trans.getRotation());
    }
    else
    {
        m_kart->setXYZ(xyz);
        m_kart->setRotation(q);
    }

    AbstractKartAnimation::update(ticks);
}   // update

// ----------------------------------------------------------------------------
void ExplosionAnimation::updateGraphics(float dt)
{
    if (m_kart->getStarsEffect() && !m_kart->getStarsEffect()->isEnabled())
    {
        // Set graphical effects for invulnerable time in updateGraphics
        // to avoid issue with rewind
        float t =
            m_kart->getKartProperties()->getExplosionInvulnerabilityTime();
        m_kart->showStarEffect(t);
    }
    AbstractKartAnimation::updateGraphics(dt);
}   // updateGraphics

// ----------------------------------------------------------------------------
bool ExplosionAnimation::hasResetAlready() const
{
    return m_reset_ticks != -1 &&
        World::getWorld()->getTicksSinceStart() > m_reset_ticks;
}   // update

// ----------------------------------------------------------------------------
void ExplosionAnimation::saveState(BareNetworkString* buffer)
{
    AbstractKartAnimation::saveState(buffer);
    buffer->addUInt8((m_direct_hit ? 1 : 0) | (m_thrown_back ? 2 : 0) |
        (m_landing_steps << 2) | ((int)m_impact << 5));
    if (RaceManager::get()->getMinorMode() ==
        RaceManager::MINOR_MODE_CAPTURE_THE_FLAG && m_direct_hit)
    {
        buffer->addInt24(m_reset_trans_compressed[0])
            .addInt24(m_reset_trans_compressed[1])
            .addInt24(m_reset_trans_compressed[2])
            .addUInt32(m_reset_trans_compressed[3]);
    }
}   // saveState

// ----------------------------------------------------------------------------
void ExplosionAnimation::restoreState(BareNetworkString* buffer)
{
    AbstractKartAnimation::restoreState(buffer);
    restoreData(buffer);
}   // restoreState
