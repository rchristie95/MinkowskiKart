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

#include "items/photon.hpp"

#include "achievements/achievements_status.hpp"
#include "audio/sfx_manager.hpp"
#include "config/stk_config.hpp"
#include "io/xml_node.hpp"
#include "items/photon_wave.hpp"
#include "items/rubber_band.hpp"
#include "items/projectile_manager.hpp"
#include "graphics/central_settings.hpp"
#include "graphics/sp/sp_base.hpp"
#include "guiengine/engine.hpp"
#include "karts/abstract_kart.hpp"
#include "karts/controller/controller.hpp"
#include "karts/kart_properties.hpp"
#include "modes/world.hpp"
#include "network/network_string.hpp"
#include "physics/physical_object.hpp"
#include "physics/physics.hpp"
#include "physics/triangle_mesh.hpp"
#include "relativity/observer_snapshot.hpp"
#include "relativity/relativity_math.hpp"
#include "relativity/spacetime_field.hpp"
#include "tracks/drive_graph.hpp"
#include "tracks/drive_node.hpp"
#include "tracks/track.hpp"
#include "utils/constants.hpp"
#include "utils/string_utils.hpp"

#include <ISceneNode.h>

#include <algorithm>
#include <map>

namespace
{
    struct PhotonHit
    {
        float m_doppler;
        bool  m_flare;
    };
    /** The last hit of each kart, only used to draw it. */
    std::map<unsigned int, PhotonHit> g_last_hits;

    /** A photon that hits nothing is absorbed after this time (in seconds) or
     *  this distance. */
    const float MAX_TIME     = 12.0f;
    const float MAX_DISTANCE = 400.0f;
    /** Its height above the road. */
    const float HEIGHT = 0.85f;
    /** How long it is drawn with its tail, and when it waits at a kart. */
    const float TAIL_LENGTH = 14.0f;
    const float MIN_TAIL_LENGTH = 1.0f;
}   // namespace

// -----------------------------------------------------------------------------
Photon::Photon(AbstractKart *kart)
       : Flyable(kart, PowerupManager::POWERUP_PHOTON)
{
    m_has_locally_played_sound = false;
    m_moved_to_infinity = false;
    m_reverse_mode = false;
    m_rubber_band = NULL;
    m_target = NULL;
    m_sector = Graph::UNKNOWN_SECTOR;
    m_launch_doppler = 1.0f;
    m_own_distance = 0.0f;
    m_drawn_time = -1.0;
    m_is_seen_late = false;
}   // Photon

// ----------------------------------------------------------------------------
Photon::~Photon()
{
    if(m_rubber_band)
        delete m_rubber_band;
}   // ~Photon

// ----------------------------------------------------------------------------
void Photon::onFireFlyable()
{
    Flyable::onFireFlyable();
    m_has_locally_played_sound = false;
    m_moved_to_infinity = false;
    m_sector = Graph::UNKNOWN_SECTOR;

    setDoTerrainInfo(false);

    const float forward_offset =
        0.5f * m_owner->getKartLength() + 0.5f * m_extend.getZ();

    m_path.clear();
    m_own_distance = 0.0f;
    m_drawn_time = -1.0;
    m_is_seen_late = false;

    // if the kart is looking backwards, release from the back
    m_reverse_mode = m_owner->getControls().getLookBack();

    // Light has the same speed for everybody, so it doesn't matter how fast
    // the kart is
    m_speed = getLightSpeed(m_owner->getXYZ());
    m_target = NULL;

    btTransform transform = m_owner->getAlignedTransform();
    createPhysics(forward_offset, btVector3(0.0f, 0.0f, m_speed),
                  new btCylinderShape(0.5f * m_extend),
                  0.5f /* restitution */, btVector3(0.0f, 0.0f, 0.0f),
                  false /* rotates */, m_reverse_mode, &transform);

    const Vec3 direction = m_body->getWorldTransform().getBasis().getColumn(2);
    m_launch_doppler = getFrequencyForKart(m_owner, direction);

    //adjust height according to terrain
    setAdjustUpVelocity(false);

    // In reverse-fire mode we still want the wavy photon tail for visuals, but
    // the rubber band is used purely for display — its physics forces and
    // length-based snap are disabled inside RubberBand::update(). Battle mode
    // continues to suppress the band entirely.
    const bool create_rubber_band = !RaceManager::get()->isBattleMode();
    if (create_rubber_band && !m_rubber_band)
        m_rubber_band = new RubberBand(this, m_owner);
    else if (!create_rubber_band && m_rubber_band)
    {
        delete m_rubber_band;
        m_rubber_band = NULL;
    }

    if (m_rubber_band)
        m_rubber_band->reset();

    m_keep_alive = -1;
    m_moved_to_infinity = false;
}   // onFireFlyable

