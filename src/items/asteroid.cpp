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
#include "graphics/mini_wormhole.hpp"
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
#include "items/projectile_manager.hpp"
#include "karts/explosion_animation.hpp"
#include "modes/linear_world.hpp"
#include "modes/world.hpp"
#include "network/network_string.hpp"
#include "physics/triangle_mesh.hpp"
#include "relativity/relativity_math.hpp"
#include "relativity/spacetime_field.hpp"
#include "tracks/drive_graph.hpp"
#include "tracks/drive_node.hpp"
#include "tracks/mobius_surface.hpp"
#include "tracks/track.hpp"
#include "utils/constants.hpp"
#include "utils/random_generator.hpp"

#include <algorithm>
#include <cstdlib>
#include <vector>

// Radius (world units) within which the asteroid's landing detonation stuns
// karts. The normal per-kart explosion radius is ~6, so this gives the
// asteroid a markedly larger blast/stun footprint (see applyBigBlast).
static const float ASTEROID_BLAST_RADIUS = 12.0f;
/** How long the wormhole is open until it comes out. */
static const float WAIT_TIME = 0.15f;
/** How long the wormhole stays open after that. */
static const float CLOSE_TIME = 0.45f;
/** The exit is this far above the road: two and a half metres, where the speed
 *  of light is five metres per second. Light needs longer to a higher one. */
static const float EXIT_HEIGHT = 10.0f;
/** Its speed at the exit compared to the speed of light, and the highest one
 *  if there are no relativistic effects. */
static const float EXIT_BETA = 0.95f;
static const float MAX_EXIT_SPEED = 25.0f;
/** It falls at least with this part of the speed of light, and moves along with
 *  its target with the rest. */
static const float MIN_FALL_BETA = 0.4f;
/** If there is no target, it comes out this far ahead of its owner. */
static const float EXIT_DISTANCE = 2.5f;
/** If light doesn't reach the target within this time, there is no target. */
static const float MAX_SEARCH_TIME = 5.0f;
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
    m_is_out = false;
    m_has_wormhole_effect = false;
    m_open_ticks = -1;
    m_start = m_mouth = m_exit_velocity = m_exit_gravity = btVector3(0.0f, 0.0f, 0.0f);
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
    if (!getNode() || !m_has_server_state || GUIEngine::isNoGraphics())
        return;
    if (!m_has_wormhole_effect && m_open_ticks >= 0 &&
        (int)m_ticks_since_thrown >= m_open_ticks)
    {
        const double opened = stk_config->ticks2Time(
            World::getWorld()->getTicksSinceStart() -
            (int)m_ticks_since_thrown + m_open_ticks);
        ProjectileManager::get()->addHitEffect(new MiniWormhole(m_mouth, m_owner,
            opened, opened + WAIT_TIME + CLOSE_TIME));
        m_has_wormhole_effect = true;
    }
    // Its images start when it comes out. It often lands before the light of
    // that arrives, so this must not wait until it is seen.
    getNode()->setVisible(m_is_out);
    if (!m_has_trail && m_is_out)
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
    if (!m_is_out)
        return false;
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
/** The wormhole can open above any kart that isn't too far away, and that light
 *  can catch up with soon. */
bool Asteroid::canReach(const AbstractKart* from, const AbstractKart* to)
{
    const Vec3 delta = to->getXYZ() - from->getXYZ();
    const float distance = delta.length();
    if (distance * distance >= m_st_max_distance_squared)
        return false;
    if (distance < 0.1f)
        return true;
    const float closing = getLightSpeed(from->getXYZ()) -
        Vec3(to->getVelocity()).dot(delta) / distance;
    return distance < 0.8f * MAX_SEARCH_TIME * closing;
}   // canReach

// ----------------------------------------------------------------------------
namespace
{
    /** Finds the track on a line. */
    bool findTrack(const btVector3& from, const btVector3& to, Vec3* point)
    {
        const Material* material = NULL;
        Vec3 hit;
        Track::getCurrentTrack()->getTriangleMesh().castRay(from, to, &hit,
                                                            &material);
        if (!material)
            return false;
        *point = hit;
        return true;
    }   // findTrack

