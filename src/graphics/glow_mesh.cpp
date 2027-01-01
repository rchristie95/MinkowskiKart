//  MinkowskiKart - a fun racing game with go-kart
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

#include "graphics/glow_mesh.hpp"

#include "graphics/camera/camera.hpp"
#include "graphics/central_settings.hpp"
#include "graphics/irr_driver.hpp"
#include "graphics/material_manager.hpp"
#include "graphics/sp/sp_base.hpp"
#include "graphics/sp/sp_dynamic_draw_call.hpp"
#include "graphics/sp/sp_shader_manager.hpp"
#include "guiengine/engine.hpp"

#ifndef SERVER_ONLY
#include <ge_main.hpp>
#include <ge_material_manager.hpp>
#include <ge_vulkan_dynamic_spm_buffer.hpp>
#endif

#include <ICameraSceneNode.h>
#include <IMeshSceneNode.h>
#include <IVideoDriver.h>
#include <SMesh.h>
#include <SMeshBuffer.h>

#include <algorithm>
#include <cmath>

using namespace irr;

// ----------------------------------------------------------------------------
GlowMesh::GlowMesh(unsigned int max_vertices)
        : m_max_vertices(max_vertices), m_num_vertices(0), m_is_used(false),
          m_node(NULL)
{
#ifndef SERVER_ONLY
    if (GUIEngine::isNoGraphics())
        return;

    if (CVS->isGLSL())
    {
        m_draw_call = std::make_shared<SP::SPDynamicDrawCall>
            (scene::EPT_TRIANGLE_STRIP,
            SP::SPShaderManager::get()->getSPShader("additive_dynamic"),
            material_manager->getDefaultSPMaterial("additive"));
        m_draw_call->getVerticesVector().resize(m_max_vertices);
        for (video::S3DVertexSkinnedMesh& v : m_draw_call->getVerticesVector())
            v.m_normal = 0x1FF << 10;
        m_draw_call->setVisible(false);
        SP::addDynamicDrawCall(m_draw_call);
    }
    else
    {
        // The strip as single triangles, all of them are visible from behind
        std::vector<uint16_t> indices;
        indices.reserve((m_max_vertices - 2) * 3);
        for (unsigned i = 0; i + 2 < m_max_vertices; i++)
        {
            indices.push_back((uint16_t)i);
            indices.push_back((uint16_t)(i + 1));
            indices.push_back((uint16_t)(i + 2));
        }
        scene::IMeshBuffer* buffer = NULL;
        if (irr_driver->getVideoDriver()->getDriverType() == video::EDT_VULKAN)
        {
            buffer = new GE::GEVulkanDynamicSPMBuffer();
            video::S3DVertexSkinnedMesh v;
            v.m_normal = 0x1FF << 10;
            v.m_color = video::SColor(0);
            std::vector<video::S3DVertexSkinnedMesh> vertices(m_max_vertices, v);
            buffer->append(vertices.data(), vertices.size(), indices.data(),
                indices.size());
            buffer->getMaterial().MaterialType =
                GE::GEMaterialManager::getIrrMaterialType("additive");
        }
        else
        {
            buffer = new scene::SMeshBuffer();
            video::S3DVertex v;
            v.Normal = core::vector3df(0, 1, 0);
            v.Color = video::SColor(0);
            std::vector<video::S3DVertex> vertices(m_max_vertices, v);
            buffer->append(vertices.data(), vertices.size(), indices.data(),
                indices.size());
            buffer->getMaterial().MaterialType =
                video::EMT_TRANSPARENT_ADD_COLOR;
            buffer->getMaterial().Lighting = false;
            buffer->getMaterial().ZWriteEnable = false;
        }
        buffer->getMaterial().BackfaceCulling = false;
        buffer->setHardwareMappingHint(scene::EHM_STREAM);
        buffer->recalculateBoundingBox();

        scene::SMesh* mesh = new scene::SMesh();
        mesh->addMeshBuffer(buffer);
        mesh->setBoundingBox(buffer->getBoundingBox());
        buffer->drop();
        m_node = static_cast<scene::IMeshSceneNode*>(
            irr_driver->addMesh(mesh, "glow"));
        mesh->drop();
        m_node->setVisible(false);
    }
#endif
}   // GlowMesh

