//  MinkowskiKart - a fun racing game with go-kart
//
//  Copyright (C) 2004-2015 Steve Baker <sjbaker1@airmail.net>
//  Copyright (C) 2006-2015 MinkowskiKart-Team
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

#include "items/item.hpp"

#include "SColor.h"
#include "graphics/irr_driver.hpp"
#include "graphics/lod_node.hpp"
#include "graphics/sp/sp_base.hpp"
#include "graphics/sp/sp_mesh.hpp"
#include "graphics/sp/sp_mesh_node.hpp"
#include "guiengine/engine.hpp"
#include "io/file_manager.hpp"
#include "items/attachment_manager.hpp"
#include "items/item_manager.hpp"
#include "karts/abstract_kart.hpp"
#include "modes/world.hpp"
#include "network/network_string.hpp"
#include "network/rewind_manager.hpp"
#include "physics/physics.hpp"
#include "tracks/arena_graph.hpp"
#include "tracks/drive_graph.hpp"
#include "tracks/drive_node.hpp"
#include "utils/constants.hpp"
#include "utils/string_utils.hpp"

#include <IBillboardSceneNode.h>
#include <IMeshSceneNode.h>
#include <ISceneManager.h>

#include "BulletCollision/CollisionDispatch/btCollisionWorld.h"
#include "BulletCollision/CollisionShapes/btBoxShape.h"
#include "BulletCollision/CollisionShapes/btCylinderShape.h"
#include "BulletCollision/CollisionShapes/btSphereShape.h"

const float ICON_SIZE = 0.7f;
const int SPARK_AMOUNT = 10;
const float SPARK_SIZE = 0.4f;
const float SPARK_SPEED_H = 1.0f;

namespace
{
const btScalar MAX_PHYSICAL_PICKUP_SWEEP_DISTANCE2 = btScalar(25.0f);

/** Lightweight point test used by AI path forecasting only. */
bool hitPredictedKartPoint(const Item& item, const Vec3& xyz,
                           const AbstractKart* kart)
{
    if (item.getPreviousOwner() == kart && item.getDeactivatedTicks() > 0)
        return false;

    Vec3 lc = quatRotate(item.getOriginalRotation().inverse(),
                         xyz - item.getXYZ());
    lc.setY(lc.getY() / 2.0f);
    return lc.length2() < item.getHitDistanceSquared();
}   // hitPredictedKartPoint

class PickupContactResult : public btCollisionWorld::ContactResultCallback
{
public:
    bool m_hit;

    PickupContactResult() : m_hit(false) {}

    virtual btScalar addSingleResult(btManifoldPoint& cp,
                                     const btCollisionObject*, int, int,
                                     const btCollisionObject*, int, int)
    {
        if (cp.getDistance() <= btScalar(0.0f))
            m_hit = true;
        return btScalar(0.0f);
    }
};   // PickupContactResult

class KartOnlySweepResult : public btCollisionWorld::ClosestConvexResultCallback
{
private:
    const btCollisionObject* m_kart_body;

public:
    KartOnlySweepResult(const btCollisionObject* kart_body,
                        const btVector3& from, const btVector3& to)
        : btCollisionWorld::ClosestConvexResultCallback(from, to),
          m_kart_body(kart_body)
    {
    }

