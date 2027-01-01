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

#include "achievements/achievements_status.hpp"
#include "config/stk_config.hpp"
#include "config/user_config.hpp"
#include "graphics/camera/camera_normal.hpp"
#include "graphics/delayed_hit_effect.hpp"
#include "graphics/explosion.hpp"
#include "graphics/flash_scale.hpp"
#include "graphics/glow_mesh.hpp"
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
#include "karts/controller/controller.hpp"
#include "items/projectile_manager.hpp"
#include "karts/explosion_animation.hpp"
#include "modes/linear_world.hpp"
#include "modes/world.hpp"
#include "network/network_string.hpp"
#include "physics/triangle_mesh.hpp"
#include "race/race_manager.hpp"
#include "relativity/relativity_math.hpp"
#include "relativity/spacetime_field.hpp"
#include "tracks/drive_graph.hpp"
#include "tracks/drive_node.hpp"
#include "tracks/mobius_surface.hpp"
#include "tracks/track.hpp"
#include "utils/constants.hpp"
#include "utils/random_generator.hpp"
#include "utils/test_env.hpp"

#include <algorithm>
#include <cstdlib>
#include <vector>

// Radius (world units) within which the asteroid's landing detonation stuns
// karts. The normal per-kart explosion radius is ~6, so this gives the
// asteroid a markedly larger blast/stun footprint (see applyBigBlast).
static const float ASTEROID_BLAST_RADIUS = 12.0f;
/** How long the wormhole is open until it comes out. */
static const float WAIT_TIME = 0.4f;
/** How long the wormhole stays open after that. */
static const float CLOSE_TIME = 0.8f;
/** The exit is this far above the road. */
static const float EXIT_HEIGHT = 22.0f;
/** Its highest speed at the exit compared to the speed of light, and the speed
 *  if there are no relativistic effects. */
static const float EXIT_BETA = 0.95f;
static const float MAX_EXIT_SPEED = 14.0f;
/** The speed downwards compared to the speed of light, at the exit and if it needs
 *  its speed to keep up with the target. */
static const float FALL_BETA = 0.5f;
static const float MIN_FALL_BETA = 0.35f;
/** The speed along the road compared to the speed of light, towards the target. So
 *  the exit is well ahead of the target, and they meet head-on. Like this it can
 *  hit a kart near the speed of light and is still slower than light. The exit is
 *  high, so it also has to be far enough away for the driver behind to see it. */
static const float MEET_BETA = 0.45f;
/** Without a target it lands at a random place on the road, where the owner sees
 *  the whole fall. This is how far away from the owner that is, at least and at
 *  most, when it lands. */
static const float MIN_RANDOM_DISTANCE = 30.0f;
static const float MAX_RANDOM_DISTANCE = 45.0f;
/** It never lands closer than this to where its owner will be, if possible. */
static const float MIN_SEEN_DISTANCE = 8.0f;
/** The asteroid is drawn larger than it is for the physics. */
static const float DRAWN_SCALE = 1.8f;
/** The shot goes through the wormhole itself, whose other end already follows the
 *  target. Light outside of it would hardly catch up with a fast kart. So this is
 *  the longest time until the wormhole opens, however far away the target is. */
static const float MAX_OPEN_TIME = 0.3f;
/** If something else has just hit the target, the wormhole waits until the kart is
 *  back on the road, but not longer than this. */
static const float MAX_WAIT_TIME = 3.0f;
/** Computer drivers don't aim at karts that are farther away. */
static const float AI_DISTANCE = 50.0f;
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

// ----------------------------------------------------------------------------
/** Finds the track on a line. */
static bool findTrack(const btVector3& from, const btVector3& to, Vec3* point)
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

#ifndef SERVER_ONLY
static const char* ROCK_MODEL = "asteroid-meshy.spm";
static const int   ROCK_COUNT = 12;
/** The last dinosaurs, which the impact throws into the air. */
static const char* DINOSAUR_MODELS[] = { "dinosaur-tyrannosaurus.spm",
    "dinosaur-triceratops.spm", "dinosaur-sauropod.spm" };
