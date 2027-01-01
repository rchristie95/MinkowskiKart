//
//  MinkowskiKart - a fun racing game with go-kart
//  Copyright (C) 2011-2015 Joerg Henrichs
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

#include "items/wormhole.hpp"

#include "achievements/achievements_status.hpp"
#include "audio/sfx_base.hpp"
#include "audio/sfx_manager.hpp"
#include "config/player_manager.hpp"
#include "config/stk_config.hpp"
#include "graphics/camera/camera.hpp"
#include "graphics/irr_driver.hpp"
#include "graphics/sp/sp_base.hpp"
#include "graphics/sp/sp_mesh_node.hpp"
#include "guiengine/engine.hpp"
#include "io/file_manager.hpp"
#include "io/xml_node.hpp"
#include "karts/abstract_kart.hpp"
#include "karts/controller/controller.hpp"
#include "modes/linear_world.hpp"
#include "modes/world.hpp"
#include "network/network_string.hpp"
#include "physics/triangle_mesh.hpp"
#include "physics/btKart.hpp"
#include "tracks/arena_graph.hpp"
#include "tracks/arena_node.hpp"
#include "tracks/drive_graph.hpp"
#include "tracks/check_manager.hpp"
#include "tracks/check_line.hpp"
#include "tracks/track_sector.hpp"
#include "tracks/drive_node.hpp"
#include "tracks/graph.hpp"
#include "tracks/track.hpp"
#include "utils/string_utils.hpp"
#include "utils/log.hpp"
#include "utils/test_env.hpp"

#ifndef SERVER_ONLY
#include <ICameraSceneNode.h>
#include <ISceneNode.h>
#include <ISceneManager.h>
#include <IVideoDriver.h>
#endif

#include <algorithm>
#include <cmath>
#include <memory>
#include <sstream>

namespace
{
/** Preferred driving distance between the two mouths in an arena. */
const float ARENA_EXIT_DISTANCE = 60.0f;
/** Mouths closer than this would not be a useful shortcut. */
const float ARENA_MIN_MOUTH_DISTANCE = 15.0f;

// ----------------------------------------------------------------------------
/** Returns the arena node with its centre closest to a position. */
int findClosestArenaNode(const ArenaGraph *graph, const btVector3 &position)
{
    int closest = Graph::UNKNOWN_SECTOR;
    float min_dist_2 = 0.0f;
    for (unsigned int i = 0; i < graph->getNumNodes(); i++)
    {
        const float dist_2 =
            (float)(graph->getNode(i)->getCenter() - position).length2();
        if (closest == Graph::UNKNOWN_SECTOR || dist_2 < min_dist_2)
        {
            closest = (int)i;
            min_dist_2 = dist_2;
        }
    }
    return closest;
}   // findClosestArenaNode

// ----------------------------------------------------------------------------
/** Finds a direction in which a kart leaving the given node has room to
 *  drive: the longest way that is about as short as the straight line, up to
 *  a reasonable distance. */
btVector3 findOpenArenaDirection(const ArenaGraph *graph, int from,
                                 const btVector3 &fallback)
{
    const btVector3 origin = graph->getNode(from)->getCenter();
    btVector3 best = fallback;
    float best_distance = 0.0f;
    for (unsigned int i = 0; i < graph->getNumNodes(); i++)
    {
        const float driving = graph->getDistance(from, (int)i);
        if ((int)i == from || driving > 40.0f)
            continue;
        const btVector3 delta = graph->getNode(i)->getCenter() - origin;
        const float straight = (float)delta.length();
        if (straight > best_distance && driving <= straight * 1.1f)
        {
            best = delta;
            best_distance = straight;
        }
    }
    return best;
}   // findOpenArenaDirection
}   // namespace

float Wormhole::m_st_entry_distance = 20.0f;
float Wormhole::m_st_exit_distance = 100.0f;
float Wormhole::m_st_lifetime = 20.0f;
float Wormhole::m_st_reentry_cooldown = 0.5f;
float Wormhole::m_st_trigger_radius = 3.5f;
float Wormhole::m_st_visual_radius = 3.0f;

// ----------------------------------------------------------------------------
Wormhole::Wormhole(AbstractKart *kart)
    : Flyable(kart, PowerupManager::POWERUP_WORMHOLE, 0.0f /* mass */),
      m_expiry_ticks(0),
      m_reentry_cooldown_ticks(0),
      m_have_endpoints(false)
#ifndef SERVER_ONLY
    , m_spawn_sfx(nullptr)
    , m_teleport_sfx(nullptr)
    , m_has_played_spawn_sfx(false)
#endif
{
    m_endpoint_transforms[0].setIdentity();
    m_endpoint_transforms[1].setIdentity();

#ifndef SERVER_ONLY
    m_spawn_sfx = SFXManager::get()->createSoundSource("portal");
    m_teleport_sfx = SFXManager::get()->createSoundSource("portal");
    fixSFXSplitscreen(m_spawn_sfx);
    fixSFXSplitscreen(m_teleport_sfx);
#endif
}   // Wormhole

// ----------------------------------------------------------------------------
Wormhole::~Wormhole()
{
#ifndef SERVER_ONLY
    destroyVisuals();
    if (m_spawn_sfx)
        m_spawn_sfx->deleteSFX();
    if (m_teleport_sfx)
        m_teleport_sfx->deleteSFX();
#endif

    // This is only a supplemental post effect. The live wormhole instance
    // that updates last will republish its location on the next frame.
#ifndef SERVER_ONLY
    if (!GUIEngine::isNoGraphics())
    {
        SP::sp_wormhole_active = false;
        SP::sp_wormhole_radius = 0.0f;
    }
#endif
}   // ~Wormhole

// ----------------------------------------------------------------------------
btQuaternion Wormhole::buildOrientation(const btVector3 &forward,
                                        const btVector3 &up)
{
    btVector3 f = forward.length2() > 0.0001f ? forward.normalized()
                                              : btVector3(0.0f, 0.0f, 1.0f);
    btVector3 u = up.length2() > 0.0001f ? up.normalized()
                                         : btVector3(0.0f, 1.0f, 0.0f);
    btVector3 r = u.cross(f);
    if (r.length2() < 0.0001f)
        r = btVector3(1.0f, 0.0f, 0.0f);
    r.normalize();
    u = f.cross(r).normalized();

    btMatrix3x3 basis(r.getX(), u.getX(), f.getX(),
                      r.getY(), u.getY(), f.getY(),
                      r.getZ(), u.getZ(), f.getZ());
    btQuaternion q;
    basis.getRotation(q);
    return q;
}   // buildOrientation

