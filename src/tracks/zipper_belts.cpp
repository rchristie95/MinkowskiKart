//  MinkowskiKart - a fun racing game with go-kart
//  Copyright (C) 2026 MinkowskiKart-Team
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


#include "tracks/zipper_belts.hpp"

#include "graphics/central_settings.hpp"
#include "graphics/irr_driver.hpp"
#include "graphics/light.hpp"
#include "graphics/material.hpp"
#include "graphics/material_manager.hpp"
#include "graphics/sp/sp_base.hpp"
#include "graphics/sp/sp_mesh.hpp"
#include "graphics/sp/sp_mesh_buffer.hpp"
#include "graphics/sp/sp_mesh_node.hpp"
#include "guiengine/engine.hpp"
#include "io/file_manager.hpp"
#include "relativity/relativity_math.hpp"
#include "tracks/drive_graph.hpp"
#include "tracks/drive_node.hpp"
#include "utils/log.hpp"
#include "utils/string_utils.hpp"
#include "mini_glm.hpp"

#ifndef SERVER_ONLY
#include <ge_main.hpp>
#include <ge_spm.hpp>
#include <ge_spm_buffer.hpp>
#endif

#include <IAnimatedMeshSceneNode.h>
#include <IFileSystem.h>
#include <ILightSceneNode.h>
#include <IMeshCache.h>
#include <IMeshSceneNode.h>
#include <ISceneManager.h>
#include <IVideoDriver.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>

namespace
{
/** Typical top speed of a kart without any boost, if light is fast. */
const float TYPICAL_ENGINE_SPEED = 25.0f;
#ifndef SERVER_ONLY
/** Length of one tile of zipper_belt.png in m, measured on the belt. */
const float PATTERN_LENGTH = 4.0f;
/** The belts are this much (in m) above the original pads. */
const float BELT_HEIGHT = 0.015f;
/** The highest energy of the lights of the track at a belt. */
const float LIGHT_ENERGY = 0.15f;
#endif

// ----------------------------------------------------------------------------
/** Position relative to the middle of a belt: to the side, up, forwards. */
Vec3 getOffset(const ZipperBelts::Belt &belt, const Vec3 &xyz)
{
    const Vec3 offset = xyz - belt.m_centre;
    return Vec3(offset.dot(belt.m_side), offset.dot(belt.m_normal),
                offset.dot(belt.m_direction));
}   // getOffset

// ----------------------------------------------------------------------------
/** The direction in which karts drive at a certain place, also in reverse races.
 *  \param normal Which side of the road, since the Moebius strip has both sides
 *         at the same place.
 *  \return False in arenas. */
bool getDriveDirection(const Vec3 &xyz, const Vec3 &normal, Vec3 *direction,
                       Vec3 *road_normal)
{
    const DriveGraph *graph = DriveGraph::get();
    if (!graph)
        return false;
    const DriveNode *nearest = NULL;
    float nearest_distance = 99999.9f;
    for (unsigned int i = 0; i < graph->getNumNodes(); i++)
    {
        const DriveNode *node = graph->getNode(i);
        if (node->getNumberOfSuccessors() == 0)
            continue;
        float distance = (node->getCenter() - xyz).length();
        if (node->getNormal().dot(normal) < 0.0f)
            distance += 5.0f;
        if (distance < nearest_distance)
        {
            nearest_distance = distance;
            nearest = node;
        }
    }
    if (!nearest)
        return false;
    *direction = graph->getNode(nearest->getSuccessor(0))->getCenter() -
                 nearest->getCenter();
    *road_normal = nearest->getNormal();
    return direction->length2() > 0.0001f;
}   // getDriveDirection

}   // anonymous namespace

// ----------------------------------------------------------------------------
ZipperBelts::ZipperBelts()
{
#ifndef SERVER_ONLY
    m_c_light  = 0.0f;
    m_max_beta = 0.0f;
#endif
}   // ZipperBelts

