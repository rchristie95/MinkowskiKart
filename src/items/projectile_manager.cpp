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

#include "items/projectile_manager.hpp"

#include "graphics/explosion.hpp"
#ifndef SERVER_ONLY
#include "graphics/sp/sp_base.hpp"
#endif
#include "graphics/hit_effect.hpp"
#include "items/anti_karticle.hpp"
#include "items/black_hole.hpp"
#include "items/asteroid.hpp"
#include "items/photon.hpp"
#include "items/powerup_manager.hpp"
#include "items/powerup.hpp"
#include "items/slit_anti_karticle.hpp"
#include "items/time_dilation_wave.hpp"
#include "items/wormhole.hpp"
#include "karts/abstract_kart.hpp"
#include "karts/controller/controller.hpp"
#include "modes/world.hpp"
#include "network/network_config.hpp"
#include "network/network_string.hpp"
#include "network/rewind_manager.hpp"
#include "utils/stk_process.hpp"
#include "utils/string_utils.hpp"

#include <typeinfo>

//=============================================================================================
ProjectileManager* g_projectile_manager[PT_COUNT];
//---------------------------------------------------------------------------------------------
ProjectileManager* ProjectileManager::get()
{
    ProcessType type = STKProcess::getType();
    return g_projectile_manager[type];
}   // get

//---------------------------------------------------------------------------------------------
void ProjectileManager::create()
{
    ProcessType type = STKProcess::getType();
    g_projectile_manager[type] = new ProjectileManager();
}   // create

//---------------------------------------------------------------------------------------------
void ProjectileManager::destroy()
{
    ProcessType type = STKProcess::getType();
    delete g_projectile_manager[type];
    g_projectile_manager[type] = NULL;
}   // destroy

//---------------------------------------------------------------------------------------------
void ProjectileManager::clear()
{
    memset(g_projectile_manager, 0, sizeof(g_projectile_manager));
}   // clear

//---------------------------------------------------------------------------------------------
void ProjectileManager::loadData()
{
}   // loadData

//-----------------------------------------------------------------------------
void ProjectileManager::removeTextures()
{
    cleanup();
    // Only the explosion is here, all other models are actually managed
    // by powerup_manager.
}   // removeTextures

//-----------------------------------------------------------------------------
void ProjectileManager::cleanup()
{
    m_active_projectiles.clear();
    m_active_time_dilation_waves.clear();
    for(HitEffects::iterator i  = m_active_hit_effects.begin();
        i != m_active_hit_effects.end(); ++i)
    {
        delete *i;
    }

    m_active_hit_effects.clear();
#ifndef SERVER_ONLY
    // The nodes belong to the player, not to a server in the same process
    if (STKProcess::getType() == PT_MAIN)
        SP::clearProjectiles();
#endif
}   // cleanup

// -----------------------------------------------------------------------------
/** Called once per rendered frame. It is used to only update any graphical
 *  effects, and calls updateGraphics in any flyable objects.
 *  \param dt Time step size (since last call).
 */
void ProjectileManager::updateGraphics(float dt)
{
    for (auto& p : m_active_projectiles)
        p.second->updateGraphics(dt);
#ifndef SERVER_ONLY
    SP::updateProjectiles(dt);
#endif
}   // updateGraphics

// -----------------------------------------------------------------------------
/** Adds the scene nodes of all flying projectiles and of all explosions. */
void ProjectileManager::getNodes(
    std::vector<irr::scene::ISceneNode*>* nodes) const
{
    for (auto& p : m_active_projectiles)
    {
        if (p.second->getNode())
            nodes->push_back(p.second->getNode());
    }
    for (HitEffect* effect : m_active_hit_effects)
    {
        if (effect->getNode())
            nodes->push_back(effect->getNode());
    }
}   // getNodes