// ----------------------------------------------------------------------------
btVector3 Wormhole::getForward(const btTransform &transform)
{
    return transform.getBasis().getColumn(2).normalized();
}   // getForward

// ----------------------------------------------------------------------------
btVector3 Wormhole::getUp(const btTransform &transform)
{
    return transform.getBasis().getColumn(1).normalized();
}   // getUp

// ----------------------------------------------------------------------------
btVector3 Wormhole::transformVectorBetween(const btTransform &src,
                                           const btTransform &dst,
                                           const btVector3 &world_vector)
{
    const btVector3 local = src.getBasis().transpose() * world_vector;
    return dst.getBasis() * local;
}   // transformVectorBetween

// ----------------------------------------------------------------------------
btTransform Wormhole::offsetAlongForward(const btTransform &transform,
                                         float distance)
{
    btTransform result = transform;
    result.setOrigin(transform.getOrigin() + getForward(transform) * distance);
    return result;
}   // offsetAlongForward

// ----------------------------------------------------------------------------
void Wormhole::ensureCooldownCapacity()
{
    World *world = World::getWorld();
    if (!world)
        return;
    m_kart_cooldowns.resize(world->getNumKarts(), 0);
}   // ensureCooldownCapacity

// ----------------------------------------------------------------------------
btVector3 Wormhole::projectToTrack(const btVector3 &position,
                                   const btVector3 &fallback_up) const
{
    const TriangleMesh &tm = Track::getCurrentTrack()->getTriangleMesh();
    Vec3 hit_point;
    const Material *material = nullptr;
    const btVector3 up = fallback_up.length2() > 0.0001f
        ? fallback_up.normalized() : btVector3(0.0f, 1.0f, 0.0f);
    // First only near the place: there can be a bridge above it
    const float height = getHeight(position, up);
    if (height < m_st_trigger_radius * 3.0f)
        return position - up * height;
    const Vec3 from(position + up * 60.0f);
    const Vec3 to(position - up * 120.0f);
    tm.castRay(from, to, &hit_point, &material);
    return material ? btVector3(hit_point) : position;
}   // projectToTrack

// ----------------------------------------------------------------------------
btTransform Wormhole::buildEntryTransform() const
{
    const btTransform owner = m_owner->getTrans();
    const btVector3 forward = getForward(owner);
    const btVector3 up = getUp(owner);

    btTransform entry;
    entry.setIdentity();
    btVector3 entry_position = m_owner->getXYZ() + forward * m_st_entry_distance;
    entry_position = projectToTrack(entry_position, up)
                   + up * (m_st_visual_radius * 0.12f);
    entry.setOrigin(entry_position);
    entry.setRotation(buildOrientation(forward, up));
    return entry;
}   // buildEntryTransform

// ----------------------------------------------------------------------------
btTransform Wormhole::buildFallbackExitTransform() const
{
    const btTransform owner = m_owner->getTrans();
    const btVector3 forward = getForward(owner);
    const btVector3 up = getUp(owner);

    btTransform exit;
    exit.setIdentity();
    btVector3 exit_position = m_owner->getXYZ() + forward * m_st_exit_distance;
    exit_position = projectToTrack(exit_position, up)
                  + up * (m_st_visual_radius * 0.12f);
    exit.setOrigin(exit_position);
    exit.setRotation(buildOrientation(forward, up));
    return exit;
}   // buildFallbackExitTransform

// ----------------------------------------------------------------------------
bool Wormhole::sampleTrackPlacement(float distance_ahead,
                                    btTransform *out_transform) const
{
    LinearWorld *world = dynamic_cast<LinearWorld*>(World::getWorld());
    DriveGraph *graph = DriveGraph::get();
    if (!world || !graph)
        return false;

    const int sector = world->getSectorForKart(m_owner);
    if (sector == Graph::UNKNOWN_SECTOR || sector < 0)
        return false;

    const DriveNode *node = graph->getNode(sector);
    if (!node || node->getNumberOfSuccessors() == 0)
        return false;

    btVector3 current = m_owner->getXYZ();
    btVector3 up = node->getNormal();
    unsigned int successor = node->getSuccessor(0);
    btVector3 next = graph->getNode(successor)->getCenter();
    btVector3 segment = next - current;
    if (segment.length2() < 0.0001f)
    {
        current = node->getCenter();
        segment = next - current;
    }

    btVector3 forward = segment.length2() > 0.0001f &&
        fabsf((float)segment.getY()) < 200.0f
        ? segment.normalized() : getForward(m_owner->getTrans());
    float remaining = distance_ahead;

    for (int guard = 0; guard < 512; guard++)
    {
        // There is no road between the places that a wormhole of the track connects
        const bool is_gap = fabsf((float)segment.getY()) > 200.0f;
        const float segment_length = is_gap ? 0.0f : (float)segment.length();
        if (segment_length < 0.0001f && !is_gap)
            break;

        if (segment_length >= remaining)
        {
            btVector3 position = current + forward * remaining;
            position = projectToTrack(position, up)
                     + up * (m_st_visual_radius * 0.12f);
            out_transform->setIdentity();
            out_transform->setOrigin(position);
            out_transform->setRotation(buildOrientation(forward, up));
            return true;
        }

        remaining -= segment_length;
        current = next;
        node = graph->getNode(successor);
        if (!node || node->getNumberOfSuccessors() == 0)
            break;

        up = node->getNormal();
        successor = node->getSuccessor(0);
        next = graph->getNode(successor)->getCenter();
        segment = next - current;
        if (segment.length2() > 0.0001f && fabsf((float)segment.getY()) < 200.0f)
            forward = segment.normalized();
    }

    return false;
}   // sampleTrackPlacement

// ----------------------------------------------------------------------------
/** Places both mouths in an arena. There is no driveline to follow there, and
 *  a fixed distance ahead can be outside of the walls, so nodes of the
 *  navigation mesh are used. All distances are taken from the mesh, which
 *  keeps the result identical on all computers in a network game.
 *  \return False if this is not an arena, or no suitable nodes exist.
 */