// ----------------------------------------------------------------------------
/** The nodes are removed in removeGraphics, because a copy of the track in
 *  another process shares this object, but not the graphics. */
ZipperBelts::~ZipperBelts()
{
}   // ~ZipperBelts

// ----------------------------------------------------------------------------
/** How fast the belts of a type of pad move, in m/s. The boost of the pad is the
 *  speed of its belt: a kart that drives on the belt with the top speed of its
 *  engine is as fast as the boost allows. Speeds are added as in special
 *  relativity, so the result is always slower than light. */
float ZipperBelts::getSpeed(const Material *material)
{
    float increase, unused;
    material->getZipperParameter(&increase, &unused, &unused, &unused, &unused);
    if (increase < 0.0f)
        increase = 15.0f;
    const double c_light = Relativity::getConfiguredNormalCLight();
    const double max_beta = Relativity::getConfiguredMaxBeta();
    const double engine = std::min(TYPICAL_ENGINE_SPEED / c_light,
        Relativity::getBetaLimit(max_beta, 0.0, 0.0));
    const double boosted = std::min((TYPICAL_ENGINE_SPEED + increase) / c_light,
        Relativity::getBetaLimit(max_beta, 1.0, 0.0));
    return (float)(c_light * (boosted - engine) / (1.0 - boosted * engine));
}   // getSpeed

// ----------------------------------------------------------------------------
scene::IMesh* ZipperBelts::getMesh(scene::ISceneNode *node)
{
    switch (node->getType())
    {
    case scene::ESNT_MESH:
    case scene::ESNT_WATER_SURFACE:
    case scene::ESNT_OCTREE:
        return ((scene::IMeshSceneNode*)node)->getMesh();
    case scene::ESNT_ANIMATED_MESH:
        return ((scene::IAnimatedMeshSceneNode*)node)->getMesh();
    default:
        return NULL;
    }
}   // getMesh

// ----------------------------------------------------------------------------
/** The material of a triangle, found in the same way as for the physics (see
 *  Track::convertTrackToBullet). */
const Material* ZipperBelts::getMaterial(scene::IMeshBuffer *mb,
                                         unsigned first_index)
{
#ifndef SERVER_ONLY
    SP::SPMeshBuffer *spmb = dynamic_cast<SP::SPMeshBuffer*>(mb);
    if (spmb)
        return spmb->getSTKMaterial(first_index);
#endif
    std::string path[2];
    for (unsigned int i = 0; i < 2; i++)
    {
        const video::ITexture *t = mb->getMaterial().getTexture(i);
        if (t)
        {
            path[i] = file_manager->getFileSystem()->getAbsolutePath(
                t->getName().getPtr()).c_str();
        }
    }
    return path[0].empty() ? NULL :
        material_manager->getMaterialSPM(path[0], path[1]);
}   // getMaterial

// ----------------------------------------------------------------------------
/** Finds all groups of connected triangles of a mesh buffer.
 *  \param material Only triangles with this material. */