    // ------------------------------------------------------------------------
    /** Follows the road from a kart, and stays on the same side of it.
     *  \return False if there is no road, or if the kart drives backwards. */
    bool followRoad(const AbstractKart* kart, float distance, btVector3* point)
    {
        LinearWorld* world = dynamic_cast<LinearWorld*>(World::getWorld());
        DriveGraph* graph = DriveGraph::get();
        if (!world || !graph)
            return false;
        int sector = world->getSectorForKart(kart);
        if (sector == Graph::UNKNOWN_SECTOR || sector < 0)
            return false;
        const DriveNode* node = graph->getNode(sector);
        btVector3 start = node->getLowerCenter();
        btVector3 way = node->getUpperCenter() - start;
        float length = way.length();
        const btVector3 velocity = kart->getVelocity();
        if (length < 0.01f || way.dot(velocity) <= 0.5f * length *
            velocity.length())
            return false;
        way /= length;
        const btVector3 offset = kart->getXYZ() - start;
        const float side =
            offset.dot(btVector3(node->getNormal()).cross(way));
        distance += std::max(0.0f, std::min(length, (float)offset.dot(way)));
        for (int i = 0; i < 100 && distance > length; i++)
        {
            if (node->getNumberOfSuccessors() == 0)
                return false;
            distance -= length;
            node = graph->getNode(node->getSuccessor(0));
            start = node->getLowerCenter();
            way = node->getUpperCenter() - start;
            length = std::max(0.01f, (float)way.length());
            way /= length;
        }
        const float max_side = std::max(0.0f, 0.5f * node->getPathWidth() - 1.0f);
        *point = start + way * std::min(distance, length) +
            btVector3(node->getNormal()).cross(way) *
            std::max(-max_side, std::min(max_side, side));
        return true;
    }   // followRoad
}   // namespace

// ----------------------------------------------------------------------------
/** Finds a place for the exit above the road ahead of the target, and the
 *  velocity with which the asteroid falls onto it. It moves along with the
 *  target while it falls, so that the exit doesn't have to be far ahead.
 */
void Asteroid::findExit(const AbstractKart* target)
{
    btVector3 up = target->getNormal();
    if (up.y() > 0.7f)
        up = btVector3(0.0f, 1.0f, 0.0f);
    const btVector3 xyz = target->getXYZ();
    const btVector3 velocity = target->getVelocity();
    auto getRoad = [&](float time)
    {
        btVector3 place;
        Vec3 point;
        if (!followRoad(target, velocity.length() * time, &place))
        {
            place = xyz + velocity * time;
            // Not behind a wall
            if (findTrack(xyz + up, place + up, &point))
                place = xyz + (btVector3(point) - up - xyz) * 0.8f;
        }
        if (findTrack(place + up * 3.0f, place - up * 20.0f, &point))
            return btVector3(point);
        return xyz;
    };
    const btVector3 below = getRoad(WAIT_TIME);
    // Below bridges and in tunnels
    const float radius = 2.0f;
    float height = EXIT_HEIGHT;
    Vec3 point;
    if (findTrack(below + up, below + up * (EXIT_HEIGHT + radius), &point))
    {
        height = std::max(3.0f,
            (float)(btVector3(point) - below).dot(up) - radius);
    }
    // Nothing can be outside of the track
    const Vec3 *min, *max;
    Track::getCurrentTrack()->getAABB(&min, &max);
    if (up.y() > 0.7f)
    {
        height = std::max(1.0f,
            std::min(height, max->getY() - 1.0f - (float)below.y()));
    }

    const float c_light = getLightSpeed(xyz);
    float fall_speed = MAX_EXIT_SPEED;
    if (Relativity::isEnabled())
    {
        const float speed = std::min((float)velocity.length(),
                                     EXIT_BETA * c_light);
        fall_speed = std::max(MIN_FALL_BETA * c_light, std::sqrt(
            EXIT_BETA * EXIT_BETA * c_light * c_light - speed * speed));
    }
    const float fall_time = height / fall_speed;
    m_mouth = below + up * height;
    m_exit_velocity = (getRoad(WAIT_TIME + fall_time) - m_mouth) / fall_time;
    m_exit_gravity = up * -m_gravity;
    if (Relativity::isEnabled() &&
        m_exit_velocity.length() > EXIT_BETA * c_light)
        m_exit_velocity = limitFall(m_exit_velocity, EXIT_BETA * c_light);
}   // findExit

// ----------------------------------------------------------------------------
/** Without a target it still doesn't come from the kart: it comes out ahead of
 *  it, as if it had been thrown from there. The body already has the velocity
 *  of such a throw. */
void Asteroid::findExitAhead(bool backwards)
{
    const btVector3 start = m_body->getWorldTransform().getOrigin();
    const btVector3 up = m_owner->getNormal();
    // The owner drives on until light has arrived there
    const float c_light = getLightSpeed(m_owner->getXYZ());
    float speed = m_owner->getSpeed();
    if (backwards)
        speed = -speed;
    speed = std::max(0.0f, std::min(speed, 0.9f * c_light));
    const float wait_time = WAIT_TIME +
        (EXIT_DISTANCE + 2.0f + speed * WAIT_TIME) / (c_light - speed);
    const btVector3 way = m_owner->getTrans().getBasis().getColumn(2) *
        (backwards ? -EXIT_DISTANCE : EXIT_DISTANCE) +
        btVector3(m_owner->getVelocity()) * wait_time + up * 1.5f;
    m_exit_velocity = m_body->getLinearVelocity();
    m_exit_gravity = m_body->getGravity();
    // Not behind a wall or below a slope
    m_mouth = start + way;
    Vec3 point;
    if (findTrack(start + up, m_mouth, &point))
        m_mouth = start + up + (btVector3(point) - start - up) * 0.7f;
    if (findTrack(m_mouth + up * 0.5f, m_mouth - up * 1.5f, &point))
        m_mouth = btVector3(point) + up * 1.5f;
}   // findExitAhead

