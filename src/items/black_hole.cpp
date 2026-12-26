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

#include "items/black_hole.hpp"

#include "audio/sfx_base.hpp"
#include "audio/sfx_manager.hpp"
#include "config/stk_config.hpp"
#include "graphics/delayed_hit_effect.hpp"
#include "graphics/hit_sfx.hpp"
#include "io/file_manager.hpp"
#include "ge_render_info.hpp"
#include "graphics/irr_driver.hpp"
#include "graphics/material.hpp"
#include "graphics/sp/sp_base.hpp"
#include "guiengine/engine.hpp"
#include "io/xml_node.hpp"
#include "karts/abstract_kart.hpp"
#include "karts/kart_properties.hpp"
#include "modes/linear_world.hpp"
#include "modes/world.hpp"
#include "physics/triangle_mesh.hpp"
#include "relativity/relativity_math.hpp"
#include "relativity/spacetime_field.hpp"
#include "tracks/track.hpp"
#include "tracks/track_object_manager.hpp"
#include "utils/stk_process.hpp"

#include <ISceneManager.h>
#include <ISceneNode.h>
#include <IBillboardSceneNode.h>
#include <SColor.h>

#include <algorithm>
#include <cmath>

float BlackHole::m_st_max_distance;   // maximum distance for a black hole to be attracted
float BlackHole::m_st_max_distance_squared;
float BlackHole::m_st_force_to_target;

// Overall scale of the black hole relative to the base model extent, applied
// to both the collision sphere and the visual lens radius so gameplay and
// appearance stay consistent.
static const float BH_VISUAL_SCALE = 1.2f;

// Extra multiplier applied to BOTH the rendered lens/disk radius and the
// collision sphere, so the black hole's gameplay hitbox matches the radius the
// player sees on screen (the lensed event-horizon disk).
static const float BH_LENS_VISUAL_SCALE = 1.35f;

// Remove escaped projectiles once their centre is this far beneath the local
// driveable surface.  This is measured along the current gravity direction so
// it also behaves correctly on tracks with non-standard gravity.
static const float BH_MAX_BELOW_ROAD_DISTANCE = 5.0f;