// -----------------------------------------------------------------------------
/** General projectile update call. */
void ProjectileManager::update(int ticks)
{
    updateServer(ticks);
    updateTimeDilationWaves(ticks);

    if (RewindManager::get()->isRewinding())
        return;
    HitEffects::iterator he = m_active_hit_effects.begin();
    while(he!=m_active_hit_effects.end())
    {
        // While this shouldn't happen, we had one crash because of this
        if(!(*he))
        {
            HitEffects::iterator next = m_active_hit_effects.erase(he);
            he = next;
        }
        // Update this hit effect. If it can be removed, remove it.
        else if((*he)->updateAndDelete(ticks))
        {
            delete *he;
            HitEffects::iterator next = m_active_hit_effects.erase(he);
            he = next;
        }   // if hit effect finished
        else  // hit effect not finished, go to next one.
            he++;
    }   // while hit effect != end
}   // update

// -----------------------------------------------------------------------------
void ProjectileManager::updateTimeDilationWaves(int ticks)
{
    for (auto it = m_active_time_dilation_waves.begin();
         it != m_active_time_dilation_waves.end();)
    {
        if (it->second->update(ticks))
            it = m_active_time_dilation_waves.erase(it);
        else
            ++it;
    }
}   // updateTimeDilationWaves

// -----------------------------------------------------------------------------
/** Updates all rockets on the server (or no networking). */
void ProjectileManager::updateServer(int ticks)
{
    auto p = m_active_projectiles.begin();
    while (p != m_active_projectiles.end())
    {
        if (!p->second->hasServerState())
        {
            p++;
            continue;
        }
        bool can_be_deleted = p->second->updateAndDelete(ticks);
        if (can_be_deleted)
        {
            HitEffect* he = p->second->getHitEffect();
            if (he)
                addHitEffect(he);

            p->second->onDeleteFlyable();
            // Flyables will be deleted by computeError in client
            if (!NetworkConfig::get()->isNetworking() ||
                NetworkConfig::get()->isServer())
                p = m_active_projectiles.erase(p);
        }
        else
            p++;
    }   // while p!=m_active_projectiles.end()

}   // updateServer

// -----------------------------------------------------------------------------
/** Creates a new projectile of the given type.
 *  \param kart The kart which shoots the projectile.
 *  \param type Type of projectile.
 */
std::shared_ptr<Flyable>
    ProjectileManager::newProjectile(AbstractKart *kart,
                                     PowerupManager::PowerupType type)
{
    const std::string& uid = getUniqueIdentity(kart, type);
    auto it = m_active_projectiles.find(uid);
    // Flyable has already created before and now rewinding, re-fire it
    if (it != m_active_projectiles.end())
    {
        it->second->onFireFlyable();
        return it->second;
    }

    std::shared_ptr<Flyable> f;
    switch(type)
    {
        case PowerupManager::POWERUP_BLACK_HOLE:
            f = std::make_shared<BlackHole>(kart);
            break;
        case PowerupManager::POWERUP_PHOTON:
            f = std::make_shared<Photon>(kart);
            break;
        case PowerupManager::POWERUP_ASTEROID:
            f = std::make_shared<Asteroid>(kart);
            break;
        case PowerupManager::POWERUP_WORMHOLE:
            f = std::make_shared<Wormhole>(kart);
            break;
        case PowerupManager::POWERUP_ANTI_KARTICLE:
            f = std::make_shared<AntiKarticle>(kart);
            break;
        default:
            return nullptr;
    }
    // This cannot be done in constructor because of virtual function
    f->onFireFlyable();
    m_active_projectiles[uid] = f;
    if (RewindManager::get()->isEnabled())
        f->addForRewind(uid);

    return f;
}   // newProjectile

// -----------------------------------------------------------------------------
/** Creates the antikart of a kart that drives through a double slit. This is only
 *  called by a server or without a network. A client gets it with the next state,
 *  see addRewinderFromNetworkState.
 *  \param slit Index of the check line that the kart crossed.
 *  \param start Where the antikart starts, driving forwards. */