void ZipperBelts::findPatches(scene::ISceneNode *node, scene::IMeshBuffer *mb,
                              const Material *material,
                              std::vector<Patch> *patches)
{
    const core::matrix4 &matrix = node->getAbsoluteTransformation();
    const u16 *indices = mb->getIndices();
    const bool is_skinned = mb->getVertexType() == video::EVT_SKINNED_MESH;
    const video::S3DVertexSkinnedMesh *vertices =
        (const video::S3DVertexSkinnedMesh*)mb->getVertices();
#ifndef SERVER_ONLY
    // Only these have different materials in one mesh buffer
    const bool is_mixed = dynamic_cast<SP::SPMeshBuffer*>(mb) != NULL;
#else
    const bool is_mixed = false;
#endif

    // Vertices at the same place are often stored more than once
    std::map<std::tuple<int, int, int>, unsigned> places;
    std::vector<unsigned> group;
    auto find_group = [&group](unsigned i)->unsigned
    {
        while (group[i] != i)
            i = group[i] = group[group[i]];
        return i;
    };
    std::vector<unsigned> first_indices, triangle_places;
    std::vector<Triangle> triangles;
    for (unsigned int i = 0; i + 2 < mb->getIndexCount(); i += 3)
    {
        if (is_mixed && getMaterial(mb, i) != material)
            continue;
        Triangle triangle;
        unsigned place[3];
        for (unsigned int j = 0; j < 3; j++)
        {
            core::vector3df v = mb->getPosition(indices[i + j]);
            matrix.transformVect(v);
            triangle[j] = Vec3(v);
            auto it = places.insert(std::make_pair(std::make_tuple(
                (int)floorf(v.X * 50.0f + 0.5f), (int)floorf(v.Y * 50.0f + 0.5f),
                (int)floorf(v.Z * 50.0f + 0.5f)), (unsigned)group.size()));
            if (it.second)
                group.push_back((unsigned)group.size());
            place[j] = it.first->second;
        }
        group[find_group(place[1])] = find_group(place[0]);
        group[find_group(place[2])] = find_group(place[0]);
        triangles.push_back(triangle);
        first_indices.push_back(i);
        triangle_places.push_back(place[0]);
    }

    std::map<unsigned, unsigned> patch_of_group;
    for (unsigned int i = 0; i < triangles.size(); i++)
    {
        auto it = patch_of_group.insert(std::make_pair(
            find_group(triangle_places[i]), (unsigned)patches->size()));
        if (it.second)
        {
            Patch patch;
            patch.m_along_u = patch.m_along_v = Vec3(0.0f, 0.0f, 0.0f);
            patch.m_material    = material;
            patch.m_node        = node;
            patch.m_mesh_buffer = mb;
            patches->push_back(patch);
        }
        Patch &patch = (*patches)[it.first->second];
        Triangle normals;
        float uv[3][2];
        for (unsigned int j = 0; j < 3; j++)
        {
            const u16 vertex = indices[first_indices[i] + j];
            core::vector3df normal;
            if (is_skinned)
            {
                normal = MiniGLM::decompressVector3(vertices[vertex].m_normal);
                uv[j][0] = MiniGLM::toFloat32(vertices[vertex].m_all_uvs[0]);
                uv[j][1] = MiniGLM::toFloat32(vertices[vertex].m_all_uvs[1]);
            }
            else
            {
                normal = mb->getNormal(vertex);
                uv[j][0] = mb->getTCoords(vertex).X;
                uv[j][1] = mb->getTCoords(vertex).Y;
            }
            matrix.rotateVect(normal);
            normals[j] = Vec3(normal);
        }
        const Vec3 side_1 = triangles[i][1] - triangles[i][0];
        const Vec3 side_2 = triangles[i][2] - triangles[i][0];
        const float u1 = uv[1][0] - uv[0][0], v1 = uv[1][1] - uv[0][1];
        const float u2 = uv[2][0] - uv[0][0], v2 = uv[2][1] - uv[0][1];
        const float determinant = u1 * v2 - u2 * v1;
        if (fabsf(determinant) > 1e-7f)
        {
            // Larger triangles count more
            const float weight =
                Vec3(side_1.cross(side_2)).length() / determinant;
            patch.m_along_u += Vec3((side_1 * v2 - side_2 * v1) * weight);
            patch.m_along_v += Vec3((side_2 * u1 - side_1 * u2) * weight);
        }
        patch.m_triangles.push_back(triangles[i]);
        patch.m_normals.push_back(normals);
        patch.m_first_indices.push_back(first_indices[i]);
    }
}   // findPatches

// ----------------------------------------------------------------------------
/** Finds out where a pad is and in which direction its belt moves.
 *  \return False if this is not a pad on the ground: some tracks have signs at
 *          the side of the road with the same material. */
