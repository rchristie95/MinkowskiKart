//
//  Minkowski Kart - Antikart that comes out of the other slit
//
//  This program is free software; you can redistribute it and/or
//  modify it under the terms of the GNU General Public License
//  as published by the Free Software Foundation; either version 3
//  of the License, or (at your option) any later version.

#include "items/slit_anti_karticle.hpp"

#include "items/powerup.hpp"
#include "network/network_string.hpp"
#include "tracks/check_manager.hpp"
#include "tracks/check_slit.hpp"
#include "tracks/track.hpp"
#include "utils/log.hpp"

SlitAntiKarticle::SlitAntiKarticle(AbstractKart* kart, int slit,
                                   const btTransform& start)
                : AntiKarticle(kart), m_slit(slit), m_start(start),
                  m_has_seen_owner(false), m_has_hit_kart(false),
                  m_has_flashed(false)
{
}   // SlitAntiKarticle

// ----------------------------------------------------------------------------
const CheckSlit* SlitAntiKarticle::getSlit() const
{
    const CheckManager* cm = Track::getCurrentTrack()->getCheckManager();
    if (m_slit < 0 || m_slit >= (int)cm->getCheckStructureCount())
        return NULL;
    return dynamic_cast<const CheckSlit*>(cm->getCheckStructure(m_slit));
}   // getSlit

// ----------------------------------------------------------------------------
void SlitAntiKarticle::onFireFlyable()
{
    launch(&m_start);
    m_has_seen_owner = false;
    m_has_hit_kart = false;
}   // onFireFlyable

// ----------------------------------------------------------------------------
/** Until the first light of its owner arrives it goes on as it was created. After
 *  that it takes the mirrored direction instead of the mirrored steering, whose
 *  errors would add up over the length of the hall. */
void SlitAntiKarticle::copyDelayedControls()
{
    recordOwner();
    const size_t now = m_ticks_since_thrown;
    // A kart that was hit or is rescued turns in ways that make no sense here
    if (m_owner->getKartAnimation() && now > 0 && m_owner_history[now - 1].m_known)
    {
        const Vec3 xyz = m_owner_history[now].m_xyz;
        m_owner_history[now] = m_owner_history[now - 1];
        m_owner_history[now].m_xyz = xyz;
    }

    float c_light, lapse;
    const size_t seen = findSeenControls(&c_light, &lapse);
    const OwnerControls& owner = m_owner_history[seen];
    const CheckSlit* slit = getSlit();
    m_has_seen_owner = slit && (c_light <= 0.0f ||
        (owner.m_xyz - getXYZ()).length() <=
        c_light * stk_config->ticks2Time((int)(now - seen)));
    if (m_has_seen_owner)
    {
        m_last_speed = owner.m_speed * lapse;
        m_last_steer = -owner.m_steer;
        m_mirrored_forward = slit->mirrorDirection(owner.m_forward);
    }
    if (c_light > 0.0f)
        m_last_speed = std::min(m_last_speed, 0.99f * c_light);
}   // copyDelayedControls

// ----------------------------------------------------------------------------
void SlitAntiKarticle::steer(Vec3* forward, const Vec3& up, float dt) const
{
    if (!m_has_seen_owner)
        return;
    const Vec3 level = m_mirrored_forward - up * m_mirrored_forward.dot(up);
    if (level.length2() > 0.01f)
        *forward = level;
}   // steer

// ----------------------------------------------------------------------------
bool SlitAntiKarticle::updateAndDelete(int ticks)
{
    if (AntiKarticle::updateAndDelete(ticks))
        return true;
    if (!hasServerState() || hasAnimation())
        return false;
    const CheckSlit* slit = getSlit();
    if (!slit || !slit->isBehindEnd(getXYZ()))
        return false;
    setHasHit();
    return true;
}   // updateAndDelete

// ----------------------------------------------------------------------------
void SlitAntiKarticle::updateGraphics(float dt)
{
    // Not in onFireFlyable: a client only creates it while it rewinds
    if (!m_has_flashed && hasServerState())
    {
        m_has_flashed = true;
        const Vec3 forward = getTrans().getBasis().getColumn(2);
        const Vec3 up = getTrans().getBasis().getColumn(1);
        const uint32_t seed = (uint32_t)m_created_ticks * 1103515245u ^
            (uint32_t)m_owner->getWorldKartId() * 2654435761u;
        if (RelativisticVFXManager::get())
        {
            RelativisticVFXManager::get()->triggerPairProduction(
                m_owner, getXYZ(), forward, up, seed, /*is_small*/true);
        }
        playDelayedSound("antikarticle_fire", getXYZ(), m_owner);
    }
    AntiKarticle::updateGraphics(dt);
}   // updateGraphics

// ----------------------------------------------------------------------------
bool SlitAntiKarticle::hit(AbstractKart* kart, PhysicalObject* obj)
{
    const bool is_shielded = kart && kart->isShielded();
    if (!AntiKarticle::hit(kart, obj))
        return false;
    if (kart)
    {
        m_has_hit_kart = true;
        if (Powerup::isBalanceLogged())
        {
            const Vec3 xyz = getXYZ();
            Log::info("Balance", "antikart kart %d hits %d time %.2f shield %d "
                "at %.1f %.1f %.1f", m_owner->getWorldKartId(),
                kart->getWorldKartId(), World::getWorld()->getTime(),
                is_shielded ? 1 : 0, xyz.getX(), xyz.getY(), xyz.getZ());
        }
    }
    return true;
}   // hit

// ----------------------------------------------------------------------------
HitEffect* SlitAntiKarticle::getHitEffect() const
{
    return m_has_hit_kart ? AntiKarticle::getHitEffect() : NULL;
}   // getHitEffect

// ----------------------------------------------------------------------------
BareNetworkString* SlitAntiKarticle::saveState(std::vector<std::string>* ru)
{
    BareNetworkString* buffer = AntiKarticle::saveState(ru);
    if (buffer)
        buffer->addUInt8((uint8_t)m_slit).addFloat(m_last_speed);
    return buffer;
}   // saveState

// ----------------------------------------------------------------------------
void SlitAntiKarticle::restoreState(BareNetworkString* buffer, int count)
{
    AntiKarticle::restoreState(buffer, count);
    m_slit = buffer->getUInt8();
    m_last_speed = buffer->getFloat();
    m_has_hit_kart = false;
}   // restoreState