std::shared_ptr<Flyable> ProjectileManager::newSlitAntiKarticle(
    AbstractKart* kart, int slit, const btTransform& start)
{
    const std::string uid = getUniqueIdentity(kart, RN_SLIT_ANTI_KARTICLE);
    auto f = std::make_shared<SlitAntiKarticle>(kart, slit, start);
    f->onFireFlyable();
    m_active_projectiles[uid] = f;
    if (RewindManager::get()->isEnabled())
        f->addForRewind(uid);
    return f;
}   // newSlitAntiKarticle

// -----------------------------------------------------------------------------
void ProjectileManager::newTimeDilationWave(AbstractKart* kart,
                                             const Vec3& origin,
                                             const Vec3& direction)
{
    if (!kart)
        return;
    auto wave = std::make_shared<TimeDilationWaveProjectile>(
        kart, origin, direction);
    const std::string uid = wave->getUniqueIdentity();
    auto it = m_active_time_dilation_waves.find(uid);
    if (it != m_active_time_dilation_waves.end())
    {
        it->second->refire(origin, direction);
        return;
    }
    m_active_time_dilation_waves[uid] = wave;
    if (RewindManager::get()->isEnabled())
        wave->rewinderAdd();
}   // newTimeDilationWave

// -----------------------------------------------------------------------------
void ProjectileManager::removeTimeDilationWave(const std::string& uid)
{
    m_active_time_dilation_waves.erase(uid);
}   // removeTimeDilationWave

// -----------------------------------------------------------------------------
/** The product of the lapses of all waves at a place. */
float ProjectileManager::getTimeDilationLapse(const btVector3& position,
                                              float time) const
{
    float lapse = 1.0f;
    for (auto& wave : m_active_time_dilation_waves)
        lapse *= wave.second->getLapse(position, time);
    return lapse;
}   // getTimeDilationLapse

// -----------------------------------------------------------------------------
void ProjectileManager::resetTimeDilationWaveKartPosition(AbstractKart* kart)
{
    for (auto& wave : m_active_time_dilation_waves)
        wave.second->resetKartPosition(kart->getWorldKartId(), kart->getXYZ());
}

// -----------------------------------------------------------------------------
/** Returns true if a projectile is within the given distance of the specified
 *  kart.
 *  \param kart The kart for which the test is done.
 *  \param radius Distance within which the projectile must be.
*/
bool ProjectileManager::projectileIsClose(const AbstractKart * const kart,
                                         float radius)
{
    float r2 = radius * radius;
    for (auto i = m_active_projectiles.begin(); i != m_active_projectiles.end(); i++)
    {
        if (!i->second->hasServerState())
            continue;
        float dist2 = i->second->getXYZ().distance2(kart->getXYZ());
        if (dist2 < r2)
            return true;
    }
    return false;
}   // projectileIsClose

// -----------------------------------------------------------------------------
/** Returns an int containing the numbers of a given flyable in a given radius
 *  around the kart
 *  \param kart The kart for which the test is done.
 *  \param radius Distance within which the projectile must be.
 *  \param type The type of projectile checked
*/
int ProjectileManager::getNearbyProjectileCount(const AbstractKart * const kart,
                                         float radius, PowerupManager::PowerupType type,
                                         bool exclude_owned)
{
    float r2 = radius * radius;
    int projectile_count = 0;
    for (auto i = m_active_projectiles.begin(); i != m_active_projectiles.end(); i++)
    {
        if (!i->second->hasServerState())
            continue;
        if (i->second->getType() == type)
        {
            if (exclude_owned && (i->second->getOwner() == kart))
                continue;

            float dist2 = i->second->getXYZ().distance2(kart->getXYZ());
            if (dist2 < r2)
            {
                projectile_count++;
            }
        }
    }
    return projectile_count;
}   // getNearbyProjectileCount