// ----------------------------------------------------------------------------
/** The speed of light at a place. */
float Photon::getLightSpeed(const Vec3& position)
{
    if (!Relativity::isEnabled())
        return 2.0f * m_st_speed[PowerupManager::POWERUP_PHOTON];
    return Spacetime::getLocalCLight(position,
        stk_config->ticks2Time(World::getWorld()->getTicksSinceStart()));
}   // getLightSpeed

// ----------------------------------------------------------------------------
/** How long a photon would take from one kart to another one, in seconds. As it
 *  is only as fast as light, this is long for a fast kart ahead. */
float Photon::getHitTime(const AbstractKart* from, const AbstractKart* to)
{
    Vec3 direction = to->getXYZ() - from->getXYZ();
    const float distance = direction.length();
    if (distance < 0.1f)
        return 0.0f;
    direction /= distance;
    const float closing = getLightSpeed(from->getXYZ()) -
        Vec3(to->getVelocity()).dot(direction);
    return closing > 0.1f ? distance / closing : 1000.0f;
}   // getHitTime

// ----------------------------------------------------------------------------
/** Turns the photon so that it follows the road, or meets a kart. It is always
 *  exactly as fast as light. */
void Photon::guide(float dt)
{
    m_speed = getLightSpeed(m_body->getWorldTransform().getOrigin());
    const AbstractKart* kart = guideAlongRoad(dt, HEIGHT, /*near*/0.0f,
                                              /*turn_radius*/2.5f, &m_sector);
    if (kart)
        m_target = kart;
}   // guide

// ----------------------------------------------------------------------------
void Photon::init(const XMLNode &node, scene::IMesh *plunger_model)
{
    Flyable::init(node, plunger_model, PowerupManager::POWERUP_PHOTON);
}   // init

// ----------------------------------------------------------------------------
void Photon::updateGraphics(float dt)
{
    Flyable::updateGraphics(dt);
#ifndef SERVER_ONLY
    if (GUIEngine::isNoGraphics())
        return;

    // Only the wave is drawn, not the model
    scene::ISceneNode *node = getNode();
    if (node)
        node->setVisible(false);

    if (!m_wave)
    {
        if (m_moved_to_infinity || hasHit())
            return;
        m_wave.reset(new PhotonWave());
    }

    const bool attached = m_rubber_band &&
        m_rubber_band->getAttachedState() != RubberBand::RB_TO_PHOTON;
    const AbstractKart *hit_kart =
        attached ? m_rubber_band->getHitKart() : NULL;
    if (m_moved_to_infinity && !attached)
        return;

    // Both ends are drawn where they are seen
    PhotonWave::State state;
    const core::vector3df height(0.0f, 0.35f, 0.0f);
    state.m_start = m_owner->getSmoothedXYZ().toIrrVector();
    SP::getSeenKart(m_owner->getNode(), &state.m_start);
    state.m_start += height;
    if (hit_kart)
    {
        state.m_end = hit_kart->getSmoothedXYZ().toIrrVector();
        SP::getSeenKart(hit_kart->getNode(), &state.m_end);
        state.m_end += height;
    }
    else if (attached)
        state.m_end = m_rubber_band->getHitPosition().toIrrVector();
    else if (getOwnImage(&state.m_start, &state.m_end))
    {
    }
    else if (!node || !SP::getSeenProjectile(node, &state.m_end))
    {
        // Its light did not arrive yet
        m_wave->hide();
        return;
    }
    else
    {
        // It is guided by the road, so its tail doesn't end at the owner
        const Vec3 direction =
            m_body->getWorldTransform().getBasis().getColumn(2);
        const float tail = std::min(TAIL_LENGTH,
            m_speed * stk_config->ticks2Time(m_ticks_since_thrown));
        state.m_start = state.m_end - Vec3(direction * tail).toIrrVector();
    }

    state.m_doppler = PhotonWave::getDoppler(m_owner,
        hit_kart ? hit_kart : m_target);
    const float c_light = Relativity::getCurrentCLight(m_owner);
    if (c_light > 0.0f)
        state.m_c_light = c_light;
    state.m_attached = attached;
    state.m_flare = m_reverse_mode;
    const float max_length =
        m_owner->getKartProperties()->getPhotonBandMaxLength();
    if (max_length > 0.0f)
        state.m_stretch = std::min(1.0f,
            (state.m_end - state.m_start).getLength() / max_length);
    m_wave->update(dt, state);
#endif
}   // updateGraphics