namespace
{
// The speed of a throw is measured by the thrower, as a part of the speed of
// light. If light is very fast, the strength of the arm is the limit.
const float LAUNCH_BETA          = 0.8f;
const float LAUNCH_MAX_SPEED     = 32.0f;
// Backwards it is thrown hard enough to roll back on the track with this speed
const float LAUNCH_BACK_BETA     = 0.25f;
const float LAUNCH_BACK_SPEED    = 16.0f;
const float LAUNCH_MIN_BACK_BETA = 0.6f;
// The part of the momentum which the kart of the thrower gets
const float RECOIL               = 0.5f;
// Never faster than this part of the local speed of light
const float MAX_BETA             = 0.995f;
// How long it takes to turn towards a kart, or to get back lost momentum
const float STEER_TIME           = 0.15f;
const float MOMENTUM_TIME        = 0.25f;

// G * M. The Schwarzschild radius is 2GM/c^2: 0.5 with the default speed of
// light. The visible radius doesn't depend on it.
const float GRAVITATIONAL_MASS   = 100.0f;
// The attraction fades out between these distances
const float ATTRACTION_FADE      = 10.0f;
const float ATTRACTION_RANGE     = 15.0f;
// The highest acceleration of a kart, so that its engine can win
const float MAX_ATTRACTION       = 16.0f;
// Tyres slip under a sideways force: speed for each unit of acceleration
const float TYRE_SLIP_TIME       = 0.6f;
// It is not much faster than its owner, who needs time to get away from it
const float OWNER_SAFE_TIME      = 4.0f;
// A new hole gets its mass during this time, so that it doesn't hold its owner
const float FORMATION_TIME       = 1.0f;

// ----------------------------------------------------------------------------
/** The time for all functions of Spacetime: it always counts up. */
float getNow()
{
    return stk_config->ticks2Time(
        World::getWorld()->getTicksSinceStart());
}   // getNow

// ----------------------------------------------------------------------------
float smoothStep(float x)
{
    x = std::max(0.0f, std::min(1.0f, x));
    return x * x * (3.0f - 2.0f * x);
}   // smoothStep

// ----------------------------------------------------------------------------
/** 1 near a black hole, and 0 where its influence ends. */
float getFade(float distance)
{
    return 1.0f - smoothStep((distance - ATTRACTION_FADE) /
                             (ATTRACTION_RANGE - ATTRACTION_FADE));
}   // getFade

// ----------------------------------------------------------------------------
/** Free fall: the weight is proportional to the energy, i.e. gamma * m. So the
 *  speed of light is never reached. */
btVector3 getFallAcceleration(const btVector3& gravity,
                              const btVector3& velocity, float c_light)
{
    return gravity - velocity * (gravity.dot(velocity) / (c_light * c_light));
}   // getFallAcceleration

// ----------------------------------------------------------------------------
float getGamma(float speed, float c_light)
{
    const float beta = std::min(speed / c_light, MAX_BETA);
    return 1.0f / std::sqrt(1.0f - beta * beta);
}   // getGamma

// ----------------------------------------------------------------------------
bool findClosestDriveableSurface(const Track* track, const btVector3& from,
                                 const btVector3& direction,
                                 btScalar* closest_distance)
{
    const btVector3 to = from + direction * 10000.0f;
    btScalar distance = BT_LARGE_FLOAT;
    bool found_surface = false;

    Vec3 mesh_hit;
    Vec3 mesh_normal;
    const Material* mesh_material = NULL;
    if (track->getTriangleMesh().castRay(from, to, &mesh_hit,
                                         &mesh_material, &mesh_normal,
                                         /*interpolate_normal*/false))
    {
        distance = (btVector3(mesh_hit) - from).dot(direction);
        found_surface = true;
    }

    TrackObjectManager* object_manager = track->getTrackObjectManager();
    if (object_manager)
    {
        Vec3 object_hit;
        Vec3 object_normal;
        const Material* object_material = NULL;
        if (object_manager->castRay(from, to, &object_hit, &object_material,
                                    &object_normal,
                                    /*interpolate_normal*/false))
        {
            const btScalar object_distance =
                (btVector3(object_hit) - from).dot(direction);
            distance = btMin(distance, object_distance);
            found_surface = true;
        }
    }

    if (found_surface && closest_distance)
        *closest_distance = distance;
    return found_surface;
}

bool isBelowDriveableSurface(const Vec3& position, const btVector3& gravity,
                             float minimum_distance)
{
    const Track* track = Track::getCurrentTrack();
    if (!track)
        return false;

    btVector3 up(0.0f, 1.0f, 0.0f);
    if (gravity.length2() > 0.0001f)
        up = -gravity.normalized();

    const btVector3 from(position);
    // A valid surface along gravity means this projectile belongs to a lower
    // road level, even if another road crosses overhead.
    if (findClosestDriveableSurface(track, from, -up, NULL))
        return false;

    btScalar surface_distance = BT_LARGE_FLOAT;
    return findClosestDriveableSurface(track, from, up, &surface_distance) &&
           surface_distance > minimum_distance;
}
}

// -----------------------------------------------------------------------------
BlackHole::BlackHole(AbstractKart *kart)
        : Flyable(kart, PowerupManager::POWERUP_BLACK_HOLE, 50.0f /* mass */)
{
    m_has_hit_kart = false;
    m_expiry_ticks = 0;
    getAll().push_back(this);
    m_roll_sfx = SFXManager::get()->createSoundSource("bowling_roll");
    fixSFXSplitscreen(m_roll_sfx);
    m_roll_sfx->play();
    m_roll_sfx->setLoop(true);

#ifndef SERVER_ONLY
    // Hide the sphere mesh — the shader event horizon renders the black core.
    if (!GUIEngine::isNoGraphics() && getNode())
        getNode()->setVisible(false);
#endif
}   // BlackHole

// ----------------------------------------------------------------------------
/** Destructor, removes any playing sfx.
 */
BlackHole::~BlackHole()
{
    removeRollSfx();
    std::vector<BlackHole*>& all = getAll();
    all.erase(std::remove(all.begin(), all.end(), this), all.end());
}   // ~BlackHole