// ----------------------------------------------------------------------------
GlowMesh::~GlowMesh()
{
#ifndef SERVER_ONLY
    if (m_draw_call)
        m_draw_call->removeFromSP();
    if (m_node)
        irr_driver->removeNode(m_node);
#endif
}   // ~GlowMesh

// ----------------------------------------------------------------------------
void GlowMesh::hide()
{
#ifndef SERVER_ONLY
    if (m_draw_call)
        m_draw_call->setVisible(false);
    if (m_node)
        m_node->setVisible(false);
#endif
}   // hide

// ----------------------------------------------------------------------------
/** For a mesh that only one camera sees. After end(), before each camera. */
void GlowMesh::show(bool is_shown)
{
#ifndef SERVER_ONLY
    if (m_draw_call)
        m_draw_call->setVisible(is_shown && m_is_used);
    if (m_node)
        m_node->setVisible(is_shown && m_is_used);
#endif
}   // show

// ----------------------------------------------------------------------------
/** Mixes two colors, f is between 0 (only a) and 1 (only b). */
video::SColorf GlowMesh::mix(const video::SColorf& a, const video::SColorf& b,
                             float f)
{
    f = std::min(1.0f, std::max(0.0f, f));
    return video::SColorf(a.r + (b.r - a.r) * f, a.g + (b.g - a.g) * f,
                          a.b + (b.b - a.b) * f);
}   // mix

// ----------------------------------------------------------------------------
void GlowMesh::begin()
{
    m_num_vertices = 0;
#ifndef SERVER_ONLY
    // All ribbons face the camera
    Camera* camera = Camera::getNumCameras() > 0 ? Camera::getCamera(0) : NULL;
    if (camera && camera->getCameraSceneNode())
        m_eye = camera->getCameraSceneNode()->getAbsolutePosition();
#endif
}   // begin

// ----------------------------------------------------------------------------
/** For a mesh that is only seen by a camera at eye. */
void GlowMesh::begin(const core::vector3df& eye)
{
    m_num_vertices = 0;
    m_eye = eye;
}   // begin

// ----------------------------------------------------------------------------
void GlowMesh::addVertex(const core::vector3df& position,
                         const video::SColorf& color, float brightness)
{
#ifndef SERVER_ONLY
    if (m_num_vertices >= m_max_vertices)
        return;
    auto get = [brightness](float f)->u32
    {
        return (u32)std::min(255.0f, std::max(0.0f, f * brightness * 255.0f));
    };
    video::SColor c(255, get(color.r), get(color.g), get(color.b));
    const unsigned i = m_num_vertices++;
    if (m_draw_call)
    {
        m_draw_call->getSPMVertex()[i].m_position = position;
        m_draw_call->getSPMVertex()[i].m_color = c;
    }
    else if (m_node)
    {
        scene::IMeshBuffer* buffer = m_node->getMesh()->getMeshBuffer(0);
        buffer->getPosition(i) = position;
        if (irr_driver->getVideoDriver()->getDriverType() == video::EDT_VULKAN)
            ((video::S3DVertexSkinnedMesh*)buffer->getVertices())[i].m_color = c;
        else
            ((video::S3DVertex*)buffer->getVertices())[i].Color = c;
    }
#endif
}   // addVertex