    virtual bool needsCollision(btBroadphaseProxy* proxy0) const
    {
        return proxy0 && proxy0->m_clientObject == m_kart_body;
    }
};   // KartOnlySweepResult

btTransform getPickupTriggerTransform(const Item& item, const Vec3& center)
{
    btTransform transform;
    transform.setIdentity();
    transform.setRotation(item.getOriginalRotation());
    transform.setOrigin(item.getXYZ() +
        quatRotate(item.getOriginalRotation(), center));
    return transform;
}   // getPickupTriggerTransform

bool triggerHitsKart(const Item& item, const AbstractKart* kart,
                     btConvexShape* shape, const Vec3& center)
{
    if (!kart || !kart->getBody())
        return false;

    const btTransform trigger_transform =
        getPickupTriggerTransform(item, center);
    btCollisionObject trigger;
    trigger.setCollisionShape(shape);
    trigger.setWorldTransform(trigger_transform);

    PickupContactResult overlap;
    Physics::get()->getPhysicsWorld()->contactPairTest(
        kart->getBody(), &trigger, overlap);
    if (overlap.m_hit)
        return true;

    const btVector3 kart_delta = kart->getTrans().getOrigin() -
        kart->getPreviousPhysicsTransform().getOrigin();
    const btScalar movement2 = kart_delta.length2();
    if (movement2 <= btScalar(1.0e-8f) ||
        movement2 > MAX_PHYSICAL_PICKUP_SWEEP_DISTANCE2)
    {
        return false;
    }

    // Move the item in the opposite relative frame to sweep a stationary
    // current kart body through the authoritative physical pickup volume.
    btTransform from = trigger_transform;
    from.setOrigin(from.getOrigin() + kart_delta);
    KartOnlySweepResult sweep(kart->getBody(), from.getOrigin(),
                              trigger_transform.getOrigin());
    Physics::get()->getPhysicsWorld()->convexSweepTest(
        shape, from, trigger_transform, sweep);
    return sweep.hasHit();
}   // triggerHitsKart
}

// ----------------------------------------------------------------------------
/** Constructor.
 *  \param type Type of the item.
 *  \param owner If not NULL it is the kart that dropped this item; NULL
 *         indicates an item that's part of the track.
 *  \param id Index of this item in the array of all items.
 */
ItemState::ItemState(ItemType type, const AbstractKart *owner, int id)
{
    setType(type);
    m_item_id = id;
    m_previous_owner = owner;
    m_used_up_counter = -1;
    if (owner)
        setDeactivatedTicks(stk_config->time2Ticks(1.5f));
    else
        setDeactivatedTicks(0);
}   // ItemState(ItemType)

//-----------------------------------------------------------------------------
/** Constructor to restore item state at current ticks in client for live join
 */
ItemState::ItemState(const BareNetworkString& buffer)
{
    m_type = (ItemType)buffer.getUInt8();
    m_original_type = (ItemType)buffer.getUInt8();
    m_ticks_till_return = buffer.getUInt32();
    m_item_id = buffer.getUInt32();
    m_deactive_ticks = buffer.getUInt32();
    m_used_up_counter = buffer.getUInt32();
    m_xyz = buffer.getVec3();
    m_original_rotation = buffer.getQuat();
    m_previous_owner = NULL;
    int8_t kart_id = buffer.getUInt8();
    if (kart_id != -1)
        m_previous_owner = World::getWorld()->getKart(kart_id);
}   // ItemState(const BareNetworkString& buffer)

// ------------------------------------------------------------------------
/** Sets the disappear counter depending on type.  */
void ItemState::setDisappearCounter()
{
    switch (m_type)
    {
    case ITEM_WARP_BUBBLE:
        m_used_up_counter = stk_config->m_warp_bubble_counter; break;
    case ITEM_EASTER_EGG:
        m_used_up_counter = -1; break;
    default:
        m_used_up_counter = -1;
    }   // switch
}   // setDisappearCounter

// -----------------------------------------------------------------------
/** Initialises an item.
 *  \param type Type for this item.
 *  \param xyz The position for this item.
 *  \param normal The normal for this item.
 */
void ItemState::initItem(ItemType type, const Vec3& xyz, const Vec3& normal)
{
    m_xyz               = xyz;
    m_original_rotation = shortestArcQuat(Vec3(0, 1, 0), normal);
    m_original_type     = ITEM_NONE;
    m_ticks_till_return = 0;
    setDisappearCounter();
}   // initItem

// ----------------------------------------------------------------------------
/** Update the state of the item, called once per physics frame.
 *  \param ticks Number of ticks to simulate. While this value is 1 when
 *         called during the normal game loop, during a rewind this value
 *         can be (much) larger than 1.
 */
void ItemState::update(int ticks)
{
    if (m_deactive_ticks > 0) m_deactive_ticks -= ticks;
    if (m_ticks_till_return>0)
    {
        m_ticks_till_return -= ticks;
    }   // if collected

}   // update