bool ZipperBelts::makeBelt(const Patch &patch, Belt *belt)
{
    // The sides of a pad are parallel to its texture
    if (patch.m_along_u.length2() < 1e-6f || patch.m_along_v.length2() < 1e-6f)
        return false;
    Vec3 normal(0.0f, 0.0f, 0.0f), centre(0.0f, 0.0f, 0.0f);
    for (unsigned int i = 0; i < patch.m_triangles.size(); i++)
    {
        for (unsigned int j = 0; j < 3; j++)
        {
            normal += patch.m_normals[i][j];
            centre += patch.m_triangles[i][j];
        }
    }
    if (normal.length2() < 1e-6f)
        return false;
    normal.normalize();
    centre /= 3.0f * patch.m_triangles.size();

    Vec3 drive_direction, road_normal(0.0f, 1.0f, 0.0f);
    const bool has_direction =
        getDriveDirection(centre, normal, &drive_direction, &road_normal);
    if (normal.dot(road_normal) < 0.6f && normal.y() < 0.6f)
        return false;

    const Vec3 u = patch.m_along_u.normalized();
    const Vec3 v = patch.m_along_v.normalized();
    // The arrows of most pads point to the top of the texture
    const Vec3 choices[4] = { -v, v, u, -u };
    float best = -99999.9f;
    for (const Vec3 &choice : choices)
    {
        // In arenas all pads are on ramps
        const float score = has_direction ?
            choice.dot(drive_direction.normalized()) : choice.y();
        if (score > best + 0.02f)
        {
            best = score;
            belt->m_direction = choice;
        }
    }
    belt->m_direction = belt->m_direction -
        normal * normal.dot(belt->m_direction);
    if (belt->m_direction.length2() < 0.01f)
        return false;
    belt->m_direction.normalize();
    belt->m_normal   = normal;
    belt->m_side     = normal.cross(belt->m_direction);
    belt->m_centre   = centre;
    belt->m_material = patch.m_material;

    Vec3 min(99999.9f), max(-99999.9f);
    for (const Triangle &triangle : patch.m_triangles)
    {
        for (const Vec3 &vertex : triangle)
        {
            const Vec3 offset = getOffset(*belt, vertex);
            min.min(offset);
            max.max(offset);
        }
    }
    belt->m_half_width  = 0.5f * (max.x() - min.x());
    belt->m_half_length = 0.5f * (max.z() - min.z());
    belt->m_centre += belt->m_side * (0.5f * (min.x() + max.x())) +
                      belt->m_direction * (0.5f * (min.z() + max.z()));
    return belt->m_half_width > 0.3f && belt->m_half_length > 0.3f;
}   // makeBelt

// ----------------------------------------------------------------------------
/** Finds the pads of a scene node. Has to be called before the vertices are
 *  freed. */
void ZipperBelts::addNode(scene::ISceneNode *node)
{
    scene::IMesh *mesh = getMesh(node);
    if (!mesh || !m_known_nodes.insert(node).second)
        return;
    node->updateAbsolutePosition();
    for (unsigned int i = 0; i < mesh->getMeshBufferCount(); i++)
    {
        scene::IMeshBuffer *mb = mesh->getMeshBuffer(i);
        std::set<const Material*> materials;
#ifndef SERVER_ONLY
        SP::SPMeshBuffer *spmb = dynamic_cast<SP::SPMeshBuffer*>(mb);
        if (spmb)
        {
            for (Material *material : spmb->getAllSTKMaterials())
                materials.insert(material);
        }
        else
#endif
        if (mb->getIndexCount() > 0)
            materials.insert(getMaterial(mb, 0));
        for (const Material *material : materials)
        {
            if (!material || !material->isZipper())
                continue;
            std::vector<Patch> patches;
            findPatches(node, mb, material, &patches);
            for (const Patch &patch : patches)
            {
                Belt belt;
                if (!makeBelt(patch, &belt))
                    continue;
                m_belts.push_back(belt);
                m_pictures.push_back(patch);
                Log::debug("ZipperBelts", "%s at %f %f %f, %f m wide, %f m long, "
                    "moves to %f %f %f with %f m/s.",
                    material->getTexFname().c_str(), belt.m_centre.x(),
                    belt.m_centre.y(), belt.m_centre.z(),
                    2.0f * belt.m_half_width, 2.0f * belt.m_half_length,
                    belt.m_direction.x(), belt.m_direction.y(),
                    belt.m_direction.z(), getSpeed(material));
            }
        }
    }
}   // addNode