// ----------------------------------------------------------------------------
/** The exit opens above the target as soon as light from the shot arrives there.
 *  So the shot can be its cause for all observers, and its owner sees how the
 *  asteroid comes out and falls. */
void Asteroid::search()
{
    const float time = stk_config->ticks2Time(m_ticks_since_thrown);
    if (m_target)
    {
        const btVector3 mouth = m_mouth;
        const btVector3 velocity = m_exit_velocity;
        const btVector3 gravity = m_exit_gravity;
        const AbstractKart* target = (const AbstractKart*)m_target;
        // Only if it is worth the effort
        const float reach = getLightSpeed(m_start) * time;
        if (target->getXYZ().distance(Vec3(m_start)) < reach)
        {
            findExit(target);
            if (m_mouth.distance(m_start) <= reach)
            {
                open();
                return;
            }
        }
        m_mouth = mouth;
        m_exit_velocity = velocity;
        m_exit_gravity = gravity;
        if (time < MAX_SEARCH_TIME)
            return;
        setDoTerrainInfo(MobiusSurface::isActive());
        m_target = NULL;
    }
    if (m_mouth.distance(m_start) <= getLightSpeed(m_start) * time)
        open();
}   // search

// ----------------------------------------------------------------------------
void Asteroid::open()
{
    m_open_ticks = m_ticks_since_thrown;
    static const bool log = getenv("MK_GIVE_POWERUP") != NULL;
    if (!log || !m_target)
        return;
    const AbstractKart* target = (const AbstractKart*)m_target;
    const Vec3 ahead(m_mouth - target->getXYZ());
    Log::info("Asteroid", "MOUTH for kart %d with speed %.1f after %.2f s, "
        "%.1f from the shot, %.1f ahead and %.1f above.",
        target->getWorldKartId(), target->getSpeed(),
        stk_config->ticks2Time(m_open_ticks), m_mouth.distance(m_start),
        ahead.length_2d(), ahead.getY());
}   // open

// ----------------------------------------------------------------------------
/** It stays at the mouth until this is wide open. */
void Asteroid::waitInWormhole()
{
    const btVector3 zero(0.0f, 0.0f, 0.0f);
    btTransform t = m_body->getWorldTransform();
    t.setOrigin(m_mouth);
    m_body->setCenterOfMassTransform(t);
    m_body->setInterpolationWorldTransform(t);
    m_motion_state->setWorldTransform(t);
    m_body->setLinearVelocity(zero);
    m_body->setInterpolationLinearVelocity(zero);
    m_body->setGravity(zero);
    setTrans(t);
    updateContact();
}   // waitInWormhole

// ----------------------------------------------------------------------------
/** Until it is out it can't push anything away. */
void Asteroid::updateContact()
{
    const int flags = m_body->getCollisionFlags();
    m_body->setCollisionFlags(m_is_out ?
        flags & ~btCollisionObject::CF_NO_CONTACT_RESPONSE :
        flags | btCollisionObject::CF_NO_CONTACT_RESPONSE);
}   // updateContact

// ----------------------------------------------------------------------------
/** If it uses the gravity depends on its target, which a client can guess
 *  wrongly. So this only depends on the track. */
bool Asteroid::hasGravityInState() const
{
    return MobiusSurface::isActive();
}   // hasGravityInState

// ----------------------------------------------------------------------------
void Asteroid::comeOut()
{
    m_is_out = true;
    waitInWormhole();
    m_body->setLinearVelocity(m_exit_velocity);
    m_body->setInterpolationLinearVelocity(m_exit_velocity);
    m_body->setGravity(m_exit_gravity);
}   // comeOut

// ----------------------------------------------------------------------------
BareNetworkString* Asteroid::saveState(std::vector<std::string>* ru)
{
    BareNetworkString* buffer = Flyable::saveState(ru);
    if (!buffer)
        return NULL;
    buffer->addUInt8((m_is_out ? 1 : 0) | (doesTerrainInfo() ? 2 : 0))
        .addUInt16((uint16_t)(int16_t)m_open_ticks).addUInt8(m_target ?
            (uint8_t)((AbstractKart*)m_target)->getWorldKartId() : 255)
        .add(Vec3(m_start))
        .add(Vec3(m_mouth))
        .add(Vec3(m_exit_velocity)).add(Vec3(m_exit_gravity));
    return buffer;
}   // saveState