static const int   DINOSAUR_COUNT = 6;
/** What was thrown up shrinks in this time after it has landed. */
static const float LANDED_TIME = 0.25f;
/** A ring of light runs along the road, this far and in this time. */
static const float SHOCK_RADIUS = 24.0f;
static const float SHOCK_TIME   = 0.8f;
/** The cameras within this distance shake. */
static const float SHAKE_DISTANCE = 70.0f;
#endif

#ifndef SERVER_ONLY
namespace
{
inline float frand() { return (float)rand() / (float)RAND_MAX; }   // 0..1

/** Layered impact effect for the asteroid landing: a brief white-hot
 *  procedural flash, the warm fireball, a rising mushroom cloud (a narrow stem
 *  plus a billowing cap spawned above it), and pieces of rock and dinosaurs flung
 *  from the blast that tumble through the air and vanish when they have landed. Owns its
 *  particle emitters and mesh nodes and tears them all down once everything has
 *  faded.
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
        float              age;        // safety cap if it never lands
        float              scale;
        float              landed;     // time since it landed, or -1
    };

    /** The ring and the flash. */
    GlowMesh                     m_glow;
    std::vector<GlowMesh::Point> m_ribbon;
    const Vec3                   m_coord, m_up;
    /** Two directions along the road. */
    core::vector3df              m_right, m_forward;
    float                        m_glow_time;

    std::vector<ParticleEmitter*> m_emitters;
    std::vector<FlyingProp>       m_props;
    int m_remaining_ticks;   // emission window
    int m_total_ticks;       // overall lifetime (covers the slow cap fade-out)
    int m_emission_frames;

    /** Finds two directions along the road, which can also be upside down. */
    void findDirections()
    {
        const core::vector3df up = m_up.toIrrVector();
        m_right = up.crossProduct(core::vector3df(0.0f, 0.0f, 1.0f));
        if (m_right.getLengthSQ() < 0.01f)
            m_right = up.crossProduct(core::vector3df(1.0f, 0.0f, 0.0f));
        m_right.normalize();
        m_forward = m_right.crossProduct(up);
    }

    /** Converts a vector to the world.
     *  \param y Upwards from the road. */
    core::vector3df toWorld(float x, float y, float z) const
    {
        return m_right * x + m_up.toIrrVector() * y + m_forward * z;
    }

    void add(const char* file, const Vec3& at)
    {
        ParticleKind* pk = ParticleKindManager::get()->getParticles(file);
        if (!pk)
            return;
        ParticleEmitter* e = new ParticleEmitter(pk, at, NULL);
        e->getNode()->setPreGenerating(false);
        // The smoke rises from the road, which can be upside down
        const core::vector3df up = m_up.toIrrVector();
        if (up.Y < 0.999f)
        {
            core::quaternion q;
            q.rotationFromTo(core::vector3df(0.0f, 1.0f, 0.0f), up);
            core::vector3df rotation;
            q.toEuler(rotation);
            e->setRotation(Vec3(rotation * core::RADTODEG));
            e->getNode()->updateAbsolutePosition();
        }
        m_emitters.push_back(e);
    }

    /** Throws something up and outwards.
     *  \param yaw Direction along the road.
     *  \param along Speed along the road.
     *  \param upwards Speed away from the road.
     *  \param spin The highest rate at which it tumbles (degrees/s). */
    void throwUp(const char* model, const char* name, float scale, float yaw,
                 float along, float upwards, float spin)
    {
        scene::IMesh* mesh = irr_driver->getMesh(
            file_manager->getAsset(FileManager::MODEL, model));
        scene::ISceneNode* node = mesh ? irr_driver->addMesh(mesh, name) : NULL;
        if (!node)
            return;
        FlyingProp p;
        p.node    = node;
        p.pos     = m_coord.toIrrVector() + toWorld(0.0f, 0.8f, 0.0f);
        p.vel     = toWorld(sinf(yaw) * along, upwards, cosf(yaw) * along);
        p.rot     = core::vector3df(frand() * 360.0f, frand() * 360.0f, 0.0f);
        p.ang_vel = core::vector3df((frand() - 0.5f) * 2.0f * spin,
                                    (frand() - 0.5f) * 2.0f * spin, 0.0f);
        p.age     = 0.0f;
        p.scale   = scale;
        p.landed  = -1.0f;
        node->setScale(core::vector3df(scale, scale, scale));
        node->setPosition(p.pos);
        node->setRotation(p.rot);
        // At rest for the relativistic effects, like the rest of the
        // explosion. Their velocity isn't estimated then, which is noisy.
        SP::setNodeRelativityVelocity(node, core::vector3df(0.0f, 0.0f, 0.0f));
        m_props.push_back(p);
    }