// ----------------------------------------------------------------------------
/** Adds a node and everything that is attached to it. */
void ZipperBelts::addAllNodes(scene::ISceneNode *node)
{
    addNode(node);
    for (unsigned int i = 0; i < node->getChildren().size(); i++)
        addAllNodes(node->getChildren()[i]);
}   // addAllNodes

// ----------------------------------------------------------------------------
/** Returns the belt below a kart, or NULL.
 *  \param up The upwards direction of the kart. */
const ZipperBelts::Belt* ZipperBelts::getBelt(const Vec3 &xyz,
                                              const Vec3 &up) const
{
    for (const Belt &belt : m_belts)
    {
        // As much as the wheels of a kart stick out
        const float margin = 0.7f;
        const Vec3 offset = getOffset(belt, xyz);
        if (fabsf(offset.x()) < belt.m_half_width  + margin &&
            fabsf(offset.z()) < belt.m_half_length + margin &&
            offset.y() > -1.0f && offset.y() < 2.0f &&
            belt.m_normal.dot(up) > 0.5f)
            return &belt;
    }
    return NULL;
}   // getBelt

// ----------------------------------------------------------------------------
/** Replaces the pictures of the pads with moving belts. */
void ZipperBelts::createGraphics()
{
#ifndef SERVER_ONLY
    if (GUIEngine::isNoGraphics() || m_belts.empty() ||
        (!CVS->isGLSL() && !GE::getGEDriver()))
        return;
    for (const Patch &patch : m_pictures)
        hidePatch(patch);
    // Many pads consist of an invisible zipper, and arrows without a zipper
    for (scene::ISceneNode *node : m_known_nodes)
        hidePictures(node);
    dimLights(irr_driver->getSceneManager()->getRootSceneNode());
    createNodes();
#endif
}   // createGraphics

// ----------------------------------------------------------------------------
void ZipperBelts::removeGraphics()
{
#ifndef SERVER_ONLY
    removeNodes();
    m_known_nodes.clear();
    m_pictures.clear();
#endif
}   // removeGraphics

// ----------------------------------------------------------------------------
/** Moves the belts. This depends only on the time of the race at which everything
 *  else is drawn, so it is right in slow motion, in the pause and in replays. */
void ZipperBelts::updateGraphics()
{
#ifndef SERVER_ONLY
    if (m_nodes.empty())
        return;
    // The lesson changes the speed of light without loading the track again
    if (m_c_light  != Relativity::getConfiguredNormalCLight() ||
        m_max_beta != Relativity::getConfiguredMaxBeta())
    {
        removeNodes();
        createNodes();
    }
    const double now = SP::getDrawnWorldTime();
    for (Node &node : m_nodes)
    {
        const float moved = -(float)fmod(now * node.m_frequency, 1.0);
        SP::SPMeshNode *spmn = dynamic_cast<SP::SPMeshNode*>(node.m_node);
        if (spmn)
            spmn->setTextureMatrix(0, {{ 0.0f, moved }});
        else
            node.m_node->getMaterial(0).getTextureMatrix(0)[9] = moved;
    }
#endif
}   // updateGraphics

#ifndef SERVER_ONLY
// ----------------------------------------------------------------------------
void ZipperBelts::removeNodes()
{
    for (Node &node : m_nodes)
    {
        node.m_node->remove();
        if (!CVS->isGLSL())
            irr_driver->removeMeshFromCache(node.m_mesh);
        node.m_mesh->drop();
    }
    m_nodes.clear();
}   // removeNodes