// ----------------------------------------------------------------------------
/** Called when the item is collected.
 *  \param kart The kart that collected the item.
 */
void ItemState::collected(const AbstractKart *kart)
{
    if (m_type == ITEM_EASTER_EGG)
    {
        // They will disappear 'forever'
        m_ticks_till_return = stk_config->time2Ticks(99999);
    }
    else if (m_used_up_counter > 0)
    {
        m_used_up_counter--;
        // Deactivates the item for a certain amount of time. It is used to
        // prevent bubble gum from hitting a kart over and over again (in each
        // frame) by giving it time to drive away.
        m_deactive_ticks = stk_config->time2Ticks(0.5f);
        // Set the time till reappear to -1 seconds --> the item will
        // reappear immediately.
        m_ticks_till_return = -1;
    }
    else
    {
        ItemType return_type = m_type;
        if (m_type == ITEM_SUPER_POSITION && m_original_type != ITEM_NONE)
            return_type = m_original_type;

        switch (return_type)
        {
            case ITEM_BONUS_BOX:
                m_ticks_till_return = stk_config->m_bonusbox_item_return_ticks;
                break;
            case ITEM_NITRO_BIG:
            case ITEM_NITRO_SMALL:
                m_ticks_till_return = stk_config->m_nitro_item_return_ticks;
                break;
            case ITEM_COMPACTIFICATION:
                m_ticks_till_return = stk_config->m_compactification_item_return_ticks;
                break;
            case ITEM_WARP_BUBBLE:
            case ITEM_WARP_BUBBLE_NOLOK:
                m_ticks_till_return = stk_config->m_warp_bubble_item_return_ticks;
                break;
            default:
                m_ticks_till_return = stk_config->time2Ticks(2.0f);
                break;
        }
    }

    if (RaceManager::get()->isBattleMode())
    {
        m_ticks_till_return *= 3;
    }
}   // collected

// ----------------------------------------------------------------------------
/** Returns the graphical type of this item should be using (takes nolok into
 *  account). */
Item::ItemType ItemState::getGrahpicalType() const
{
    return m_previous_owner && m_previous_owner->getIdent() == "nolok" &&
        getType() == ITEM_WARP_BUBBLE ?
        ITEM_WARP_BUBBLE_NOLOK : getType();
}   // getGrahpicalType

//-----------------------------------------------------------------------------
/** Save item state at current ticks in server for live join
 */
void ItemState::saveCompleteState(BareNetworkString* buffer) const
{
    buffer->addUInt8((uint8_t)m_type).addUInt8((uint8_t)m_original_type)
        .addUInt32(m_ticks_till_return).addUInt32(m_item_id)
        .addUInt32(m_deactive_ticks).addUInt32(m_used_up_counter)
        .add(m_xyz).add(m_original_rotation)
        .addUInt8(m_previous_owner ?
            (int8_t)m_previous_owner->getWorldKartId() : (int8_t)-1);
}   // saveCompleteState

// ============================================================================
/** Constructor for an item.
 *  \param type Type of the item.
 *  \param xyz Location of the item.
 *  \param normal The normal upon which the item is placed (so that it can
 *         be aligned properly with the ground).
 *  \param mesh The mesh to be used for this item.
 *  \param owner 'Owner' of this item, i.e. the kart that drops it. This is
 *         used to deactivate this item for the owner, i.e. avoid that a kart
 *         'collects' its own bubble gum. NULL means no owner, and the item
 *         can be collected immediatley by any kart.
 */
