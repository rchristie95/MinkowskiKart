//
//  MinkowskiKart - a fun racing game with go-kart
//  Copyright (C) 2007-2015 Joerg Henrichs
//
//  Physics improvements and linear intersection algorithm by
//  Copyright (C) 2009-2015 David Mikos.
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

#include "items/asteroid.hpp"

#include "config/stk_config.hpp"
#include "config/user_config.hpp"
#include "graphics/delayed_hit_effect.hpp"
#include "graphics/explosion.hpp"
#include "graphics/hit_sfx.hpp"
#include "graphics/irr_driver.hpp"
#include "graphics/mesh_tools.hpp"
#ifndef SERVER_ONLY
#include "graphics/particle_emitter.hpp"
#include "graphics/particle_kind.hpp"
#include "graphics/particle_kind_manager.hpp"
#include "graphics/relativistic_vfx.hpp"
#include "graphics/sp/sp_base.hpp"
#include "graphics/stk_particle.hpp"
#include <ISceneNode.h>
#endif
#include "guiengine/engine.hpp"
#include "io/file_manager.hpp"
#include "io/xml_node.hpp"
#include "karts/abstract_kart.hpp"
#include "karts/explosion_animation.hpp"
#include "modes/world.hpp"
#include "relativity/relativity_math.hpp"
#include "relativity/spacetime_field.hpp"
#include "tracks/mobius_surface.hpp"
#include "utils/constants.hpp"
#include "utils/random_generator.hpp"

#include <algorithm>
#include <cstdlib>
#include <vector>

// Radius (world units) within which the asteroid's landing detonation stuns
// karts. The normal per-kart explosion radius is ~6, so this gives the
// asteroid a markedly larger blast/stun footprint (see applyBigBlast).
static const float ASTEROID_BLAST_RADIUS = 12.0f;
/** It is not aimed at karts that it would reach later than this. */
static const float MAX_AIM_TIME = 2.0f;
/** Its highest speed compared to the speed of light. */
static const float MAX_BETA = 0.99f;

// ----------------------------------------------------------------------------
/** The speed of light at a place, or practically no limit if there are no
 *  relativistic effects. */
static float getLightSpeed(const Vec3& position)
{
    if (!Relativity::isEnabled())
        return 10000.0f;
    return Spacetime::getLocalCLight(position,
        stk_config->ticks2Time(World::getWorld()->getTicksSinceStart()));
}   // getLightSpeed

#ifndef SERVER_ONLY
// Mesh flung from the explosion. velociraptor.spm was converted from the
// source .glb (which STK can't load) and normalised to unit size, so
// RAPTOR_SCALE reads directly as the creature's length in metres.
static const char* RAPTOR_MODEL = "velociraptor.spm";
static const float RAPTOR_SCALE = 3.0f;   // ~3 m raptor (clearly readable)
static const int   RAPTOR_COUNT = 2;
#endif

#ifndef SERVER_ONLY
namespace
{
inline float frand() { return (float)rand() / (float)RAND_MAX; }   // 0..1

/** Layered impact effect for the asteroid landing: a brief white-hot
 *  procedural flash, the warm fireball, a rising mushroom cloud (a narrow stem
 *  plus a billowing cap spawned above it), and two meshes flung from the blast
 *  that tumble through the air and vanish on ground contact. Owns its particle
 *  emitters and mesh nodes and tears them all down once everything has faded.
 *  Lifecycle modeled on graphics/explosion.cpp. Purely visual (client-side):
 *  the props have no gameplay collision, so non-deterministic randomness is
 *  fine. */
class AsteroidImpact : public HitSFX
{
private:
    /** A mesh flung from the explosion, integrated ballistically each tick. */
    struct FlyingProp
    {
        scene::ISceneNode* node;
        core::vector3df    pos;        // world position (m)
        core::vector3df    vel;        // velocity (m/s)
        core::vector3df    rot;        // current euler rotation (deg)
        core::vector3df    ang_vel;    // tumble rate (deg/s)
        float              ground_y;   // remove once it falls back to here
        float              age;        // safety cap if it never lands
    };

    std::vector<ParticleEmitter*> m_emitters;
    std::vector<FlyingProp>       m_props;
    int m_remaining_ticks;   // emission window
    int m_total_ticks;       // overall lifetime (covers the slow cap fade-out)
    int m_emission_frames;