// ----------------------------------------------------------------------------
/** Makes the scene nodes of the belts. All pads with the same material that belong
 *  to the same node of the track become one node. The shape of the original pad
 *  is kept, only the texture coordinates and colors are new, see
 *  zipper_belt.frag. */
void ZipperBelts::createNodes()
{
    m_c_light  = Relativity::getConfiguredNormalCLight();
    m_max_beta = Relativity::getConfiguredMaxBeta();

    // Colors are made darker when they are uploaded. This finds the color that
    // becomes the wanted number.
    const bool is_linear = CVS->isGLSL() ? CVS->isDeferredEnabled() :
        GE::getGEConfig()->m_pbr;
    auto get_color = [is_linear](float value, float *result)->unsigned
    {
        const int wanted =
            core::clamp((int)(value * 255.0f + 0.5f), 0, 255);
        int color = wanted;
        if (is_linear)
        {
            color = 0;
            for (int i = 1; i < 256; i++)
            {
                if (abs((int)GE::srgb255ToLinear(i) - wanted) <
                    abs((int)GE::srgb255ToLinear(color) - wanted))
                    color = i;
            }
        }
        if (result)
            *result = (is_linear ? GE::srgb255ToLinear(color) : color) / 255.0f;
        return (unsigned)color;
    };

    typedef std::pair<scene::ISceneNode*, const Material*> Key;
    std::map<Key, std::vector<unsigned> > groups;
    for (unsigned int i = 0; i < m_belts.size(); i++)
    {
        groups[Key(m_pictures[i].m_node, m_belts[i].m_material)].push_back(i);
    }

    for (auto &p : groups)
    {
        const float speed = getSpeed(p.first.second);
        // The distance between two segments is shorter for the road than for
        // somebody on the belt
        const float periods_per_m = (float)Relativity::gammaForSpeed(speed,
            m_c_light) / PATTERN_LENGTH;
        const float frequency = speed * periods_per_m;
        core::matrix4 to_local;
        p.first.first->getAbsoluteTransformation().getInverse(to_local);

        std::vector<video::S3DVertexSkinnedMesh> vertices;
        std::vector<u16> indices;
        for (unsigned int index : p.second)
        {
            const Belt &belt = m_belts[index];
            const Patch &picture = m_pictures[index];
            Vec3 min(99999.9f), max(-99999.9f);
            for (const Triangle &triangle : picture.m_triangles)
            {
                for (const Vec3 &vertex : triangle)
                {
                    min.min(getOffset(belt, vertex));
                    max.max(getOffset(belt, vertex));
                }
            }
            const float width  = max.x() - min.x();
            const float length = max.z() - min.z();
            float red;
            video::SColor color(255, get_color(width / 32.0f, &red),
                get_color(length / 32.0f, NULL),
                get_color(frequency / 16.0f, NULL));
            // The same as getBeltLanes in zipper_belt.frag
            const float lanes = std::max(floorf(red * 10.0f + 0.5f), 1.0f);

            for (unsigned int i = 0; i < picture.m_triangles.size() &&
                 vertices.size() + 3 < 65535; i++)
            {
                const Triangle &triangle = picture.m_triangles[i];
                for (unsigned int j = 0; j < 3; j++)
                {
                    const Vec3 offset = getOffset(belt, triangle[j]) - min;
                    Vec3 normal = picture.m_normals[i][j];
                    if (normal.dot(belt.m_normal) < 0.0f)
                        normal = -normal;
                    core::vector3df position = Vec3(triangle[j] +
                        belt.m_normal * BELT_HEIGHT).toIrrVector();
                    core::vector3df local_normal = normal.toIrrVector();
                    to_local.transformVect(position);
                    to_local.rotateVect(local_normal);
                    local_normal.normalize();

                    video::S3DVertexSkinnedMesh vertex = {};
                    vertex.m_position = position;
                    // The highest bits allow to move the texture
                    vertex.m_normal =
                        MiniGLM::compressVector3(local_normal) | 1 << 30;
                    vertex.m_tangent = MiniGLM::quickTangent(vertex.m_normal);
                    color.setAlpha(core::clamp(
                        (int)(offset.z() / length * 255.0f + 0.5f), 0, 255));
                    vertex.m_color = color;
                    vertex.m_all_uvs[0] =
                        MiniGLM::toFloat16(offset.x() / width * lanes);
                    vertex.m_all_uvs[1] =
                        MiniGLM::toFloat16(offset.z() * periods_per_m);
                    vertices.push_back(vertex);
                }
                // The visible side has to be on top
                const u16 first = (u16)(vertices.size() - 3);
                const bool is_up = Vec3(triangle[1] - triangle[0]).cross(
                    triangle[2] - triangle[0]).dot(belt.m_normal) > 0.0f;
                indices.push_back(first);
                indices.push_back(first + (is_up ? 1 : 2));
                indices.push_back(first + (is_up ? 2 : 1));
            }
        }
        if (indices.empty())
            continue;

        Node node;
        node.m_material  = p.first.second;
        node.m_frequency = frequency;
        Material *material =
            material_manager->getMaterialSPM("zipper_belt.png", "");
        if (CVS->isGLSL())
        {
            SP::SPMeshBuffer *buffer = new SP::SPMeshBuffer();
            buffer->setSPMVertices(vertices);
            buffer->setIndices(indices);
            buffer->setSTKMaterial(material);
            buffer->uploadGLMesh();
            SP::SPMesh *mesh = new SP::SPMesh();
            mesh->addSPMeshBuffer(buffer);
            mesh->updateBoundingBox();
            node.m_mesh = mesh;
        }
        else
        {
            GE::GESPMBuffer *buffer = new GE::GESPMBuffer();
            buffer->getVerticesVector() = std::move(vertices);
            buffer->getIndicesVector() = std::move(indices);
            buffer->recalculateBoundingBox();
            material->setMaterialProperties(&buffer->getMaterial(), buffer);
            buffer->getMaterial().setTexture(0, material->getTexture());
            GE::GESPM *mesh = new GE::GESPM();
            mesh->addMeshBuffer(buffer);
            mesh->finalize();
            node.m_mesh = mesh;
            irr_driver->getSceneManager()->getMeshCache()->addMesh(
                ("zipper_belts_" + StringUtils::toString((uint64_t)mesh))
                .c_str(), mesh);
        }
        node.m_node = irr_driver->addMesh(node.m_mesh, "zipper_belts",
                                          p.first.first);
        node.m_node->updateAbsolutePosition();
        m_nodes.push_back(node);
    }
}   // createNodes