    /** Pieces of the asteroid, and dinosaurs. */
    void spawnProps()
    {
        for (int i = 0; i < ROCK_COUNT; i++)
        {
            throwUp(ROCK_MODEL, "asteroid_rock", 0.15f + 0.3f * frand(),
                    2.0f * core::PI * (i + frand()) / ROCK_COUNT,
                    4.0f + 7.0f * frand(), 8.0f + 7.0f * frand(), 400.0f);
        }
        const int count = sizeof(DINOSAUR_MODELS) / sizeof(DINOSAUR_MODELS[0]);
        for (int i = 0; i < DINOSAUR_COUNT; i++)
        {
            throwUp(DINOSAUR_MODELS[i % count], "asteroid_dinosaur",
                    0.9f + 0.5f * frand(),
                    2.0f * core::PI * (i + 0.6f * frand()) / DINOSAUR_COUNT,
                    3.5f + 3.5f * frand(), 9.0f + 5.0f * frand(), 150.0f);
        }
    }

    /** The shock wave on the road and the flash. */
    void updateGlow(float dt)
    {
        m_glow_time += dt;
        const float f = m_glow_time / SHOCK_TIME;
        if (f >= 1.0f)
        {
            m_glow.hide();
            return;
        }
        m_glow.begin();
        const core::vector3df up = m_up.toIrrVector();
        const core::vector3df centre = m_coord.toIrrVector() + up * 0.5f;
        const float radius = 1.0f + SHOCK_RADIUS * (1.0f - (1.0f - f) * (1.0f - f));
        const video::SColorf WHITE(1.0f, 0.95f, 0.85f), HOT(1.0f, 0.45f, 0.12f);
        const int POINTS = 41;
        for (int i = 0; i < 2; i++)
        {
            m_ribbon.clear();
            for (int j = 0; j < POINTS; j++)
            {
                const float angle = 2.0f * core::PI * j / (POINTS - 1);
                GlowMesh::Point p;
                p.m_position = centre + (m_right * cosf(angle) +
                    m_forward * sinf(angle)) * radius;
                p.m_half_width = (i == 0 ? 1.8f : 0.35f) * (1.0f - 0.5f * f);
                p.m_color      = i == 0 ? HOT : WHITE;
                m_ribbon.push_back(p);
            }
            m_glow.addRibbon(m_ribbon, (i == 0 ? 0.5f : 1.0f) * (1.0f - f));
        }
        const float flash = std::max(0.0f, 1.0f - m_glow_time / 0.3f) *
            getFlashScale();
        m_glow.addFlare(centre + up, 14.0f * flash, WHITE, flash, 0.3f);
        m_glow.end();
    }

    /** Ballistic + tumble integration; each prop shrinks away on ground contact
     *  (or after a safety timeout if it somehow never returns to ground). */
    void updateProps(float dt)
    {
        const float GRAVITY = 9.8f;    // m/s^2 (visible, ~2.5 s hang time)
        const core::vector3df up = m_up.toIrrVector();
        for (size_t i = 0; i < m_props.size(); )
        {
            FlyingProp& p = m_props[i];
            p.age += dt;
            if (p.landed >= 0.0f)
                p.landed += dt;
            else
            {
                p.vel   -= up * (GRAVITY * dt);
                p.pos   += p.vel * dt;
                p.rot   += p.ang_vel * dt;
                if ((p.pos - m_coord.toIrrVector()).dotProduct(up) <= 0.0f ||
                    p.age > 4.0f)
                    p.landed = 0.0f;
            }
            if (p.landed >= LANDED_TIME)
            {
                SP::clearNodeRelativityVelocity(p.node);
                irr_driver->removeNode(p.node);
                m_props[i] = m_props.back();
                m_props.pop_back();
            }
            else
            {
                const float scale = p.scale *
                    (1.0f - std::max(0.0f, p.landed) / LANDED_TIME);
                p.node->setScale(core::vector3df(scale, scale, scale));
                p.node->setPosition(p.pos);
                p.node->setRotation(p.rot);
                SP::setNodeRelativityVelocity(p.node,
                                              core::vector3df(0.0f, 0.0f, 0.0f));
                ++i;
            }
        }
    }