// ----------------------------------------------------------------------------
/** All black holes of this process, for a quick test if there are any. */
std::vector<BlackHole*>& BlackHole::getAll()
{
    static std::vector<BlackHole*> all[PT_COUNT];
    return all[STKProcess::getType()];
}   // getAll

// ----------------------------------------------------------------------------
bool BlackHole::exists()
{
    return !getAll().empty();
}   // exists

// ----------------------------------------------------------------------------
/** If a black hole can change the lapse on a line between a time and now. */
bool BlackHole::isNearLine(const btVector3& from, const btVector3& to,
                           float earliest)
{
    const btVector3 line = to - from;
    const float length2 = std::max((float)line.length2(), 1.0e-6f);
    for (const BlackHole* hole : getAll())
    {
        if (!hole->isInTrack())
            continue;
        const btVector3 position =
            hole->m_body->getWorldTransform().getOrigin();
        const float part = std::max(0.0f, std::min(1.0f,
            (float)(position - from).dot(line) / length2));
        const float range = ATTRACTION_RANGE +
            hole->m_body->getLinearVelocity().length() *
            std::max(0.0f, getNow() - earliest);
        if ((from + line * part).distance2(position) < range * range)
            return true;
    }
    return false;
}   // isNearLine

// ----------------------------------------------------------------------------
/** False if the server doesn't know it, or if it was removed. */
bool BlackHole::isInTrack() const
{
    return m_has_server_state && m_body && !hasAnimation();
}   // isInTrack

// ----------------------------------------------------------------------------
/** G * M, which grows from zero after the launch. */
float BlackHole::getMass() const
{
    return GRAVITATIONAL_MASS * smoothStep(
        stk_config->ticks2Time(m_ticks_since_thrown) / FORMATION_TIME);
}   // getMass

// ----------------------------------------------------------------------------
/** The lapse sqrt(1 - rs / r) around this black hole. Before now it is assumed
 *  that it always had its present velocity. */
float BlackHole::getOwnLapse(const btVector3& position, float time) const
{
    if (!isInTrack())
        return 1.0f;
    btVector3 distance = m_body->getWorldTransform().getOrigin() - position;
    const float dt = std::min(0.0f, time - getNow());
    if (dt < 0.0f)
    {
        if (-dt > stk_config->ticks2Time(m_ticks_since_thrown))
            return 1.0f;
        distance += m_body->getLinearVelocity() * dt;
    }
    const float r2 = distance.length2();
    if (r2 >= ATTRACTION_RANGE * ATTRACTION_RANGE)
        return 1.0f;
    const float r = std::sqrt(r2);
    const float c_light = Relativity::getConfiguredNormalCLight();
    const float rs = 2.0f * getMass() / (c_light * c_light) * getFade(r);
    const float min2 = Spacetime::MIN_LAPSE * Spacetime::MIN_LAPSE;
    return rs >= (1.0f - min2) * r ? Spacetime::MIN_LAPSE
                                   : std::sqrt(1.0f - rs / r);
}   // getOwnLapse

// ----------------------------------------------------------------------------
float BlackHole::getLapse(const btVector3& position, float time,
                          const BlackHole* without)
{
    float lapse = 1.0f;
    for (const BlackHole* hole : getAll())
    {
        if (hole != without)
            lapse *= hole->getOwnLapse(position, time);
    }
    return lapse;
}   // getLapse

// ----------------------------------------------------------------------------
/** The speed of light for this black hole. */
float BlackHole::getCLight(const btVector3& position, float time) const
{
    return Spacetime::getLapseForBlackHole(position, time, this) *
           Relativity::getConfiguredNormalCLight();
}   // getCLight

// -----------------------------------------------------------------------------
/** Initialises this object with data from the power.xml file.
 *  \param node XML Node
 *  \param black_hole The black hole mesh
 */
void BlackHole::init(const XMLNode &node, scene::IMesh *black_hole)
{
    Flyable::init(node, black_hole, PowerupManager::POWERUP_BLACK_HOLE);
    m_st_max_distance         = 20.0f;
    m_st_max_distance_squared = 20.0f * 20.0f;
    m_st_force_to_target      = 10.0f;

    node.get("max-distance",    &m_st_max_distance   );
    m_st_max_distance_squared = m_st_max_distance*m_st_max_distance;

    node.get("force-to-target", &m_st_force_to_target);
}   // init