    void add(const char* file, const Vec3& at)
    {
        ParticleKind* pk = ParticleKindManager::get()->getParticles(file);
        if (!pk)
            return;
        ParticleEmitter* e = new ParticleEmitter(pk, at, NULL);
        e->getNode()->setPreGenerating(false);
        m_emitters.push_back(e);
    }

    /** Flings RAPTOR_COUNT meshes up and out from the blast, two of them in
     *  roughly opposite directions, each spinning on all axes. */
    void spawnProps(const Vec3& coord)
    {
        scene::IMesh* mesh = irr_driver->getMesh(
            file_manager->getAsset(FileManager::MODEL, RAPTOR_MODEL));
        if (!mesh)
            return;
        for (int i = 0; i < RAPTOR_COUNT; i++)
        {
            scene::ISceneNode* node =
                irr_driver->addMesh(mesh, "asteroid_raptor");
            if (!node)
                continue;
            node->setScale(core::vector3df(RAPTOR_SCALE));

            FlyingProp p;
            p.node     = node;
            p.ground_y = coord.getY();
            p.pos      = coord.toIrrVector() + core::vector3df(0.0f, 1.2f, 0.0f);
            // Launch up and outward in opposite-ish headings so the two
            // raptors arc out of the smoke column to either side, tumbling,
            // before falling back to the ground.
            float side  = (i % 2 == 0) ? 1.0f : -1.0f;
            float yaw   = side * (1.1f + (frand() * 0.6f - 0.3f));   // radians
            float horiz = 7.0f + frand() * 2.5f;                     // m/s out
            p.vel = core::vector3df(sinf(yaw) * horiz,
                                    11.5f + frand() * 2.5f,
                                    cosf(yaw) * horiz);
            p.rot = core::vector3df(frand() * 360.0f, frand() * 360.0f,
                                    frand() * 360.0f);
            p.ang_vel = core::vector3df((frand() * 2.0f - 1.0f) * 520.0f,
                                        (frand() * 2.0f - 1.0f) * 420.0f,
                                        (frand() * 2.0f - 1.0f) * 600.0f);
            p.age = 0.0f;
            node->setPosition(p.pos);
            node->setRotation(p.rot);
            // Relativity-stationary (velocity 0): keeps the props un-warped and
            // co-located with the rest of the (un-warped) explosion, and the
            // explicit-0 override path is stable - not the noisy estimator that
            // ghosted the raptors.
            SP::setNodeRelativityVelocity(node,
                                          core::vector3df(0.0f, 0.0f, 0.0f));
            m_props.push_back(p);
        }
    }

    /** Ballistic + tumble integration; removes each prop on ground contact
     *  (or after a safety timeout if it somehow never returns to ground). */
    void updateProps(float dt)
    {
        const float GRAVITY = 12.0f;   // m/s^2 (visible, ~2 s hang time)
        for (size_t i = 0; i < m_props.size(); )
        {
            FlyingProp& p = m_props[i];
            p.age += dt;
            p.vel.Y -= GRAVITY * dt;
            p.pos   += p.vel * dt;
            p.rot   += p.ang_vel * dt;
            if (p.pos.Y <= p.ground_y || p.age > 4.0f)
            {
                SP::clearNodeRelativityVelocity(p.node);
                irr_driver->removeNode(p.node);
                m_props[i] = m_props.back();
                m_props.pop_back();   // disappear on ground contact
            }
            else
            {
                p.node->setPosition(p.pos);
                p.node->setRotation(p.rot);
                SP::setNodeRelativityVelocity(p.node,
                                              core::vector3df(0.0f, 0.0f, 0.0f));
                ++i;
            }
        }
    }

public:
    AsteroidImpact(const Vec3& coord) : HitSFX(coord, "asteriod_impact")
    {
        if (RelativisticVFXManager::get())
            RelativisticVFXManager::get()->triggerLightEcho(coord);
        m_remaining_ticks = stk_config->time2Ticks(0.12f);
        m_total_ticks     = stk_config->time2Ticks(4.0f);
        m_emission_frames = 0;

        if (UserConfigParams::m_particles_effects > 1)
        {
            add("asteroid_flash.xml",         coord);
            add("explosion_asteroid.xml",     coord);
            add("asteroid_mushroom_stem.xml", coord);
            // Cap forms a few metres up so it sits atop the rising stem.
            add("asteroid_mushroom_cap.xml",  coord + Vec3(0.0f, 3.2f, 0.0f));
        }

        // Two raptors blasted out of the explosion, tumbling through the air.
        spawnProps(coord);
    }

