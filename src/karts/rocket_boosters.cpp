//
//  SuperTuxKart - a fun racing game with go-kart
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

#ifndef SERVER_ONLY

#include "karts/rocket_boosters.hpp"

#include "config/user_config.hpp"
#include "graphics/irr_driver.hpp"
#include "graphics/particle_emitter.hpp"
#include "graphics/camera/camera.hpp"
#include "graphics/particle_kind_manager.hpp"
#include "graphics/stk_particle.hpp"
#include "graphics/sp/sp_base.hpp"
#include "io/file_manager.hpp"
#include "karts/abstract_kart.hpp"
#include "modes/world.hpp"
#include "race/race_manager.hpp"
#include "utils/log.hpp"
#include "utils/test_env.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <ICameraSceneNode.h>
#include <ISceneManager.h>
#include <ISceneNode.h>

namespace
{
    /** Distance from the middle of the booster model to its nozzle. */
    const float NOZZLE = 0.52f;
    /** Time to grow to full size when the boosters appear. */
    const float APPEAR_TIME = 0.15f;
    /** The flames die down at the end of the burn. */
    const float TAIL_OFF_TIME = 0.4f;
    /** How long the dropped boosters stay on the road, and how long they take
     *  to vanish at the end of that time. */
    const float DROPPED_TIME = 4.0f;
    const float VANISH_TIME = 0.3f;
    const float GRAVITY = 6.0f;
    /** Height of the middle of a booster that lies on the road. */
    const float RADIUS = 0.1f;
}

// ----------------------------------------------------------------------------
/** Creates the hidden boosters, so that nothing is loaded during the race.
 *  \param light If the renderer supports lights.
 */
RocketBoosters::RocketBoosters(const AbstractKart* kart, bool light)
              : m_light(NULL), m_kart(kart), m_state(RB_HIDDEN), m_time(0.0f),
                m_burn_time(0.0f)
{
    scene::ISceneNode* parent = kart->getNode();
    // Less important karts have no particles if the user wants few of them
    const int particles = UserConfigParams::m_particles_effects;
    const bool has_particles = particles >= 2 || (particles == 1 &&
        kart->getType() != RaceManager::KT_AI &&
        kart->getType() != RaceManager::KT_SPARE_TIRE);

    // Above the wheels, which stay free to steer
    float x = 0.5f * kart->getKartWidth() + 0.03f;
    float y = 0.36f;
    // Next to the deck of a skateboard, which is narrower than its driver
    const float wheels = std::fabs(kart->getWheelGraphicsPosition(2).getX());
    if (wheels < 0.25f)
    {
        x = wheels + 0.165f;
        y = 0.135f;
    }

    for (int i = 0; i < 2; i++)
    {
        Booster& b = m_boosters[i];
        const float side = i == 0 ? 1.0f : -1.0f;
        b.m_position = Vec3(side * x, y, -0.05f);

        const std::string file = file_manager->getAsset(FileManager::MODEL,
            i == 0 ? "mk_srb_right.spm" : "mk_srb_left.spm");
        scene::IMesh* mesh = irr_driver->getMesh(file);
        if (!mesh)
        {
            Log::error("RocketBoosters", "Cannot load '%s'.", file.c_str());
            continue;
        }
        b.m_node = irr_driver->addMesh(mesh, "rocket_booster", parent);
        b.m_node->grab();
        b.m_node->setVisible(false);

        // Particles stay in the world and are quickly behind the camera of
        // this kart, so there is also a flame which moves with it
        const std::string flame =
            file_manager->getAsset(FileManager::MODEL, "mk_srb_flame.spm");
        if (scene::IMesh* flame_mesh = irr_driver->getMesh(flame))
        {
            b.m_flame_node =
                irr_driver->addMesh(flame_mesh, "booster_flame", b.m_node);
            b.m_flame_node->setPosition(core::vector3df(0.0f, 0.0f, -NOZZLE));
            b.m_flame_node->setVisible(false);
        }

        if (!has_particles)
            continue;
        const Vec3 nozzle = b.m_position - Vec3(0.0f, 0.0f, NOZZLE);
        try
        {
            ParticleKindManager* pkm = ParticleKindManager::get();
            b.m_flame.reset(new ParticleEmitter(
                pkm->getParticles("srb_flame.xml"), nozzle, parent,
                false, true));
            b.m_smoke.reset(new ParticleEmitter(
                pkm->getParticles("srb_smoke.xml"),
                nozzle - Vec3(0.0f, 0.0f, 0.45f), parent, false, true));
            b.m_flame->setCreationRateAbsolute(0.0f);
            b.m_smoke->setCreationRateAbsolute(0.0f);
        }
        catch (std::exception& e)
        {
            Log::error("RocketBoosters", "%s", e.what());
        }
    }

    if (light)
    {
        m_light = irr_driver->addLight(
            core::vector3df(0.0f, 0.4f, -NOZZLE - 0.5f), /*force*/0.05f,
            /*radius*/3.0f, 1.0f, 0.55f, 0.2f, false, parent);
        m_light->grab();
        m_light->setVisible(false);
    }
}   // RocketBoosters