bool Wormhole::sampleArenaPlacement(btTransform *out_entry,
                                    btTransform *out_exit) const
{
    const ArenaGraph *graph = ArenaGraph::get();
    if (!graph || graph->getNumNodes() < 2)
        return false;

    const btVector3 owner_position = m_owner->getXYZ();
    const btVector3 owner_forward = getForward(m_owner->getTrans());
    const int owner_node = findClosestArenaNode(graph, owner_position);
    const btVector3 wanted_entry =
        owner_position + owner_forward * m_st_entry_distance;

    // Entry: closest reachable node to the usual place ahead of the kart,
    // but never on top of the kart that fired.
    const float unreachable = 9999.0f;
    const float min_owner_distance = m_st_trigger_radius * 2.0f;
    int entry = Graph::UNKNOWN_SECTOR;
    float best_score = 0.0f;
    for (unsigned int i = 0; i < graph->getNumNodes(); i++)
    {
        const btVector3 center = graph->getNode(i)->getCenter();
        if (graph->getDistance(owner_node, (int)i) >= unreachable ||
            (center - owner_position).length() < min_owner_distance)
            continue;
        const float score = (float)(center - wanted_entry).length();
        if (entry == Graph::UNKNOWN_SECTOR || score < best_score)
        {
            entry = (int)i;
            best_score = score;
        }
    }
    if (entry == Graph::UNKNOWN_SECTOR)
        return false;

    // Exit: about ARENA_EXIT_DISTANCE away (or as far as a small arena
    // allows), and preferably not right next to a wall.
    const btVector3 entry_center = graph->getNode(entry)->getCenter();
    int exit = Graph::UNKNOWN_SECTOR;
    for (unsigned int i = 0; i < graph->getNumNodes(); i++)
    {
        const float driving = graph->getDistance(entry, (int)i);
        const btVector3 center = graph->getNode(i)->getCenter();
        if (driving >= unreachable ||
            (center - entry_center).length() < ARENA_MIN_MOUTH_DISTANCE ||
            (center - owner_position).length() < min_owner_distance)
            continue;
        const float score = fabsf(driving - ARENA_EXIT_DISTANCE)
                          + (graph->getNode(i)->isNearEdge() ? 10.0f : 0.0f);
        if (exit == Graph::UNKNOWN_SECTOR || score < best_score)
        {
            exit = (int)i;
            best_score = score;
        }
    }
    if (exit == Graph::UNKNOWN_SECTOR)
        return false;

    // The center of a node can be far off the path of the kart. Use the place
    // straight ahead if it is part of the arena.
    btVector3 entry_position = entry_center;
    int wanted_node = Graph::UNKNOWN_SECTOR;
    graph->findRoadSector(Vec3(wanted_entry), &wanted_node);
    if (wanted_node != Graph::UNKNOWN_SECTOR &&
        graph->getDistance(owner_node, wanted_node) < unreachable)
    {
        const btVector3 up = graph->getNode(wanted_node)->getNormal();
        const btVector3 center = graph->getNode(wanted_node)->getCenter();
        entry_position = wanted_entry - up * (wanted_entry - center).dot(up);
        entry = wanted_node;
    }

    const int nodes[2] = { entry, exit };
    const btVector3 positions[2] =
        { entry_position, graph->getNode(exit)->getCenter() };
    const btVector3 forwards[2] =
    {
        entry_position - owner_position,
        findOpenArenaDirection(graph, exit, owner_forward)
    };
    btTransform *transforms[2] = { out_entry, out_exit };
    for (int i = 0; i < 2; i++)
    {
        const btVector3 up = graph->getNode(nodes[i])->getNormal();
        // Keep the forward direction in the plane of the ground
        const btVector3 forward = forwards[i] - up * forwards[i].dot(up);
        transforms[i]->setIdentity();
        transforms[i]->setOrigin(positions[i]
                               + up * (m_st_visual_radius * 0.12f));
        transforms[i]->setRotation(buildOrientation(forward, up));
    }
    return true;
}   // sampleArenaPlacement

// ----------------------------------------------------------------------------
void Wormhole::alignBodyToEndpoints()
{
    btTransform midpoint = m_endpoint_transforms[0];
    midpoint.setOrigin((m_endpoint_transforms[0].getOrigin()
                      + m_endpoint_transforms[1].getOrigin()) * 0.5f);
    getBody()->setCenterOfMassTransform(midpoint);
    getBody()->proceedToTransform(midpoint);
    setTrans(midpoint);
}   // alignBodyToEndpoints

// ----------------------------------------------------------------------------
void Wormhole::updateLensingAnchor() const
{
#ifndef SERVER_ONLY
    // The server of a hosted game is a thread of the same program, and must
    // not use the cameras or the lens of the player
    if (GUIEngine::isNoGraphics())
        return;

    if (!m_have_endpoints)
    {
        SP::sp_wormhole_active = false;
        SP::sp_wormhole_radius = 0.0f;
        return;
    }

    // It opens when its light arrives
    const double opened = stk_config->ticks2Time(
        World::getWorld()->getTicksSinceStart() - (int)m_ticks_since_thrown);

    // Pick whichever endpoint is closer to the active camera so the
    // Interstellar-style lens sits on the mouth the player is actually
    // looking at. Falls back to endpoint 0 when no camera is available
    // (e.g. during lobby / screenshot code paths).
    int anchor_index = 0;
    Camera *active_cam = Camera::getActiveCamera();
    if (active_cam && active_cam->getCameraSceneNode())
    {
        const core::vector3df cam_pos =
            active_cam->getCameraSceneNode()->getAbsolutePosition();
        const btVector3 btcam(cam_pos.X, cam_pos.Y, cam_pos.Z);
        const btScalar d0 =
            (m_endpoint_transforms[0].getOrigin() - btcam).length2();
        const btScalar d1 =
            (m_endpoint_transforms[1].getOrigin() - btcam).length2();
        anchor_index = (d1 < d0) ? 1 : 0;
    }

    // Apply the same collapse curve the visuals use so the lens shrinks
    // as the wormhole ages out, instead of popping off all at once.
    const float remaining = stk_config->ticks2Time(
        std::max(0, m_expiry_ticks - World::getWorld()->getTicksSinceStart()));
    const float collapse = remaining < 1.0f ? std::max(0.0f, remaining) : 1.0f;

    SP::sp_wormhole_world_pos =
        Vec3(m_endpoint_transforms[anchor_index].getOrigin()).toIrrVector();
    SP::sp_wormhole_radius  = m_st_visual_radius * collapse;
    SP::sp_wormhole_active  = SP::isEventSeen(
        m_endpoint_transforms[anchor_index].getOrigin(), opened, m_owner);
#endif
}   // updateLensingAnchor

// ----------------------------------------------------------------------------
/** Finds the place on the road some metres further along the driveline. A
 *  straight line doesn't stay on the road in corners, and it leads through the
 *  road where that bends upwards.
 *  \param start Where to start, on or a bit above the road. Its y axis tells
 *         which side of the road is meant, a Moebius strip has two.
 *  \param distance How many metres to follow the driveline.
 *  \param side Metres to the right, the result is always between the edges.
 *  \param[out] place A point on the surface, z shows along the road and y is its
 *         normal. Not changed if there is no road.
 *  \return True if there is a road. */
