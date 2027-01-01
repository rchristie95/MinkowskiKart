//
//  Minkowski Kart - Antikart that comes out of the other slit
//
//  This program is free software; you can redistribute it and/or
//  modify it under the terms of the GNU General Public License
//  as published by the Free Software Foundation; either version 3
//  of the License, or (at your option) any later version.

#include "items/slit_anti_karticle.hpp"

#include "graphics/flash_scale.hpp"
#include "graphics/glow_mesh.hpp"
#include "guiengine/engine.hpp"
#include "items/powerup.hpp"
#include "karts/controller/controller.hpp"
#include "modes/world.hpp"
#include "network/network_string.hpp"
#include "states_screens/race_gui_base.hpp"
#include "tracks/check_manager.hpp"
#include "tracks/check_slit.hpp"
#include "tracks/track.hpp"
#include "utils/log.hpp"
#include "utils/string_utils.hpp"
#include "utils/translation.hpp"

#include <cmath>

SlitAntiKarticle::SlitAntiKarticle(AbstractKart* kart, int slit,
                                   const btTransform& start)
                : AntiKarticle(kart), m_slit(slit), m_start(start),
                  m_has_seen_owner(false), m_has_hit_kart(false),
                  m_has_flashed(false)
{
#ifndef SERVER_ONLY
    m_wave_time = 0.0f;
#endif
}   // SlitAntiKarticle

// ----------------------------------------------------------------------------
SlitAntiKarticle::~SlitAntiKarticle()
{
}   // ~SlitAntiKarticle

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
#ifndef SERVER_ONLY
        if (!GUIEngine::isNoGraphics())
        {
            m_waves.reset(new GlowMesh(4096));
            m_slits[0]  = Vec3(m_owner->getSmoothedXYZ()) + up * 0.35f;
            m_slits[1]  = getXYZ() + up * 0.35f;
            m_up        = up;
            m_wave_time = 0.0f;
        }
        RaceGUIBase* gui = World::getWorld()->getRaceGUI();
        if (gui && m_owner->getController()->isLocalPlayerController())
        {
            //I18N: Shown when the player went through both slits at once
            gui->addMessage(_("Superposition! You took both slits"), m_owner,
                2.0f, video::SColor(255, 120, 235, 255), true,
                /*big_font*/true);
        }
#endif
    }
    AntiKarticle::updateGraphics(dt);
#ifndef SERVER_ONLY
    updateWaves(dt);
#endif
}   // updateGraphics

#ifndef SERVER_ONLY
// ----------------------------------------------------------------------------
/** Rings run over the floor from both slits, like the waves of a double slit. The
 *  kart and its antikart stay connected by a wave, which fades. */
void SlitAntiKarticle::updateWaves(float dt)
{
    if (!m_waves)
        return;
    const float RINGS_TIME = 2.2f, LINK_TIME = 5.0f;
    m_wave_time += dt;
    if (m_wave_time > LINK_TIME || m_owner->isEliminated())
    {
        m_waves.reset();
        return;
    }
    const float flash = getFlashScale();
    // The colours of a kart and of its antikart
    const video::SColorf colors[2] = { video::SColorf(1.0f, 0.62f, 0.20f),
                                       video::SColorf(0.25f, 0.75f, 1.0f) };
    m_waves->begin();

    const Vec3 axis = (m_slits[1] - m_slits[0]).normalized();
    const Vec3 ahead = axis.cross(m_up).normalized();
    std::vector<GlowMesh::Point> ribbon;
    for (int slit = 0; slit < 2 && m_wave_time < RINGS_TIME; slit++)
    {
        for (int ring = 0; ring < 6; ring++)
        {
            const float age = m_wave_time - 0.16f * ring;
            if (age <= 0.0f)
                continue;
            const float radius = 1.0f + 20.0f * age;
            const float left = 1.0f - m_wave_time / RINGS_TIME;
            const int POINTS = 48;
            ribbon.clear();
            for (int i = 0; i <= POINTS; i++)
            {
                const float a = 2.0f * irr::core::PI * i / POINTS;
                const Vec3 p = m_slits[slit] +
                    (axis * std::cos(a) + ahead * std::sin(a)) * radius;
                ribbon.push_back({ p.toIrrVector(), 0.12f + 0.008f * radius,
                                   colors[slit] });
            }
            m_waves->addRibbon(ribbon, 0.55f * flash * left);
        }
    }

    // The wave between both
    const Vec3 from = Vec3(m_owner->getSmoothedXYZ()) + m_up * 0.7f;
    const Vec3 to   = getXYZ() + m_up * 0.7f;
    const Vec3 way  = to - from;
    const float length = way.length();
    const float left = 1.0f - m_wave_time / LINK_TIME;
    if (length > 1.0f && length < 150.0f)
    {
        const int POINTS = 90;
        for (int phase = 0; phase < 2; phase++)
        {
            ribbon.clear();
            for (int i = 0; i <= POINTS; i++)
            {
                const float f = (float)i / POINTS;
                // Fixed at both ends, and highest in the middle
                const float envelope = std::sin(irr::core::PI * f);
                const float wave = std::sin(f * length * 0.9f -
                    m_wave_time * 9.0f + phase * irr::core::PI);
                const Vec3 p = from + way * f +
                    m_up * (envelope * (0.9f + 0.7f * wave));
                ribbon.push_back({ p.toIrrVector(), 0.07f,
                    GlowMesh::mix(colors[0], colors[1], f) });
            }
            m_waves->addRibbon(ribbon, 0.8f * flash * left);
        }
        // The own kart must not hide the road
        const float size = 1.0f + 1.6f * std::exp(-3.0f * m_wave_time);
        m_waves->addFlare(from.toIrrVector(), 0.3f * size, colors[0],
            0.5f * flash * left, m_wave_time);
        m_waves->addFlare(to.toIrrVector(), size, colors[1],
            flash * left, -m_wave_time);
    }
    m_waves->end();
}   // updateWaves
#endif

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