    ~AsteroidImpact()
    {
        for (ParticleEmitter* e : m_emitters)
            delete e;
        for (FlyingProp& p : m_props)
        {
            SP::clearNodeRelativityVelocity(p.node);
            irr_driver->removeNode(p.node);
        }
    }

    virtual bool updateAndDelete(int ticks) OVERRIDE
    {
        HitSFX::updateAndDelete(ticks);
        m_emission_frames++;
        m_remaining_ticks -= ticks;
        m_total_ticks     -= ticks;

        updateProps(stk_config->ticks2Time(ticks));

        // Stop emission shortly after the burst (but keep a couple of frames
        // in case the framerate is very low), then let the already emitted
        // particles rise and fade out over the rest of the lifetime. The
        // STKParticle nodes self-animate, so no per-frame update is needed.
        if (m_remaining_ticks <= 0 && m_emission_frames > 2)
        {
            for (ParticleEmitter* e : m_emitters)
            {
                e->getNode()->getEmitter()->setMinParticlesPerSecond(0);
                e->getNode()->getEmitter()->setMaxParticlesPerSecond(0);
            }
        }
        // Stay alive until the cloud has faded AND every raptor has landed, so
        // none get popped out of the air on teardown.
        return m_total_ticks <= 0 && m_props.empty();
    }
};   // AsteroidImpact
}   // namespace
#endif

#include "utils/log.hpp" //TODO: remove after debugging is done

float Asteroid::m_st_max_distance_squared;
float Asteroid::m_gravity;

Asteroid::Asteroid (AbstractKart *kart) : Flyable(kart, PowerupManager::POWERUP_ASTEROID)
{
    m_target = NULL;
    m_has_trail = false;
}   // Asteroid

// ----------------------------------------------------------------------------
Asteroid::~Asteroid()
{
}   // ~Asteroid

// ----------------------------------------------------------------------------
/** Per-rendered-frame update. Adds the re-entry plasma tail: a bright
 *  incandescent core and a darker trailing smoke wake. Both are shed into world
 *  space where the asteroid is seen, so they stream out behind it.
 */
void Asteroid::updateGraphics(float dt)
{
    Flyable::updateGraphics(dt);

#ifndef SERVER_ONLY
    if (!m_has_trail && getNode() && !GUIEngine::isNoGraphics())
    {
        SP::addProjectileTrail(getNode(), "asteroid_plasma.xml");
        SP::addProjectileTrail(getNode(), "asteroid_smoke.xml");
        m_has_trail = true;
    }
#endif
}   // updateGraphics

// -----------------------------------------------------------------------------
/** Initialises the object from an entry in the powerup.xml file.
 *  \param node The xml node for this object.
 *  \param asteroid_model The mesh model of the asteroid.
 */
void Asteroid::init(const XMLNode &node, scene::IMesh *asteroid_model)
{
    Flyable::init(node, asteroid_model, PowerupManager::POWERUP_ASTEROID);
    float max_distance        = 80.0f;
    m_gravity                 = 9.8f;

    // Keep the original collision envelope for launch offset and collision
    // shape so asteroid visuals don't change the classic arc/seek behaviour.
    const std::string legacy_model =
        file_manager->getAsset(FileManager::MODEL, "asteroid_collision.spm");
    scene::IMesh* legacy_collision_model = irr_driver->getMesh(legacy_model);
    if (legacy_collision_model != NULL)
    {
        Vec3 min, max;
        MeshTools::minMax3D(legacy_collision_model, &min, &max);
        m_st_extend[PowerupManager::POWERUP_ASTEROID] = btVector3(max-min);
    }

    node.get("max-distance",    &max_distance  );
    m_st_max_distance_squared = max_distance*max_distance;
}   // init

// ----------------------------------------------------------------------------
/** Callback from the physics in case that a kart or physical object is hit.
 *  The asteroid triggers an explosion when hit.
 *  \param kart The kart hit (NULL if no kart was hit).
 *  \param object The object that was hit (NULL if none).
 *  \returns True if there was actually a hit (i.e. not owner, and target is
 *           not immune), false otherwise.
 */
bool Asteroid::hit(AbstractKart* kart, PhysicalObject* obj)
{
    bool was_real_hit = Flyable::hit(kart, obj);
    if(was_real_hit)
    {
        if(kart && kart->isShielded())
        {
            kart->decreaseShieldTime();
            return false; //Not sure if a shield hit is a real hit.
        }
        // Direct hit only here: handles the direct kart's full stun plus
        // scoring/achievements and track-object impulses. The oversized area
        // stun is applied separately so the asteroid's blast/stun radius is
        // much larger than the normal per-kart explosion radius.
        explode(kart, obj, /*secondary_hits*/false);
        applyBigBlast(kart);
    }

    return was_real_hit;
}   // hit