bool Wormhole::getRoadPlace(const btTransform &start, float distance,
                            float side, btTransform *place) const
{
    const DriveGraph *graph = DriveGraph::get();
    if (!graph)
        return false;
    const Vec3 position(start.getOrigin());
    const DriveNode *node = NULL;
    float best = 0.0f;
    for (unsigned int i = 0; i < graph->getNumNodes(); i++)
    {
        const DriveNode *other = graph->getNode(i);
        if (!other->pointInside(position) ||
            other->getNormal().dot(getUp(start)) < 0.5f)
            continue;
        const float height = fabsf((float)(position - other->getCenter())
                                   .dot(other->getNormal()));
        if (!node || height < best)
        {
            node = other;
            best = height;
        }
    }
    if (!node)
        return false;

    btVector3 along = node->getUpperCenter() - node->getLowerCenter();
    float length = along.length();
    if (length < 0.01f)
        return false;
    const btVector3 offset = position - node->getLowerCenter();
    side += offset.dot(node->getNormal().cross(along)) / length;
    distance += std::min(std::max(offset.dot(along) / length, 0.0f), length);

    // The distance is only a few metres, so this ends early
    for (int i = 0; i < 64 && distance > length &&
                    node->getNumberOfSuccessors() > 0; i++)
    {
        const DriveNode *next = graph->getNode(node->getSuccessor(0));
        const btVector3 next_along =
            next->getUpperCenter() - next->getLowerCenter();
        if (next_along.length() < 0.01f)
            break;
        distance -= length;
        node   = next;
        along  = next_along;
        length = along.length();
    }

    // Leave room for a kart beside the wall
    const float limit = std::max(node->getPathWidth() * 0.5f - 1.2f, 0.0f);
    side = std::min(std::max(side, -limit), limit);
    btVector3 up = node->getNormal(), normal = up;
    btVector3 point = node->getLowerCenter()
                    + along * (std::min(distance, length) / length)
                    + up.cross(along) * (side / length);
    const float height = getHeight(point, up, &normal);
    if (height > m_st_trigger_radius * 3.0f)
        return false;
    point -= up * height;
    // The surface follows bends more closely than the driveline. Something
    // steep is an obstacle, not the road.
    if (normal.angle(up) < 0.5f)
        up = normal;
    place->setIdentity();
    place->setOrigin(point);
    place->setRotation(buildOrientation(along - up * along.dot(up), up));
    return true;
}   // getRoadPlace

// ----------------------------------------------------------------------------
void Wormhole::teleportKart(AbstractKart *kart, int source_index)
{
    // Without a known road route, a linear race could bypass mandatory checks.
    if (dynamic_cast<LinearWorld*>(World::getWorld()) && m_checkpoint_path.empty())
        return;
    const int destination_index = 1 - source_index;
    btTransform source = m_endpoint_transforms[source_index];
    btTransform destination = m_endpoint_transforms[destination_index];
    const btVector3 dst_forward = getForward(destination);

    btVector3 planar_offset = source.getBasis().transpose()
                            * (kart->getXYZ() - source.getOrigin());
    planar_offset.setZ(0.0f);

    btTransform kart_transform = kart->getTrans();
    btTransform new_transform = kart_transform;
    const float exit_distance = m_st_trigger_radius
                              + kart->getKartLength() * 0.6f;
    btVector3 exit_position = destination.getOrigin()
                            + destination.getBasis() * planar_offset
                            + dst_forward * exit_distance;
    // On a road the kart gets to the same place between its edges, as high above
    // it and turned in the same way as before
    btTransform road;
    if (getRoadPlace(destination, exit_distance,
                     planar_offset.getX(), &road))
    {
        destination = road;
        float height = planar_offset.getY() + m_st_visual_radius * 0.12f;
        if (getRoadPlace(kart_transform, 0.0f, 0.0f, &road))
        {
            source = road;
            height = (float)(kart->getXYZ() - road.getOrigin())
                   .dot(getUp(road));
        }
        exit_position = destination.getOrigin()
                      + getUp(destination) * std::max(height, 0.0f);
    }
    if (const ArenaGraph *arena = ArenaGraph::get())
    {
        // The mouth itself is always inside of the arena. If the usual place
        // in front of it is not, leave from the mouth instead: the cooldown
        // prevents the kart from being sent straight back.
        int sector = Graph::UNKNOWN_SECTOR;
        arena->findRoadSector(Vec3(exit_position), &sector);
        if (sector == Graph::UNKNOWN_SECTOR)
            exit_position = destination.getOrigin();
    }
    static const bool log_use = testEnv("MK_GIVE_POWERUP") != NULL;
    if (log_use)
    {
        Log::info("Wormhole", "Kart %d teleported from %f %f %f to %f %f %f.",
                  kart->getWorldKartId(), kart->getXYZ().getX(),
                  kart->getXYZ().getY(), kart->getXYZ().getZ(),
                  exit_position.x(), exit_position.y(), exit_position.z());
    }
    new_transform.setOrigin(exit_position);
    new_transform.setRotation(destination.getRotation()
                            * source.getRotation().inverse()
                            * kart_transform.getRotation());

    btVector3 linear_velocity =
        transformVectorBetween(source, destination, kart->getBody()->getLinearVelocity());
    btVector3 angular_velocity =
        transformVectorBetween(source, destination, kart->getBody()->getAngularVelocity());

    std::vector<Vec3> route;
    route.push_back(kart->getFrontXYZ());
    if (source_index == 0)
        route.insert(route.end(), m_checkpoint_path.begin(), m_checkpoint_path.end());
    else
        route.insert(route.end(), m_checkpoint_path.rbegin(), m_checkpoint_path.rend());

    kart->getBody()->clearForces();
    kart->getBody()->setCenterOfMassTransform(new_transform);
    kart->getBody()->proceedToTransform(new_transform);
    kart->getBody()->setLinearVelocity(linear_velocity);
    kart->getBody()->setAngularVelocity(angular_velocity);
    kart->getBody()->activate(true);

    kart->setTrans(new_transform);
    kart->setXYZ(exit_position);
    kart->setRotation(new_transform.getRotation());
    kart->setVelocity(linear_velocity);
    kart->setSpeed(linear_velocity.length());
    kart->getVehicle()->updateAllWheelPositions();
    kart->resetPositionHistoryAfterTeleport();

    route.push_back(kart->getFrontXYZ());
    CheckManager* checks = Track::getCurrentTrack()->getCheckManager();
    checks->processTeleportRoute(kart, route);
    checks->resetAfterKartMove(kart);
    if (LinearWorld* world = dynamic_cast<LinearWorld*>(World::getWorld()))
        world->updateTrackSectors();

    ensureCooldownCapacity();
    m_kart_cooldowns[kart->getWorldKartId()] =
        World::getWorld()->getTicksSinceStart() + m_reentry_cooldown_ticks;
    if (kart->getController()->canGetAchievements())
    {
        PlayerManager::increaseAchievement(
            AchievementsStatus::WORMHOLE_TRAVERSAL, 1);
    }

#ifndef SERVER_ONLY
    // A rewind can repeat this, but the sound must not start again
    const int now = World::getWorld()->getTicksSinceStart();
    auto last = m_portal_sound_ticks.find(kart->getWorldKartId());
    if (last == m_portal_sound_ticks.end() ||
        std::abs(now - last->second) > stk_config->time2Ticks(0.5f))
    {
        m_portal_sound_ticks[kart->getWorldKartId()] = now;
        playPortalSound(exit_position);
    }
#endif
}   // teleportKart