// ----------------------------------------------------------------------------
/** Finds where the photon is for the kart that fired it. By its own clock and
 *  its own measure of distances, light always moves away with the speed of
 *  light, also while the kart accelerates or brakes: a signal that is sent at t0
 *  and reflected back at t2 is by definition c (t2 - t0) / 2 away at the time
 *  (t0 + t2) / 2. If it were drawn where its light comes from, it would only
 *  have half of this speed, and almost stand still for a kart that brakes.
 *  This only changes the picture, not when and where it hits something.
 *  \param start, end The ends of the wave.
 *  \return False if it has to be drawn where it is seen. */
bool Photon::getOwnImage(core::vector3df* start, core::vector3df* end)
{
#ifndef SERVER_ONLY
    Relativity::ObserverVisualState view;
    if (m_is_seen_late || m_moved_to_infinity || !getNode() ||
        !SP::getOwnView(m_owner, &view))
        return false;

    const Vec3 position(getNode()->getPosition());
    const double now = SP::getDrawnWorldTime();
    const bool is_first = m_drawn_time < 0.0;
    const float dt = is_first ? 0.0f :
        (float)std::max(0.0, now - m_drawn_time);
    m_drawn_time = now;
    // It went through a wormhole
    if (!m_path.empty() && (position - m_path.back()).length() >
        5.0f + 3.0f * m_speed * dt)
    {
        m_is_seen_late = true;
        return false;
    }
    if (m_path.empty() || dt > 0.0f)
        m_path.push_back(position);

    // The shader shows a point this many times further away, because the
    // directions of light are different for a moving kart
    const Vec3 kart = m_owner->getSmoothedXYZ();
    auto getScale = [&](const Vec3& point)
    {
        const Vec3 way = point - kart;
        const float distance = way.length();
        return distance < 0.01f ? 1.0f : view.m_gamma *
            (1.0f + (float)view.m_beta_vector.dot(way) / distance);
    };
    auto getOwnDistance = [&](const Vec3& point)
    {
        return getScale(point) * (point - kart).length();
    };

    if (is_first)
        m_own_distance = getOwnDistance(position);
    else if (view.m_c_light > 1.1f * Relativity::getConfiguredNormalCLight())
    {
        // In a warp bubble light is faster, but the photon can be outside
        m_own_distance = std::max(m_own_distance, getOwnDistance(position));
    }
    else
        m_own_distance += view.m_c_light * dt / std::max(1.0f, view.m_gamma);

    Vec3 direction = m_body->getWorldTransform().getBasis().getColumn(2);
    Vec3 image = position;
    const float missing = m_own_distance - getOwnDistance(position);
    if (missing > 0.0f)
    {
        // It is where the photon will be soon
        image = position + direction *
            (missing / std::max(0.05f, getScale(position)));
        btVector3 wall;
        const Material* material = NULL;
        if (Track::getCurrentTrack()->getTriangleMesh().castRay(position,
            image, &wall, &material) && material)
            image = wall;
    }
    else
    {
        for (int i = (int)m_path.size() - 1; i > 0; i--)
        {
            const float near_distance = getOwnDistance(m_path[i - 1]);
            if (near_distance > m_own_distance && i > 1)
                continue;
            const float far_distance = getOwnDistance(m_path[i]);
            const float f = far_distance - near_distance > 0.001f ?
                (m_own_distance - near_distance) /
                (far_distance - near_distance) : 1.0f;
            const Vec3 step = m_path[i] - m_path[i - 1];
            image = m_path[i - 1] + step * std::max(0.0f, std::min(f, 1.0f));
            if (step.length2() > 0.0001f)
                direction = step.normalized();
            break;
        }
    }

    float tail = std::min(TAIL_LENGTH, (float)(image - kart).length());
    *end = image.toIrrVector();
    // At the image of its target it waits until the light of the hit arrives
    if (m_target && direction.dot(m_target->getXYZ() - position) > -1.0f)
    {
        core::vector3df seen = m_target->getSmoothedXYZ().toIrrVector();
        SP::getSeenKart(m_target->getNode(), &seen);
        const Vec3 way = Vec3(seen) - kart;
        const float too_far = (float)(image - kart).length() - way.length();
        if (too_far > 0.0f && way.length2() > 0.01f &&
            direction.dot(way) > 0.8f * way.length())
        {
            tail = std::max(MIN_TAIL_LENGTH, tail - too_far);
            *end = seen + core::vector3df(0.0f, 0.35f, 0.0f);
        }
    }
    *start = *end - Vec3(direction * tail).toIrrVector();
    return true;
#else
    return false;
#endif
}   // getOwnImage