// ----------------------------------------------------------------------------
RocketBoosters::~RocketBoosters()
{
    for (Booster& b : m_boosters)
    {
        if (!b.m_node)
            continue;
        SP::clearNodeRelativityVelocity(b.m_node);
        // A dropped booster is not removed together with the kart
        b.m_node->remove();
        b.m_node->drop();
    }
    if (m_light)
        m_light->drop();
}   // ~RocketBoosters

// ----------------------------------------------------------------------------
/** Debug: only used if powerups are granted by MK_GIVE_POWERUP. */
void RocketBoosters::logState(const char* state) const
{
    static const bool log = testEnv("MK_GIVE_POWERUP") != NULL;
    if (log && World::getWorld())
    {
        const Vec3& xyz = m_kart->getSmoothedXYZ();
        Log::info("RocketBoosters", "Kart %d %s at %f, position %f %f %f.",
            m_kart->getWorldKartId(), state, World::getWorld()->getTime(),
            xyz.getX(), xyz.getY(), xyz.getZ());
    }
}   // logState

// ----------------------------------------------------------------------------
void RocketBoosters::setBurning(bool burning)
{
    for (Booster& b : m_boosters)
    {
        if (b.m_flame_node)
            b.m_flame_node->setVisible(burning);
        if (b.m_flame)
            b.m_flame->setCreationRateAbsolute(burning ? 500.0f : 0.0f);
        if (b.m_smoke)
            b.m_smoke->setCreationRateAbsolute(burning ? 30.0f : 0.0f);
    }
    if (m_light)
        m_light->setVisible(burning);
}   // setBurning

// ----------------------------------------------------------------------------
/** Attaches and ignites the boosters. A second boost extends the burn.
 *  \param duration Burn time in seconds.
 */
void RocketBoosters::fire(float duration)
{
    if (m_state == RB_BURNING)
    {
        m_burn_time = std::max(m_burn_time, m_time + duration);
        return;
    }
    m_state = RB_BURNING;
    m_time = 0.0f;
    m_burn_time = duration;
    logState("fired");
    for (Booster& b : m_boosters)
    {
        if (!b.m_node)
            continue;
        SP::clearNodeRelativityVelocity(b.m_node);
        if (b.m_node->getParent() != m_kart->getNode())
            b.m_node->setParent(m_kart->getNode());
        b.m_node->setPosition(b.m_position.toIrrVector());
        b.m_node->setRotation(core::vector3df(0.0f, 0.0f, 0.0f));
        b.m_node->setScale(core::vector3df(0.1f, 0.1f, 0.1f));
        b.m_node->setVisible(true);
    }
    setBurning(true);
}   // fire

// ----------------------------------------------------------------------------
void RocketBoosters::hide()
{
    m_state = RB_HIDDEN;
    if (m_paused)
        setParticlesVisible(true);
    m_paused = false;
    for (Booster& b : m_boosters)
    {
        if (b.m_node)
            b.m_node->setVisible(false);
    }
    setBurning(false);
}   // hide

