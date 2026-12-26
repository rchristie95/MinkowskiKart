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
    /** The road guides it to karts that are closer than this. Without a road it
     *  is guided from further away. */
    const float GUIDE_DISTANCE       = 12.0f;
    const float GUIDE_DISTANCE_ARENA = 30.0f;
    /** Its height above the road, and how far ahead it looks for slopes. */
    const float HEIGHT     = 0.85f;
    const float LOOK_AHEAD = 2.5f;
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
/** The velocity of the space at a place, if it is in a warp bubble. */
static btVector3 getSpaceVelocity(const Vec3& position)
{
    return Spacetime::getCarrierVelocity(position,
        stk_config->ticks2Time(World::getWorld()->getTicksSinceStart()));
}   // getSpaceVelocity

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
/** Finds the closest kart in front of the photon that it can hit. */
const AbstractKart* Photon::findKartAhead(const Vec3& position,
                                          const Vec3& direction,
                                          float max_distance) const
{
    World* world = World::getWorld();
    const AbstractKart* closest = NULL;
    for (unsigned int i = 0; i < world->getNumKarts(); i++)
    {
        const AbstractKart* kart = world->getKart(i);
        if (kart == m_owner || kart->isEliminated() || kart->isInvulnerable() ||
            kart->isGhostKart() || kart->getKartAnimation())
            continue;
        if (world->hasTeam() && world->getKartTeam(kart->getWorldKartId()) ==
            world->getKartTeam(m_owner->getWorldKartId()))
            continue;
        const Vec3 delta = kart->getXYZ() - position;
        const float distance = delta.length();
        if (distance >= max_distance ||
            delta.dot(direction) < 0.6f * distance)
            continue;
        max_distance = distance;
        closest = kart;
    }
    return closest;
}   // findKartAhead

// ----------------------------------------------------------------------------
/** Finds a point of the road in front of the photon, at the same side of the
 *  road. In a bend the light is guided, as in an optical fibre.
 *  \return False if there is no road. */
bool Photon::getRoadAhead(const Vec3& position, const Vec3& direction,
                          float distance, Vec3* ahead)
{
    const DriveGraph* graph = DriveGraph::get();
    if (!graph)
        return false;
    const int last_sector = m_sector;
    graph->findRoadSector(position, &m_sector);
    if (m_sector == Graph::UNKNOWN_SECTOR)
        m_sector = graph->findOutOfRoadSector(position, last_sector);
    if (m_sector == Graph::UNKNOWN_SECTOR)
        return false;

    const DriveNode* node = graph->getNode(m_sector);
    Vec3 along = node->getUpperCenter() - node->getLowerCenter();
    if (along.length2() < 0.0001f)
        return false;
    along.normalize();
    const bool backwards = along.dot(direction) < 0.0f;
    const Vec3 side = Vec3(along.cross(node->getNormal())).normalized();
    const Vec3 offset = position - node->getLowerCenter();
    const float max_side = 0.35f * node->getPathWidth();
    const float at_side = std::max(-max_side,
        std::min(offset.dot(side), max_side));

    // Go along the middle of the road
    float in_node = offset.dot(along);
    if (backwards)
        in_node = node->getNodeLength() - in_node;
    distance += std::max(0.0f, std::min(in_node, node->getNodeLength()));
    int sector = m_sector;
    for (int i = 0; i < 100 && distance > node->getNodeLength(); i++)
    {
        const unsigned int count = backwards ?
            node->getNumberOfPredecessors() : node->getNumberOfSuccessors();
        if (count == 0)
            break;
        // At a junction it goes straight on
        const Vec3 previous = Vec3(node->getUpperCenter() -
            node->getLowerCenter()).normalized();
        int best = -1;
        float best_angle = -2.0f;
        for (unsigned int j = 0; j < count; j++)
        {
            const int next = backwards ? node->getPredecessor(j) :
                                         node->getSuccessor(j);
            const DriveNode* n = graph->getNode(next);
            const float angle = Vec3(n->getUpperCenter() -
                n->getLowerCenter()).normalized().dot(previous);
            if (angle > best_angle)
            {
                best_angle = angle;
                best = next;
            }
        }
        distance -= node->getNodeLength();
        sector = best;
        node = graph->getNode(sector);
    }
    const float length = std::max(node->getNodeLength(), 0.001f);
    float f = std::min(distance / length, 1.0f);
    if (backwards)
        f = 1.0f - f;
    along = Vec3(node->getUpperCenter() - node->getLowerCenter()) / length;
    const float width = 0.35f * node->getPathWidth();
    const Vec3 new_side = Vec3(along.cross(node->getNormal())).normalized();
    *ahead = node->getLowerCenter() + along * (f * length) +
        new_side * std::max(-width, std::min(at_side, width)) +
        node->getNormal() * HEIGHT;
    return true;
}   // getRoadAhead