    // Gamepads of players nearby
    void rumble() const
    {
        const World* world = World::getWorld();
        for (unsigned int i = 0;
             i < RaceManager::get()->getNumLocalPlayers(); i++)
        {
            AbstractKart* kart = world ? world->getLocalPlayerKart(i) : NULL;
            if (!kart || !kart->getController())
                continue;
            const float strength = 1.0f -
                (kart->getXYZ() - m_coord).length() / SHAKE_DISTANCE;
            if (strength > 0.0f)
                kart->getController()->rumble(0.8f * strength,
                                              0.4f * strength, 300);
        }
    }

public:
    AsteroidImpact(const Vec3& coord, const Vec3& up)
        : HitSFX(coord, "asteriod_impact"), m_glow(1024), m_coord(coord),
          m_up(up), m_glow_time(0.0f)
    {
        findDirections();
        CameraNormal::shakeAll(coord, SHAKE_DISTANCE);
        rumble();
        if (RelativisticVFXManager::get())
            RelativisticVFXManager::get()->triggerLightEcho(coord);
        m_remaining_ticks = stk_config->time2Ticks(0.12f);
        m_total_ticks     = stk_config->time2Ticks(4.0f);
        m_emission_frames = 0;

        if (UserConfigParams::m_particles_effects > 1)
        {
            if (!UserConfigParams::m_reduce_flashing)
                add("asteroid_flash.xml",     coord);
            add("explosion_asteroid.xml",     coord);
            add("asteroid_mushroom_stem.xml", coord);
            // Cap forms a few metres up so it sits atop the rising stem.
            add("asteroid_mushroom_cap.xml",  coord + up * 3.2f);
        }

        spawnProps();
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
        updateGlow(stk_config->ticks2Time(ticks));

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
        // Stay alive until the cloud has faded AND everything has landed, so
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
        // Where it will land, if its target doesn't turn
        const btVector3 up = m_exit_gravity.length2() > 0.01f ?
            btVector3(-m_exit_gravity.normalized()) :
            btVector3(0.0f, 1.0f, 0.0f);
        Vec3 landing(m_mouth + m_exit_velocity);
        findTrack(m_mouth, m_mouth + m_exit_velocity * 3.0f, &landing);
        const float time = Vec3(landing - m_mouth).length() /
            std::max(1.0f, (float)m_exit_velocity.length());
        const float height =
            (float)(m_mouth - btVector3(landing)).dot(up);
        ProjectileManager::get()->addHitEffect(new MiniWormhole(m_mouth, m_owner,
            opened, opened + WAIT_TIME + CLOSE_TIME,
            // Without a target it is there to be seen from far away
            (m_target ? 1.0f : 1.4f) *
            std::max(1.0f, std::min(5.5f, 0.45f * height)), landing, up,
            opened + WAIT_TIME + time));
        m_has_wormhole_effect = true;
        playDelayedSound("asteroid_portal", m_mouth, m_owner);
    }
    // Its images start when it comes out. It often lands before the light of
    // that arrives, so this must not wait until it is seen.
    getNode()->setVisible(m_is_out);
    getNode()->setScale(core::vector3df(DRAWN_SCALE, DRAWN_SCALE, DRAWN_SCALE));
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
    // It hardly gets faster, so that everybody sees it come down
    m_gravity                 = 2.0f;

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
    // It can also wait for its target until its owner is there
    if (!m_is_out || (kart && kart == m_owner))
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
        const bool was_free = kart && !kart->getKartAnimation();
        explode(kart, obj, /*secondary_hits*/false);
        ExplosionAnimation* explosion = kart ?
            dynamic_cast<ExplosionAnimation*>(kart->getKartAnimation()) : NULL;
        if (was_free && explosion)
            countForAchievements(AchievementsStatus::ASTEROID_HIT, kart);
        if (explosion && kart == (AbstractKart*)m_target)
            explosion->throwBack();
        static const bool log = testEnv("MK_GIVE_POWERUP") != NULL;
        if (log && m_target)
        {
            const AbstractKart* target = (const AbstractKart*)m_target;
            const Vec3 local = target->getTrans().inverse()(getXYZ());
            Log::info("Asteroid", "LANDING %.1f from kart %d, direct hit %d, "
                "%.1f ahead of it, %.1f above and %.1f to the right.",
                local.length(), target->getWorldKartId(), (int)(kart == target),
                local.getZ(), local.getY(), local.getX());
        }
        else if (log)
        {
            const Vec3 local = m_owner->getTrans().inverse()(getXYZ());
            Log::info("Asteroid", "RANDOM LANDING for kart %d: %.1f ahead, "
                "%.1f above and %.1f to the right.",
                m_owner->getWorldKartId(), local.getZ(), local.getY(),
                local.getX());
        }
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
        if (ExplosionAnimation::create(k, pos, /*direct_hit*/true))
            countForAchievements(AchievementsStatus::ASTEROID_HIT, k);
    }
}   // applyBigBlast