// ----------------------------------------------------------------------------
/** Many pads have lamps, because the original pads don't glow. They would hide the
 *  arrows of a belt, some are so bright that the whole pad is white. */
void ZipperBelts::dimLights(scene::ISceneNode *node) const
{
    LightNode *light = dynamic_cast<LightNode*>(node);
    if (light ? light->isPointLight() : node->getType() == scene::ESNT_LIGHT)
    {
        const Vec3 position(node->getAbsolutePosition());
        for (const Belt &belt : m_belts)
        {
            const Vec3 offset = getOffset(belt, position);
            if (fabsf(offset.x()) > belt.m_half_width  + 1.5f ||
                fabsf(offset.z()) > belt.m_half_length + 1.5f ||
                fabsf(offset.y()) > 2.0f)
                continue;
            if (light)
            {
                light->setEnergy(std::min(light->getEnergy(), LIGHT_ENERGY));
            }
            else
            {
                float &energy = ((scene::ILightSceneNode*)node)
                    ->getLightData().Attenuation.X;
                energy = std::min(energy, LIGHT_ENERGY);
            }
            break;
        }
    }
    for (unsigned int i = 0; i < node->getChildren().size(); i++)
        dimLights(node->getChildren()[i]);
}   // dimLights

// ----------------------------------------------------------------------------
/** Uploads the changed indices of a mesh buffer. */
void ZipperBelts::updateIndices(scene::IMeshBuffer *mb)
{
    if (CVS->isGLSL())
    {
        SP::SPMeshBuffer *spmb = dynamic_cast<SP::SPMeshBuffer*>(mb);
        if (spmb)
            spmb->updateGLIndices();
        return;
    }
    GE::GESPMBuffer *spmb = dynamic_cast<GE::GESPMBuffer*>(mb);
    if (spmb)
    {
        spmb->destroyVertexIndexBuffer();
        spmb->createVertexIndexBuffer();
    }
}   // updateIndices