// ----------------------------------------------------------------------------
/** Updates the plunger in each frame. If this function returns true, the
 *  object will be removed by the projectile manager.
 *  \param dt Time step size.
 *  \returns True of this object should be removed.
 */
bool Photon::updateAndDelete(int ticks)
{
    // In keep-alive mode, just update the rubber band
    if(m_keep_alive >= 0)
    {
        m_keep_alive -= ticks;
        if(m_keep_alive<=0)
        {
            setHasHit();
            return true;
        }
        if(m_rubber_band != NULL) m_rubber_band->update(ticks);
        return false;
    }

    // Else: update the flyable and rubber band
    bool ret = Flyable::updateAndDelete(ticks);
    if (!ret && m_has_server_state && !m_moved_to_infinity && !hasAnimation())
    {
        const float time = stk_config->ticks2Time(m_ticks_since_thrown);
        if (time > std::min(MAX_TIME, MAX_DISTANCE / m_speed))
        {
            Log::debug("Photon", "Absorbed after %.2f s.", time);
            m_keep_alive = 0;
            moveToInfinity(false/*set_moveable_trans*/);
            m_moved_to_infinity = true;
            return false;
        }
        guide(stk_config->ticks2Time(ticks));
    }
    if(m_rubber_band != NULL) m_rubber_band->update(ticks);

    return ret;

}   // updateAndDelete
// -----------------------------------------------------------------------------
/** Virtual function called when the plunger hits something.
 *  The plunger is special in that it is not deleted when hitting an object.
 *  Instead it stays around (though not as a graphical or physical object)
 *  till the rubber band expires.
 *  \param kart Pointer to the kart hit (NULL if not a kart).
 *  \param obj  Pointer to PhysicalObject object if hit (NULL otherwise).
 *  \returns True if there was actually a hit (i.e. not owner, and target is
 *           not immune), false otherwise.
 */