// ----------------------------------------------------------------------------
// Rebuilt from the authoritative endpoint transforms after firing and rewind;
// no additional projectile wire state is needed. Follow driveline bends, never
// the straight chord between mouths (which may cross unrelated road sections).
void Wormhole::rebuildCheckpointPath()
{
    m_checkpoint_path.clear();
    DriveGraph* graph = DriveGraph::get();
    if (!graph)
        return;
    int first = Graph::UNKNOWN_SECTOR;
    int last = Graph::UNKNOWN_SECTOR;
    graph->findRoadSector(Vec3(m_endpoint_transforms[0].getOrigin()), &first);
    graph->findRoadSector(Vec3(m_endpoint_transforms[1].getOrigin()), &last);
    if (first == Graph::UNKNOWN_SECTOR || last == Graph::UNKNOWN_SECTOR)
        return;
    m_checkpoint_path.push_back(Vec3(m_endpoint_transforms[0].getOrigin()));
    int current = first;
    float travelled = 0.0f;
    for (unsigned int guard = 0; current != last && guard < graph->getNumNodes(); ++guard)
    {
        const DriveNode* node = graph->getNode(current);
        if (node->getNumberOfSuccessors() == 0)
            break;
        current = node->getSuccessor(0);
        if (current == last)
            break;
        const DriveNode* next = graph->getNode(current);
        const Vec3 point(next->getCenter() + next->getNormal() * 0.3f);
        const Vec3 step = point - m_checkpoint_path.back();
        if (fabsf(step.getY()) < 200.0f)
            travelled += step.length();
        else
        {
            // A wormhole of the track, which has no length. Go up to the ends of both
            // roads, otherwise the check lines there would be missed.
            m_checkpoint_path.push_back(Vec3(node->getUpperCenter() +
                node->getNormal() * 0.3f));
            m_checkpoint_path.push_back(Vec3(next->getLowerCenter() +
                next->getNormal() * 0.3f));
        }
        if (travelled > m_st_exit_distance * 3.0f || current == first)
            break;
        m_checkpoint_path.push_back(point);
    }
    if (current != last)
        m_checkpoint_path.clear();
    else
        m_checkpoint_path.push_back(Vec3(m_endpoint_transforms[1].getOrigin()));
}

// ----------------------------------------------------------------------------
void Wormhole::updateTeleporters()
{
    World *world = World::getWorld();
    if (!world || !m_have_endpoints)
        return;

    ensureCooldownCapacity();
    const int now = world->getTicksSinceStart();
    const float trigger_radius_sq = m_st_trigger_radius * m_st_trigger_radius;

    for (unsigned int i = 0; i < world->getNumKarts(); i++)
    {
        AbstractKart *kart = world->getKart(i);
        if (!kart || kart->isGhostKart() || kart->isEliminated() || kart->hasFinishedRace() ||
            kart->getKartAnimation())
        {
            continue;
        }

        if (m_kart_cooldowns[i] > now)
        {
            // A kart has to leave the mouth before it can be used again,
            // otherwise a slow kart is sent back and forth.
            for (const btTransform &endpoint : m_endpoint_transforms)
            {
                if ((kart->getXYZ() - endpoint.getOrigin()).length2() <=
                    trigger_radius_sq)
                {
                    m_kart_cooldowns[i] = std::max((int)m_kart_cooldowns[i],
                        now + stk_config->time2Ticks(m_st_reentry_cooldown));
                }
            }
            continue;
        }

        const btVector3 kart_position = kart->getXYZ();
        for (int endpoint = 0; endpoint < 2; endpoint++)
        {
            const btVector3 delta = kart_position - m_endpoint_transforms[endpoint].getOrigin();
            if (delta.length2() <= trigger_radius_sq)
            {
                teleportKart(kart, endpoint);
                break;
            }
        }
    }
}   // updateTeleporters

#ifndef SERVER_ONLY
// ----------------------------------------------------------------------------
void Wormhole::playPortalSound(const btVector3 &position)
{
    if (!m_teleport_sfx)
        return;
    m_teleport_sfx->setPosition(Vec3(position));
    m_teleport_sfx->play();
}   // playPortalSound

// ----------------------------------------------------------------------------
void Wormhole::destroyVisuals()
{
    for (size_t i = 0; i < m_visuals.size(); i++)
    {
        if (m_visuals[i].mouth_node)
            irr_driver->removeNode(m_visuals[i].mouth_node);
        if (m_visuals[i].halo_front)
            irr_driver->removeNode(m_visuals[i].halo_front);
        if (m_visuals[i].halo_back)
            irr_driver->removeNode(m_visuals[i].halo_back);
        if (m_visuals[i].camera)
            irr_driver->removeCameraSceneNode(m_visuals[i].camera);
        m_visuals[i] = EndpointVisual();
    }
}   // destroyVisuals

// ----------------------------------------------------------------------------
void Wormhole::createVisuals()
{
    if (GUIEngine::isNoGraphics())
        return;

    destroyVisuals();

    // The wormhole should read as warped space, not as a physical blue/white
    // object. Endpoint visibility now comes from the screen-space lensing pass
    // in tonemap.frag, so no sphere or halo scene nodes are spawned here.
    if (m_spawn_sfx && !m_has_played_spawn_sfx)
    {
        m_has_played_spawn_sfx = true;
        m_spawn_sfx->setPosition(Vec3(m_endpoint_transforms[0].getOrigin()));
        m_spawn_sfx->play();
    }
    if (m_node)
        m_node->setVisible(false);
}   // createVisuals

