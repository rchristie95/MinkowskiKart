//
//  MinkowskiKart - a fun racing game with go-kart
//  Copyright (C) 2006-2015 Joerg Henrichs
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

#include "physics/physics.hpp"

#include "animations/three_d_animation.hpp"
#include "config/player_manager.hpp"
#include "config/player_profile.hpp"
#include "config/user_config.hpp"
#include "karts/abstract_kart.hpp"
#include "graphics/irr_driver.hpp"
#include "graphics/stars.hpp"
#include "items/flyable.hpp"
#include "karts/kart_properties.hpp"
#include "karts/rescue_animation.hpp"
#include "karts/controller/local_player_controller.hpp"
#include "modes/soccer_world.hpp"
#include "modes/world.hpp"
#include "network/network_config.hpp"
#include "karts/explosion_animation.hpp"
#include "physics/btKart.hpp"
#include "physics/irr_debug_drawer.hpp"
#include "physics/physical_object.hpp"
#include "physics/stk_dynamics_world.hpp"
#include "physics/triangle_mesh.hpp"
#include "race/race_manager.hpp"
#include "scriptengine/script_engine.hpp"
#include "tracks/track.hpp"
#include "tracks/track_object.hpp"
#include "utils/profiler.hpp"
#include "utils/stk_process.hpp"
#include "relativity/relativity_math.hpp"
#include "relativity/observer_snapshot.hpp"

#include <IVideoDriver.h>

#include <algorithm>
#include <cmath>

//=============================================================================
Physics* g_physics[PT_COUNT];
// ----------------------------------------------------------------------------
Physics* Physics::get()
{
    ProcessType type = STKProcess::getType();
    return g_physics[type];
}   // get

// ----------------------------------------------------------------------------
void Physics::create()
{
    ProcessType type = STKProcess::getType();
    g_physics[type] = new Physics();
}   // create

// ----------------------------------------------------------------------------
void Physics::destroy()
{
    ProcessType type = STKProcess::getType();
    delete g_physics[type];
    g_physics[type] = NULL;
}   // destroy

// ----------------------------------------------------------------------------
/** Initialise physics.
 *  Create the bullet dynamics world.
 */
Physics::Physics() : btSequentialImpulseConstraintSolver()
{
    m_collision_conf      = new btDefaultCollisionConfiguration();
    m_dispatcher          = new btCollisionDispatcher(m_collision_conf);
}   // Physics

//-----------------------------------------------------------------------------
/** The actual initialisation of the physics, which is called after the track
 *  model is loaded. This allows the physics to use the actual track dimension
 *  for the axis sweep.
 */
void Physics::init(const Vec3 &world_min, const Vec3 &world_max)
{
    m_physics_loop_active = false;
    m_axis_sweep          = new btAxisSweep3(world_min, world_max);
    m_dynamics_world      = new STKDynamicsWorld(m_dispatcher,
                                                 m_axis_sweep,
                                                 this,
                                                 m_collision_conf);
    m_karts_to_delete.clear();
    m_dynamics_world->setGravity(
        btVector3(0.0f,
                  -Track::getCurrentTrack()->getGravity(),
                  0.0f));
    m_debug_drawer = new IrrDebugDrawer();
    m_dynamics_world->setDebugDrawer(m_debug_drawer);

    // Get the solver settings from the config file
    btContactSolverInfo& info = m_dynamics_world->getSolverInfo();
    info.m_numIterations = stk_config->m_solver_iterations;
    info.m_splitImpulse  = stk_config->m_solver_split_impulse;
    info.m_splitImpulsePenetrationThreshold =
        stk_config->m_solver_split_impulse_thresh;

    // Modify the mode according to the bits of the solver mode:
    info.m_solverMode = (info.m_solverMode & (~stk_config->m_solver_reset_flags))
                      | stk_config->m_solver_set_flags;
}   // init

//-----------------------------------------------------------------------------
Physics::~Physics()
{
    delete m_debug_drawer;
    delete m_dynamics_world;
    delete m_axis_sweep;
    delete m_dispatcher;
    delete m_collision_conf;
}   // ~Physics

// ----------------------------------------------------------------------------
/** Adds a kart to the physics engine.
 *  This adds the rigid body and the vehicle but only if the kart is not
 *  already in the physics world.
 *  \param kart The kart to add.
 *  \param vehicle The raycast vehicle object.
 */
void Physics::addKart(const AbstractKart *kart)
{
    const btCollisionObjectArray &all_objs =
        m_dynamics_world->getCollisionObjectArray();
    for(unsigned int i=0; i<(unsigned int)all_objs.size(); i++)
    {
        if(btRigidBody::upcast(all_objs[i])== kart->getBody())
            return;
    }
    m_dynamics_world->addRigidBody(kart->getBody());
    m_dynamics_world->addVehicle(kart->getVehicle());
}   // addKart