// -----------------------------------------------------------------------------
std::vector<Vec3> ProjectileManager::getWormholePositions()
{
    std::vector<Vec3> positions;
    for (auto i = m_active_projectiles.begin(); i != m_active_projectiles.end(); i++)
    {
        if (!i->second->hasServerState())
            continue;
        if (i->second->getType() != PowerupManager::POWERUP_WORMHOLE)
            continue;

        Wormhole* wormhole = dynamic_cast<Wormhole*>(i->second.get());
        if (wormhole)
            wormhole->getMinimapPositions(&positions);
        else
            positions.emplace_back(i->second->getXYZ());
    } // loop over projectiles

    return positions;
} // getWormholePositions

// -----------------------------------------------------------------------------
/** Collects the entrance (endpoint 0) and exit (endpoint 1) of every active
 *  wormhole into two parallel lists, so the entries[i]/exits[i] pair belongs to
 *  the same wormhole. Unlike getWormholePositions() (which interleaves both
 *  endpoints for the minimap) this keeps them apart, which the AI needs to tell
 *  a forward shortcut (entrance) from a backward trap (exit).
 *  \param entries Filled with the entrance positions (may not be NULL).
 *  \param exits   Filled with the exit positions (may not be NULL). */
void ProjectileManager::getWormholeEndpoints(std::vector<Vec3>* entries,
                                             std::vector<Vec3>* exits)
{
    if (!entries || !exits)
        return;
    for (auto i = m_active_projectiles.begin(); i != m_active_projectiles.end(); i++)
    {
        if (!i->second->hasServerState())
            continue;
        if (i->second->getType() != PowerupManager::POWERUP_WORMHOLE)
            continue;

        Wormhole* wormhole = dynamic_cast<Wormhole*>(i->second.get());
        if (!wormhole || !wormhole->hasEndpoints())
            continue;
        entries->emplace_back(wormhole->getEntryPosition());
        exits->emplace_back(wormhole->getExitPosition());
    } // loop over projectiles
} // getWormholeEndpoints

// ----------------------------------------------------------------------------
/** Returns the antikarts that came out of a slit, for the minimap. */
void ProjectileManager::getSlitAntiKarticles(
    std::vector<const Flyable*>* antikarts) const
{
    for (auto& p : m_active_projectiles)
    {
        if (p.second->hasServerState() &&
            dynamic_cast<const SlitAntiKarticle*>(p.second.get()))
            antikarts->push_back(p.second.get());
    }
}   // getSlitAntiKarticles

// ----------------------------------------------------------------------------
/** Returns all wormholes that are open, in the same order on all computers. */
void ProjectileManager::getWormholes(std::vector<Wormhole*>* wormholes) const
{
    for (auto& p : m_active_projectiles)
    {
        if (p.second->getType() != PowerupManager::POWERUP_WORMHOLE)
            continue;
        Wormhole* wormhole = dynamic_cast<Wormhole*>(p.second.get());
        if (wormhole && wormhole->isOpen())
            wormholes->push_back(wormhole);
    }
}   // getWormholes

// -----------------------------------------------------------------------------
std::string ProjectileManager::getUniqueIdentity(AbstractKart* kart,
                                                 PowerupManager::PowerupType t)
{
    BareNetworkString uid;
    switch (t)
    {
        case PowerupManager::POWERUP_BLACK_HOLE:
        {
            uid.addUInt8(RN_BLACK_HOLE);
            break;
        }
        case PowerupManager::POWERUP_PHOTON:
        {
            uid.addUInt8(RN_PHOTON);
            break;
        }
        case PowerupManager::POWERUP_ASTEROID:
        {
            uid.addUInt8(RN_CAKE);
            break;
        }
        case PowerupManager::POWERUP_WORMHOLE:
        {
            uid.addUInt8(RN_WORMHOLE);
            break;
        }
        case PowerupManager::POWERUP_ANTI_KARTICLE:
        {
            uid.addUInt8(RN_ANTI_KARTICLE);
            break;
        }
        default:
            assert(false);
            return "";
    }
    uid.addUInt8((uint8_t)kart->getWorldKartId())
        .addUInt32(World::getWorld()->getTicksSinceStart());
    return std::string((char*)uid.getBuffer().data(), uid.getBuffer().size());
}   // getUniqueIdentity