// ----------------------------------------------------------------------------
void Wormhole::updateVisualState(float dt)
{
    if (!m_have_endpoints)
        return;

    const float remaining = stk_config->ticks2Time(
        std::max(0, m_expiry_ticks - World::getWorld()->getTicksSinceStart()));
    const float collapse = remaining < 1.0f ? std::max(0.0f, remaining) : 1.0f;
    const float pulse = 1.0f + 0.08f * sinf(World::getWorld()->getTime() * 5.0f);

    for (int i = 0; i < 2; i++)
    {
        EndpointVisual &visual = m_visuals[i];
        if (!visual.mouth_node)
            continue;

        const btTransform &endpoint = m_endpoint_transforms[i];
        const btVector3 forward = getForward(endpoint);
        const btQuaternion rotation = endpoint.getRotation();
        Vec3 hpr;
        hpr = rotation;

        const float radius = m_st_visual_radius * collapse;
        const core::vector3df mouth_scale(radius * pulse,
                                          radius * pulse,
                                          radius * 0.16f * collapse);
        const core::vector3df halo_scale(radius * 0.72f * pulse,
                                         radius * 0.72f * pulse,
                                         radius * 0.28f * collapse);

        visual.mouth_node->setPosition(
            Vec3(endpoint.getOrigin()).toIrrVector());
        visual.mouth_node->setRotation(hpr.toIrrHPR());
        visual.mouth_node->setScale(mouth_scale);
        visual.mouth_node->setVisible(true);

        if (visual.halo_front)
        {
            visual.halo_front->setPosition(
                Vec3(endpoint.getOrigin() + forward * (radius * 0.32f))
                    .toIrrVector());
            visual.halo_front->setRotation(hpr.toIrrHPR());
            visual.halo_front->setScale(halo_scale);
            visual.halo_front->setVisible(true);
        }
        if (visual.halo_back)
        {
            visual.halo_back->setPosition(
                Vec3(endpoint.getOrigin() - forward * (radius * 0.32f))
                    .toIrrVector());
            visual.halo_back->setRotation(hpr.toIrrHPR());
            visual.halo_back->setScale(halo_scale);
            visual.halo_back->setVisible(true);
        }
    }

    if (m_node)
        m_node->setVisible(false);
}   // updateVisualState

// ----------------------------------------------------------------------------
void Wormhole::updateRenderTargets()
{
    // Do not render portal RTTs from here. Calling ISceneManager::drawAll()
    // inside item graphics update bypasses the shader renderer's shadow and
    // framebuffer pipeline, leaving global GL state unstable for the main
    // world pass. The tonemap lensing stays active; true see-through portals
    // need to be implemented through ShaderBasedRenderer.
}   // updateRenderTargets
#endif

// ----------------------------------------------------------------------------
void Wormhole::init(const XMLNode &node, scene::IMesh *rubberball)
{
    node.get("entry-distance", &m_st_entry_distance);
    node.get("exit-distance", &m_st_exit_distance);
    node.get("lifetime", &m_st_lifetime);
    node.get("reentry-cooldown", &m_st_reentry_cooldown);

    if (m_st_entry_distance < 1.0f) m_st_entry_distance = 1.0f;
    if (m_st_exit_distance <= m_st_entry_distance)
        m_st_exit_distance = m_st_entry_distance + 20.0f;
    if (m_st_lifetime < 1.0f) m_st_lifetime = 1.0f;
    if (m_st_reentry_cooldown < 0.05f) m_st_reentry_cooldown = 0.05f;

    Flyable::init(node, rubberball, PowerupManager::POWERUP_WORMHOLE);

    const Vec3 &extent = m_st_extend[PowerupManager::POWERUP_WORMHOLE];
    const float extent_radius = std::max(std::max(extent.getX(), extent.getY()),
                                         extent.getZ());
    m_st_trigger_radius = std::max(3.0f, extent_radius * 1.4f);
    m_st_visual_radius = std::max(2.8f, m_st_trigger_radius * 0.8f);
}   // init

// ----------------------------------------------------------------------------
void Wormhole::unitTesting()
{
    btTransform source;
    source.setIdentity();
    source.setRotation(buildOrientation(btVector3(0.0f, 0.0f, 1.0f),
                                        btVector3(0.0f, 1.0f, 0.0f)));
    btTransform destination;
    destination.setIdentity();
    destination.setRotation(buildOrientation(btVector3(1.0f, 0.0f, 0.0f),
                                             btVector3(0.0f, 1.0f, 0.0f)));

    const btTransform offset = offsetAlongForward(source, 20.0f);
    assert((offset.getOrigin() - btVector3(0.0f, 0.0f, 20.0f)).length() < 0.001f);

    const btVector3 velocity(0.0f, 0.0f, 42.0f);
    const btVector3 rotated = transformVectorBetween(source, destination, velocity);
    assert(fabs(rotated.length() - velocity.length()) < 0.001f);
    assert(fabs(rotated.getX() - 42.0f) < 0.05f);

    // A U-shaped route must cross its road checkpoint, not the unrelated
    // checkpoint intersected by the straight entrance-to-exit chord.
    class RouteCheck : public CheckLine
    {
    public:
        int hits = 0;
        RouteCheck(const XMLNode& xml, const Vec3& start) : CheckLine(xml, 0)
        {
            m_is_active.assign(1, true);
            m_previous_position.push_back(start);
        }
        bool isTriggered(const Vec3& from, const Vec3& to, int) OVERRIDE
        { return CheckLine::isTriggered(from, to, -1); }
        void trigger(unsigned int i) OVERRIDE
        { ++hits; m_is_active[i] = false; }
    };
    const Vec3 start(-10, 0, 0), end(10, 0, 0);
    std::unique_ptr<XMLNode> phantom_xml(file_manager->createXMLTreeFromString(
        "<check-line kind='lap' p1='0 -2' p2='0 2' min-height='0'/>"));
    std::unique_ptr<XMLNode> road_xml(file_manager->createXMLTreeFromString(
        "<check-line kind='lap' p1='0 18' p2='0 22' min-height='0'/>"));
    RouteCheck phantom(*phantom_xml, start), road(*road_xml, start);
    if (!phantom.isTriggered(start, end, -1))
        Log::fatal("Wormhole", "Invalid checkpoint regression geometry");
    for (const Vec3& point : {Vec3(-10, 0, 20), Vec3(10, 0, 20), end})
    {
        phantom.updateKartAtPosition(0, point);
        road.updateKartAtPosition(0, point);
    }
    phantom.updateKartAtPosition(0, end);
    road.updateKartAtPosition(0, end);
    if (phantom.hits != 0 || road.hits != 1)
        Log::fatal("Wormhole", "Teleport route crossed the wrong checkpoint");
}   // unitTesting