// ----------------------------------------------------------------------------
/** Asteroid-specific oversized detonation: stuns every (non-owner,
 *  non-teammate) kart within ASTEROID_BLAST_RADIUS with a full explosion
 *  animation. Passing direct_hit=true bypasses the normal per-kart explosion
 *  radius gate (~6) and applies the full, un-halved stun duration, giving the
 *  asteroid a markedly larger blast and stun footprint than other powerups.
 *  \param direct_hit The kart already handled by explode() (skipped here).
 */
void Asteroid::applyBigBlast(const AbstractKart* direct_hit)
{
    World* world = World::getWorld();
    if (!world)
        return;
    const Vec3 pos = getXYZ();
    const float r2 = ASTEROID_BLAST_RADIUS * ASTEROID_BLAST_RADIUS;
    for (unsigned int i = 0; i < world->getNumKarts(); i++)
    {
        AbstractKart* k = world->getKart(i);
        if (k == direct_hit || k == m_owner)
            continue;
        if (k->isGhostKart() || k->getKartAnimation())
            continue;
        if (world->hasTeam() && m_owner &&
            world->getKartTeam(k->getWorldKartId()) ==
            world->getKartTeam(m_owner->getWorldKartId()))
            continue;
        if (pos.distance2(k->getXYZ()) > r2)
            continue;
        ExplosionAnimation::create(k, pos, /*direct_hit*/true);
    }
}   // applyBigBlast

// ----------------------------------------------------------------------------
HitEffect* Asteroid::getHitEffect() const
{
    if (GUIEngine::isNoGraphics())
        return NULL;
    if (m_deleted_once)
        return NULL;
#ifndef SERVER_ONLY
    // Procedural flash + fireball + rising mushroom cloud on landing. Use the
    // smoothed (rendered) position, not the raw physics position, so the
    // explosion spawns exactly where the mesh is drawn rather than slightly
    // ahead of it.
    const Vec3 position = getSmoothedXYZ();
    return new DelayedHitEffect(position, m_owner,
        [position]() { return new AsteroidImpact(position); });
#else
    return new Explosion(getXYZ(), "explosion", "explosion_asteroid.xml");
#endif
}   // getHitEffect

// ----------------------------------------------------------------------------
/** The speed along the road with which a kart throws an asteroid. */
float Asteroid::getLaunchSpeed(const AbstractKart* kart, bool backwards)
{
    const float c_light = getLightSpeed(kart->getXYZ());
    float speed = backwards ? -kart->getSpeed() : kart->getSpeed();
    speed = std::max(-0.95f * c_light, std::min(speed, 0.95f * c_light));
    const float throw_speed = std::min(0.8f * c_light,
                                       16.0f + 1.2f * std::max(0.0f, speed));
    return std::max(1.0f,
        Spacetime::addVelocities(speed, throw_speed, c_light));
}   // getLaunchSpeed

// ----------------------------------------------------------------------------
/** If it reaches a kart before it would have to be thrown too high. A kart that
 *  is almost as fast as light can only be hit from nearby. */
bool Asteroid::canHitInTime(const AbstractKart* from, const AbstractKart* to,
                            bool backwards)
{
    const Vec3 direction = to->getXYZ() - from->getXYZ();
    const float distance = direction.length();
    if (distance < 0.1f)
        return false;
    const float closing = getLaunchSpeed(from, backwards) -
        Vec3(to->getVelocity()).dot(direction / distance);
    return closing > 0.0f && distance / closing < MAX_AIM_TIME;
}   // canHitInTime

// ----------------------------------------------------------------------------
/** The speed upwards counts, too. */
void Asteroid::limitLaunchSpeed(float c_light)
{
    const float speed = m_initial_velocity.length();
    if (speed > MAX_BETA * c_light)
        m_initial_velocity *= MAX_BETA * c_light / speed;
}   // limitLaunchSpeed

// ----------------------------------------------------------------------------
/** While it falls it gets faster, but it never reaches the speed of light. */
bool Asteroid::updateAndDelete(int ticks)
{
    const bool is_over = Flyable::updateAndDelete(ticks);
    if (!is_over && m_has_server_state && !hasAnimation())
    {
        const btVector3 velocity = m_body->getLinearVelocity();
        const float max_speed = MAX_BETA * getLightSpeed(getXYZ());
        if (velocity.length2() > max_speed * max_speed)
            m_body->setLinearVelocity(velocity * (max_speed / velocity.length()));
    }
    return is_over;
}   // updateAndDelete