//-----------------------------------------------------------------------------
/** Removes a kart from the physics engine. This is used when rescuing a kart
 *  (and during cleanup).
 *  \param kart The kart to remove.
 */
void Physics::removeKart(const AbstractKart *kart)
{
    // We can't simply remove a kart from the physics world when currently
    // loops over all kart objects are active. This can happen in collision
    // handling, where a collision of a kart with an asteroid etc. removes
    // a kart from the physics. In this case save pointers to the kart
    // to be removed, and remove them once the physics processing is done.
    if(m_physics_loop_active)
    {
        // Make sure to remove each kart only once.
        if(std::find(m_karts_to_delete.begin(), m_karts_to_delete.end(), kart)
                     == m_karts_to_delete.end())
        {
            m_karts_to_delete.push_back(kart);
        }
    }
    else
    {
        m_dynamics_world->removeRigidBody(kart->getBody());
        m_dynamics_world->removeVehicle(kart->getVehicle());
    }
}   // removeKart

//-----------------------------------------------------------------------------
/** Updates the physics simulation and handles all collisions.
 *  \param ticks Number of physics steps to simulate.
 */
void Physics::update(int ticks)
{
    PROFILER_PUSH_CPU_MARKER("Physics", 0, 0, 0);

    m_physics_loop_active = true;
    // Bullet can report the same collision more than once (up to 4
    // contact points per collision). Additionally, more than one internal
    // substep might be taken, resulting in potentially even more
    // duplicates. To handle this, all collisions (i.e. pair of objects)
    // are stored in a vector, but only one entry per collision pair
    // of objects.
    m_all_collisions.clear();

    // Since the world update (which calls physics update) is called at the
    // fixed frequency necessary for the physics update, we need to do exactly
    // one physic step only.
    double start;
    if(UserConfigParams::m_physics_debug) start = StkTime::getRealTime();

    const float dt = stk_config->ticks2Time(1);
    m_dynamics_world->stepSimulation(dt, 1, dt);
    if (UserConfigParams::m_physics_debug)
    {
        Log::verbose("Physics", "At %d physics duration %12.8f",
                     World::getWorld()->getTicksSinceStart(),
                     StkTime::getRealTime() - start);
    }

    // Now handle the actual collision. Note: flyables can not be removed
    // inside of this loop, since the same flyables might hit more than one
    // other object. So only a flag is set in the flyables, the actual
    // clean up is then done later in the projectile manager.
    std::vector<CollisionPair>::iterator p;
    // Child process currently has no scripting engine
    bool is_child = STKProcess::getType() == PT_CHILD;
    for(p=m_all_collisions.begin(); p!=m_all_collisions.end(); ++p)
    {
        // Kart-kart collision
        // --------------------
        if(p->getUserPointer(0)->is(UserPointer::UP_KART))
        {
            KartKartCollision(p->getUserPointer(0)->getPointerKart(),
                              p->getContactPointCS(0),
                              p->getUserPointer(1)->getPointerKart(),
                              p->getContactPointCS(1)                );
            if (!is_child)
            {
                Scripting::ScriptEngine* script_engine =
                                                Scripting::ScriptEngine::getInstance();
                int kartid1 = p->getUserPointer(0)->getPointerKart()->getWorldKartId();
                int kartid2 = p->getUserPointer(1)->getPointerKart()->getWorldKartId();
                script_engine->runFunction(false, "void onKartKartCollision(int, int)",
                    [=](asIScriptContext* ctx) {
                        ctx->SetArgDWord(0, kartid1);
                        ctx->SetArgDWord(1, kartid2);
                    });
            }
            continue;
        }  // if kart-kart collision

        if(p->getUserPointer(0)->is(UserPointer::UP_PHYSICAL_OBJECT))
        {
            // Kart hits physical object
            // -------------------------
            AbstractKart *kart = p->getUserPointer(1)->getPointerKart();
            int kartId = kart->getWorldKartId();
            PhysicalObject* obj = p->getUserPointer(0)->getPointerPhysicalObject();
            const std::string& obj_id = obj->getID();
            const std::string& scripting_function =
                obj->getOnKartCollisionFunction();

            TrackObject* to = obj->getTrackObject();
            TrackObject* library = to->getParentLibrary();
            const std::string empty_lib_id;
            std::string lib_id;
            const std::string* lib_id_ptr = &empty_lib_id;
            if (library != NULL)
            {
                lib_id = library->getID();
                lib_id_ptr = &lib_id;
            }

            if (!is_child && scripting_function.size() > 0)
            {
                Scripting::ScriptEngine* script_engine = Scripting::ScriptEngine::getInstance();
                script_engine->runFunction(true, "void " + scripting_function + "(int, const string, const string)",
                    [&](asIScriptContext* ctx) {
                        ctx->SetArgDWord(0, kartId);
                        ctx->SetArgObject(1, const_cast<std::string*>(lib_id_ptr));
                        ctx->SetArgObject(2, const_cast<std::string*>(&obj_id));
                    });
            }
            if (obj->isCrashReset())
            {
                RescueAnimation::create(kart);
            }
            else if (obj->isExplodeKartObject())
            {
                ExplosionAnimation::create(kart);
                if (kart->getKartAnimation() != NULL)
                {
                    World::getWorld()->kartHit(kart->getWorldKartId());
                }
            }
            else if (obj->isFlattenKartObject())
            {
                const KartProperties *kp = kart->getKartProperties();
                // Count squash only once from original state
                bool was_squashed = kart->isSquashed();
                if (kart->setSquash(kp->getAntiKarticleSquashDuration(),
                    kp->getAntiKarticleSquashSlowdown()) && !was_squashed)
                {
                    World::getWorld()->kartHit(kart->getWorldKartId());
                }
            }
            else if(obj->isSoccerBall() &&
                    RaceManager::get()->getMinorMode() == RaceManager::MINOR_MODE_SOCCER)
            {
                SoccerWorld* soccerWorld = (SoccerWorld*)World::getWorld();
                soccerWorld->setBallHitter(kartId);
            }
            continue;
        }

        if (p->getUserPointer(0)->is(UserPointer::UP_ANIMATION))
        {
            // Kart hits animation
            ThreeDAnimation *anim=p->getUserPointer(0)->getPointerAnimation();
            if(anim->isCrashReset())
            {
                AbstractKart *kart = p->getUserPointer(1)->getPointerKart();
                RescueAnimation::create(kart);
            }
            else if (anim->isExplodeKartObject())
            {
                AbstractKart *kart = p->getUserPointer(1)->getPointerKart();
                ExplosionAnimation::create(kart);
                if (kart->getKartAnimation() != NULL)
                {
                    World::getWorld()->kartHit(kart->getWorldKartId());
                }
            }
            else if (anim->isFlattenKartObject())
            {
                AbstractKart *kart = p->getUserPointer(1)->getPointerKart();
                const KartProperties *kp = kart->getKartProperties();

                // Count squash only once from original state
                bool was_squashed = kart->isSquashed();
                if (kart->setSquash(kp->getAntiKarticleSquashDuration(),
                    kp->getAntiKarticleSquashSlowdown()) && !was_squashed)
                {
                    World::getWorld()->kartHit(kart->getWorldKartId());
                }

            }
            continue;

        }
        // now the first object must be a projectile
        // =========================================
        if(p->getUserPointer(1)->is(UserPointer::UP_TRACK))
        {
            // Projectile hits track
            // ---------------------
            p->getUserPointer(0)->getPointerFlyable()->hitTrack();
        }
        else if(p->getUserPointer(1)->is(UserPointer::UP_PHYSICAL_OBJECT))
        {
            // Projectile hits physical object
            // -------------------------------
            Flyable* flyable = p->getUserPointer(0)->getPointerFlyable();
            PhysicalObject* obj = p->getUserPointer(1)->getPointerPhysicalObject();
            const std::string& obj_id = obj->getID();
            const std::string& scripting_function =
                obj->getOnItemCollisionFunction();
            if (!is_child && scripting_function.size() > 0)
            {
                Scripting::ScriptEngine* script_engine = Scripting::ScriptEngine::getInstance();
                script_engine->runFunction(true, "void " + scripting_function + "(int, int, const string)",
                        [&](asIScriptContext* ctx) {
                        ctx->SetArgDWord(0, (int)flyable->getType());
                        ctx->SetArgDWord(1, flyable->getOwnerId());
                        ctx->SetArgObject(2, const_cast<std::string*>(&obj_id));
                    });
            }
            flyable->hit(NULL, obj);

            if (obj->isSoccerBall() &&
                RaceManager::get()->getMinorMode() == RaceManager::MINOR_MODE_SOCCER)
            {
                int kartId = p->getUserPointer(0)->getPointerFlyable()->getOwnerId();
                SoccerWorld* soccerWorld = (SoccerWorld*)World::getWorld();
                soccerWorld->setBallHitter(kartId);
            }

        }
        else if(p->getUserPointer(1)->is(UserPointer::UP_KART))
        {
            // Projectile hits kart
            // --------------------
            // Only explode a black hole if the target is
            // not invulnerable
            AbstractKart* target_kart = p->getUserPointer(1)->getPointerKart();
            PowerupManager::PowerupType type = p->getUserPointer(0)->getPointerFlyable()->getType();
            if(type != PowerupManager::POWERUP_BLACK_HOLE || !target_kart->isInvulnerable())
            {
                Flyable *f = p->getUserPointer(0)->getPointerFlyable();
                const bool was_hit = f->hit(target_kart);

                // Check for achievements
                AbstractKart * kart = World::getWorld()->getKart(f->getOwnerId());
                LocalPlayerController *lpc =
                    dynamic_cast<LocalPlayerController*>(kart->getController());

                // Check that it's not a kart hitting itself (this can
                // happen at the time a flyable is shot - release too close
                // to the kart, and it's the current player. At this stage
                // only the current player can get achievements.
                if (target_kart != kart && lpc && lpc->canGetAchievements())
                {
                    // It touches teammates, too, but passes through them
                    if (type == PowerupManager::POWERUP_BLACK_HOLE && was_hit)
                    {
                        PlayerManager::increaseAchievement(AchievementsStatus::BLACK_HOLE_HIT, 1);
                        if (RaceManager::get()->isLinearRaceMode())
                            PlayerManager::increaseAchievement(AchievementsStatus::BLACK_HOLE_HIT_1RACE, 1);
                    }   // is black hole
                }   // if target_kart != kart && is a player kart and is current player
            }

        }
        else
        {
            // Projectile hits projectile
            // --------------------------
            Flyable* first  = p->getUserPointer(0)->getPointerFlyable();
            Flyable* second = p->getUserPointer(1)->getPointerFlyable();
            if (first->isSolid() && second->isSolid())
            {
                first->hit(NULL);
                second->hit(NULL);
            }
        }
    }  // for all p in m_all_collisions

    m_physics_loop_active = false;
    // Now remove the karts that were removed while the above loop
    // was active. Now we can safely call removeKart, since the loop
    // is finished and m_physics_world_active is not set anymore.
    for(unsigned int i=0; i<m_karts_to_delete.size(); i++)
        removeKart(m_karts_to_delete[i]);
    m_karts_to_delete.clear();

    PROFILER_POP_CPU_MARKER();
}   // update