// ----------------------------------------------------------------------------
void Wormhole::onFireFlyable()
{
    Flyable::onFireFlyable();
    setDoTerrainInfo(false);
    setAdjustUpVelocity(false);
    ensureCooldownCapacity();
    std::fill(m_kart_cooldowns.begin(), m_kart_cooldowns.end(), 0);

    btTransform midpoint = buildEntryTransform();
    midpoint.setOrigin((midpoint.getOrigin() + buildFallbackExitTransform().getOrigin()) * 0.5f);
    createPhysics(0.0f, btVector3(0.0f, 0.0f, 0.0f),
                  new btSphereShape(std::max(0.5f, m_st_trigger_radius * 0.25f)),
                  0.0f, btVector3(0.0f, 0.0f, 0.0f),
                  false /* rotates */, false /* backwards */, &midpoint);
    int flags = getBody()->getCollisionFlags();
    getBody()->setCollisionFlags(flags | btCollisionObject::CF_NO_CONTACT_RESPONSE);
    // Nothing can touch the body, it is halfway between the mouths. This also
    // hides it from the rays of photons and wheels.
    getBody()->getBroadphaseHandle()->m_collisionFilterGroup = 0;
    getBody()->getBroadphaseHandle()->m_collisionFilterMask = 0;
    getBody()->setLinearVelocity(btVector3(0.0f, 0.0f, 0.0f));
    getBody()->setAngularVelocity(btVector3(0.0f, 0.0f, 0.0f));

    if (!sampleArenaPlacement(&m_endpoint_transforms[0],
                              &m_endpoint_transforms[1]))
    {
        m_endpoint_transforms[0] = buildEntryTransform();
        sampleTrackPlacement(m_st_entry_distance, &m_endpoint_transforms[0]);
        if (!sampleTrackPlacement(m_st_exit_distance,
                                  &m_endpoint_transforms[1]))
            m_endpoint_transforms[1] = buildFallbackExitTransform();
    }

    rebuildCheckpointPath();
    if (testEnv("MK_GIVE_POWERUP"))
    {
        const btVector3 &a = m_endpoint_transforms[0].getOrigin();
        const btVector3 &b = m_endpoint_transforms[1].getOrigin();
        const btVector3 k = m_owner->getXYZ();
        Log::info("Wormhole", "Kart at %f %f %f opened %f %f %f and %f %f %f.",
            k.x(), k.y(), k.z(), a.x(), a.y(), a.z(), b.x(), b.y(), b.z());
    }

    alignBodyToEndpoints();
    m_have_endpoints = true;
    m_expiry_ticks = World::getWorld()->getTicksSinceStart()
                   + stk_config->time2Ticks(m_st_lifetime);
    m_reentry_cooldown_ticks = stk_config->time2Ticks(m_st_reentry_cooldown);

    if (m_node)
        m_node->setVisible(false);

#ifndef SERVER_ONLY
    createVisuals();
#endif
    updateLensingAnchor();
}   // onFireFlyable

// ----------------------------------------------------------------------------
bool Wormhole::updateAndDelete(int ticks)
{
    if (!m_has_server_state || !m_have_endpoints)
        return false;

    if (m_ticks_since_thrown < 32767)
        m_ticks_since_thrown += ticks;

    if (World::getWorld()->getTicksSinceStart() >= m_expiry_ticks)
        return true;

    alignBodyToEndpoints();
    Moveable::update(ticks);
    updateTeleporters();
    updateLensingAnchor();
    return false;
}   // updateAndDelete

// ----------------------------------------------------------------------------
bool Wormhole::hit(AbstractKart* kart, PhysicalObject* obj)
{
    (void)kart;
    (void)obj;
    return false;
}   // hit

// ----------------------------------------------------------------------------
HitEffect* Wormhole::getHitEffect() const
{
    return nullptr;
}   // getHitEffect

// ----------------------------------------------------------------------------
void Wormhole::updateGraphics(float dt)
{
    Flyable::updateGraphics(dt);
    if (!m_have_endpoints)
        return;

#ifndef SERVER_ONLY
    updateVisualState(dt);
    updateRenderTargets();
#endif
    updateLensingAnchor();
}   // updateGraphics

// ----------------------------------------------------------------------------
BareNetworkString* Wormhole::saveState(std::vector<std::string>* ru)
{
    BareNetworkString* buffer = Flyable::saveState(ru);
    if (!buffer)
        return nullptr;

    const int now = World::getWorld()->getTicksSinceStart();
    buffer->addUInt8(m_have_endpoints ? 1 : 0);
    for (int i = 0; i < 2; i++)
    {
        buffer->add(Vec3(m_endpoint_transforms[i].getOrigin()));
        const btQuaternion q = m_endpoint_transforms[i].getRotation();
        buffer->addFloat(q.getX());
        buffer->addFloat(q.getY());
        buffer->addFloat(q.getZ());
        buffer->addFloat(q.getW());
    }
    buffer->addUInt16((uint16_t)std::max(0, m_expiry_ticks - now));
    buffer->addUInt16((uint16_t)m_reentry_cooldown_ticks);

    ensureCooldownCapacity();
    buffer->addUInt8((uint8_t)m_kart_cooldowns.size());
    for (size_t i = 0; i < m_kart_cooldowns.size(); i++)
        buffer->addUInt16((uint16_t)std::max(0, m_kart_cooldowns[i] - now));

    return buffer;
}   // saveState

// ----------------------------------------------------------------------------
void Wormhole::restoreState(BareNetworkString *buffer, int count)
{
    Flyable::restoreState(buffer, count);
    m_have_endpoints = buffer->getUInt8() != 0;
    for (int i = 0; i < 2; i++)
    {
        const btVector3 origin = buffer->getVec3();
        btQuaternion rotation;
        rotation.setX(buffer->getFloat());
        rotation.setY(buffer->getFloat());
        rotation.setZ(buffer->getFloat());
        rotation.setW(buffer->getFloat());
        m_endpoint_transforms[i].setIdentity();
        m_endpoint_transforms[i].setOrigin(origin);
        m_endpoint_transforms[i].setRotation(rotation);
    }

    const int now = World::getWorld()->getTicksSinceStart();
    m_expiry_ticks = now + buffer->getUInt16();
    m_reentry_cooldown_ticks = buffer->getUInt16();

    const unsigned int cooldown_count = buffer->getUInt8();
    m_kart_cooldowns.assign(cooldown_count, 0);
    for (unsigned int i = 0; i < cooldown_count; i++)
        m_kart_cooldowns[i] = now + buffer->getUInt16();

    rebuildCheckpointPath();

    alignBodyToEndpoints();
    if (m_node)
        m_node->setVisible(false);

#ifndef SERVER_ONLY
    createVisuals();
#endif
    updateLensingAnchor();
}   // restoreState