// ----------------------------------------------------------------------------
/** Shows or hides the particles that already exist. */
void RocketBoosters::setParticlesVisible(bool visible)
{
    for (Booster& b : m_boosters)
    {
        for (ParticleEmitter* emitter : { b.m_flame.get(), b.m_smoke.get() })
        {
            if (emitter && emitter->getNode())
                emitter->getNode()->setVisible(visible);
        }
    }
}   // setParticlesVisible

// ----------------------------------------------------------------------------
/** Hides the boosters, their flames, smoke and light while the race stands
 *  still, and shows them again as they were.
 */
void RocketBoosters::setPaused(bool paused)
{
    if (paused == m_paused)
        return;
    m_paused = paused;
    // Smoke can still be there if the boosters are gone
    setParticlesVisible(!paused);
    if (m_state == RB_HIDDEN)
        return;
    for (Booster& b : m_boosters)
    {
        if (b.m_node)
            b.m_node->setVisible(!paused);
    }
    // The next update lowers the flames again if they were dying down
    if (m_state == RB_BURNING)
        setBurning(!paused);
}   // setPaused

// ----------------------------------------------------------------------------
void RocketBoosters::update(float dt)
{
    for (Booster& b : m_boosters)
    {
        if (b.m_flame)
            b.m_flame->update(dt);
        if (b.m_smoke)
            b.m_smoke->update(dt);
    }
    if (m_state == RB_HIDDEN)
        return;
    m_time += dt;

    if (m_state == RB_BURNING)
    {
        const float size = std::min(1.0f, 0.1f + 0.9f * m_time / APPEAR_TIME);
        // The boosters shake a little while they burn
        const float shake = 0.004f * std::sin(m_time * 97.0f);
        for (Booster& b : m_boosters)
        {
            if (!b.m_node)
                continue;
            b.m_node->setScale(core::vector3df(size, size, size));
            core::vector3df p = b.m_position.toIrrVector();
            p.Y += shake;
            b.m_node->setPosition(p);
        }
        const float left = m_burn_time - m_time;
        const float power = std::max(0.0f, std::min(1.0f,
            left / TAIL_OFF_TIME));
        for (int i = 0; i < 2; i++)
        {
            if (!m_boosters[i].m_flame_node)
                continue;
            // The two flames don't flicker in step
            const float t = m_time + 0.37f * i;
            const float flicker = UserConfigParams::m_reduce_flashing ? 0.0f :
                0.10f * std::sin(t * 71.0f) +
                0.07f * std::sin(t * 113.0f);
            m_boosters[i].m_flame_node->setScale(core::vector3df(
                (0.5f + 0.5f * power) * (1.0f - 0.4f * flicker),
                (0.5f + 0.5f * power) * (1.0f - 0.4f * flicker),
                std::max(0.05f, power * (1.0f + flicker))));
        }
        if (left < TAIL_OFF_TIME)
        {
            const float f = power;
            for (Booster& b : m_boosters)
            {
                if (b.m_flame)
                    b.m_flame->setCreationRateAbsolute(500.0f * f);
            }
        }
        if (left <= 0.0f)
        {
            setBurning(false);
            drop();
        }
        return;
    }

    updateDropped(dt);
}   // update