// ----------------------------------------------------------------------------
/** Updates the black hole in each frame. If this function returns true, the
 *  object will be removed by the projectile manager.
 *  \param dt Time step size.
 *  \returns True of this object should be removed.
 */
bool BlackHole::updateAndDelete(int ticks)
{
    const float dt = stk_config->ticks2Time(ticks);
    const bool relativistic = Relativity::isEnabled();
    if (relativistic && isInTrack())
        limitSpeed(ticks);

    bool can_be_deleted = Flyable::updateAndDelete(ticks);
    if (can_be_deleted)
    {
        removeRollSfx();
        return true;
    }

    // Flyable's normal terrain query looks along gravity.  If that found no
    // road below us, look in the opposite direction: a road more than five
    // metres overhead means this projectile escaped through its underside.
    // Requiring the downward query to miss prevents an upper level of a
    // multi-storey track from deleting a projectile on a valid lower road.
    if (!getMaterial() &&
        isBelowDriveableSurface(getXYZ(), m_body->getGravity(),
                                BH_MAX_BELOW_ROAD_DISTANCE))
    {
        removeRollSfx();
        return true;
    }

    const AbstractKart *kart=0;
    Vec3        direction;
    float       minDistSquared;
    if (relativistic)
        steer(dt);
    else
        getClosestKart(&kart, &minDistSquared, &direction);
    if(kart && minDistSquared<m_st_max_distance_squared)   // move black hole towards kart
    {
        // limit angle, so that the black hole does not turn
        // around to hit a kart behind
        if(fabs(m_body->getLinearVelocity().angle(direction)) < 1.3)
        {
            direction*=1/direction.length()*m_st_force_to_target;
            m_body->applyCentralForce(direction);
        }
    }
    
   
    // Black holes lose energy (e.g. when hitting the track), so increase
    // the speed if the ball is too slow, but only if it's not too high (if
    // the ball is too high, it is 'pushed down', which can reduce the
    // speed, which causes the speed to increase, which in turn causes
    // the ball to fly higher and higher.
    //btTransform trans = getTrans();
    float hat = (getXYZ() - getHitPoint()).length();
    if(hat-0.5f*m_extend.getY()<0.01f)
    {
        const Material *material = getMaterial();
        if(!material || material->isDriveReset())
        {
            hit(NULL);
            removeRollSfx();
            return true;
        }
    }
    btVector3 v       = m_body->getLinearVelocity();
    float vlen        = v.length2();
    if (relativistic)
    {
        if (hat <= m_max_height)
            keepMomentum(dt);
    }
    else if (hat<= m_max_height)
    {
        if(vlen<0.8*m_speed*m_speed)
        {   // black hole lost energy (less than 80%), i.e. it's too slow - speed it up:
            if(vlen==0.0f) {
                v = btVector3(.5f, .0, 0.5f);  // avoid 0 div.
            }
            m_body->setLinearVelocity(v*(m_speed/sqrt(vlen)));
        }   // vlen < 0.8*m_speed*m_speed
    }   // hat< m_max_height

    if(vlen<0.1)
    {
        hit(NULL);
        removeRollSfx();
        return true;
    }

    if (relativistic)
    {
        attractKarts(dt);
        // Bullet adds this to the velocity in the next step. Flyable sets the
        // normal gravity again before that.
        m_body->setGravity(getFallAcceleration(m_body->getGravity(),
            m_body->getLinearVelocity(),
            getCLight(getXYZ(), getNow())));
    }

    if (m_roll_sfx && m_roll_sfx->getStatus()==SFXBase::SFX_PLAYING)
    {
        m_roll_sfx->setSpeedPosition(SFXManager::get()->getDopplerFactor(
            getXYZ(), Vec3(getVelocity())), getXYZ());
    }

    return false;
}   // updateAndDelete

// ----------------------------------------------------------------------------
/** Called after each step of the physics, which doesn't know the speed of light.
 *  A collision can have made the black hole too fast. Also, where light is
 *  slower, the black hole keeps its speed relative to that of light. */