Item::Item(ItemType type, const Vec3& xyz, const Vec3& normal,
           scene::IMesh* mesh, scene::IMesh* lowres_mesh,
           const std::string& icon, const AbstractKart *owner)
    : ItemState(type, owner)
{
    m_icon_node = NULL;
    m_superposition_node = NULL;
    m_was_available_previously = true;
    // Prevent appear animation at start
    m_animation_start_ticks = -9999;
    m_distance_2        = 1.2f;
    initItem(type, xyz, normal);
    m_graphical_type    = getGrahpicalType();

    m_node = NULL;
    if (mesh && !GUIEngine::isNoGraphics())
    {
        LODNode* lodnode =
            new LODNode("item", irr_driver->getSceneManager()->getRootSceneNode(),
            irr_driver->getSceneManager());
        scene::ISceneNode* meshnode =
            irr_driver->addMesh(mesh, StringUtils::insertValues("item_%i", (int)type));

        lodnode->add(1, meshnode, true);
        if (lowres_mesh != NULL)
        {
            scene::ISceneNode* meshnode =
                irr_driver->addMesh(lowres_mesh,
                StringUtils::insertValues("item_lo_%i", (int)type));
            lodnode->add(2, meshnode, true);
        }

        // Auto-compute the rendering distance, but use a high scaling factor
        // to ensure that even at low settings, on-track items only become invisible
        // when already quite far.
        lodnode->autoComputeLevel(24); // The distance grows with the square root of the scaling factor
        m_node = lodnode;
        m_appear_anime_node = irr_driver->getSceneManager()->addEmptySceneNode(m_node);
    }
    setType(type);
    handleNewMesh(getGrahpicalType());

    if (!m_node)
        return;
#ifdef DEBUG
    std::string debug_name("item: ");
    debug_name += getType();
    m_node->setName(debug_name.c_str());
#endif
    m_node->setAutomaticCulling(scene::EAC_FRUSTUM_BOX);
    m_node->setPosition(xyz.toIrrVector());
    Vec3 hpr;
    hpr.setHPR(getOriginalRotation());
    m_node->setRotation(hpr.toIrrHPR());
    m_node->grab();

    for (int n = 0; n < SPARK_AMOUNT; n++)
    {
        scene::ISceneNode* billboard =
            irr_driver->addBillboard(core::dimension2df(SPARK_SIZE, SPARK_SIZE),
                                     "item_spark.png", m_appear_anime_node);
#ifdef DEBUG
        billboard->setName("spark");
#endif

        billboard->setVisible(true);

        m_spark_nodes.push_back(billboard);
    }
}   // Item(type, xyz, normal, mesh, lowres_mesh)

//-----------------------------------------------------------------------------
/** Initialises the item. Note that m_distance_2 must be defined before calling
 *  this function, since it pre-computes some values based on this.
 *  \param type Type of the item.
 *  \param xyz Position of this item.
 *  \param normal Normal for this item.
 */
void Item::initItem(ItemType type, const Vec3 &xyz, const Vec3&normal)
{
    ItemState::initItem(type, xyz, normal);
    // Now determine in which quad this item is, and its distance
    // from the center within this quad.
    m_graph_node = Graph::UNKNOWN_SECTOR;
    m_distance_from_center = 9999.9f;
    m_avoidance_points[0] = NULL;
    m_avoidance_points[1] = NULL;

    // Check that Graph exist (it might not in battle mode without navmesh)
    if (Graph::get())
    {
        Graph::get()->findRoadSector(xyz, &m_graph_node);
    }
    if (DriveGraph::get() && m_graph_node != Graph::UNKNOWN_SECTOR)
    {
        // Item is on drive graph. Pre-compute the distance from center
        // of this item, which is used by the AI (mostly for avoiding items)
        Vec3 distances;
        DriveGraph::get()->spatialToTrack(&distances, getXYZ(), m_graph_node);
        m_distance_from_center = distances.getX();
        const DriveNode* dn = DriveGraph::get()->getNode(m_graph_node);
        const Vec3& right = dn->getRightUnitVector();
        // Give it 10% more space, since the kart will not always come
        // parallel to the drive line.
        Vec3 delta = right * sqrt(m_distance_2) * 1.3f;
        m_avoidance_points[0] = new Vec3(getXYZ() + delta);
        m_avoidance_points[1] = new Vec3(getXYZ() - delta);
    }

}   // initItem