bool Photon::hit(AbstractKart *kart, PhysicalObject *obj)
{
    if (isOwnerImmunity(kart) || m_moved_to_infinity || !m_has_server_state)
        return false;
    Log::debug("Photon", "Hit %s after %.2f s, Doppler %.2f, "
        "%.1f from the owner, %s.", kart ? "a kart" : obj ? "an object" :
        "the track", stk_config->ticks2Time(m_ticks_since_thrown),
        kart ? getHitDoppler(kart) : 1.0f,
        Vec3(getXYZ() - m_owner->getXYZ()).length(),
        m_reverse_mode ? "backwards" : "forwards");

    // A teammate absorbs the photon without being blinded or pulled back.
    World *world = World::getWorld();
    if (kart && world->hasTeam() &&
        world->getKartTeam(kart->getWorldKartId()) ==
        world->getKartTeam(m_owner->getWorldKartId()))
    {
        m_keep_alive = 0;
        moveToInfinity(false/*set_moveable_trans*/);
        m_moved_to_infinity = true;
        return false;
    }

    if (kart && !kart->isShielded())
        countForAchievements(AchievementsStatus::PHOTON_HIT, kart);

    // pulling back makes no sense in battle mode, since this mode is not a race.
    // so in battle mode, always hide view
    if( m_reverse_mode || RaceManager::get()->isBattleMode() )
    {
        if(kart)
        {
            rememberHit(kart);
            kart->blockViewWithPhoton(getHitStrength(kart));
            if (kart->getController()->isLocalPlayerController() &&
                !m_has_locally_played_sound)
            {
                m_has_locally_played_sound = true;
                SFXManager::get()->quickSound("plunger");
            }
        }

        m_keep_alive = 0;
        // Previously removeBody will break rewind
        moveToInfinity(false/*set_moveable_trans*/);
        m_moved_to_infinity = true;
    }
    else
    {
        // The other end of the band feels it when the light has arrived
        const KartProperties* kp = m_owner->getKartProperties();
        m_keep_alive = (int16_t)stk_config->time2Ticks(
            kp->getPhotonBandDuration() +
            kp->getPhotonBandMaxLength() / getLightSpeed(m_owner->getXYZ()));
        if(kart)
        {
            rememberHit(kart);
            kart->blockViewWithPhoton(getHitStrength(kart));
            m_rubber_band->hit(kart);
        }
        else if(obj)
        {
            Vec3 pos(obj->getBody()->getWorldTransform().getOrigin());
            m_rubber_band->hit(NULL, &pos);
        }
        else
        {
            m_rubber_band->hit(NULL, &(getXYZ()));
        }
        // Previously removeBody will break rewind
        moveToInfinity(false/*set_moveable_trans*/);
        m_moved_to_infinity = true;
    }

    // Rubber band attached.
    return false;
}   // hit

// -----------------------------------------------------------------------------
/** Called when the plunger hits the track. In this case, notify the rubber
 *  band, and remove the plunger (but keep it alive).
 */
void Photon::hitTrack()
{
    if (m_moved_to_infinity || !m_has_server_state)
        return;
    hit(NULL, NULL);
}   // hitTrack

// ----------------------------------------------------------------------------
BareNetworkString* Photon::saveState(std::vector<std::string>* ru)
{
    BareNetworkString* buffer = Flyable::saveState(ru);
    if (!buffer)
        return NULL;

    buffer->addUInt16(m_keep_alive);
    if (m_rubber_band)
        buffer->addUInt8(m_rubber_band->get8BitState());
    else
        buffer->addUInt8(255);
    return buffer;
}   // saveState

// ----------------------------------------------------------------------------
void Photon::restoreState(BareNetworkString *buffer, int count)
{
    Flyable::restoreState(buffer, count);
    m_keep_alive = buffer->getUInt16();
    // Restore position base on m_keep_alive in Photon::hit
    if (m_keep_alive == -1)
        m_moved_to_infinity = false;
    else
    {
        moveToInfinity(false/*set_moveable_trans*/);
        m_moved_to_infinity = true;
    }

    uint8_t bit_state = buffer->getUInt8();
    if (bit_state == 255 && m_rubber_band)
    {
        delete m_rubber_band;
        m_rubber_band = NULL;
        if (!m_reverse_mode)
            m_reverse_mode = true;
    }
    else if (bit_state != 255 && !m_rubber_band)
    {
        m_rubber_band = new RubberBand(this, m_owner);
        if (m_reverse_mode)
            m_reverse_mode = false;
    }
    if (bit_state != 255)
        m_rubber_band->set8BitState(bit_state);
}   // restoreState