// ----------------------------------------------------------------------------
void Wormhole::getMinimapPositions(std::vector<Vec3>* positions) const
{
    if (!positions || !m_have_endpoints)
        return;

    positions->push_back(m_endpoint_transforms[0].getOrigin());
    positions->push_back(m_endpoint_transforms[1].getOrigin());
}   // getMinimapPositions

// ----------------------------------------------------------------------------
bool Wormhole::isOpen() const
{
    return m_has_server_state && m_have_endpoints &&
        World::getWorld()->getTicksSinceStart() < m_expiry_ticks;
}   // isOpen

// ----------------------------------------------------------------------------
/** Adds both directions through this wormhole, if it is open at a time. The
 *  mouths are at rest and both ways are free, so nothing gets back to a place
 *  before it left. */
void Wormhole::getShortcuts(float time,
                            std::vector<Spacetime::Shortcut>* shortcuts) const
{
    const float opened = stk_config->ticks2Time(
        World::getWorld()->getTicksSinceStart() - (int)m_ticks_since_thrown);
    if (time < opened || time > stk_config->ticks2Time(m_expiry_ticks))
        return;
    for (int i = 0; i < 2; i++)
    {
        const btTransform& entry = m_endpoint_transforms[i];
        const btTransform& exit = m_endpoint_transforms[1 - i];
        Spacetime::Shortcut shortcut;
        shortcut.m_entry    = entry.getOrigin();
        shortcut.m_exit     = exit.getOrigin();
        shortcut.m_radius   = m_st_trigger_radius;
        shortcut.m_rotation = exit.getRotation() *
                              entry.getRotation().inverse();
        shortcut.m_opened   = opened;
        shortcuts->push_back(shortcut);
    }
}   // getShortcuts

// ----------------------------------------------------------------------------
/** Tests if an item gets into a mouth from outside in a physics step. Whatever
 *  is inside of one mouth is also inside of the other one, so it continues at
 *  the same place in the other mouth, flies through it and comes out in front.
 *  This also is why it isn't sent back: it never enters the other mouth from
 *  outside.
 *  \param radius Size of the item. If it doesn't fit, this wormhole closes.
 *  \param[out] change Moves the item to the other mouth.
 *  \return True if the item goes through. */
bool Wormhole::isEntered(const btVector3& from, const btVector3& to,
                         float radius, btTransform* change)
{
    const btVector3 step = to - from;
    const float length = step.length();
    if (length < 1.0e-5f)
        return false;
    const btVector3 direction = step / length;
    const float mouth_radius = m_st_trigger_radius;
    // Distance to the first point of a sphere on a line, or false
    auto get_contact = [&](const btVector3& start, const btVector3& line,
                           const btVector3& centre, float* distance)
    {
        const btVector3 offset = start - centre;
        const float b = offset.dot(line);
        const float d = b * b - offset.length2() + mouth_radius * mouth_radius;
        if (d < 0.0f)
            return false;
        *distance = -b - sqrtf(d);
        return true;
    };

    for (int i = 0; i < 2; i++)
    {
        const btTransform& entry = m_endpoint_transforms[i];
        const btTransform& exit = m_endpoint_transforms[1 - i];
        float distance;
        if (!get_contact(from, direction, entry.getOrigin(), &distance) ||
            distance < 0.0f || distance > length)
            continue;
        if (radius > mouth_radius)
        {
            // It collapses like at the end of its life
            m_expiry_ticks = std::min(m_expiry_ticks, World::getWorld()
                ->getTicksSinceStart() + stk_config->time2Ticks(1.0f));
            if (testEnv("MK_GIVE_POWERUP"))
            {
                Log::info("Wormhole", "Closes at %f, because of an item with "
                    "a radius of %f.", stk_config->ticks2Time(m_expiry_ticks),
                    radius);
            }
            return false;
        }

        btTransform through = exit * entry.inverse();
        btVector3 position = through * to;

        // The road can have a different slope there
        btVector3 normal = getUp(entry), new_normal = getUp(exit);
        const float height = getHeight(to, getUp(entry), &normal);
        const float new_height =
            getHeight(position, getUp(exit), &new_normal);
        normal = through.getBasis() * normal;
        const float MAX_SLOPE = 0.7f;
        if (normal.angle(new_normal) < MAX_SLOPE)
        {
            through.setRotation(shortestArcQuat(normal, new_normal) *
                                through.getRotation());
        }
        const btVector3 new_direction = through.getBasis() * direction;
        if (new_height < height)
        {
            position += getUp(exit) *
                std::min(height - new_height, 2.0f * mouth_radius);
        }
        // Always a bit inside, so that the next step starts there
        const float MIN_DEPTH = 0.2f;
        if (get_contact(position, new_direction, exit.getOrigin(), &distance) &&
            distance > -MIN_DEPTH - length)
            position += new_direction * (distance + MIN_DEPTH + length);

        *change = through;
        change->setOrigin(position - through.getBasis() * to);
        if (testEnv("MK_GIVE_POWERUP"))
        {
            Log::info("Wormhole", "Item enters mouth %d at %f %f %f, continues "
                "at %f %f %f, %.2f and %.2f above the road.", i,
                to.x(), to.y(), to.z(), position.x(), position.y(),
                position.z(), height, getHeight(position, getUp(exit)));
        }
        return true;
    }
    return false;
}   // isEntered

// ----------------------------------------------------------------------------
/** Returns how far a point near a mouth is above the road, negative if it is
 *  below, or a large value if there is no road.
 *  \param[out] normal Changed to the one of the road, if there is one. */
float Wormhole::getHeight(const btVector3& position, const btVector3& up,
                          btVector3* normal) const
{
    // Not from too high, there can be another road above
    const float range = m_st_trigger_radius;
    Vec3 hit, hit_normal;
    const Material* material = NULL;
    Track::getCurrentTrack()->getTriangleMesh().castRay(
        Vec3(position + up * range), Vec3(position - up * range * 2.0f), &hit,
        &material, &hit_normal);
    if (!material)
        return 1000.0f;
    if (normal && hit_normal.length2() > 0.5f)
        *normal = hit_normal.normalized();
    return (float)(position - hit).dot(up);
}   // getHeight