// ----------------------------------------------------------------------------
/** Releases the spent boosters from the kart. */
void RocketBoosters::drop()
{
    m_state = RB_DROPPED;
    m_time = 0.0f;
    const btTransform& trans = m_kart->getSmoothedTrans();
    const btMatrix3x3& basis = trans.getBasis();
    logState("dropped");
    m_basis = basis;
    m_up = Vec3(basis.getColumn(1));

    // Light needs some time to reach the camera, so another kart is seen where
    // it was a moment ago. Its boosters have to fall off there, and to move as
    // fast as the kart seems to.
    btVector3 shift(0.0f, 0.0f, 0.0f);
    float apparent = 1.0f;
    m_as_seen = false;
    bool followed = false;
    for (unsigned i = 0; i < Camera::getNumCameras(); i++)
        followed = followed || Camera::getCamera(i)->getKart() == m_kart;
    core::vector3df seen;
    const float delay = (float)SP::getSeenKart(m_kart->getNode(), &seen);
    if (!followed && delay > 0.0f && Camera::getNumCameras() > 0)
    {
        m_as_seen = true;
        shift = Vec3(seen) - trans.getOrigin();
        const Vec3 path(seen -
            Camera::getCamera(0)->getCameraSceneNode()->getPosition());
        const float distance = std::max(0.1f, path.length());
        // How much longer the light takes each second
        const float recede = m_kart->getVelocity().dot(path) /
            (distance * distance) * delay;
        apparent = 1.0f / std::max(0.3f, 1.0f + recede);
    }

    for (int i = 0; i < 2; i++)
    {
        Booster& b = m_boosters[i];
        if (!b.m_node)
            continue;
        const float side = i == 0 ? 1.0f : -1.0f;
        b.m_xyz = Vec3(trans(b.m_position) + shift);
        b.m_rotation = trans.getRotation();
        // Pushed away to the side and slowed down by the air
        b.m_velocity = Vec3(m_kart->getVelocity() * (0.7f * apparent) +
            basis * btVector3(side * 0.9f, 0.7f, 0.0f));
        b.m_spin = Vec3(basis * btVector3(-1.2f, side * 1.0f, -side * 3.0f));
        b.m_node->setParent(
            irr_driver->getSceneManager()->getRootSceneNode());
        b.m_node->setScale(core::vector3df(1.0f, 1.0f, 1.0f));
    }
    updateDropped(0.0f);
}   // drop

// ----------------------------------------------------------------------------
/** The dropped boosters fall, bounce, and slide along the road until they lie
 *  still. */
void RocketBoosters::updateDropped(float dt)
{
    if (m_time >= DROPPED_TIME)
    {
        hide();
        return;
    }
    // Avoids large steps if the game was stuck
    dt = std::min(dt, 0.05f);
    const float size = std::min(1.0f,
        std::max(0.01f, (DROPPED_TIME - m_time) / VANISH_TIME));

    for (Booster& b : m_boosters)
    {
        if (!b.m_node)
            continue;
        b.m_velocity -= m_up * (GRAVITY * dt);
        b.m_xyz += b.m_velocity * dt;

        // Look for the road from a little above the booster. There may be
        // none, e.g. next to a bridge: then the booster just falls.
        b.m_terrain.update(m_basis,
                           Vec3(b.m_xyz + m_up * 0.5f));
        if (b.m_terrain.getMaterial())
        {
            const Vec3 hit = b.m_terrain.getHitPoint();
            const float height = (b.m_xyz - hit).dot(m_up);
            if (height < RADIUS)
            {
                b.m_xyz += m_up * (RADIUS - height);
                const float fall = b.m_velocity.dot(m_up);
                Vec3 along = Vec3(b.m_velocity - m_up * fall);
                along *= std::max(0.0f, 1.0f - 2.5f * dt);
                b.m_velocity = along;
                // Bounce, unless it hardly moves any more
                if (fall < -0.4f)
                    b.m_velocity -= m_up * (0.35f * fall);
                b.m_spin *= std::max(0.0f, 1.0f - 4.0f * dt);
                // It comes to rest on its side, not on its nose
                const Vec3 axis(quatRotate(b.m_rotation,
                                           btVector3(0.0f, 0.0f, 1.0f)));
                const Vec3 flat(axis - m_up * axis.dot(m_up));
                b.m_spin += Vec3(axis.cross(flat)) * (60.0f * dt);
            }
        }

        const float spin = b.m_spin.length();
        if (spin * dt > 0.0001f)
        {
            b.m_rotation = btQuaternion(b.m_spin / spin, spin * dt) *
                b.m_rotation;
            b.m_rotation.normalize();
        }
        Vec3 hpr;
        hpr.setHPR(b.m_rotation);
        b.m_node->setPosition(b.m_xyz.toIrrVector());
        // Otherwise it would jump ahead when it leaves the kart. If it already
        // is where it is seen, it must not be moved again.
        SP::setNodeRelativityVelocity(b.m_node, m_as_seen ?
            core::vector3df(0.0f, 0.0f, 0.0f) : b.m_velocity.toIrrVector());
        b.m_node->setRotation(hpr.toIrrHPR());
        b.m_node->setScale(core::vector3df(size, size, size));
    }
}   // updateDropped

#endif