//-----------------------------------------------------------------------------
/** The heavier of two karts that touch takes over some speed of the lighter one:
 *  25 % of it if a heavy kart meets a light one, and 11 to 14 % between
 *  neighbouring classes.
 *  \param light The lighter kart.
 *  \param heavy The heavier kart.
 *  \param difference Difference of their masses, as part of the mass of both.
 *  \param force_light Returns the force along the lighter kart, which acts for
 *         the time of the collision impulse.
 *  \param force_heavy The same for the heavier kart.
 */
static void getCollisionForces(const AbstractKart *light,
                               const AbstractKart *heavy, float difference,
                               float *force_light, float *force_heavy)
{
    *force_light = *force_heavy = 0.0f;
    const float duration =
        heavy->getKartProperties()->getCollisionImpulseTime();
    const float speed = light->getSpeed();
    // A kart that is still being pushed ignores a new impulse
    if (difference <= 0.0f || duration <= 0.0f || speed <= 0.0f ||
        light->getVehicle()->getCentralImpulseTicks() > 0)
        return;

    // A kart that is pushed from behind doesn't get slower
    const float distance = light->getTrans().inverse()(heavy->getXYZ()).getZ();
    if (distance < -0.35f * (light->getKartLength() + heavy->getKartLength()))
        return;

    // Karts can touch for a long time, e.g. next to a wall, and this is called
    // again and again. So the speed only drops to a part of that of the other.
    const btVector3 forward_light = light->getTrans().getBasis().getColumn(2);
    const btVector3 forward_heavy = heavy->getTrans().getBasis().getColumn(2);
    const float speed_heavy = heavy->getVelocity().dot(forward_light);
    const float loss = std::min(difference * speed,
        speed - (1.0f - difference) * speed_heavy);
    if (loss <= 0.0f)
        return;
    *force_light = -loss * light->getKartProperties()->getMass() / duration;

    // Only a kart that drives in about the same direction gets faster
    if (heavy->getSpeed() > 0.0f)
    {
        *force_heavy = -*force_light *
            std::max(0.0f, (float)forward_light.dot(forward_heavy));
    }
}   // getCollisionForces