//-----------------------------------------------------------------------------
void Item::setMesh(scene::IMesh* mesh, scene::IMesh* lowres_mesh)
{
#ifndef SERVER_ONLY
    if (m_node == NULL)
        return;

    unsigned i = 0;
    for (auto* node : m_node->getAllNodes())
    {
        scene::IMesh* m = i == 0 ? mesh : lowres_mesh;
        if (m == NULL)
        {
            continue;
        }
        SP::SPMeshNode* spmn = dynamic_cast<SP::SPMeshNode*>(node);
        if (spmn)
        {
            spmn->setMesh(static_cast<SP::SPMesh*>(m));
        }
        else
        {
            ((scene::IMeshSceneNode*)node)->setMesh(m);
        }
        i++;
    }
#endif
}   // setMesh

//-----------------------------------------------------------------------------
/** Removes an item.
 */
Item::~Item()
{
    if (m_node != NULL)
    {
        for (auto* node : m_spark_nodes)
            m_appear_anime_node->removeChild(node);
        if (m_icon_node)
            m_appear_anime_node->removeChild(m_icon_node);
        
        m_node->removeChild(m_appear_anime_node);

#ifndef SERVER_ONLY
        // Another node can get the same address later
        for (auto* node : m_node->getAllNodes())
            SP::setVulkanNodeGlowColor(node, video::SColorf(0.0f, 0.0f, 0.0f));
#endif
        irr_driver->removeNode(m_node);
        m_node->drop();
    }
    if(m_avoidance_points[0])
        delete m_avoidance_points[0];
    if(m_avoidance_points[1])
        delete m_avoidance_points[1];
}   // ~Item

//-----------------------------------------------------------------------------
/** Resets before a race (esp. if a race is restarted).
 */
void Item::reset()
{
    m_was_available_previously = true;
    m_animation_start_ticks = -9999;
    ItemState::reset();

    if (m_node != NULL)
    {
        m_node->setScale(core::vector3df(1,1,1));
        m_node->setVisible(true);
    }

}   // reset

// ----------------------------------------------------------------------------
void Item::handleNewMesh(ItemType type)
{
#ifndef SERVER_ONLY
    if (m_node == NULL)
        return;
    ItemType base_type = type == ITEM_SUPER_POSITION ? ITEM_BONUS_BOX : type;
    setMesh(ItemManager::getItemModel(base_type),
        ItemManager::getItemLowResolutionModel(base_type));
    for (auto* node : m_node->getAllNodes())
    {
        SP::SPMeshNode* spmn = dynamic_cast<SP::SPMeshNode*>(node);
        if (spmn)
            spmn->setGlowColor(ItemManager::getGlowColor(type));
        else
        {
            // GE Vulkan renderer: nodes are not SPMeshNodes; register the
            // glow colour for the GE glow pass instead.
            SP::setVulkanNodeGlowColor(node, ItemManager::getGlowColor(type));
        }
    }
    Vec3 hpr;
    hpr.setHPR(getOriginalRotation());
    m_node->setRotation(hpr.toIrrHPR());

    if (m_icon_node)
        m_appear_anime_node->removeChild(m_icon_node);
    m_icon_node = NULL;
    if (m_superposition_node)
    {
        m_superposition_node->remove();
        m_superposition_node = NULL;
    }
    auto icon = ItemManager::getIcon(type);

    if (!icon.empty())
    {
        m_icon_node = irr_driver->addBillboard(core::dimension2df(1.0f, 1.0f),
                                        icon, m_appear_anime_node);

        m_icon_node->setPosition(core::vector3df(0.0f, 0.5f, 0.0f));
        m_icon_node->setVisible(false);
        ((scene::IBillboardSceneNode*)m_icon_node)
            ->setColor(ItemManager::getGlowColor(type).toSColor());
    }

    if (type == ITEM_SUPER_POSITION)
    {
        scene::ISceneNode* superposition_parent = m_node->getFirstNode();
        if (!superposition_parent)
            superposition_parent = m_node;

        // It is loaded again when the graphics settings change
        scene::IAnimatedMesh* cat_mesh = attachment_manager->getMesh(
            Attachment::ATTACH_SUPERPOSITION_CAT);
        if (cat_mesh != NULL)
        {
            m_superposition_node = irr_driver->addAnimatedMesh(
                cat_mesh,
                StringUtils::insertValues("item_super_position_cat_%i",
                                          getItemId()),
                superposition_parent);
        }
        if (m_superposition_node)
        {
            m_superposition_node->setName(
                StringUtils::insertValues("item_super_position_cat_%i",
                                          getItemId()).c_str());
            m_superposition_node->setPosition(core::vector3df(0.0f, 0.95f, 0.0f));
            m_superposition_node->setVisible(true);
            m_superposition_node->setScale(core::vector3df(2.0f, 2.0f, 2.0f));
        }
        else
        {
            m_superposition_node = irr_driver->addBillboard(
                core::dimension2df(1.15f, 1.15f),
                "cat-superposition.png",
                superposition_parent);
            if (m_superposition_node)
            {
                m_superposition_node->setName(
                    StringUtils::insertValues("item_super_position_cat_%i",
                                              getItemId()).c_str());
                m_superposition_node->setPosition(core::vector3df(0.0f, 1.45f, 0.0f));
                m_superposition_node->setVisible(true);

                scene::IBillboardSceneNode* billboard =
                    dynamic_cast<scene::IBillboardSceneNode*>(m_superposition_node);
                if (billboard)
                    billboard->setColor(video::SColor(255, 255, 255, 255));
            }
        }
    }
#endif
}   // handleNewMesh