void BlackHole::limitSpeed(int ticks)
{
    const float dt = stk_config->ticks2Time(ticks);
    const float now = getNow();
    btTransform t = m_body->getWorldTransform();
    btVector3 v = m_body->getLinearVelocity();
    const btVector3 old_position = getXYZ();
    const float old_c = getCLight(old_position, now - dt);
    const float limit = MAX_BETA * old_c;
    const float speed = v.length();
    if (speed > limit)
        v *= limit / speed;
    // Bullet also moves it out of what it touches, without any velocity
    const btVector3 way = t.getOrigin() - old_position;
    const float distance = way.length();
    if (distance > limit * dt)
    {
        t.setOrigin(old_position + way * (limit * dt / distance));
        m_body->proceedToTransform(t);
        m_motion_state->setWorldTransform(t);
    }
    const float new_c = getCLight(t.getOrigin(), now);
    if (new_c != old_c)
        v *= new_c / old_c;
    m_body->setLinearVelocity(v);
}   // limitSpeed

// ----------------------------------------------------------------------------
/** If a kart has thrown this black hole only a short time ago. */
bool BlackHole::isSafeOwner(const AbstractKart* kart) const
{
    return kart == m_owner && Relativity::isEnabled() &&
        (int)m_ticks_since_thrown < stk_config->time2Ticks(OWNER_SAFE_TIME);
}   // isSafeOwner

// ----------------------------------------------------------------------------
/** If a kart can be hit: not in an animation, invulnerable or in the same team.
 */
bool BlackHole::canAffect(const AbstractKart* kart) const
{
    if (kart->isEliminated() || kart->isGhostKart() ||
        kart->getKartAnimation() || kart->isInvulnerable())
        return false;
    World* world = World::getWorld();
    return kart == m_owner || !world->hasTeam() ||
           world->getKartTeam(kart->getWorldKartId()) !=
           world->getKartTeam(m_owner->getWorldKartId());
}   // canAffect

// ----------------------------------------------------------------------------
/** Turns towards the light of the nearest kart ahead. The force is constant in
 *  the frame in which the black hole is at rest, and orthogonal to its
 *  four-velocity. So the mass doesn't change, and it can't turn quickly when it
 *  is almost as fast as light. */
void BlackHole::steer(float dt)
{
    const btVector3 v = m_body->getLinearVelocity();
    const float speed = v.length();
    if (speed < 0.001f)
        return;
    const btVector3 forward = v / speed;
    const float c_light = getCLight(getXYZ(), getNow());
    btVector3 up = -m_body->getGravity();
    if (up.length2() > 0.0f)
        up.normalize();

    btVector3 across(0.0f, 0.0f, 0.0f);
    float sine = 0.0f, angle = 0.0f;
    float nearest = m_st_max_distance;
    World* world = World::getWorld();
    for (unsigned int i = 0; i < world->getNumKarts(); i++)
    {
        const AbstractKart* kart = world->getKart(i);
        if (kart == m_owner || !canAffect(kart))
            continue;
        const btVector3 delta = kart->getXYZ() - getXYZ();
        const float distance = delta.length();
        if (distance >= nearest)
            continue;
        // Where the kart was when it sent the light that arrives now
        btVector3 seen = Relativity::getEmissionPosition(delta,
            kart->getVelocity(), c_light);
        // Not off the road
        seen -= up * seen.dot(up);
        if (seen.length2() < 0.01f)
            continue;
        seen.normalize();
        const btVector3 kart_across = seen - forward * seen.dot(forward);
        const float kart_sine = kart_across.length();
        const float kart_angle = std::atan2(kart_sine, seen.dot(forward));
        // It does not turn around to hit a kart behind
        if (kart_angle > 1.3f)
            continue;
        nearest = distance;
        across  = kart_across;
        sine    = kart_sine;
        angle   = kart_angle;
    }
    if (sine < 0.001f)
        return;
    // A sideways acceleration is smaller by gamma^2 for the track: once
    // because of the momentum, and once because of the force
    const float gamma = getGamma(speed, c_light);
    const float acceleration = std::min(speed * angle / STEER_TIME,
        m_st_force_to_target / (gamma * gamma));
    btVector3 turned = v + across * (acceleration * dt / sine);
    m_body->setLinearVelocity(turned * (speed / turned.length()));
}   // steer