//-----------------------------------------------------------------------------
/** Handles the special case of two karts colliding with each other, which
 *  means that bombs must be passed on. If both karts have a bomb, they'll
 *  explode immediately. This function is called from physics::update() on the
 *  server and if no networking is used, and from race_state on the client to
 *  replay what happened on the server.
 *  \param kart_a First kart involved in the collision.
 *  \param contact_point_a Location of collision at first kart (in kart
 *         coordinates).
 *  \param kart_b Second kart involved in the collision.
 *  \param contact_point_b Location of collision at second kart (in kart
 *         coordinates).
 */
void Physics::KartKartCollision(AbstractKart *kart_a,
                                const Vec3 &contact_point_a,
                                AbstractKart *kart_b,
                                const Vec3 &contact_point_b)
{
    // Only one kart needs to handle the attachments, it will
    // fix the attachments for the other kart.
    kart_a->crashed(kart_b, /*handle_attachments*/true);
    kart_b->crashed(kart_a, /*handle_attachments*/false);

    AbstractKart *left_kart, *right_kart;

        if(contact_point_a.getX() < contact_point_b.getX())
        {
            left_kart  = kart_b;
            right_kart = kart_a;
        }
        else
        {
            left_kart  = kart_a;
            right_kart = kart_b;
        }

        float f_right =  right_kart->getKartProperties()->getMass() > 0
                         ? left_kart->getKartProperties()->getMass()
                           / right_kart->getKartProperties()->getMass()
                         : 1.5f;
        f_right *= right_kart->getSpeed() > 0
                   ? left_kart->getSpeed()
                      / right_kart->getSpeed()
                   : 1.5f;
        if(f_right > 1.25f)
            f_right = 1.25f;
        else if(f_right< 0.8f)
            f_right = 0.8f;
        float f_left = 1/f_right;

        float vel_left  = left_kart->getVelocityLC().getX();
        float vel_right = right_kart->getVelocityLC().getX();
        float vel_diff = vel_right + vel_left;

        if(vel_diff<0)
        {
            if(fabsf(vel_left)>2.0f)
                f_left *= 1.0f - vel_diff/fabsf(vel_left);
            if(f_left > 2.0f)
                f_left = 2.0f;
        }
        else
        {
            if(fabsf(vel_right)>2.0f)
                f_right *= 1.0f + vel_diff/fabsf(vel_right);
            if(f_right > 2.0f)
                f_right = 2.0f;
        }

        f_left  = f_left  * f_left;
        f_right = f_right * f_right;

        // The heavier kart comes off better. This is after the limits above, so
        // that a lighter kart can't make up for its weight with its speed.
        // 0.25 for a heavy kart against a light one, 0 for the same weight.
        const float mass_left  = left_kart->getKartProperties()->getMass();
        const float mass_right = right_kart->getKartProperties()->getMass();
        const float heavier = mass_left + mass_right > 0.0f ?
            (mass_left - mass_right) / (mass_left + mass_right) : 0.0f;
        f_left  *= 1.0f - 2.0f * heavier;
        f_right *= 1.0f + 2.0f * heavier;
        float force_left, force_right;
        if (heavier > 0.0f)
        {
            getCollisionForces(right_kart, left_kart, heavier, &force_right,
                               &force_left);
        }
        else
        {
            getCollisionForces(left_kart, right_kart, -heavier, &force_left,
                               &force_right);
        }

        if(right_kart->getVehicle()->getCentralImpulseTicks()<=0)
        {
            const KartProperties *kp = left_kart->getKartProperties();
            Vec3 impulse(kp->getCollisionImpulse()*f_right, 0, force_right);
            impulse = right_kart->getTrans().getBasis() * impulse;
            right_kart->getVehicle()
                ->setTimedCentralImpulse(
                (uint16_t)stk_config->time2Ticks(kp->getCollisionImpulseTime()),
                impulse);
            right_kart ->getBody()->setAngularVelocity(btVector3(0,0,0));
        }

        if(left_kart->getVehicle()->getCentralImpulseTicks()<=0)
        {
            const KartProperties *kp = right_kart->getKartProperties();
            Vec3 impulse = Vec3(-kp->getCollisionImpulse()*f_left, 0, force_left);
            impulse = left_kart->getTrans().getBasis() * impulse;
            left_kart->getVehicle()
                ->setTimedCentralImpulse(
                (uint16_t)stk_config->time2Ticks(kp->getCollisionImpulseTime()),
                impulse);
            left_kart->getBody()->setAngularVelocity(btVector3(0,0,0));
        }
}   // KartKartCollision