// ----------------------------------------------------------------------------
void Asteroid::restoreState(BareNetworkString *buffer, int count)
{
    Flyable::restoreState(buffer, count);
    const uint8_t flags = buffer->getUInt8();
    m_is_out        = (flags & 1) != 0;
    setDoTerrainInfo((flags & 2) != 0);
    m_open_ticks    = (int16_t)buffer->getUInt16();
    const uint8_t target = buffer->getUInt8();
    m_target = target < World::getWorld()->getNumKarts() ?
        World::getWorld()->getKart(target) : NULL;
    m_start         = buffer->getVec3();
    m_mouth         = buffer->getVec3();
    m_exit_velocity = buffer->getVec3();
    m_exit_gravity  = buffer->getVec3();
    if (!hasAnimation())
    {
        updateContact();
        m_body->setGravity(m_is_out ? m_exit_gravity
                                    : btVector3(0.0f, 0.0f, 0.0f));
    }
}   // restoreState

// ----------------------------------------------------------------------------
/** The speed upwards counts, too. */
void Asteroid::limitLaunchSpeed(float c_light)
{
    const float speed = m_initial_velocity.length();
    if (speed > MAX_BETA * c_light)
        m_initial_velocity *= MAX_BETA * c_light / speed;
}   // limitLaunchSpeed

// ----------------------------------------------------------------------------
/** Limits a velocity without losing the speed along the road, if possible. */
btVector3 Asteroid::limitFall(const btVector3& velocity, float max_speed) const
{
    btVector3 down = m_exit_gravity;
    if (down.length2() < 0.0001f)
        return velocity * (max_speed / velocity.length());
    down.normalize();
    const float fall = velocity.dot(down);
    const btVector3 along = velocity - down * fall;
    const float min_fall = std::min(std::fabs(fall), MIN_FALL_BETA * max_speed);
    const float max_along =
        std::sqrt(max_speed * max_speed - min_fall * min_fall);
    const float along_speed = std::min((float)along.length(), max_along);
    const float new_fall = std::sqrt(std::max(0.0f,
        max_speed * max_speed - along_speed * along_speed));
    btVector3 limited = down * (fall < 0.0f ? -new_fall : new_fall);
    if (along_speed > 0.001f)
        limited += along.normalized() * along_speed;
    return limited;
}   // limitFall

// ----------------------------------------------------------------------------
/** While it falls it gets faster, but it never reaches the speed of light. */
bool Asteroid::updateAndDelete(int ticks)
{
    const bool is_over = Flyable::updateAndDelete(ticks);
    if (!is_over && m_has_server_state && !hasAnimation())
    {
        if (!m_is_out)
        {
            if (m_open_ticks < 0)
                search();
            if (m_open_ticks < 0 || (int)m_ticks_since_thrown <
                m_open_ticks + stk_config->time2Ticks(WAIT_TIME))
                waitInWormhole();
            else
                comeOut();
        }
        const btVector3 velocity = m_body->getLinearVelocity();
        const float max_speed = MAX_BETA * getLightSpeed(getXYZ());
        if (velocity.length2() > max_speed * max_speed)
            m_body->setLinearVelocity(limitFall(velocity, max_speed));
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
    // A fall onto a target is straight, too.
    m_is_out = false;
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

    // The nearest kart ahead, or behind if the driver looks back
    const AbstractKart* target = findTarget(m_owner, backwards,
                                            std::sqrt(m_st_max_distance_squared));
    if (target && !canReach(m_owner, target))
        target = NULL;
    m_target = (AbstractKart*)target;
    setDoTerrainInfo(MobiusSurface::isActive() && !target);

    const float pitch = m_owner->getTerrainPitch(m_owner->getHeading());
    const btTransform trans = m_owner->getAlignedTransform(pitch);
    m_initial_velocity = Vec3(0.0f, up_velocity, m_speed);
    limitLaunchSpeed(c_light);
    createPhysics(forward_offset, m_initial_velocity,
                  new btCylinderShape(0.5f*m_extend),
                  0.5f /* restitution */, gravity_vector,
                  true /* rotation */, backwards, &trans);
    m_start = m_owner->getXYZ();
    m_open_ticks = -1;
    m_has_wormhole_effect = false;
    findExitAhead(backwards);
    waitInWormhole();

    //do not adjust height according to terrain
    setAdjustUpVelocity(false);
    m_body->setActivationState(DISABLE_DEACTIVATION);
    m_body->clearForces();
    m_body->applyTorque(btVector3(5.0f, -3.0f, 7.0f));
}   // onFireFlyable
