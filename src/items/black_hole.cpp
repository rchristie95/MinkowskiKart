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
#ifndef SERVER_ONLY
#include "graphics/hawking_flash.hpp"
#endif
#include "io/file_manager.hpp"
#include "ge_render_info.hpp"
#include "graphics/irr_driver.hpp"
#include "graphics/material.hpp"
#include "graphics/sp/sp_base.hpp"
#include "guiengine/engine.hpp"
#include "io/xml_node.hpp"
#include "karts/abstract_kart.hpp"
#include "karts/cannon_animation.hpp"
#include "karts/controller/controller.hpp"
#include "karts/swallowed_animation.hpp"
#include "modes/follow_the_leader.hpp"
#include "config/player_manager.hpp"
#include "modes/world.hpp"
#include "network/network_string.hpp"
#include "physics/triangle_mesh.hpp"
#include "relativity/relativity_math.hpp"
#include "relativity/spacetime_field.hpp"
#include "tracks/track.hpp"
#include "tracks/track_object_manager.hpp"
#include "utils/stk_process.hpp"
#include "utils/test_env.hpp"

#include <ISceneManager.h>
#include <ISceneNode.h>
#include <IBillboardSceneNode.h>
#include <SColor.h>

#include <algorithm>
#include <cmath>

float BlackHole::m_st_max_distance;   // maximum distance for a black hole to be attracted
float BlackHole::m_st_max_distance_squared;
float BlackHole::m_st_force_to_target;

// Its radius compared to that of the model, for collisions and on the screen
static const float BH_SCALE = 1.2f * 1.35f;

// Remove escaped projectiles once their centre is this far beneath the local
// driveable surface.  This is measured along the current gravity direction so
// it also behaves correctly on tracks with non-standard gravity.
static const float BH_MAX_BELOW_ROAD_DISTANCE = 5.0f;