// ----------------------------------------------------------------------------
void Photon::onDeleteFlyable()
{
    Flyable::onDeleteFlyable();
    m_wave.reset();
}   // onDeleteFlyable

// ----------------------------------------------------------------------------
/** Hands the wave over to an effect that breaks it up into sparks. */
HitEffect* Photon::getHitEffect() const
{
    if (!m_wave)
        return NULL;
    return new PhotonSparks(std::move(m_wave));
}   // getHitEffect

// ----------------------------------------------------------------------------
/** The frequency of the photon for a kart, divided by the one for the track. */
float Photon::getFrequencyForKart(const AbstractKart *kart,
                                  const Vec3& direction)
{
    if (!Relativity::isEnabled())
        return 1.0f;
    const Vec3 position = kart->getXYZ();
    const float c_light = getLightSpeed(position);
    const btVector3 velocity =
        kart->getVelocity() - Spacetime::getCarrierVelocity(position,
            stk_config->ticks2Time(World::getWorld()->getTicksSinceStart()));
    // Where light is slower, clocks are slower too, so they count more waves
    return Spacetime::getFrequency(velocity / c_light, direction) *
        Relativity::getConfiguredNormalCLight() / c_light;
}   // getFrequencyForKart

// ----------------------------------------------------------------------------
/** How the frequency changed from the kart that fired to the one that is hit.
 *  Both the shot and the hit are the same events for all observers, and so is
 *  this factor, which is the energy of the photon for the kart. */
float Photon::getHitDoppler(const AbstractKart *kart) const
{
    if (!Relativity::isEnabled())
        return 1.0f;
    // The collision has already changed the velocity
    const Vec3 direction = m_body->getWorldTransform().getBasis().getColumn(2);
    const float doppler =
        getFrequencyForKart(kart, direction) / m_launch_doppler;
    return std::max(0.125f, std::min(doppler, 8.0f));
}   // getHitDoppler

// ----------------------------------------------------------------------------
/** A blueshifted photon has more energy, and dazzles longer. */
float Photon::getHitStrength(const AbstractKart *kart) const
{
    return getHitStrength(getHitDoppler(kart));
}   // getHitStrength

// ----------------------------------------------------------------------------
float Photon::getHitStrength(float doppler)
{
    return std::max(0.5f, std::min(doppler, 2.0f));
}   // getHitStrength

// ----------------------------------------------------------------------------
/** Stores how a kart was hit. While its view is still blocked by an earlier
 *  photon another one has no effect.
 */
void Photon::rememberHit(const AbstractKart *kart)
{
    // The world of a server inside the game runs in another thread
    if (GUIEngine::isNoGraphics() || kart->getBlockedByPhotonTicks() > 0)
        return;
    PhotonHit& hit = g_last_hits[kart->getWorldKartId()];
    hit.m_doppler = getHitDoppler(kart);
    hit.m_flare = m_reverse_mode;
}   // rememberHit

// ----------------------------------------------------------------------------
void Photon::getLastHit(const AbstractKart *kart, float *doppler, bool *flare)
{
    auto it = g_last_hits.find(kart->getWorldKartId());
    *doppler = it != g_last_hits.end() ? it->second.m_doppler : 1.0f;
    *flare = it != g_last_hits.end() && it->second.m_flare;
}   // getLastHit

// ----------------------------------------------------------------------------
/** How long ago a kart whose view is still blocked was hit, in seconds. The
 *  duration depends on the Doppler effect of the hit. */
float Photon::getTimeSinceHit(const AbstractKart *kart)
{
    float doppler = 1.0f;
    bool flare = false;
    if (!GUIEngine::isNoGraphics())
        getLastHit(kart, &doppler, &flare);
    return std::max(0.0f, getHitStrength(doppler) *
        kart->getKartProperties()->getPhotonInFaceTime() -
        stk_config->ticks2Time(kart->getBlockedByPhotonTicks()));
}   // getTimeSinceHit