// ----------------------------------------------------------------------------
/** Updated the item - rotates it, takes care of items coming back into
 *  the game after it has been collected.
 *  \param ticks Number of physics time steps - should be 1.
 */
void Item::updateGraphics(float dt)
{
    if (m_node == NULL)
        return;

    if (m_graphical_type != getGrahpicalType())
    {
        handleNewMesh(getGrahpicalType());
        m_graphical_type = getGrahpicalType();
    }

    float time_till_return = stk_config->ticks2Time(getTicksTillReturn());
    bool is_visible = isAvailable() || time_till_return <= 1.0f ||
                      (getType() == ITEM_WARP_BUBBLE &&
                       getOriginalType() == ITEM_NONE && !isUsedUp());

    m_node->setVisible(is_visible);
    m_node->setPosition(getXYZ().toIrrVector());

    if (!m_was_available_previously && isAvailable())
    {
        // Play animation when item respawns
        m_animation_start_ticks = World::getWorld()->getTicksSinceStart();
        m_node->setScale(core::vector3df(0.0f, 0.0f, 0.0f));
    }

    float time_since_return = stk_config->ticks2Time(
        World::getWorld()->getTicksSinceStart() - m_animation_start_ticks);

    if (is_visible)
    {
        if (!isAvailable() && !(getType() == ITEM_WARP_BUBBLE &&
                getOriginalType() == ITEM_NONE && !isUsedUp()))
        {
            // Keep it visible so particles work, but hide the model
            m_node->setScale(core::vector3df(0.0f, 1.0f, 0.0f));
        }
        else if (time_since_return <= 1.0f && m_animation_start_ticks)
        {
            float p = time_since_return, f = (1.0f - time_since_return);
            float factor_v = sin(-13.0f * M_PI_2 * (p + 1.0f))
                            * pow(2.0f, -10.0f * p) + 1.0f;
            float factor_h = 1.0f - (f * f * f * f * f - f * f * f * sin(f * M_PI));

            m_node->setScale(core::vector3df(factor_h, factor_v, factor_h));
        }
        else
        {
            m_node->setScale(core::vector3df(1.0f, 1.0f, 1.0f));
        }

        // Handle rotation of the item
        Vec3 hpr;
        if (rotating())
        {
            // have it rotate
            float angle =
                fmodf((float)World::getWorld()->getTicksSinceStart() / 40.0f,
                M_PI * 2);

            btMatrix3x3 m;
            m.setRotation(getOriginalRotation());
            btQuaternion r = btQuaternion(m.getColumn(1), angle) *
                getOriginalRotation();
            hpr.setHPR(r);
        }
        else
            hpr.setHPR(getOriginalRotation());
        m_node->setRotation(hpr.toIrrHPR());
    } // if item is available

    bool is_in_appear_anime = time_since_return < 1.0f
                             || (!isAvailable() && time_till_return < 1.0f);
    m_appear_anime_node->setVisible(is_in_appear_anime);

    if (is_in_appear_anime)
    {
        for (size_t i = 0; i < SPARK_AMOUNT; i++)
        {
            float t = time_since_return + 0.5f;
            float t2 = time_since_return + 1.0f;

            float node_angle = !rotating() ? 0.0f :
                    fmodf((float)World::getWorld()->getTicksSinceStart() / 40.0f,
                    M_PI * 2);

            float x = sin(float(i) / float(SPARK_AMOUNT) * 2.0f * M_PI - node_angle)
                        * t * SPARK_SPEED_H;
            float y = 2.0f * t2 - t2 * t2 - 0.5f;
            float z = cos(float(i) / float(SPARK_AMOUNT) * 2.0f * M_PI - node_angle)
                        * t * SPARK_SPEED_H;

            m_spark_nodes[i]->setPosition(core::vector3df(x, y, z));

            float factor = std::max(0.0f, 1.0f - t / 2.0f);

            m_spark_nodes[i]->setVisible(true);

            ((scene::IBillboardSceneNode*)m_spark_nodes[i])
                    ->setSize(core::dimension2df(factor * SPARK_SIZE,
                                                factor * SPARK_SIZE));
        }

        if (m_icon_node)
        {
            if (!isAvailable())
            {
                m_icon_node->setVisible(true);
                float size = 1.0f / (pow(6.0f, -time_till_return - 0.2f) *
                            (-time_till_return - 0.2f)) + 7.0f;

                ((scene::IBillboardSceneNode*)m_icon_node)
                        ->setSize(core::dimension2df(size * ICON_SIZE,
                                                    size * ICON_SIZE));
            }
            else
            {
                m_icon_node->setVisible(false);
            }
        }
    }

    m_was_available_previously = isAvailable();
}   // updateGraphics