//-----------------------------------------------------------------------------
/** This function is called at each internal bullet timestep. It is used
 *  here to do the collision handling: using the contact manifolds after a
 *  physics time step might miss some collisions (when more than one internal
 *  time step was done, and the collision is added and removed). So this
 *  function stores all collisions in a list, which is then handled after the
 *  actual physics timestep. This list only stores a collision if it's not
 *  already in the list, so a collisions which is reported more than once is
 *  nevertheless only handled once.
 *  The list of collision
 *  Parameters: see bullet documentation for details.
 */
btScalar Physics::solveGroup(btCollisionObject** bodies, int numBodies,
                             btPersistentManifold** manifold,int numManifolds,
                             btTypedConstraint** constraints,
                             int numConstraints,
                             const btContactSolverInfo& info,
                             btIDebugDraw* debugDrawer,
                             btStackAlloc* stackAlloc,
                             btDispatcher* dispatcher)
{
    // Modify/warp contact points for warped track collision physics
    if (Relativity::isEnabled() && Relativity::useWarpedTrackCollisionPhysics())
    {
        for (int i = 0; i < numManifolds; i++)
        {
            btPersistentManifold* contact_manifold = manifold[i];
            const btCollisionObject* objA = static_cast<const btCollisionObject*>(contact_manifold->getBody0());
            const btCollisionObject* objB = static_cast<const btCollisionObject*>(contact_manifold->getBody1());
            if (!objA || !objB) continue;

            const UserPointer* upA = (UserPointer*)(objA->getUserPointer());
            const UserPointer* upB = (UserPointer*)(objB->getUserPointer());
            if (!upA || !upB) continue;

            bool a_is_kart = upA->is(UserPointer::UP_KART);
            bool b_is_kart = upB->is(UserPointer::UP_KART);
            bool a_is_track = upA->is(UserPointer::UP_TRACK);
            bool b_is_track = upB->is(UserPointer::UP_TRACK);

            if ((a_is_kart && b_is_track) || (b_is_kart && a_is_track))
            {
                // Experimental mode: warps contact manifolds toward the
                // *visual* surface. Note the observer here is the kart at its
                // own position, while rendering warps relative to the camera
                // position with a smoothed beta, so the physics surface and
                // the rendered surface never quite agree; this mode is no
                // longer the default for that reason.
                AbstractKart* kart = a_is_kart ? upA->getPointerKart() : upB->getPointerKart();
                const btVector3 kart_pos = kart->getBody()->getWorldTransform().getOrigin();
                const btVector3 kart_velocity = kart->getBody()->getLinearVelocity();
                const Relativity::ObserverVisualState observer_state =
                    Relativity::buildObserverVisualState(kart, kart_pos);

                if (observer_state.m_valid)
                {
                    int num_contacts = contact_manifold->getNumContacts();
                    for (int j = 0; j < num_contacts; j++)
                    {
                        btManifoldPoint& pt = contact_manifold->getContactPoint(j);
                        btVector3 contact_pos = a_is_kart ? pt.m_positionWorldOnB : pt.m_positionWorldOnA;
                        
                        // Limit warping to a 3.0-meter sphere around the kart
                        if ((contact_pos - kart_pos).length2() <= 9.0f)
                        {
                            // Warp BOTH contact points (the kart side with
                            // the kart's velocity, the track side as static
                            // geometry); mixing one warped and one unwarped
                            // point made m_distance1 report phantom
                            // penetration/separation.
                            if (a_is_kart) // A is kart, B is track
                            {
                                btVector3 warped_pos_A = Relativity::applyVisualPosition(
                                    pt.m_positionWorldOnA, observer_state, kart_velocity);
                                btVector3 warped_pos_B = Relativity::applyVisualPosition(
                                    pt.m_positionWorldOnB, observer_state);
                                btVector3 warped_normal = Relativity::applyVisualNormal(
                                    pt.m_positionWorldOnB, pt.m_normalWorldOnB, observer_state);
                                warped_normal.normalize();

                                pt.m_positionWorldOnA = warped_pos_A;
                                pt.m_positionWorldOnB = warped_pos_B;
                                pt.m_normalWorldOnB = warped_normal;
                                pt.m_distance1 = (pt.m_positionWorldOnA - pt.m_positionWorldOnB).dot(pt.m_normalWorldOnB);
                            }
                            else // B is kart, A is track
                            {
                                btVector3 warped_pos_A = Relativity::applyVisualPosition(
                                    pt.m_positionWorldOnA, observer_state);
                                btVector3 warped_pos_B = Relativity::applyVisualPosition(
                                    pt.m_positionWorldOnB, observer_state, kart_velocity);
                                btVector3 warped_normal = Relativity::applyVisualNormal(
                                    pt.m_positionWorldOnA, pt.m_normalWorldOnB, observer_state);
                                warped_normal.normalize();

                                pt.m_positionWorldOnA = warped_pos_A;
                                pt.m_positionWorldOnB = warped_pos_B;
                                pt.m_normalWorldOnB = warped_normal;
                                pt.m_distance1 = (pt.m_positionWorldOnA - pt.m_positionWorldOnB).dot(pt.m_normalWorldOnB);
                            }
                        }
                    }
                }
            }
        }
    }

    btScalar returnValue=
        btSequentialImpulseConstraintSolver::solveGroup(bodies, numBodies,
                                                        manifold, numManifolds,
                                                        constraints,
                                                        numConstraints, info,
                                                        debugDrawer,
                                                        stackAlloc,
                                                        dispatcher);
    int currentNumManifolds = m_dispatcher->getNumManifolds();
    // We can't explode a rocket in a loop, since a rocket might collide with
    // more than one object, and/or more than once with each object (if there
    // is more than one collision point). So keep a list of rockets that will
    // be exploded after the collisions
    for(int i=0; i<currentNumManifolds; i++)
    {
        btPersistentManifold* contact_manifold =
            m_dynamics_world->getDispatcher()->getManifoldByIndexInternal(i);

        const btCollisionObject* objA =
            static_cast<const btCollisionObject*>(contact_manifold->getBody0());
        const btCollisionObject* objB =
            static_cast<const btCollisionObject*>(contact_manifold->getBody1());

        unsigned int num_contacts = contact_manifold->getNumContacts();
        if(!num_contacts) continue;   // no real collision

        const UserPointer *upA = (UserPointer*)(objA->getUserPointer());
        const UserPointer *upB = (UserPointer*)(objB->getUserPointer());

        if(!upA || !upB) continue;

        // 1) object A is a track
        // =======================
        if(upA->is(UserPointer::UP_TRACK))
        {
            if(upB->is(UserPointer::UP_FLYABLE))   // 1.1 projectile hits track
                m_all_collisions.push_back(
                    upB, contact_manifold->getContactPoint(0).m_localPointB,
                    upA, contact_manifold->getContactPoint(0).m_localPointA);
            else if(upB->is(UserPointer::UP_KART))
            {
                AbstractKart *kart=upB->getPointerKart();
                int n = contact_manifold->getContactPoint(0).m_index0;
                const Material *m
                    = n>=0 ? upA->getPointerTriangleMesh()->getMaterial(n)
                           : NULL;
                // I assume that the normal needs to be flipped in this case,
                // but  I can't verify this since it appears that bullet
                // always has the kart as object A, not B.
                const btVector3 &normal = -contact_manifold->getContactPoint(0)
                                                            .m_normalWorldOnB;
                kart->crashed(m, normal);
            }
            else if(upB->is(UserPointer::UP_PHYSICAL_OBJECT))
            {
                std::vector<int> used;
                for(int i=0; i< contact_manifold->getNumContacts(); i++)
                {
                    int n = contact_manifold->getContactPoint(i).m_index0;
                    // Make sure to call the callback function only once
                    // per triangle.
                    if(std::find(used.begin(), used.end(), n)!=used.end())
                        continue;
                    used.push_back(n);
                    const Material *m
                        = n >= 0 ? upB->getPointerTriangleMesh()->getMaterial(n)
                        : NULL;
                    const btVector3 &normal = contact_manifold->getContactPoint(i)
                        .m_normalWorldOnB;
                    upA->getPointerPhysicalObject()->hit(m, normal);
                }   // for i in getNumContacts()
            }   // upB is physical object
        }   // upA is track
        // 2) object a is a kart
        // =====================
        else if(upA->is(UserPointer::UP_KART))
        {
            if(upB->is(UserPointer::UP_TRACK))
            {
                AbstractKart *kart = upA->getPointerKart();
                int n = contact_manifold->getContactPoint(0).m_index1;
                const Material *m
                    = n>=0 ? upB->getPointerTriangleMesh()->getMaterial(n)
                           : NULL;
                const btVector3 &normal = contact_manifold->getContactPoint(0)
                                                           .m_normalWorldOnB;
                kart->crashed(m, normal);   // Kart hit track
            }
            else if(upB->is(UserPointer::UP_FLYABLE))
                // 2.1 projectile hits kart
                m_all_collisions.push_back(
                    upB, contact_manifold->getContactPoint(0).m_localPointB,
                    upA, contact_manifold->getContactPoint(0).m_localPointA);
            else if(upB->is(UserPointer::UP_KART))
                // 2.2 kart hits kart
                m_all_collisions.push_back(
                    upA, contact_manifold->getContactPoint(0).m_localPointA,
                    upB, contact_manifold->getContactPoint(0).m_localPointB);
            else if(upB->is(UserPointer::UP_PHYSICAL_OBJECT))
            {
                // 2.3 kart hits physical object
                m_all_collisions.push_back(
                    upB, contact_manifold->getContactPoint(0).m_localPointB,
                    upA, contact_manifold->getContactPoint(0).m_localPointA);
                // If the object is a statical object (e.g. a door in
                // overworld) add a push back to avoid that karts get stuck
                if (objB->isStaticObject())
                {
                    AbstractKart *kart = upA->getPointerKart();
                    const btVector3 &normal = contact_manifold->getContactPoint(0)
                        .m_normalWorldOnB;
                    kart->crashed((Material*)NULL, normal);
                }   // isStatiObject
            }
            else if(upB->is(UserPointer::UP_ANIMATION))
                m_all_collisions.push_back(
                    upB, contact_manifold->getContactPoint(0).m_localPointB,
                    upA, contact_manifold->getContactPoint(0).m_localPointA);
        }
        // 3) object is a projectile
        // =========================
        else if(upA->is(UserPointer::UP_FLYABLE))
        {
            // 3.1) projectile hits track
            // 3.2) projectile hits projectile
            // 3.3) projectile hits physical object
            // 3.4) projectile hits kart
            if(upB->is(UserPointer::UP_TRACK          ) ||
               upB->is(UserPointer::UP_FLYABLE        ) ||
               upB->is(UserPointer::UP_PHYSICAL_OBJECT) ||
               upB->is(UserPointer::UP_KART           )   )
            {
                m_all_collisions.push_back(
                    upA, contact_manifold->getContactPoint(0).m_localPointA,
                    upB, contact_manifold->getContactPoint(0).m_localPointB);
            }
        }
        // Object is a physical object
        // ===========================
        else if(upA->is(UserPointer::UP_PHYSICAL_OBJECT))
        {
            if(upB->is(UserPointer::UP_FLYABLE))
                m_all_collisions.push_back(
                    upB, contact_manifold->getContactPoint(0).m_localPointB,
                    upA, contact_manifold->getContactPoint(0).m_localPointA);
            else if(upB->is(UserPointer::UP_KART))
            {
                m_all_collisions.push_back(
                    upA, contact_manifold->getContactPoint(0).m_localPointA,
                    upB, contact_manifold->getContactPoint(0).m_localPointB);
            }
            else if(upB->is(UserPointer::UP_TRACK))
            {
                std::vector<int> used;
                for(int i=0; i< contact_manifold->getNumContacts(); i++)
                {
                    int n = contact_manifold->getContactPoint(i).m_index1;
                    // Make sure to call the callback function only once
                    // per triangle.
                    if(std::find(used.begin(), used.end(), n)!=used.end())
                        continue;
                    used.push_back(n);
                    const Material *m
                        = n >= 0 ? upB->getPointerTriangleMesh()->getMaterial(n)
                        : NULL;
                    const btVector3 &normal = contact_manifold->getContactPoint(i)
                                             .m_normalWorldOnB;
                    upA->getPointerPhysicalObject()->hit(m, normal);
                }   // for i in getNumContacts()
            }   // upB is track
        }   // upA is physical object
        else if (upA->is(UserPointer::UP_ANIMATION))
        {
            if(upB->is(UserPointer::UP_KART))
                m_all_collisions.push_back(
                    upA, contact_manifold->getContactPoint(0).m_localPointA,
                    upB, contact_manifold->getContactPoint(0).m_localPointB);
        }
        else
            assert("Unknown user pointer");           // 4) Should never happen
    }   // for i<numManifolds

    return returnValue;
}   // solveGroup

// ----------------------------------------------------------------------------
/** A debug draw function to show the track and all karts.
 */
void Physics::draw()
{
    if(!m_debug_drawer->debugEnabled() ||
        !World::getWorld()->isRacePhase()) return;

    video::SColor color(77,179,0,0);
    video::SMaterial material;
    material.Thickness = 2;
    material.AmbientColor = color;
    material.DiffuseColor = color;
    material.EmissiveColor= color;
    material.BackfaceCulling = false;
    material.setFlag(video::EMF_LIGHTING, false);
    irr_driver->getVideoDriver()->setMaterial(material);
    irr_driver->getVideoDriver()->setTransform(video::ETS_WORLD,
                                               core::IdentityMatrix);
    m_dynamics_world->debugDrawWorld();
    return;
}   // draw

// ----------------------------------------------------------------------------

/* EOF */