// ----------------------------------------------------------------------------
void Asteroid::onFireFlyable()
{
    Flyable::onFireFlyable();
    // On the Mobius track the surface "down" curves as the asteroid flies, so
    // it must follow the strip's local gravity. That adaptation lives in
    // Flyable::updateAndDelete but is gated on terrain info, so enable terrain
    // info on Mobius (otherwise the fixed launch-time gravity makes the rock
    // fly off over the strip or plough straight into it). Normal tracks keep
    // the simple ballistic arc with terrain info off.
    setDoTerrainInfo(MobiusSurface::isActive());

    btVector3 gravity_vector;
    btQuaternion q = m_owner->getTrans().getRotation();
    gravity_vector = Vec3(0, -1, 0).rotate(q.getAxis(), q.getAngle());
    gravity_vector = gravity_vector.normalize() * m_gravity;
    // A bit of a hack: the mass of this kinematic object is still 1.0
    // (see flyable), which enables collisions. I tried setting
    // collisionFilterGroup/mask, but still couldn't get this object to
    // collide with the track. By setting the mass to 1, collisions happen.
    // (if bullet is compiled with _DEBUG, a warning will be printed the first
    // time a homing-track collision happens).
    float forward_offset=m_owner->getKartLength()/2.0f + m_extend.getZ()/2.0f;

    float up_velocity = m_speed/7.0f;

    // It is thrown with this speed relative to the kart, which is always less
    // than the speed of light. The velocities are added as in relativity, so
    // it is also slower than light for the track.
    const bool  backwards = m_owner->getControls().getLookBack();
    const float c_light = getLightSpeed(m_owner->getXYZ());
    m_speed = getLaunchSpeed(m_owner, backwards);

    btTransform trans = m_owner->getTrans();

    float heading=m_owner->getHeading();
    float pitch = m_owner->getTerrainPitch(heading);

    // Find closest kart in front of the current one
    const AbstractKart *closest_kart=NULL;
    Vec3        direction;
    float       kart_dist_squared;
    getClosestKart(&closest_kart, &kart_dist_squared, &direction,
                   m_owner /* search in front of this kart */, backwards);

    // aim at this kart if 1) it's not too far, 2) if the aimed kart's speed
    // allows the projectile to catch up with it
    //
    // this code finds the correct angle and upwards velocity to hit an opponents'
    // vehicle if they were to continue travelling in the same direction and same speed
    // (barring any obstacles in the way of course)
    if(closest_kart != NULL && kart_dist_squared < m_st_max_distance_squared &&
        canHitInTime(m_owner, closest_kart, backwards))
    {
        m_target = (AbstractKart*)closest_kart;

        float fire_angle     = 0.0f;
        getLinearKartItemIntersection (m_owner->getXYZ(), closest_kart,
                                       m_speed, m_gravity, forward_offset,
                                       &fire_angle, &up_velocity);

        // apply transformation to the bullet object (without pitch)
        btQuaternion q;
        q = trans.getRotation() * btQuaternion(btVector3(0, 1, 0), fire_angle);
        trans.setRotation(q);
        m_initial_velocity = Vec3(0.0f, up_velocity, m_speed);
        limitLaunchSpeed(c_light);

        createPhysics(forward_offset, m_initial_velocity,
                      new btCylinderShape(0.5f*m_extend),
                      0.5f /* restitution */, gravity_vector,
                      true /* rotation */, false /* backwards */, &trans);
    }
    else
    {
        m_target = NULL;
        // kart is too far to be hit. so throw the projectile in a generic way,
        // straight ahead, without trying to hit anything in particular
        trans = m_owner->getAlignedTransform(pitch);

        m_initial_velocity = Vec3(0.0f, up_velocity, m_speed);
        limitLaunchSpeed(c_light);

        createPhysics(forward_offset, m_initial_velocity,
                      new btCylinderShape(0.5f*m_extend),
                      0.5f /* restitution */, gravity_vector,
                      true /* rotation */, backwards, &trans);
    }

    //do not adjust height according to terrain
    setAdjustUpVelocity(false);
    m_body->setActivationState(DISABLE_DEACTIVATION);
    m_body->clearForces();
    m_body->applyTorque(btVector3(5.0f, -3.0f, 7.0f));
}   // onFireFlyable