// ----------------------------------------------------------------------------
/** A black hole loses momentum e.g. when it hits the track. It gets it back, but
 *  never more than it had after the launch. */
void BlackHole::keepMomentum(float dt)
{
    const btVector3 v = m_body->getLinearVelocity();
    const float speed = v.length();
    const float normal_c = Relativity::getConfiguredNormalCLight();
    if (speed < 0.001f)
        return;
    // As parts of the local speed of light. Momentum is gamma * beta.
    const float c_light = getCLight(getXYZ(), getNow());
    const float wanted =
        getGamma(m_speed, normal_c) * m_speed / normal_c;
    const float momentum = getGamma(speed, c_light) * speed / c_light;
    if (momentum >= wanted)
        return;
    const float p = momentum +
        (wanted - momentum) * std::min(1.0f, dt / MOMENTUM_TIME);
    m_body->setLinearVelocity(
        v * (c_light * p / std::sqrt(1.0f + p * p) / speed));
}   // keepMomentum

// ----------------------------------------------------------------------------
/** Karts nearby are attracted with the potential of Paczynski and Wiita, which
 *  is a good approximation for a black hole at rest. The attraction points to
 *  where the hole is now: that is where its field, which is as late as light,
 *  points if the hole doesn't accelerate. */
void BlackHole::attractKarts(float dt)
{
    const float mass = getMass();
    if (mass <= 0.0f)
        return;
    World* world = World::getWorld();
    const float normal_c = Relativity::getConfiguredNormalCLight();
    const float rs = 2.0f * mass / (normal_c * normal_c);
    for (unsigned int i = 0; i < world->getNumKarts(); i++)
    {
        AbstractKart* kart = world->getKart(i);
        // The space in a warp bubble is flat
        if (!canAffect(kart) || kart->isShielded() || isSafeOwner(kart))
            continue;

        btRigidBody* body = kart->getBody();
        btTransform t = body->getWorldTransform();
        btVector3 direction = getXYZ() - t.getOrigin();
        const float r = direction.length();
        if (r >= ATTRACTION_RANGE || r < 0.5f)
            continue;
        direction /= r;
        const float distance = std::max(r - rs, 0.1f);
        float attraction = getFade(r) *
            std::min(MAX_ATTRACTION, mass / (distance * distance));
        // Not into or off the road
        const bool on_ground = kart->isOnGround();
        if (on_ground)
        {
            const btVector3 up = t.getBasis().getColumn(1);
            direction -= up * direction.dot(up);
        }
        const float c_light = Relativity::getPhysicsCLightForKart(kart);
        const btVector3 v = body->getLinearVelocity();
        const btVector3 acceleration =
            getFallAcceleration(direction * attraction, v, c_light);
        body->activate();
        body->applyCentralForce(acceleration / body->getInvMass());
        if (on_ground)
        {
            // The tyres don't let the kart slide sideways, but they slip.
            // Sideways velocities are smaller by gamma for the track, so
            // that this can't exceed the speed of light.
            const btVector3 axle = t.getBasis().getColumn(0);
            const float slip = axle.dot(direction) * attraction *
                TYRE_SLIP_TIME / getGamma(v.length(), c_light);
            t.setOrigin(t.getOrigin() + axle * (slip * dt));
            body->proceedToTransform(t);
        }
    }
}   // attractKarts

// ----------------------------------------------------------------------------
/** Per-rendered-frame update. The screen-space lens/disk is registered here
 *  rather than in updateAndDelete so it follows the image of the node, which
 *  is where the light of the black hole was emitted.
 */