namespace
{
// All times until it is thrown are measured by the clock of the driver.
// The lasers in the ring need this long until their light is a black hole
const float CHARGE_TIME          = 0.5f;
// Then the bar for the spin swings: from left to right and back in this time
const float SWING_TIME           = 2.4f;
// It is thrown without the driver after this number of swings
const float MAX_SWINGS           = 3.0f;
// The part of the bar on each side of its middle where nothing rotates
const float NO_SPIN_PART         = 0.14f;
// The centre of the ring: how far it is from the front or back of the kart,
// and how high above the road
const float RING_DISTANCE        = 0.95f;
const float RING_HEIGHT          = 1.15f;
// If the kart was moved further than this, e.g. by a wormhole, so is the ring
const float RING_MAX_LAG         = 4.0f;
// The size in the ring, and how long it takes to get its full size after it
const float RING_SIZE            = 0.4f;
const float GROW_TIME            = 0.4f;

// The speed of a throw is measured by the thrower, as a part of the speed of
// light. If light is very fast, the strength of the ring is the limit.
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
// With the highest spin its way is curved by this angle per second. That gets
// weaker during this time, so that it never drives in circles.
const float CURVE_RATE           = 0.9f;
const float CURVE_TIME           = 1.5f;
// How long it exists after the throw, including the time to evaporate
const float LIFE_TIME            = 20.0f;
const float EVAPORATION_TIME     = 0.8f;
// How long it exists after the first kart fell into it. The mass of each further one
// makes it evaporate later by the same time. This is also measured by the clock of
// the track, so that all karts in it are free at the same time.
const float CATCH_TIME           = 4.0f;
// Almost the highest spin, for an achievement
const float MAX_SPIN_LIMIT       = 0.9f;
// A shield protects its kart for this long, or it would be hit again at once
const float SHIELD_TIME          = 1.2f;

// G * M. The Schwarzschild radius is 2GM/c^2: 0.5 with the default speed of
// light. The visible radius doesn't depend on it.
const float GRAVITATIONAL_MASS   = 100.0f;
// The attraction fades out between these distances
const float ATTRACTION_FADE      = 10.0f;
const float ATTRACTION_RANGE     = 15.0f;
// The highest acceleration of a kart, so that its engine can win
const float MAX_ATTRACTION       = 16.0f;
// Space is dragged along by the spin. This is the part of the attraction that
// then acts sideways, up to this distance. Further away it is weaker.
const float FRAME_DRAGGING       = 0.6f;
const float FRAME_DRAGGING_RANGE = 4.0f;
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
/** Seconds on the clock of the driver for each second of the track. */
float getDriverClockRate(const AbstractKart* kart)
{
    return (float)Relativity::getKartClockRate(getGamma(
        kart->getVelocity().length(),
        Relativity::getPhysicsCLightForKart(kart)));
}   // getDriverClockRate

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
    m_is_released = false;
    m_backwards = false;
    m_spin = 0;
    m_release_ticks = 0;
    m_catch_ticks = -1;
    m_catch_up = btVector3(0.0f, 1.0f, 0.0f);
    m_catch_forward = btVector3(0.0f, 0.0f, 1.0f);
    m_ring_time = 0.0f;
    m_disk_phase = 0.0f;
    m_is_rolling = false;
    getAll().push_back(this);
    m_roll_sfx = SFXManager::get()->createSoundSource(
        SFXManager::get()->soundExist("black_hole_loop") ? "black_hole_loop"
                                                         : "bowling_roll");
    fixSFXSplitscreen(m_roll_sfx);
    m_roll_sfx->setLoop(true);

#ifndef SERVER_ONLY
    // The shader draws the black hole, see updateGraphics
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
void BlackHole::getPositions(std::vector<btVector3>* positions)
{
    for (const BlackHole* hole : getAll())
    {
        if (hole->isInTrack())
        {
            positions->push_back(
                hole->m_body->getWorldTransform().getOrigin());
        }
    }
}   // getPositions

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
/** The black hole in the ring of a kart, which is not thrown yet, or NULL. */
BlackHole* BlackHole::getHeld(const AbstractKart* kart)
{
    for (BlackHole* hole : getAll())
    {
        if (hole->m_owner == kart && hole->isInTrack() && !hole->m_is_released)
            return hole;
    }
    return NULL;
}   // getHeld

// ----------------------------------------------------------------------------
/** The black hole that a kart has thrown last, or NULL if that was earlier than
 *  max_age seconds ago or if it doesn't exist any more. */
BlackHole* BlackHole::getLastThrown(const AbstractKart* kart, float max_age)
{
    BlackHole* last = NULL;
    for (BlackHole* hole : getAll())
    {
        if (hole->m_owner == kart && hole->isInTrack() && hole->m_is_released &&
            hole->getAge() <= (last ? last->getAge() : max_age))
            last = hole;
    }
    return last;
}   // getLastThrown

// ----------------------------------------------------------------------------
/** Where it is seen, relative to where its kart is seen, in the world. */
Vec3 BlackHole::getSeenOffset() const
{
    Vec3 offset = getXYZ() - m_owner->getXYZ();
#ifndef SERVER_ONLY
    core::vector3df hole, kart = m_owner->getSmoothedXYZ().toIrrVector();
    if (getNode() && SP::getSeenProjectile(getNode(), &hole))
    {
        SP::getSeenKart(m_owner->getNode(), &kart);
        offset = Vec3(hole - kart);
    }
#endif
    return offset;
}   // getSeenOffset

// ----------------------------------------------------------------------------
/** Time since it was thrown, in seconds. */
float BlackHole::getAge() const
{
    return m_is_released ? stk_config->ticks2Time(
        (int)m_ticks_since_thrown - m_release_ticks) : 0.0f;
}   // getAge

// ----------------------------------------------------------------------------
/** False while the lasers still make it. */
bool BlackHole::isReady() const
{
    return m_ring_time >= CHARGE_TIME;
}   // isReady

// ----------------------------------------------------------------------------
/** How often the bar for the spin was back at the left. */
float BlackHole::getSwings() const
{
    return std::max(0.0f, m_ring_time - CHARGE_TIME) / SWING_TIME;
}   // getSwings

// ----------------------------------------------------------------------------
/** The present spin: -1 is the highest one to the left, which is
 *  counterclockwise if it is seen from above, and 1 to the right. It is exactly 0
 *  around the middle of the bar. */
float BlackHole::getSpin() const
{
    if (m_is_released)
        return m_spin / 127.0f;
    const float part = getSwings() - std::floor(getSwings());
    const float x = part < 0.5f ? 4.0f * part - 1.0f : 3.0f - 4.0f * part;
    const float spin = (std::fabs(x) - NO_SPIN_PART) / (1.0f - NO_SPIN_PART);
    return spin <= 0.0f ? 0.0f : x < 0.0f ? -spin : spin;
}   // getSpin

// ----------------------------------------------------------------------------
/** What the bar for the spin shows for a kart.
 *  \param position Set to the position on the bar, from -1 (left) to 1.
 *  \param middle Set to the half width of the part without spin.
 *  \param chosen Set to true if the black hole has just been thrown.
 *  \return False if there is no bar. */
bool BlackHole::getSpinBar(const AbstractKart* kart, float* position,
                           float* middle, bool* chosen)
{
    const float SHOW_CHOSEN_TIME = 0.8f;
    const BlackHole* hole = getHeld(kart);
    *chosen = !hole;
    if (!hole)
    {
        for (const BlackHole* other : getAll())
        {
            if (other->m_owner == kart && other->isInTrack() &&
                other->getAge() * getDriverClockRate(kart) < SHOW_CHOSEN_TIME)
                hole = other;
        }
    }
    if (!hole)
        return false;
    const float spin = hole->getSpin();
    *middle = NO_SPIN_PART;
    *position = spin == 0.0f ? 0.0f : (spin < 0.0f ? -1.0f : 1.0f) *
        (NO_SPIN_PART + std::fabs(spin) * (1.0f - NO_SPIN_PART));
    if (!hole->m_is_released && spin == 0.0f)
    {
        // It also moves through the middle
        const float part = hole->getSwings() - std::floor(hole->getSwings());
        *position = part < 0.5f ? 4.0f * part - 1.0f : 3.0f - 4.0f * part;
    }
    return true;
}   // getSpinBar

// ----------------------------------------------------------------------------
/** For the computer drivers: if the present spin would curve the way of the
 *  black hole in the ring to the target. */
bool BlackHole::isAimed() const
{
    if (!isReady())
        return false;
    // Debug: MK_TEST_SPIN=-0.9 is the spin that all computer drivers choose
    static const char* test_spin = testEnv("MK_TEST_SPIN");
    if (test_spin)
        return std::fabs(getSpin() - (float)atof(test_spin)) < 0.04f;
    float wanted = 0.0f;
    const AbstractKart* target = findTarget(m_owner, m_backwards, 60.0f);
    if (target)
    {
        const Vec3 local = m_owner->getTrans().inverse()(target->getXYZ());
        const float sign = m_backwards ? -1.0f : 1.0f;
        const float angle = std::atan2(sign * local.getX(),
                                       std::max(0.5f, sign * local.getZ()));
        // It has to be straight at the end, so the average angle counts
        if (std::fabs(angle) > 0.08f)
            wanted = std::max(-0.9f, std::min(0.9f,
                angle / (0.5f * CURVE_RATE * CURVE_TIME)));
    }
    return std::fabs(getSpin() - wanted) < 0.08f;
}   // isAimed

// ----------------------------------------------------------------------------
/** How long it exists after the throw. */
float BlackHole::getLifeTime() const
{
    // The drivers in it have to wait, so these are the seconds that they see
    return m_catch_ticks < 0 ? LIFE_TIME :
        m_num_catches * CATCH_TIME / SwallowedAnimation::getTimeScale() +
        stk_config->ticks2Time(m_catch_ticks - m_release_ticks);
}   // getLifeTime

// ----------------------------------------------------------------------------
/** How long before its end it starts to shrink. */
float BlackHole::getEvaporationTime() const
{
    return m_catch_ticks < 0 ? EVAPORATION_TIME :
        EVAPORATION_TIME / SwallowedAnimation::getTimeScale();
}   // getEvaporationTime

// ----------------------------------------------------------------------------
/** Sets when it has to be removed. */
void BlackHole::setLifespan()
{
    m_max_lifespan = m_release_ticks + stk_config->time2Ticks(getLifeTime());
}   // setLifespan

// ----------------------------------------------------------------------------
/** 1 until it starts to evaporate, 0 at its end. */
float BlackHole::getRemainder() const
{
    return smoothStep((getLifeTime() - getAge()) / getEvaporationTime());
}   // getRemainder

// ----------------------------------------------------------------------------
/** Its radius, which is the same for collisions and on the screen. */
float BlackHole::getRadius() const
{
    const float size = m_is_released ? getRemainder() *
        (RING_SIZE + (1.0f - RING_SIZE) * smoothStep(getAge() / GROW_TIME)) :
        RING_SIZE * smoothStep(m_ring_time / CHARGE_TIME);
    return 0.5f * m_extend.getY() * BH_SCALE * std::max(0.05f, size);
}   // getRadius

// ----------------------------------------------------------------------------
/** If it is worth making a black hole, for the computer drivers. Both karts and
 *  black holes are slower than light, so it can take very long to catch up with
 *  a fast kart.
 *  \param ahead, behind The next karts, or NULL.
 *  \param backwards Set to the better direction. */
bool BlackHole::canReach(const AbstractKart* kart,
                         const AbstractKart* ahead, float distance_ahead,
                         const AbstractKart* behind, float distance_behind,
                         bool* backwards)
{
    const float MAX_TIME = 4.0f;
    bool can_ahead = ahead && !ahead->isInvulnerable() &&
        distance_ahead > 2.0f && distance_ahead < 40.0f;
    if (can_ahead)
    {
        const float c_light =
            Spacetime::getLocalCLight(kart->getXYZ(), getNow());
        const float speed = Spacetime::addVelocities(
            std::max(0.0f, std::min(kart->getSpeed(), MAX_BETA * c_light)),
            std::min(LAUNCH_BETA * c_light, LAUNCH_MAX_SPEED), c_light);
        Vec3 direction = ahead->getXYZ() - kart->getXYZ();
        direction /= std::max(0.1f, direction.length());
        const float closing =
            speed - Vec3(ahead->getVelocity()).dot(direction);
        can_ahead = distance_ahead < closing * MAX_TIME;
    }
    const bool can_behind = behind && !behind->isInvulnerable() &&
        distance_behind > 4.0f && distance_behind < 30.0f;
    *backwards = !can_ahead;
    return can_ahead || can_behind;
}   // canReach

// ----------------------------------------------------------------------------
/** G * M, which grows from zero after the launch. */
float BlackHole::getMass() const
{
    return GRAVITATIONAL_MASS * getRemainder() *
           smoothStep(getAge() / FORMATION_TIME);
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
    if (relativistic && isInTrack() && m_is_released && m_catch_ticks < 0)
        limitSpeed(ticks);

    bool can_be_deleted = Flyable::updateAndDelete(ticks);
    if (can_be_deleted)
    {
        removeRollSfx();
        return true;
    }
    if (!isInTrack())
        return false;
    if (!m_is_released)
        return holdInRing(dt);
    updateShape();
    if (m_catch_ticks >= 0)
    {
        // Only heavy, but at rest. Flyable has set the gravity.
        updatePhase();
        attractKarts(dt);
        return false;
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

    curve(dt);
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
            direction*=1/direction.length()*m_st_force_to_target*
                       (1.0f - std::fabs(getCurve()));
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

    attractKarts(dt);
    if (relativistic)
    {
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
/** Its sphere for collisions grows and shrinks with it. */
void BlackHole::updateShape()
{
    const float scale = getRadius() / (0.5f * m_extend.getY() * BH_SCALE);
    m_shape->setLocalScaling(btVector3(scale, scale, scale));
}   // updateShape

// ----------------------------------------------------------------------------
/** Nothing can touch it while the ring of the kart holds it. Then it is a normal
 *  heavy ball, until a kart falls into it. */
void BlackHole::updatePhase()
{
    const int no_contact = btCollisionObject::CF_NO_CONTACT_RESPONSE;
    const int flags = m_body->getCollisionFlags();
    const bool is_free = m_is_released && m_catch_ticks < 0;
    m_body->setCollisionFlags(is_free ? flags & ~no_contact :
                                        flags | no_contact);
    m_body->setAngularFactor(is_free ? 1.0f : 0.0f);
    if (!is_free)
        m_body->setGravity(btVector3(0.0f, 0.0f, 0.0f));
    if (m_catch_ticks >= 0)
    {
        m_body->setLinearVelocity(btVector3(0.0f, 0.0f, 0.0f));
        m_body->setAngularVelocity(btVector3(0.0f, 0.0f, 0.0f));
    }
}   // updatePhase

// ----------------------------------------------------------------------------
/** Limits a velocity, so that it is slower than light for the track, even in a
 *  warp bubble. Then it is slower than light for all observers. */
btVector3 BlackHole::limitVelocity(const btVector3& velocity) const
{
    if (!Relativity::isEnabled())
        return velocity;
    const float max_speed = MAX_BETA * getCLight(getXYZ(), getNow());
    const float speed = velocity.length();
    return speed > max_speed ? velocity * (max_speed / speed) : velocity;
}   // limitVelocity

// ----------------------------------------------------------------------------
/** The centre of the ring at the kart, in front of it or behind it.
 *  \param length Length of the kart. */
Vec3 BlackHole::getRingCentre(float length, bool backwards)
{
    return Vec3(0.0f, RING_HEIGHT,
                (0.5f * length + RING_DISTANCE) * (backwards ? -1.0f : 1.0f));
}   // getRingCentre

// ----------------------------------------------------------------------------
/** The lasers in the ring make it, and the ring carries it while the bar for the
 *  spin swings.
 *  \return True if it has to be removed. */
bool BlackHole::holdInRing(float dt)
{
    // Without its kart, it evaporates
    if (m_owner->isEliminated() || (m_owner->getKartAnimation() &&
        !dynamic_cast<const CannonAnimation*>(m_owner->getKartAnimation())))
    {
        hit(NULL);
        removeRollSfx();
        return true;
    }
    m_ring_time += dt * getDriverClockRate(m_owner);
    carry(dt);
    updateShape();
    // The terrain changes the gravity
    updatePhase();
    if (getSwings() >= MAX_SWINGS)
        release();
    return false;
}   // holdInRing

// ----------------------------------------------------------------------------
/** Follows the centre of the ring while the kart drives. If that moves faster than
 *  light, the black hole stays behind it.
 *  \param dt Time step, or 0 to start at the centre. */
void BlackHole::carry(float dt)
{
    btTransform t = m_owner->getTrans();
    t.setOrigin(t(getRingCentre(m_owner->getKartLength(), m_backwards)));
    btVector3 velocity = m_owner->getVelocity();
    const btVector3 position = m_body->getWorldTransform().getOrigin();
    if (dt > 0.0f && Relativity::isEnabled() &&
        position.distance2(t.getOrigin()) < RING_MAX_LAG * RING_MAX_LAG)
    {
        // It moves to where the centre is after this step
        velocity = limitVelocity(
            (t.getOrigin() - position) / dt + m_owner->getVelocity());
        t.setOrigin(position);
    }
    else
        velocity = limitVelocity(velocity);
    m_body->setCenterOfMassTransform(t);
    m_body->setInterpolationWorldTransform(t);
    m_motion_state->setWorldTransform(t);
    setTrans(t);
    m_body->setLinearVelocity(velocity);
    m_body->setInterpolationLinearVelocity(velocity);
    m_body->setAngularVelocity(btVector3(0.0f, 0.0f, 0.0f));
}   // carry

// ----------------------------------------------------------------------------
/** Throws it with the spin that the bar shows now. Does nothing if the lasers
 *  haven't made it yet. */
void BlackHole::release()
{
    if (m_is_released || !isReady() || !isInTrack())
        return;
    m_spin = (int8_t)std::floor(getSpin() * 127.0f + 0.5f);
    m_release_ticks = m_ticks_since_thrown;
    m_is_released = true;
    updatePhase();
    updateShape();

    // The ring can be on the other side of a wall. The black hole can't.
    btTransform t = m_body->getWorldTransform();
    const btVector3 from = m_owner->getTrans()(
        btVector3(0.0f, 0.5f * RING_HEIGHT, 0.0f));
    Vec3 wall, normal;
    const Material* material = NULL;
    if (Track::getCurrentTrack()->getTriangleMesh().castRay(from,
        t.getOrigin(), &wall, &material, &normal, false))
    {
        const btVector3 way = t.getOrigin() - from;
        const float distance =
            std::max(0.0f, (float)(wall - Vec3(from)).length() - getRadius());
        t.setOrigin(from + way * (distance / way.length()));
        m_body->proceedToTransform(t);
        m_motion_state->setWorldTransform(t);
        setTrans(t);
    }
    m_body->setGravity(-70.0f * m_owner->getNormal());
    launch();

    // Debug: see Powerup::use
    static const bool log_throw = testEnv("MK_GIVE_POWERUP") != NULL;
    if (log_throw)
    {
        Log::info("BlackHole", "Thrown by kart %d with the spin %.2f after "
            "%.2f s and %.1f swings, %.1f m/s, kart %.1f m/s.",
            m_owner->getWorldKartId(), getSpin(), m_ring_time, getSwings(),
            m_body->getLinearVelocity().length(), m_owner->getSpeed());
    }
}   // release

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
    return kart == m_owner && getAge() < OWNER_SAFE_TIME;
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
/** How strong its way is curved now: from -1 (to the left) to 1. Like a spinning
 *  ball, a spinning black hole that moves through something is pushed sideways. */
float BlackHole::getCurve() const
{
    return getSpin() * std::exp(-getAge() / CURVE_TIME);
}   // getCurve

// ----------------------------------------------------------------------------
/** Turns its velocity because of its spin. The speed doesn't change. */
void BlackHole::curve(float dt)
{
    const float angle = CURVE_RATE * getCurve() * dt;
    const btVector3 gravity = m_body->getGravity();
    if (angle == 0.0f || gravity.length2() <= 0.0f)
        return;
    const btVector3 up = -gravity.normalized();
    const btVector3 v = m_body->getLinearVelocity();
    const btVector3 vertical = up * up.dot(v);
    m_body->setLinearVelocity(vertical + (v - vertical) * std::cos(angle) +
                              up.cross(v) * std::sin(angle));
}   // curve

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
    // It would undo the effect of the spin
    const float acceleration = (1.0f - std::fabs(getCurve())) *
        std::min(speed * angle / STEER_TIME,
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
 *  points if the hole doesn't accelerate. A spinning one also drags space around
 *  itself, and the karts in it. */
void BlackHole::attractKarts(float dt)
{
    const float mass = getMass();
    if (mass <= 0.0f)
        return;
    World* world = World::getWorld();
    const float normal_c = Relativity::getConfiguredNormalCLight();
    const float rs = 2.0f * mass / (normal_c * normal_c);
    const float spin = getSpin();
    const btVector3 up = getUp();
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
        direction += direction.cross(up) * (spin * FRAME_DRAGGING *
            std::min(1.0f, FRAME_DRAGGING_RANGE / r));
        // Not into or off the road
        const bool on_ground = kart->isOnGround();
        if (on_ground)
        {
            const btVector3 normal = t.getBasis().getColumn(1);
            direction -= normal * direction.dot(normal);
        }
        const float c_light = Relativity::getPhysicsCLightForKart(kart);
        const btVector3 v = body->getLinearVelocity();
        btVector3 acceleration = direction * attraction;
        if (Relativity::isEnabled())
            acceleration = getFallAcceleration(acceleration, v, c_light);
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

    // It only rolls after the throw
    if (m_roll_sfx && m_is_rolling != (m_is_released && m_catch_ticks < 0 &&
                                       isInTrack()))
    {
        m_is_rolling = !m_is_rolling;
        if (m_is_rolling)
            m_roll_sfx->play();
        else
            m_roll_sfx->stop();
    }

#ifndef SERVER_ONLY
    if (GUIEngine::isNoGraphics() || !m_has_server_state || !getNode())
        return;

    // The matter of the disk orbits with the spin, and more and more if the
    // spin is chosen
    m_disk_phase += dt * getSpin();
    // It is as large as it is for collisions
    const bool has_lens = SP::setBlackHoleLens(getNode(),
        core::vector3df(0.0f, 0.0f, 0.0f), getRadius(), getSpin(),
        m_disk_phase, m_catch_ticks >= 0 ? &m_catch_up : NULL);
    // Without advanced lighting there is only a black sphere
    getNode()->setVisible(!has_lens);
    const float scale = getRadius() / (0.5f * m_extend.getY());
    getNode()->setScale(core::vector3df(scale, scale, scale));
#endif
}   // updateGraphics

// -----------------------------------------------------------------------------
/** Callback from the physics in case that a kart or physical object is hit.
 *  A kart falls into it, and the black hole stays there until it evaporates.
 *  \param kart The kart hit (NULL if no kart was hit).
 *  \param object The object that was hit (NULL if none).
 *  \returns True if there was actually a hit (i.e. not owner, and target is
 *           not immune), false otherwise.
 */
bool BlackHole::hit(AbstractKart* kart, PhysicalObject* obj)
{
    if (kart == NULL && obj == NULL)
        return Flyable::hit(NULL, NULL);
    if (!m_is_released || !m_has_server_state || hasAnimation())
        return false;
    if (kart)
    {
        if (isSafeOwner(kart) || kart->getKartAnimation())
            return false;
        // It passes through teammates
        const World* world = World::getWorld();
        if (kart != m_owner && world->hasTeam() &&
            world->getKartTeam(kart->getWorldKartId()) ==
            world->getKartTeam(m_owner->getWorldKartId()))
            return false;
        if (kart->isShielded())
        {
            kart->decreaseShieldTime();
            // Without this it would hit the same kart in the next time step
            kart->setInvulnerableTicks(stk_config->time2Ticks(SHIELD_TIME));
        }
        else
        {
            // Do NOT call Flyable::hit(), since that flag schedules this
            // projectile for deletion next tick.
            return swallow(kart);
        }
        return true;
    }

    // It has to stay until its karts are free
    if (m_catch_ticks >= 0)
        return false;

    // Physical objects are blown away
    const bool was_real_hit = Flyable::hit(kart, obj);
    if (was_real_hit)
        explode(kart, obj, /*hit_secondary*/false);
    return was_real_hit;
}   // hit

// ----------------------------------------------------------------------------
/** Upwards for the road below it, which can be upside down. */
btVector3 BlackHole::getUp() const
{
    // Its own gravity is tilted if it is fast, and 0 while it is at rest
    const btVector3 up = m_catch_ticks < 0 ? btVector3(getTerrainUp()) : m_catch_up;
    return up.length2() > 0.01f ? up.normalized() : btVector3(0.0f, 1.0f, 0.0f);
}   // getUp

// ----------------------------------------------------------------------------
/** A kart falls into it. Then it stays where it is until it evaporates: all karts
 *  in it get out at the same time. Each further kart makes that later.
 *  \return False if the kart doesn't fall into it. */
bool BlackHole::swallow(AbstractKart* kart)
{
    World* world = World::getWorld();
    // At the end it is too small, and it can already have hit something else
    if (hasHit() || kart->isInvulnerable() || kart->isEliminated() || kart->isGhostKart() ||
        world->isGoalPhase() || getAge() > getLifeTime() - getEvaporationTime())
        return false;
    if (FollowTheLeaderRace* race = dynamic_cast<FollowTheLeaderRace*>(world))
    {
        if (race->isLeader(kart->getWorldKartId()))
            race->leaderHit();
    }
    if (m_catch_ticks < 0)
    {
        m_catch_up = getUp();
        m_catch_forward =
            SwallowedAnimation::findReleaseDirection(kart, m_catch_up);
        m_catch_ticks = m_ticks_since_thrown;
        m_num_catches = 1;
        setLifespan();
        updatePhase();
    }
    else
    {
        m_num_catches++;
        setLifespan();
    }
    const int end_ticks =
        world->getTicksSinceStart() + m_max_lifespan - m_ticks_since_thrown;
    for (unsigned int i = 0; i < world->getNumKarts(); i++)
    {
        SwallowedAnimation* other = SwallowedAnimation::get(world->getKart(i));
        if (other && other->isInHoleAt(getXYZ()))
            other->extend(end_ticks);
    }
    new SwallowedAnimation(kart, getXYZ(), m_catch_up, m_catch_forward,
        getRadius(), getSpin(), end_ticks, m_owner);
    playDelayedSound("black_hole_catch", getXYZ(), m_owner);
    if (std::fabs(getSpin()) > MAX_SPIN_LIMIT)
        countForAchievements(AchievementsStatus::MAX_SPIN_HIT, kart);

    world->kartHit(kart->getWorldKartId(), m_owner->getWorldKartId());
    if (m_owner->getController()->canGetAchievements())
    {
        if (m_owner != kart)
            PlayerManager::addKartHit(kart->getWorldKartId());
        PlayerManager::increaseAchievement(AchievementsStatus::ALL_HITS, 1);
        if (RaceManager::get()->isLinearRaceMode())
        {
            PlayerManager::increaseAchievement(
                AchievementsStatus::ALL_HITS_1RACE, 1);
        }
    }
    Controller* controller = kart->getController();
    if (controller && controller->isLocalPlayerController())
        controller->rumble(0, 0.8f, 500);

    // Debug: see Powerup::use
    static const bool log_catch = testEnv("MK_GIVE_POWERUP") != NULL;
    if (log_catch)
    {
        Log::info("BlackHole", "Kart %d fell into the black hole of kart %d at "
            "%.2f s, which will evaporate in %.2f shown seconds.",
            kart->getWorldKartId(), m_owner->getWorldKartId(), getNow(),
            (getLifeTime() - getAge()) * SwallowedAnimation::getTimeScale());
    }
    return true;
}   // swallow

// ----------------------------------------------------------------------------
BareNetworkString* BlackHole::saveState(std::vector<std::string>* ru)
{
    BareNetworkString* buffer = Flyable::saveState(ru);
    if (buffer)
    {
        buffer->addUInt8((m_is_released ? 1 : 0) | (m_backwards ? 2 : 0) |
                         (m_catch_ticks >= 0 ? 4 : 0));
        if (m_is_released)
        {
            buffer->addUInt8((uint8_t)m_spin)
                   .addUInt16((uint16_t)m_release_ticks).addFloat(m_speed);
            if (m_catch_ticks >= 0)
                buffer->addUInt16((uint16_t)m_catch_ticks)
                    .addUInt8(m_num_catches)
                    .add(Vec3(m_catch_up)).add(Vec3(m_catch_forward));
        }
        else
            buffer->addFloat(m_ring_time);
    }
    return buffer;
}   // saveState

// ----------------------------------------------------------------------------
void BlackHole::restoreState(BareNetworkString* buffer, int count)
{
    Flyable::restoreState(buffer, count);
    const uint8_t flags = buffer->getUInt8();
    m_is_released = (flags & 1) != 0;
    m_backwards = (flags & 2) != 0;
    m_catch_ticks = -1;
    m_num_catches = 0;
    if (m_is_released)
    {
        m_spin = buffer->getInt8();
        m_release_ticks = buffer->getUInt16();
        m_speed = buffer->getFloat();
        if (flags & 4)
        {
            m_catch_ticks = buffer->getUInt16();
            m_num_catches = buffer->getUInt8();
            m_catch_up = buffer->getVec3();
            m_catch_forward = buffer->getVec3();
        }
        // If it was thrown in a state that never happened here
        m_ring_time = std::max(m_ring_time, CHARGE_TIME);
        setLifespan();
    }
    else
    {
        m_ring_time = buffer->getFloat();
        m_max_lifespan = -1;
    }
    if (isInTrack())
    {
        updatePhase();
        updateShape();
    }
}   // restoreState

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
/** The rest of its mass becomes a flash of Hawking radiation. */
HitEffect* BlackHole::getHitEffect() const
{
    if (GUIEngine::isNoGraphics() || m_deleted_once)
        return NULL;
#ifndef SERVER_ONLY
    const Vec3 position = getXYZ();
    return new DelayedHitEffect(position, m_owner,
        [position]() { return new HawkingFlash(position); });
#else
    return NULL;
#endif
}   // getHitEffect

// ----------------------------------------------------------------------------
/** Starts the lasers in the ring. The driver chooses the spin afterwards, see
 *  release. */
void BlackHole::onFireFlyable()
{
    Flyable::onFireFlyable();

    m_is_released = false;
    m_backwards = m_owner->getControls().getLookBack();
    m_spin = 0;
    m_release_ticks = 0;
    m_catch_ticks = -1;
    m_num_catches = 0;
    m_ring_time = 0.0f;
    m_max_lifespan = -1;
    // Do not adjust the up velociy depending on height above terrain, since
    // this would disable gravity.
    setAdjustUpVelocity(false);

    createPhysics(0.0f, btVector3(0.0f, 0.0f, 0.0f),
                  new btSphereShape(0.5f * m_extend.getY() * BH_SCALE),
                  0.4f /*restitution*/,
                  -70.0f * m_owner->getNormal() /*gravity*/,
                  true /*rotates*/);
    m_body->setActivationState(DISABLE_DEACTIVATION);
    updatePhase();
    carry(0.0f);
    updateShape();
}   // onFireFlyable

// ----------------------------------------------------------------------------
/** Throws the black hole. Its speed is the relativistic sum of the speeds of the
 *  kart and of the throw, so it is always slower than light. */
void BlackHole::launch()
{
    setLifespan();
    const btVector3 direction =
        m_owner->getAlignedTransform().getBasis().getColumn(2);
    if (!Relativity::isEnabled())
    {
        // Fast enough that the driver doesn't catch up with it
        float speed = m_speed * 2.0f;
        if (m_backwards)
            speed = -speed;
        else
            speed = std::max(m_owner->getSpeed() + m_speed, 4.0f * m_speed);
        m_body->setLinearVelocity(direction * (2.0f * speed));
        // Always positive, otherwise it vibrates when energy is added
        m_speed = std::fabs(speed);
        return;
    }
    const float c_light = getCLight(m_owner->getXYZ(),
                                    getNow());
    // In a warp bubble the kart can be faster than light
    const float max_speed = 0.99f * c_light;
    const float kart_speed =
        std::max(-max_speed, std::min(max_speed, m_owner->getSpeed()));
    float throw_speed = std::min(LAUNCH_BETA * c_light, LAUNCH_MAX_SPEED);
    if (m_backwards)
    {
        throw_speed = -std::max(
            Spacetime::addVelocities(kart_speed, std::min(LAUNCH_BACK_SPEED,
                                     LAUNCH_BACK_BETA * c_light), c_light),
            std::min(LAUNCH_BACK_SPEED, LAUNCH_MIN_BACK_BETA * c_light));
    }
    const float speed =
        Spacetime::addVelocities(kart_speed, throw_speed, c_light);
    m_body->setLinearVelocity(direction * speed);
    // The launch momentum, where light has its normal speed
    m_speed = std::fabs(speed) / c_light *
              Relativity::getConfiguredNormalCLight();

    // The recoil
    btRigidBody* body = m_owner->getBody();
    if (!m_owner->getKartAnimation())
    {
        const float gamma = getGamma(std::fabs(kart_speed), c_light);
        const float recoil = -RECOIL * m_mass * body->getInvMass() *
            getGamma(std::fabs(throw_speed), c_light) * throw_speed;
        body->setLinearVelocity(body->getLinearVelocity() +
            direction *
            (recoil / (gamma * gamma)));
    }
}   // launch