// ----------------------------------------------------------------------------
bool Item::hitKart(const Vec3 &xyz, const AbstractKart *kart) const
{
    return hitPredictedKartPoint(*this, xyz, kart);
}   // hitKart

// ----------------------------------------------------------------------------
bool Item::hitKartPhysically(const AbstractKart *kart) const
{
    if (getPreviousOwner() == kart && getDeactivatedTicks() > 0)
        return false;

    const ItemManager::PickupTriggerShape trigger_shape =
        ItemManager::getPickupTriggerShape(getType());
    const Vec3& center = ItemManager::getPickupTriggerCenter(getType());
    const Vec3& half_extents =
        ItemManager::getPickupTriggerHalfExtents(getType());

    // Most items are too far away for the exact tests in triggerHitsKart. The
    // last metre is only a margin.
    if (trigger_shape != ItemManager::PTS_NONE)
    {
        const btRigidBody *body = kart->getBody();
        if (!body)
            return false;
        const btScalar range =
            body->getCollisionShape()->getAngularMotionDisc() +
            center.length() + half_extents.length() +
            btSqrt(MAX_PHYSICAL_PICKUP_SWEEP_DISTANCE2) + btScalar(1.0f);
        if (body->getWorldTransform().getOrigin().distance2(getXYZ()) >
            range * range)
            return false;
    }

    switch (trigger_shape)
    {
    case ItemManager::PTS_BOX:
    {
        btBoxShape shape(half_extents);
        // Do not invisibly extend the trigger through the track surface.
        shape.setMargin(btScalar(0.0f));
        return triggerHitsKart(*this, kart, &shape, center);
    }
    case ItemManager::PTS_CYLINDER_Y:
    {
        btCylinderShape shape(half_extents);
        // Do not invisibly extend the trigger through the track surface.
        shape.setMargin(btScalar(0.0f));
        return triggerHitsKart(*this, kart, &shape, center);
    }
    case ItemManager::PTS_SPHERE:
    {
        btSphereShape shape(half_extents.getX());
        return triggerHitsKart(*this, kart, &shape, center);
    }
    case ItemManager::PTS_NONE:
    default:
        return hitPredictedKartPoint(*this, kart->getXYZ(), kart);
    }
}   // hitKartPhysically