void BlackHole::updateGraphics(float dt)
{
    Flyable::updateGraphics(dt);

#ifndef SERVER_ONLY
    if (GUIEngine::isNoGraphics() || !m_has_server_state || !getNode())
        return;

    // Collapse scale: linearly shrink the lens from 1->0 over the final second.
    const float remaining = stk_config->ticks2Time(
        std::max(0, m_expiry_ticks - World::getWorld()->getTicksSinceStart()));
    const float collapse = remaining < 1.0f ? std::max(0.0f, remaining) : 1.0f;

    // Lift the rendered singularity ~one (physics) radius above the rolling
    // ball so it sits around kart height; the visual radius is the larger
    // BH_LENS_VISUAL_SCALE so the lens/disk read bigger than the hitbox.
    const float phys_r = 0.5f * m_extend.getY() * BH_VISUAL_SCALE * collapse;
    const float vis_r  = phys_r * BH_LENS_VISUAL_SCALE;
    SP::setBlackHoleLens(getNode(),
                         irr::core::vector3df(0.0f, phys_r, 0.0f), vis_r);
#endif
}   // updateGraphics

// -----------------------------------------------------------------------------
/** Callback from the physics in case that a kart or physical object is hit.
 *  The black hole triggers an explosion when hit.
 *  \param kart The kart hit (NULL if no kart was hit).
 *  \param object The object that was hit (NULL if none).
 *  \returns True if there was actually a hit (i.e. not owner, and target is
 *           not immune), false otherwise.
 */
bool BlackHole::hit(AbstractKart* kart, PhysicalObject* obj)
{
    // Kart collisions: detonate damage on the hit kart but keep the black hole
    // alive in place. It continues to roll / lens the scene until its
    // m_max_lifespan (20s) expires, at which point the flyable framework
    // deletes it naturally. Shield still absorbs the hit, but also does not
    // remove the ball.
    if (kart && isSafeOwner(kart))
        return false;
    if (kart && !isOwnerImmunity(kart) && m_has_server_state &&
        !hasAnimation())
    {
        if (kart->isShielded())
        {
            kart->decreaseShieldTime();
            return true;
        }
        if (!kart->getKartAnimation())
        {
            m_has_hit_kart = true;
            // Direct-hit-only explosion; do NOT call Flyable::hit(), since
            // that flag schedules this projectile for deletion next tick.
            explode(kart, obj, /*hit_secondary*/false);
        }
        return true;
    }

    // Non-kart collisions (track geometry, physical objects) fall back to the
    // original behaviour: the ball explodes and is removed.
    bool was_real_hit = Flyable::hit(kart, obj);
    if(was_real_hit)
    {
        m_has_hit_kart = false;
        explode(kart, obj, /*hit_secondary*/false);
    }
    return was_real_hit;
}   // hit

// ----------------------------------------------------------------------------
void BlackHole::removeRollSfx()
{
    if (m_roll_sfx)
    {
        m_roll_sfx->deleteSFX();
        m_roll_sfx = NULL;
    }
}   // removeRollSfx

// ----------------------------------------------------------------------------
/** Returns the hit effect object to use when this objects hits something.
 *  \returns The hit effect object, or NULL if no hit effect should be played.
 */
HitEffect* BlackHole::getHitEffect() const
{
    if (GUIEngine::isNoGraphics())
        return NULL;
    if (m_deleted_once)
        return NULL;
    const Vec3 position = getXYZ();
    const char* sound = m_has_hit_kart ? "strike" : "crash";
    return new DelayedHitEffect(position, m_owner,
        [position, sound]() { return new HitSFX(position, sound); });
}   // getHitEffect

// ----------------------------------------------------------------------------
void BlackHole::onFireFlyable()
{
    Flyable::onFireFlyable();

    m_has_hit_kart = false;
    m_expiry_ticks = World::getWorld()->getTicksSinceStart()
                   + stk_config->time2Ticks(20);
    float y_offset = 0.5f*m_owner->getKartLength() + m_extend.getZ()*0.5f;

    // should not live forever, auto-destruct after 20 seconds
    m_max_lifespan = stk_config->time2Ticks(20);
    // Do not adjust the up velociy depending on height above terrain, since
    // this would disable gravity.
    setAdjustUpVelocity(false);

    if (Relativity::isEnabled())
    {
        launch(-70.0f * m_owner->getNormal(), y_offset);
        return;
    }

    // if the kart is looking backwards, release from the back
    if( m_owner->getControls().getLookBack())
    {
        y_offset   = -y_offset;
        m_speed    = -m_speed*2;
    }
    else
    {
        float min_speed = m_speed*4.0f;
        /* make it go faster when throwing forward
           so the player doesn't catch up with the ball
           and explode by touching it */
        m_speed = m_owner->getSpeed() + m_speed;
        if(m_speed < min_speed) m_speed = min_speed;
    }

    const Vec3& normal = m_owner->getNormal();
    createPhysics(y_offset, btVector3(0.0f, 0.0f, m_speed*2),
                  new btSphereShape(0.5f*m_extend.getY()*BH_VISUAL_SCALE
                                    *BH_LENS_VISUAL_SCALE),
                  0.4f /*restitution*/,
                  -70.0f*normal /*gravity*/,
                  true /*rotates*/);
    // Even if the ball is fired backwards, m_speed must be positive,
    // otherwise the ball can start to vibrate when energy is added.
    m_speed = fabsf(m_speed);
}   // onFireFlyable