// ----------------------------------------------------------------------------
/** Makes triangles invisible. The physics already has its own copy of them. */
void ZipperBelts::hidePatch(const Patch &patch)
{
    u16 *indices = patch.m_mesh_buffer->getIndices();
    for (unsigned int first : patch.m_first_indices)
        indices[first + 1] = indices[first + 2] = indices[first];
    updateIndices(patch.m_mesh_buffer);
}   // hidePatch

// ----------------------------------------------------------------------------
/** Hides arrows etc. of a node that are painted on a pad. If they are longer than
 *  the pad itself, the belt gets their size. */
void ZipperBelts::hidePictures(scene::ISceneNode *node)
{
    const float margin = 0.6f;
    scene::IMesh *mesh = getMesh(node);
    for (unsigned int i = 0; mesh && i < mesh->getMeshBufferCount(); i++)
    {
        scene::IMeshBuffer *mb = mesh->getMeshBuffer(i);
        const u16 *indices = mb->getIndices();
        // Only few mesh buffers have to be searched thoroughly
        std::set<const Material*> materials;
        for (unsigned int j = 0; j + 2 < mb->getIndexCount(); j += 3)
        {
            if (indices[j] == indices[j + 1])
                continue;
            core::vector3df v = (mb->getPosition(indices[j]) +
                mb->getPosition(indices[j + 1]) +
                mb->getPosition(indices[j + 2])) / 3.0f;
            node->getAbsoluteTransformation().transformVect(v);
            for (const Belt &belt : m_belts)
            {
                const Vec3 offset = getOffset(belt, Vec3(v));
                if (fabsf(offset.x()) > belt.m_half_width + margin ||
                    fabsf(offset.y()) > margin ||
                    fabsf(offset.z()) > belt.m_half_length + 8.0f)
                    continue;
                const Material *material = getMaterial(mb, j);
                if (material && !material->isZipper() &&
                    material->useAlphaChannel())
                    materials.insert(material);
                break;
            }
        }
        for (const Material *material : materials)
        {
            std::vector<Patch> patches;
            findPatches(node, mb, material, &patches);
            for (Patch &patch : patches)
            {
                for (unsigned int j = 0; j < m_belts.size(); j++)
                {
                    const Belt &belt = m_belts[j];
                    Vec3 min(99999.9f), max(-99999.9f);
                    for (const Triangle &triangle : patch.m_triangles)
                    {
                        for (const Vec3 &vertex : triangle)
                        {
                            min.min(getOffset(belt, vertex));
                            max.max(getOffset(belt, vertex));
                        }
                    }
                    if (min.x() < -belt.m_half_width - margin ||
                        max.x() >  belt.m_half_width + margin ||
                        min.y() < -margin || max.y() > margin ||
                        min.z() > 0.0f || max.z() < 0.0f ||
                        max.z() - min.z() > 2.0f * belt.m_half_length + 8.0f)
                        continue;
                    hidePatch(patch);
                    if (max.z() - min.z() >
                        2.0f * (belt.m_half_length + margin))
                        m_pictures[j] = patch;
                    break;
                }
            }
        }
    }
}   // hidePictures
#endif
