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
#include "graphics/sp/sp_base.hpp"
#include "guiengine/engine.hpp"
#include "io/xml_node.hpp"
#include "karts/abstract_kart.hpp"
#include "items/photon.hpp"
#include "modes/world.hpp"
#include "network/network_string.hpp"
#include "relativity/relativity_math.hpp"
#include "relativity/spacetime_field.hpp"
#include "tracks/drive_graph.hpp"
#include "utils/stk_process.hpp"

#include <ISceneManager.h>
#include <ISceneNode.h>
#include <IBillboardSceneNode.h>
#include <SColor.h>

#include <algorithm>
#include <cmath>

// Overall scale of the black hole relative to the base model extent, applied
// to both the collision sphere and the visual lens radius so gameplay and
// appearance stay consistent.
static const float BH_VISUAL_SCALE = 0.9f;

// Extra multiplier applied to BOTH the rendered lens/disk radius and the
// collision sphere, so the black hole's gameplay hitbox matches the radius the
// player sees on screen (the lensed event-horizon disk).
static const float BH_LENS_VISUAL_SCALE = 1.35f;

namespace
{
// The lasers of the kart focus their light for this long. Then its energy is a
// small black hole, a kugelblitz.
const float CHARGE_TIME          = 0.35f;
// The focus is this far away from the front or back of the kart, and this high
// above the road
const float FOCUS_DISTANCE       = 1.3f;
const float FOCUS_HEIGHT         = 0.9f;
// The lasers can turn to the side by up to this tangent
const float MAX_SIDE             = 0.7f;
// How far away a kart can be to be chosen as the target
const float TARGET_DISTANCE      = 80.0f;
// Then the lasers push it to the target. Their light makes it larger and heavier
// for this long, starting with these parts of its size, mass and range.
const float GROW_TIME            = 2.0f;
const float START_SIZE           = 0.3f;
const float START_MASS           = 0.08f;
const float START_RANGE          = 0.3f;
// How long it exists if it doesn't catch anybody, and after it has caught a kart.
// Then it evaporates, so that this kart isn't held for long.
const float LIFE_TIME            = 9.0f;
const float CATCH_TIME           = 1.2f;
// How long it takes to evaporate
const float EVAPORATION_TIME     = 0.8f;
// It is this far above the road, in addition to its radius
const float ROAD_DISTANCE        = 0.1f;
// It turns around for karts that are closer than this, within such a circle
const float NEAR_DISTANCE        = 6.0f;
const float TURN_RADIUS          = 1.5f;
// The light pushes it with nearly its own speed
const float MAX_BETA             = 0.995f;

// G * M. The Schwarzschild radius is 2GM/c^2: 1.25 with the default speed of
// light. The visible radius doesn't depend on it.
const float GRAVITATIONAL_MASS   = 250.0f;
// The attraction fades out between these distances
const float ATTRACTION_FADE      = 15.0f;
const float ATTRACTION_RANGE     = 25.0f;
// The highest acceleration of a kart, so that its engine can win
const float MAX_ATTRACTION       = 16.0f;
// Tyres slip under a sideways force: speed for each unit of acceleration
const float TYRE_SLIP_TIME       = 0.6f;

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
/** 1 near a black hole, and 0 where its influence ends.
 *  \param scale Its range compared to that of a large black hole. */
float getFade(float distance, float scale)
{
    return 1.0f - smoothStep((distance / scale - ATTRACTION_FADE) /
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
}

// -----------------------------------------------------------------------------
BlackHole::BlackHole(AbstractKart *kart)
        : Flyable(kart, PowerupManager::POWERUP_BLACK_HOLE, 50.0f /* mass */)
{
    m_is_pushed = true;
    m_backwards = false;
    m_push_ticks = 0;
    m_sector = Graph::UNKNOWN_SECTOR;
    getAll().push_back(this);
    m_roll_sfx = SFXManager::get()->createSoundSource("bowling_roll");
    fixSFXSplitscreen(m_roll_sfx);
    m_roll_sfx->play();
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
/** The black hole that the lasers of a kart work on, or NULL. */
const BlackHole* BlackHole::getPushed(const AbstractKart* kart)
{
    const BlackHole* newest = NULL;
    for (const BlackHole* hole : getAll())
    {
        if (hole->m_owner == kart && hole->isInTrack() && hole->m_is_pushed &&
            hole->getRemainder() >= 1.0f && (!newest ||
            hole->m_ticks_since_thrown < newest->m_ticks_since_thrown))
            newest = hole;
    }
    return newest;
}   // getPushed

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
/** If it is still made in the focus of the lasers. */
bool BlackHole::isCharging() const
{
    return (int)m_ticks_since_thrown < stk_config->time2Ticks(CHARGE_TIME);
}   // isCharging

// ----------------------------------------------------------------------------
/** How much it has already grown: 0 to 1. Only the lasers make it larger. */
float BlackHole::getGrowth() const
{
    return std::min(1.0f, stk_config->ticks2Time(m_push_ticks) / GROW_TIME);
}   // getGrowth

// ----------------------------------------------------------------------------
/** Its radius, which is the same for collisions and on the screen. */
float BlackHole::getRadius() const
{
    const float charged = smoothStep(
        stk_config->ticks2Time(m_ticks_since_thrown) / CHARGE_TIME);
    return 0.5f * m_extend.getY() * BH_VISUAL_SCALE * BH_LENS_VISUAL_SCALE *
        std::max(0.05f, charged * getRemainder()) *
        (START_SIZE + (1.0f - START_SIZE) * getGrowth());
}   // getRadius

// ----------------------------------------------------------------------------
/** How far it reaches compared to a large black hole. */
float BlackHole::getRangeScale() const
{
    return START_RANGE + (1.0f - START_RANGE) * getGrowth();
}   // getRangeScale

// ----------------------------------------------------------------------------
/** If it is worth making a black hole, for the computer drivers. As it is only as
 *  fast as light, it takes long to reach a fast kart ahead.
 *  \param ahead, behind The next karts, or NULL.
 *  \param backwards Set to the better direction. */
bool BlackHole::canReach(const AbstractKart* kart,
                         const AbstractKart* ahead, float distance_ahead,
                         const AbstractKart* behind, float distance_behind,
                         bool* backwards)
{
    const float MAX_TIME = 0.6f * (LIFE_TIME - CHARGE_TIME);
    const bool can_ahead = ahead && !ahead->isInvulnerable() &&
        distance_ahead > 2.0f && distance_ahead < 40.0f &&
        Photon::getHitTime(kart, ahead) < MAX_TIME;
    const bool can_behind = behind && !behind->isInvulnerable() &&
        distance_behind > 4.0f && distance_behind < 40.0f;
    *backwards = !can_ahead;
    return can_ahead || can_behind;
}   // canReach

// ----------------------------------------------------------------------------
/** 1 until it starts to evaporate, 0 at its end. */
float BlackHole::getRemainder() const
{
    return smoothStep(stk_config->ticks2Time(
        m_max_lifespan - (int)m_ticks_since_thrown) / EVAPORATION_TIME);
}   // getRemainder

// ----------------------------------------------------------------------------
/** G * M. It has none until the lasers have made it. */
float BlackHole::getMass() const
{
    return isCharging() ? 0.0f : GRAVITATIONAL_MASS * getRemainder() *
        (START_MASS + (1.0f - START_MASS) * getGrowth());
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
    const float rs = 2.0f * getMass() / (c_light * c_light) *
                     getFade(r, getRangeScale());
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
}   // init

// ----------------------------------------------------------------------------
/** Updates the black hole in each frame. If this function returns true, the
 *  object will be removed by the projectile manager.
 *  \param dt Time step size.
 *  \returns True of this object should be removed.
 */
bool BlackHole::updateAndDelete(int ticks)
{
    if (Flyable::updateAndDelete(ticks))
    {
        removeRollSfx();
        return true;
    }
    if (!isInTrack())
        return false;

    const float dt = stk_config->ticks2Time(ticks);
    if (isCharging())
        carry(dt);
    else if (m_is_pushed)
    {
        m_push_ticks += ticks;
        push(dt);
    }
    else
    {
        const btVector3 zero(0.0f, 0.0f, 0.0f);
        m_body->setLinearVelocity(zero);
        m_body->setInterpolationLinearVelocity(zero);
    }
    updateShape();
    attractKarts(dt);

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
    const float scale = getRadius() / (0.5f * m_extend.getY() *
        BH_VISUAL_SCALE * BH_LENS_VISUAL_SCALE);
    m_shape->setLocalScaling(btVector3(scale, scale, scale));
}   // updateShape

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
/** Follows the focus of the lasers while the kart drives. The dish turns to the
 *  nearest kart ahead, or behind if the driver looks back. If the focus moves
 *  faster than light, the black hole stays behind it.
 *  \param dt Time step, or 0 to start at the focus. */
void BlackHole::carry(float dt)
{
    btTransform t = m_owner->getTrans();
    const float sign = m_backwards ? -1.0f : 1.0f;
    float side = 0.0f;
    const AbstractKart* target =
        findTarget(m_owner, m_backwards, TARGET_DISTANCE);
    if (target)
    {
        const Vec3 local = t.inverse()(target->getXYZ());
        side = std::max(-MAX_SIDE, std::min(MAX_SIDE,
            local.getX() / std::max(0.5f, sign * local.getZ())));
    }
    const btVector3 up = t.getBasis().getColumn(1);
    const btVector3 direction = (t.getBasis().getColumn(2) * sign +
        t.getBasis().getColumn(0) * side).normalized();
    const btVector3 right = up.cross(direction).normalized();
    t.setOrigin(t.getOrigin() + up * FOCUS_HEIGHT + direction *
        (0.5f * m_owner->getKartLength() + FOCUS_DISTANCE));
    t.setBasis(btMatrix3x3(right.x(), up.x(), direction.x(),
                           right.y(), up.y(), direction.y(),
                           right.z(), up.z(), direction.z()));
    btVector3 velocity = m_owner->getVelocity();
    if (dt > 0.0f && Relativity::isEnabled())
    {
        // It moves to where the focus is after this step
        const btVector3 position = m_body->getWorldTransform().getOrigin();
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
}   // carry

// ----------------------------------------------------------------------------
/** The light of the lasers pushes it along the road, and to the next kart. */
void BlackHole::push(float dt)
{
    m_speed = MAX_BETA * (Relativity::isEnabled() ?
        getCLight(getXYZ(), getNow()) :
        Relativity::getConfiguredNormalCLight());
    guideAlongRoad(dt, getRadius() + ROAD_DISTANCE, NEAR_DISTANCE, TURN_RADIUS,
                   &m_sector);
    // A warp bubble carries light along, but nothing with mass faster than light
    const btVector3 velocity = limitVelocity(m_body->getLinearVelocity());
    m_body->setLinearVelocity(velocity);
    m_body->setInterpolationLinearVelocity(velocity);
}   // push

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
    const float range = getRangeScale();
    for (unsigned int i = 0; i < world->getNumKarts(); i++)
    {
        AbstractKart* kart = world->getKart(i);
        // The space in a warp bubble is flat. The kart that made it isn't
        // attracted.
        if (!canAffect(kart) || kart->isShielded() || kart == m_owner)
            continue;

        btRigidBody* body = kart->getBody();
        btTransform t = body->getWorldTransform();
        btVector3 direction = getXYZ() - t.getOrigin();
        const float r = direction.length();
        if (r >= ATTRACTION_RANGE * range || r < 0.5f)
            continue;
        direction /= r;
        const float distance = std::max(r - rs, 0.1f);
        float attraction = getFade(r, range) *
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

#ifndef SERVER_ONLY
    if (GUIEngine::isNoGraphics() || !m_has_server_state || !getNode())
        return;

    // It is as large as it is for collisions
    const bool has_lens = SP::setBlackHoleLens(getNode(),
        core::vector3df(0.0f, 0.0f, 0.0f), getRadius());
    // Without advanced lighting there is only a black sphere
    getNode()->setVisible(!has_lens);
    const float scale = getRadius() / (0.5f * m_extend.getY());
    getNode()->setScale(core::vector3df(scale, scale, scale));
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
    // The kart that made it is safe from it. Any other kart stops it: the
    // lasers can't push it any more, and it evaporates soon. The flyable
    // framework deletes it then. A shield absorbs the hit.
    if (kart == NULL && obj == NULL)
        return Flyable::hit(NULL, NULL);
    if (isCharging() || kart == m_owner || !m_has_server_state ||
        hasAnimation())
        return false;
    if (kart)
    {
        if (kart->getKartAnimation())
            return false;
        // It passes through teammates
        const World* world = World::getWorld();
        if (world->hasTeam() && world->getKartTeam(kart->getWorldKartId()) ==
            world->getKartTeam(m_owner->getWorldKartId()))
            return false;
        if (kart->isShielded())
        {
            kart->decreaseShieldTime();
            // Without this it would hit the same kart in the next time step
            kart->setInvulnerableTicks(stk_config->time2Ticks(CATCH_TIME));
        }
        else
        {
            // Direct-hit-only explosion; do NOT call Flyable::hit(), since
            // that flag schedules this projectile for deletion next tick.
            explode(kart, obj, /*hit_secondary*/false);
        }
        m_is_pushed = false;
        m_max_lifespan = std::min(m_max_lifespan, (int)m_ticks_since_thrown +
                                  stk_config->time2Ticks(CATCH_TIME));
        return true;
    }

    // Physical objects are blown away
    const bool was_real_hit = Flyable::hit(kart, obj);
    if (was_real_hit)
        explode(kart, obj, /*hit_secondary*/false);
    return was_real_hit;
}   // hit

// ----------------------------------------------------------------------------
BareNetworkString* BlackHole::saveState(std::vector<std::string>* ru)
{
    BareNetworkString* buffer = Flyable::saveState(ru);
    if (buffer)
    {
        buffer->addUInt16((uint16_t)m_max_lifespan)
               .addUInt16((uint16_t)m_push_ticks)
               .addUInt8((m_is_pushed ? 1 : 0) | (m_backwards ? 2 : 0));
    }
    return buffer;
}   // saveState

// ----------------------------------------------------------------------------
void BlackHole::restoreState(BareNetworkString* buffer, int count)
{
    Flyable::restoreState(buffer, count);
    m_max_lifespan = buffer->getUInt16();
    m_push_ticks = buffer->getUInt16();
    const uint8_t flags = buffer->getUInt8();
    m_is_pushed = (flags & 1) != 0;
    m_backwards = (flags & 2) != 0;
    if (isInTrack())
        updateShape();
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
void BlackHole::onFireFlyable()
{
    Flyable::onFireFlyable();

    m_is_pushed = true;
    m_backwards = m_owner->getControls().getLookBack();
    m_push_ticks = 0;
    m_sector = Graph::UNKNOWN_SECTOR;

    // should not live forever
    m_max_lifespan = stk_config->time2Ticks(LIFE_TIME);
    // The lasers hold it above the road, see push
    setAdjustUpVelocity(false);
    setDoTerrainInfo(false);

    m_speed = 0.0f;
    createPhysics(0.0f, btVector3(0.0f, 0.0f, 0.0f),
                  new btSphereShape(0.5f * m_extend.getY() * BH_VISUAL_SCALE *
                                    BH_LENS_VISUAL_SCALE),
                  0.0f /*restitution*/, btVector3(0.0f, 0.0f, 0.0f),
                  false /*rotates*/);
    m_body->setActivationState(DISABLE_DEACTIVATION);
    // Nothing can push it away, and its owner can drive through it
    m_body->setCollisionFlags(m_body->getCollisionFlags() |
                              btCollisionObject::CF_NO_CONTACT_RESPONSE);
    carry(0.0f);
    updateShape();
}   // onFireFlyable