// ----------------------------------------------------------------------------
/** If a black hole thrown forwards reaches a kart soon. Both are slower than
 *  light, so it can take very long to catch up with a fast kart. */
bool BlackHole::canCatchUp(const AbstractKart* from, const AbstractKart* to)
{
    if (!Relativity::isEnabled())
        return true;
    const float MAX_TIME = 3.0f;
    const Vec3 direction = to->getXYZ() - from->getXYZ();
    const float distance = direction.length();
    if (distance < 0.1f)
        return true;
    const float c_light = Spacetime::getLocalCLight(from->getXYZ(), getNow());
    const float speed = std::min(MAX_BETA * c_light, Spacetime::addVelocities(
        std::min(from->getSpeed(), MAX_BETA * c_light),
        std::min(LAUNCH_BETA * c_light, LAUNCH_MAX_SPEED), c_light));
    const float closing =
        speed - Vec3(to->getVelocity()).dot(direction / distance);
    return distance < closing * MAX_TIME;
}   // canCatchUp

// ----------------------------------------------------------------------------
/** Throws the black hole. Its speed is the relativistic sum of the speeds of the
 *  kart and of the throw, so it is always slower than light.
 *  \param y_offset Distance from the kart. */
void BlackHole::launch(const btVector3& gravity, float y_offset)
{
    const bool backwards = m_owner->getControls().getLookBack();
    const float c_light = getCLight(m_owner->getXYZ(),
                                    getNow());
    // In a warp bubble the kart can be faster than light
    const float max_speed = 0.99f * c_light;
    const float kart_speed =
        std::max(-max_speed, std::min(max_speed, m_owner->getSpeed()));
    float throw_speed = std::min(LAUNCH_BETA * c_light, LAUNCH_MAX_SPEED);
    if (backwards)
    {
        throw_speed = -std::max(
            Spacetime::addVelocities(kart_speed, std::min(LAUNCH_BACK_SPEED,
                                     LAUNCH_BACK_BETA * c_light), c_light),
            std::min(LAUNCH_BACK_SPEED, LAUNCH_MIN_BACK_BETA * c_light));
    }
    const float speed =
        Spacetime::addVelocities(kart_speed, throw_speed, c_light);
    createPhysics(backwards ? -y_offset : y_offset,
                  btVector3(0.0f, 0.0f, speed),
                  new btSphereShape(0.5f*m_extend.getY()*BH_VISUAL_SCALE
                                    *BH_LENS_VISUAL_SCALE),
                  0.4f /*restitution*/, gravity, true /*rotates*/);
    // The launch momentum, where light has its normal speed
    m_speed = std::fabs(speed) / c_light *
              Relativity::getConfiguredNormalCLight();

    // The recoil, unless a client creates the black hole later from the state
    // of the server, which already includes it
    btRigidBody* body = m_owner->getBody();
    if (m_created_ticks == World::getWorld()->getTicksSinceStart() &&
        !m_owner->getKartAnimation())
    {
        const float gamma = getGamma(std::fabs(kart_speed), c_light);
        const float recoil = -RECOIL * m_mass * body->getInvMass() *
            getGamma(std::fabs(throw_speed), c_light) * throw_speed;
        body->setLinearVelocity(body->getLinearVelocity() +
            m_owner->getTrans().getBasis().getColumn(2) *
            (recoil / (gamma * gamma)));
    }
}   // launch