// ----------------------------------------------------------------------------
/** Turns the photon so that it follows the road, or meets a kart. It is always
 *  exactly as fast as light. Only its transform is used, which is saved for a
 *  rewind.
 *  \param dt Time step size. */
void Photon::guide(float dt)
{
    btTransform transform = m_body->getWorldTransform();
    const Vec3 position = transform.getOrigin();
    Vec3 up = transform.getBasis().getColumn(1);
    Vec3 direction = transform.getBasis().getColumn(2);
    m_speed = getLightSpeed(position);

    // The road below, and a bit ahead, where a slope can begin or end
    const TriangleMesh& mesh = Track::getCurrentTrack()->getTriangleMesh();
    TerrainInfo::update(position + up * 0.7f, -up);
    const float height = (position - Vec3(getHitPoint())).dot(up);
    const bool near_road = getMaterial() && height < 3.0f;
    float climb = 0.0f;
    if (near_road)
    {
        Vec3 normal = getNormal();
        if (normal.dot(up) < 0.0f)
            normal = -normal;
        climb = (HEIGHT - height) / LOOK_AHEAD;
        const Vec3 from = position + direction * LOOK_AHEAD + up * 1.5f;
        btVector3 hit;
        const Material* material = NULL;
        btVector3 next_normal;
        if (mesh.castRay(from, from - up * 5.0f, &hit, &material, &next_normal))
        {
            if (next_normal.dot(up) < 0.0f)
                next_normal = -next_normal;
            // Not a wall
            if (next_normal.dot(up) > 0.4f)
            {
                normal += Vec3(next_normal);
                normal.normalize();
                climb = std::max(climb, (float)(hit + next_normal * HEIGHT -
                    position - direction * LOOK_AHEAD).dot(up) / LOOK_AHEAD);
            }
        }
        if (normal.dot(up) > 0.4f)
        {
            up = Vec3(up + normal *
                std::min(1.0f, 1.5f * m_speed * dt)).normalized();
        }
    }

    const bool has_road = DriveGraph::get() != NULL;
    const AbstractKart* kart = findKartAhead(position, direction,
        has_road ? GUIDE_DISTANCE : GUIDE_DISTANCE_ARENA);
    btVector3 wall;
    const Material* wall_material = NULL;
    // Behind a corner the road leads there
    if (kart && mesh.castRay(position + up * 0.3f, kart->getXYZ() + up * 0.6f,
                             &wall, &wall_material))
        kart = NULL;
    if (kart)
        m_target = kart;
    Vec3 wanted = direction;
    Vec3 ahead;
    if (kart)
    {
        // Where it will be when the light arrives
        const Vec3 delta = kart->getXYZ() - position;
        const float closing = std::max(0.2f * m_speed,
            m_speed - Vec3(kart->getVelocity()).dot(direction));
        const float time = std::min(delta.length() / closing, 0.5f);
        wanted = delta + kart->getVelocity() * time;
    }
    else if (getRoadAhead(position, direction,
                          std::max(5.0f, std::min(0.3f * m_speed, 15.0f)),
                          &ahead))
        wanted = ahead - position;

    if (near_road)
    {
        // It keeps its height above the road
        wanted -= up * wanted.dot(up);
        if (wanted.length2() > 0.0001f)
            wanted.normalize();
        wanted += up * std::max(-0.4f, std::min(climb, 1.0f));
    }
    if (wanted.length2() > 0.0001f)
    {
        wanted.normalize();
        // It can turn within a circle of about 2.5 units
        const float max_change = std::min(1.0f, m_speed * dt / 2.5f);
        const Vec3 change = wanted - direction;
        const float amount = change.length();
        direction += change * (amount > max_change ? max_change / amount : 1.0f);
        direction.normalize();
    }
    // A warp bubble carries the light in it along
    const btVector3 velocity = direction * m_speed + getSpaceVelocity(position);
    m_body->setLinearVelocity(velocity);
    m_body->setInterpolationLinearVelocity(velocity);

    const Vec3 side = Vec3(up.cross(direction)).normalized();
    up = direction.cross(side);
    transform.setBasis(btMatrix3x3(
        side.getX(), up.getX(), direction.getX(),
        side.getY(), up.getY(), direction.getY(),
        side.getZ(), up.getZ(), direction.getZ()));
    m_body->setCenterOfMassTransform(transform);
    m_body->setInterpolationWorldTransform(transform);
    setTrans(transform);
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
        const float tail = std::min(14.0f,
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
        kart->getVelocity() - getSpaceVelocity(position);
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
    return std::max(0.5f, std::min(getHitDoppler(kart), 2.0f));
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