// ----------------------------------------------------------------------------
/** Adds ribbon, which is brightest in the middle and fades to its edges. */
void GlowMesh::addRibbon(const std::vector<Point>& ribbon,
                         float brightness)
{
    const int count = (int)ribbon.size();
    // Both halves, each with two vertices to separate it from others
    if (count < 2 || m_num_vertices + 2 * (2 * count + 2) > m_max_vertices)
        return;
    for (int half = 0; half < 2; half++)
    {
        for (int i = 0; i < count; i++)
        {
            const Point& p = ribbon[i];
            core::vector3df side =
                (ribbon[std::min(i + 1, count - 1)].m_position -
                 ribbon[std::max(i - 1, 0)].m_position)
                .crossProduct(m_eye - p.m_position);
            if (side.getLengthSQ() > 1e-8f)
                side.normalize();
            const core::vector3df edge = p.m_position +
                side * (half == 0 ? -p.m_half_width : p.m_half_width);
            if (i == 0)
                addVertex(edge, p.m_color, 0.0f);
            addVertex(edge, p.m_color, 0.0f);
            addVertex(p.m_position, p.m_color, brightness);
            if (i == count - 1)
                addVertex(p.m_position, p.m_color, 0.0f);
        }
    }
}   // addRibbon

// ----------------------------------------------------------------------------
/** Adds a star of crossing rays which always faces the camera. */
void GlowMesh::addFlare(const core::vector3df& position, float size,
                          const video::SColorf& color, float brightness, float angle)
{
    core::vector3df view = m_eye - position;
    if (view.getLengthSQ() < 1e-4f || size <= 0.0f)
        return;
    view.normalize();
    core::vector3df right = view.crossProduct(core::vector3df(0, 1, 0));
    if (right.getLengthSQ() < 1e-6f)
        right = core::vector3df(1, 0, 0);
    right.normalize();
    const core::vector3df up = right.crossProduct(view);
    constexpr int RAYS = 4, FLARE_POINTS = 7;
    const video::SColorf WHITE(1.0f, 1.0f, 1.0f);
    std::vector<Point> ribbon;
    for (int ray = 0; ray < RAYS; ray++)
    {
        const float ray_angle = core::PI * ray / RAYS + angle;
        // Every other ray is short and wide, which gives a round glow
        const bool is_glow = ray % 2 == 1;
        const core::vector3df direction = (right * std::cos(ray_angle) +
            up * std::sin(ray_angle)) * (is_glow ? size * 0.55f : size);
        ribbon.clear();
        for (int i = 0; i < FLARE_POINTS; i++)
        {
            const float t = 2.0f * i / (FLARE_POINTS - 1) - 1.0f;
            const float fade = (1.0f - t * t) * (1.0f - t * t);
            Point p;
            p.m_position = position + direction * t;
            p.m_half_width = size * (is_glow ? 0.5f : 0.09f) *
                std::sqrt(1.0f - t * t);
            p.m_color = mix(color, WHITE, is_glow ? 0.0f : fade * 0.4f);
            p.m_color.r *= fade;
            p.m_color.g *= fade;
            p.m_color.b *= fade;
            ribbon.push_back(p);
        }
        addRibbon(ribbon, brightness * (is_glow ? 0.45f : 1.0f));
    }
}   // addFlare

// ----------------------------------------------------------------------------
void GlowMesh::end()
{
#ifndef SERVER_ONLY
    const bool visible = m_num_vertices > 0;
    m_is_used = visible;
    core::aabbox3df box;
    // Shrink the part that is not used to a point
    core::vector3df last;
    if (visible)
    {
        last = m_node ? m_node->getMesh()->getMeshBuffer(0)
            ->getPosition(m_num_vertices - 1) : m_draw_call ?
            m_draw_call->getSPMVertex()[m_num_vertices - 1].m_position : last;
        while (m_num_vertices < m_max_vertices)
            addVertex(last, video::SColorf(), 0.0f);
    }
    if (m_draw_call)
    {
        m_draw_call->setVisible(visible);
        m_draw_call->setUpdateOffset(0);
        m_draw_call->recalculateBoundingBox();
    }
    if (m_node)
    {
        m_node->setVisible(visible);
        scene::IMesh* mesh = m_node->getMesh();
        scene::IMeshBuffer* buffer = mesh->getMeshBuffer(0);
        buffer->recalculateBoundingBox();
        buffer->setDirtyOffset(0, scene::EBT_VERTEX);
        mesh->setBoundingBox(buffer->getBoundingBox());
    }
#endif
}   // end