// -----------------------------------------------------------------------------
std::string ProjectileManager::getUniqueIdentity(AbstractKart* kart,
                                                 RewinderName name)
{
    BareNetworkString uid;
    uid.addUInt8(name).addUInt8((uint8_t)kart->getWorldKartId())
        .addUInt32(World::getWorld()->getTicksSinceStart());
    return std::string((char*)uid.getBuffer().data(), uid.getBuffer().size());
}   // getUniqueIdentity

// -----------------------------------------------------------------------------
/* If any flyable is not found in current game state, create it with respect to
 * its uid as below. */
std::shared_ptr<Rewinder>
          ProjectileManager::addRewinderFromNetworkState(const std::string& uid)
{
    if (uid.size() != 6)
        return nullptr;
    BareNetworkString data(uid.data(), (int)uid.size());

    RewinderName rn = (RewinderName)data.getUInt8();
    if (rn == RN_TIME_DILATION_WAVE)
    {
        AbstractKart* kart = World::getWorld()->getKart(data.getUInt8());
        data.getUInt32();
        if (!kart)
            return nullptr;
        auto existing = m_active_time_dilation_waves.find(uid);
        if (existing != m_active_time_dilation_waves.end())
            return existing->second;
        auto wave = std::make_shared<TimeDilationWaveProjectile>(
            kart, kart->getXYZ(), Vec3(0.0f, 0.0f, 0.0f));
        wave->setNetworkIdentity(uid);
        m_active_time_dilation_waves[uid] = wave;
        wave->rewinderAdd();
        return wave;
    }

    if (!(rn == RN_BLACK_HOLE || rn == RN_PHOTON ||
        rn == RN_CAKE || rn == RN_WORMHOLE || rn == RN_ANTI_KARTICLE ||
        rn == RN_SLIT_ANTI_KARTICLE))
        return nullptr;

    AbstractKart* kart = World::getWorld()->getKart(data.getUInt8());
    int created_ticks = data.getUInt32();
    std::shared_ptr<Flyable> f;
    switch (rn)
    {
        case RN_BLACK_HOLE:
        {
            f = std::make_shared<BlackHole>(kart);
            break;
        }
        case RN_PHOTON:
        {
            f = std::make_shared<Photon>(kart);
            break;
        }
        case RN_CAKE:
        {
            f = std::make_shared<Asteroid>(kart);
            break;
        }
        case RN_WORMHOLE:
        {
            f = std::make_shared<Wormhole>(kart);
            break;
        }
        case RN_ANTI_KARTICLE:
        {
            f = std::make_shared<AntiKarticle>(kart);
            break;
        }
        case RN_SLIT_ANTI_KARTICLE:
        {
            // Its slit and its place follow with the state
            f = std::make_shared<SlitAntiKarticle>(kart, -1, kart->getTrans());
            break;
        }
        default:
        {
            break;
        }
    }
    assert(f);
    f->setCreatedTicks(created_ticks);
    f->onFireFlyable();
    f->addForRewind(uid);
    Flyable* flyable = f.get();
    Log::debug("ProjectileManager", "Missed a firing event, "
        "add the flyable %s by %s created at %d manually.",
        typeid(*flyable).name(),
        StringUtils::wideToUtf8(kart->getController()->getName()).c_str(),
        created_ticks);

    m_active_projectiles[uid] = f;
    return f;
}   // addProjectileFromNetworkState


bool ProjectileManager::hasActiveProjectile(const AbstractKart* kart) const
{
    for (auto const& it : m_active_projectiles)
    {
        if (it.second->getOwner() == kart)
            return true;
    }
    return false;
}