// ----------------------------------------------------------------------------
HitEffect* Asteroid::getHitEffect() const
{
    if (GUIEngine::isNoGraphics())
        return NULL;
    if (m_deleted_once || !m_is_out)
        return NULL;
#ifndef SERVER_ONLY
    // Procedural flash + fireball + rising mushroom cloud on landing. Use the
    // smoothed (rendered) position, not the raw physics position, so the
    // explosion spawns exactly where the mesh is drawn rather than slightly
    // ahead of it.
    const Vec3 position = getSmoothedXYZ();
    const Vec3 up = m_exit_gravity.length2() > 0.01f ?
        Vec3(-m_exit_gravity.normalized()) : Vec3(0.0f, 1.0f, 0.0f);
    return new DelayedHitEffect(position, m_owner,
        [position, up]() { return new AsteroidImpact(position, up); });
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
/** The wormhole can open above any kart, but computer drivers only use it if they
 *  are close enough. */
bool Asteroid::canReach(const AbstractKart* from, const AbstractKart* to)
{
    return (to->getXYZ() - from->getXYZ()).length() < AI_DISTANCE;
}   // canReach

// ----------------------------------------------------------------------------
namespace
{
    /** Where a kart drives to, or where it points to if it hardly moves. */
    btVector3 getWay(const AbstractKart* kart)
    {
        const btVector3 velocity = kart->getVelocity();
        return velocity.length() > 1.0f ? btVector3(velocity.normalized())
            : kart->getTrans().getBasis().getColumn(2);
    }   // getWay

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
        if (length < 0.01f || way.dot(getWay(kart)) <= 0.5f * length)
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
/** Upwards for an asteroid that falls onto a kart. */
static btVector3 getFallUp(const AbstractKart* target)
{
    const btVector3 up = target->getNormal();
    return up.y() > 0.7f ? btVector3(0.0f, 1.0f, 0.0f) : up;
}   // getFallUp

// ----------------------------------------------------------------------------
/** Where the road is that a kart will reach after it has driven a distance. */
static btVector3 findRoadAhead(const AbstractKart* target, float distance)
{
    const btVector3 up = getFallUp(target);
    const btVector3 xyz = target->getXYZ();
    btVector3 place;
    Vec3 point;
    if (!followRoad(target, distance, &place))
    {
        place = xyz + getWay(target) * distance;
        // Not behind a wall
        if (findTrack(xyz + up, place + up, &point))
            place = xyz + (btVector3(point) - up - xyz) * 0.8f;
    }
    if (findTrack(place + up * 3.0f, place - up * 20.0f, &point))
        return btVector3(point);
    return xyz;
}   // findRoadAhead

// ----------------------------------------------------------------------------
/** If a projectile can be there without being removed. */
static bool isInTrackBox(const btVector3& position)
{
    Vec3 min, max;
    Track::getCurrentTrack()->getProjectileAABB(&min, &max);
    for (int i = 0; i < 3; i++)
    {
        if (position[i] < min[i] + 1.0f || position[i] > max[i] - 1.0f)
            return false;
    }
    return true;
}   // isInTrackBox

// ----------------------------------------------------------------------------
/** Finds a place for the exit above the road well ahead of the target, and the
 *  velocity with which the asteroid flies towards the target and down, so that they
 *  meet on the road.
 */
void Asteroid::findExit(const AbstractKart* target)
{
    const btVector3 up = getFallUp(target);
    const float target_speed = Vec3(target->getVelocity()).length();
    const float c_light = getLightSpeed(target->getXYZ());
    const float fall_speed =
        Relativity::isEnabled() ? FALL_BETA * c_light : MAX_EXIT_SPEED;
    const float closing_speed =
        target_speed + fall_speed * MEET_BETA / FALL_BETA;
    // Below bridges and in tunnels it is lower, and then also closer
    const float radius = 2.0f, MIN_HEIGHT = 3.0f;
    float height = EXIT_HEIGHT;
    btVector3 landing;
    while (true)
    {
        const btVector3 below = findRoadAhead(target, target_speed * WAIT_TIME +
            closing_speed * height / fall_speed);
        landing = findRoadAhead(target,
            target_speed * (WAIT_TIME + height / fall_speed));
        Vec3 point;
        float free_height = height;
        if (findTrack(below + up, below + up * (height + radius), &point))
        {
            free_height = std::max(MIN_HEIGHT,
                (float)(btVector3(point) - below).dot(up) - radius);
        }
        m_mouth = below + up * std::min(height, free_height);
        // The way down has to be free, too
        const bool is_free = free_height > height - 0.1f &&
            isInTrackBox(m_mouth) && !findTrack(m_mouth, landing + up, &point);
        if (is_free || height <= MIN_HEIGHT)
            break;
        height = std::max(MIN_HEIGHT, std::min(free_height, height - 1.5f));
    }
    setExit(landing, up, height / fall_speed);
}   // findExit

// ----------------------------------------------------------------------------
/** Sets the velocity with which it flies from the mouth to where it lands. */
void Asteroid::setExit(const btVector3& landing, const btVector3& up,
                       float fall_time)
{
    m_exit_velocity = (landing - m_mouth) / fall_time;
    m_exit_gravity = up * -m_gravity;
    const float max_speed = EXIT_BETA * getLightSpeed(m_mouth);
    if (Relativity::isEnabled() && m_exit_velocity.length() > max_speed)
        m_exit_velocity = limitFall(m_exit_velocity, max_speed);
}   // setExit

// ----------------------------------------------------------------------------
/** The target can steer, brake or use a boost while the asteroid falls. So this
 *  keeps the speed of the fall, but turns it to where the target will be. */
void Asteroid::followTarget()
{
    const AbstractKart* target = (const AbstractKart*)m_target;
    // It falls down where a target was that is gone, e.g. one that was hit by
    // something else or that uses a wormhole
    if (!target || target->isEliminated() || target->getKartAnimation())
        return;
    const btVector3 up = getFallUp(target);
    const btVector3 xyz = getXYZ();
    const btVector3 velocity = m_body->getLinearVelocity();
    const float fall_speed = -(float)velocity.dot(up);
    const float height = (float)(xyz - btVector3(target->getXYZ())).dot(up);
    if (fall_speed < 0.1f || height < 0.3f)
        return;
    const float time = height / fall_speed;
    const btVector3 way = findRoadAhead(target,
        Vec3(target->getVelocity()).length() * time) - xyz;
    if (way.length() > 4.0f * EXIT_HEIGHT)
        return;
    const btVector3 along = (way - up * way.dot(up)) / time;
    m_body->setLinearVelocity(along - up * fall_speed);
    m_body->setInterpolationLinearVelocity(along - up * fall_speed);
}   // followTarget

// ----------------------------------------------------------------------------
/** Without a target it falls onto a random place on the road ahead, near the edge
 *  of what the owner can see well. Nothing may be in front of the wormhole or of
 *  the place where it lands, so that the owner sees everything. The place only
 *  depends on the time and the kart, so that all computers find the same.
 */
void Asteroid::findRandomExit(bool backwards)
{
    const float c_light = getLightSpeed(m_owner->getXYZ());
    const float fall_speed =
        Relativity::isEnabled() ? FALL_BETA * c_light : MAX_EXIT_SPEED;
    // The owner drives on until it lands
    const float drive = std::max(0.0f, m_owner->getSpeed()) *
        (MAX_OPEN_TIME + WAIT_TIME + EXIT_HEIGHT / fall_speed);
    const btVector3 owner_up = getFallUp(m_owner);
    const float approach = Relativity::isEnabled() ?
        std::max(0.0f, std::min(0.95f, m_owner->getSpeed() / c_light)) : 0.0f;
    const unsigned int number = 7919 * World::getWorld()->getTicksSinceStart() +
        104729 * m_owner->getWorldKartId();
    const float random = (float)(number % 1000) / 1000.0f;
    float distance = MIN_RANDOM_DISTANCE +
        random * (MAX_RANDOM_DISTANCE - MIN_RANDOM_DISTANCE);
    // Light from behind hardly gets to a fast owner, so there it lands as close as
    // possible
    if (backwards)
        distance = ASTEROID_BLAST_RADIUS + 1.0f + 4.0f * random;
    // Returns if the owner sees everything there. The last place is always used.
    auto use = [&](const btVector3& eye, const btVector3& place, bool is_last)
    {
        // The road can be twisted
        btVector3 up = owner_up;
        {
            const Material* material = NULL;
            btVector3 hit, normal;
            Track::getCurrentTrack()->getTriangleMesh().castRay(
                place + up * 1.5f, place - up * 1.5f, &hit, &material, &normal);
            if (material && normal.length2() > 0.5f)
            {
                up = normal.dot(up) < 0.0f ? btVector3(-normal) : normal;
                up = up.y() > 0.7f ? btVector3(0.0f, 1.0f, 0.0f) : up;
            }
        }
        float height = EXIT_HEIGHT;
        Vec3 point;
        if (findTrack(place + up, place + up * (EXIT_HEIGHT + 2.0f), &point))
        {
            height = std::max(3.0f,
                (float)(btVector3(point) - place).dot(up) - 2.0f);
        }
        // It comes from further away and flies towards the owner
        btVector3 away = place - eye;
        away -= up * away.dot(up);
        away = away.length2() > 0.01f ? btVector3(away.normalized())
                                      : btVector3(0.0f, 0.0f, 0.0f);
        m_mouth = place + up * height + away * (height * MEET_BETA / FALL_BETA);
        // At the last place it falls straight down
        if (is_last && !isInTrackBox(m_mouth))
            m_mouth = place + up * height;
        // A place that a wall limits can be right at the owner
        const bool is_visible = (place - eye).length() > MIN_SEEN_DISTANCE &&
                                isInTrackBox(m_mouth) &&
                                !findTrack(eye, place + up, &point) &&
                                !findTrack(eye, m_mouth, &point);
        if (!is_visible && !is_last)
            return false;
        setExit(place, up, height / fall_speed);
        return true;
    };

    for (; distance >= 10.0f; distance -= 4.0f)
    {
        // Where the owner is when it lands, or when its light arrives. That light
        // comes from further away if the owner drives towards it.
        const btVector3 eye = findRoadAhead(m_owner,
            drive + (backwards ? 0.0f : distance * approach)) + owner_up * 1.2f;
        btVector3 place;
        if (backwards && drive > distance)
            place = findRoadAhead(m_owner, drive - distance);
        else if (backwards)
        {
            place = btVector3(m_owner->getXYZ()) -
                getWay(m_owner) * (distance - drive);
            Vec3 point;
            if (findTrack(place + owner_up * 3.0f, place - owner_up * 20.0f,
                          &point))
                place = point;
        }
        else
            place = findRoadAhead(m_owner, drive + distance * (1.0f + approach));
        if (use(eye, place, false))
            return;
    }

    // E.g. an arena with a wall ahead: the owner has to turn there, so this tries
    // the other directions, too
    const btVector3 last = findRoadAhead(m_owner, drive);
    const btVector3 eye = last + owner_up * 1.2f;
    const float ANGLES[] = { 0.0f, 45.0f, -45.0f, 90.0f, -90.0f, 135.0f, -135.0f,
                             180.0f };
    const int COUNT = 8;
    for (int i = 0; i < COUNT; i++)
    {
        const float angle = ANGLES[backwards ? COUNT - 1 - i : i];
        const btVector3 way = getWay(m_owner).rotate(owner_up,
                                                     angle * DEGREE_TO_RAD);
        for (float d = MIN_RANDOM_DISTANCE; d > MIN_SEEN_DISTANCE; d -= 6.0f)
        {
            Vec3 point;
            const btVector3 place = last + way * d;
            if (findTrack(place + owner_up * 3.0f, place - owner_up * 20.0f,
                          &point) && use(eye, point, false))
                return;
        }
    }
    use(eye, last, true);
}   // findRandomExit

// ----------------------------------------------------------------------------
/** The exit opens above the target when light from the shot arrives there, or
 *  after a short time if the shot is faster through the wormhole. */
void Asteroid::search()
{
    const float time = stk_config->ticks2Time(m_ticks_since_thrown);
    if (m_target)
    {
        const AbstractKart* target = (const AbstractKart*)m_target;
        if (target->getKartAnimation() && time < MAX_WAIT_TIME)
            return;
        const float reach = getLightSpeed(m_start) * time;
        if (time >= MAX_OPEN_TIME ||
            target->getXYZ().distance(Vec3(m_start)) < reach)
        {
            findExit(target);
            open();
        }
    }
    else if (time >= MAX_OPEN_TIME)
        open();
}   // search

// ----------------------------------------------------------------------------
void Asteroid::open()
{
    m_open_ticks = m_ticks_since_thrown;
    static const bool log = testEnv("MK_GIVE_POWERUP") != NULL;
    if (!log)
        return;
    if (!m_target)
    {
        const Vec3 local =
            m_owner->getTrans().inverse()(Vec3(m_mouth));
        Log::info("Asteroid", "RANDOM MOUTH of kart %d with speed %.1f: %.1f "
            "ahead, %.1f above and %.1f to the right.",
            m_owner->getWorldKartId(), m_owner->getSpeed(), local.getZ(),
            local.getY(), local.getX());
        return;
    }
    const AbstractKart* target = (const AbstractKart*)m_target;
    const Vec3 ahead(m_mouth - target->getXYZ());
    const bool is_behind = Vec3(target->getXYZ() - m_owner->getXYZ()).dot(
        m_owner->getTrans().getBasis().getColumn(2)) < 0.0f;
    Log::info("Asteroid", "MOUTH from place %d %s for kart %d with speed %.1f "
        "after %.2f s, %.1f from the shot, %.1f ahead and %.1f above.",
        m_owner->getPosition(), is_behind ? "backwards" : "forwards",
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
/** Until it is out it can't push anything away. Asteroids for the same kart come out
 *  of wormholes at the same place, so they never hit each other. */
void Asteroid::updateContact()
{
    const int flags = m_body->getCollisionFlags();
    m_body->setCollisionFlags(m_is_out ?
        flags & ~btCollisionObject::CF_NO_CONTACT_RESPONSE :
        flags | btCollisionObject::CF_NO_CONTACT_RESPONSE);
    // Not used by anything else, see btBroadphaseProxy::CollisionFilterGroups
    const short ASTEROID_GROUP = 256;
    if (btBroadphaseProxy* proxy = m_body->getBroadphaseHandle())
    {
        proxy->m_collisionFilterGroup = ASTEROID_GROUP;
        proxy->m_collisionFilterMask  = ~ASTEROID_GROUP;
    }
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
        if (m_is_out && m_target)
            followTarget();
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
    // It falls straight onto the road, so it needs no gravity of the terrain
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
    bool backwards = m_owner->getControls().getLookBack();
    // The nearest kart ahead, or behind if the driver looks back. Whoever is first
    // in a race has nobody to overtake, so it is always the next one behind.
    const float max_distance = std::sqrt(m_st_max_distance_squared);
    const AbstractKart* target = NULL;
    if (!backwards && m_owner->getPosition() == 1 &&
        dynamic_cast<LinearWorld*>(World::getWorld()))
    {
        target = findTarget(m_owner, true, max_distance);
        backwards = target != NULL;
    }
    if (!target)
        target = findTarget(m_owner, backwards, max_distance);
    const float c_light = getLightSpeed(m_owner->getXYZ());
    m_speed = getLaunchSpeed(m_owner, backwards);

    m_target = (AbstractKart*)target;
    setDoTerrainInfo(false);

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
    if (!target)
        findRandomExit(backwards);
    else
        findExit(target);
    waitInWormhole();

    //do not adjust height according to terrain
    setAdjustUpVelocity(false);
    m_body->setActivationState(DISABLE_DEACTIVATION);
    m_body->clearForces();
    m_body->applyTorque(btVector3(5.0f, -3.0f, 7.0f));
}   // onFireFlyable
