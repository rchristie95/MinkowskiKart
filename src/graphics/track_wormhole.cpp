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
//
//  You should have received a copy of the GNU General Public License
//  along with this program; if not, write to the Free Software
//  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

#ifndef SERVER_ONLY
#include "graphics/track_wormhole.hpp"

#include "graphics/camera/camera.hpp"
#include "graphics/central_settings.hpp"
#include "graphics/irr_driver.hpp"
#include "graphics/material.hpp"
#include "graphics/material_manager.hpp"
#include "graphics/sp/sp_base.hpp"
#include "graphics/sp/sp_dynamic_draw_call.hpp"
#include "graphics/sp/sp_shader_manager.hpp"
#include "io/xml_node.hpp"
#include "mini_glm.hpp"
#include "utils/log.hpp"
#include "utils/string_utils.hpp"
#include "utils/test_env.hpp"

#include <ge_main.hpp>
#include <ge_material_manager.hpp>
#include <ge_vulkan_dynamic_spm_buffer.hpp>

#include <ICameraSceneNode.h>
#include <IMeshSceneNode.h>
#include <IVideoDriver.h>
#include <SMesh.h>
#include <SMeshBuffer.h>

#include <algorithm>
#include <array>
#include <cmath>

using namespace irr;

namespace
{
    const int   RINGS    = 56;
    const int   SEGMENTS = 72;
    const int   MAX_VERTICES = (RINGS - 1) * (2 * (SEGMENTS + 1) + 2);
    /** Length of the throat, in radii. The longer, the more often light goes
     *  around it, and the smaller the other world looks. This is only for the
     *  picture: the road is longer. */
    const float THROAT = 0.6f;
    /** Light that is turned by more than this isn't told apart any more. */
    const float MAX_TURN = 3.0f * core::PI;
    /** Vertices are not closer to the camera, whose near plane is at 1 m. */
    const float MIN_DISTANCE = 2.5f;
    /** Radius around the axis at which the inside is drawn. */
    const float INSIDE_RADIUS = 8.2f;
    /** Ripples of space on the wall of the throat. They stay at their places, so
     *  that a kart is seen to rush through. */
    const float RIPPLE_TURN = 0.30f, RIPPLE_LENGTH = 26.0f, RIPPLE_SHADE = 0.08f;
    /** Where the world behind a camera begins to be a picture, and where nothing else is
     *  seen of it any more, in metres behind the front of the first sphere. Karts are
     *  moved when they are 2 radii behind it, and the camera is up to 14 m behind them. */
    const float FADE_START = 0.0f, FADE_END = 5.5f;
    /** The lens around a mouth ends when a camera is this close to the sphere. Then its
     *  rim is hardly in the picture any more. */
    const float LENS_START = 4.0f, LENS_END = 1.0f;
    /** The mouths are seen from this far. */
    const float MAX_DISTANCE = 500.0f;
    /** The places are further above each other than this. */
    const float MAX_HEIGHT = 150.0f;
    /** How far a camera sees the road in the passage. Before the middle it sees it up
     *  to there, where the other world begins to look different. */
    const float SIGHT = 25.0f;
    /** The fringes at the rim are this strong for a mouth of 1 m, compared with those
     *  of the power-up. */
    const float FRINGE = 1.75f;

    // ------------------------------------------------------------------------
    float smooth(float x)
    {
        x = std::max(0.0f, std::min(1.0f, x));
        return x * x * (3.0f - 2.0f * x);
    }   // smooth

    // ------------------------------------------------------------------------
    /** Turns v like the smallest rotation that turns a to b. All have length 1. */
    Vec3 turn(const Vec3& v, const Vec3& a, const Vec3& b)
    {
        const Vec3 sum = a + b;
        const float k = 1.0f + a.dot(b);
        if (k < 0.001f)
            return v;
        return v - sum * (sum.dot(v) / k) + b * (2.0f * a.dot(v));
    }   // turn

    // ------------------------------------------------------------------------
    /** Any two directions that are orthogonal to axis, the second one upwards. */
    void getSides(const Vec3& axis, Vec3* side, Vec3* up)
    {
        *side = Vec3(0.0f, 1.0f, 0.0f).cross(axis);
        if (side->length2() < 0.0001f)
            *side = Vec3(1.0f, 0.0f, 0.0f);
        side->normalize();
        *up = axis.cross(*side);
    }   // getSides

    // ------------------------------------------------------------------------
    struct Ring
    {
        /** Angle to the axis at the throat, and by how much light is turned. */
        float m_angle, m_turn;
    };

    // ------------------------------------------------------------------------
    /** Chooses angles between 0 and 90 degrees, closer together where the
     *  direction of the light changes fast.
     *  \param get_turn Returns the angle on the other side for an angle here. */
    template<typename F> void getRings(std::array<Ring, RINGS>* rings, F get_turn)
    {
        const int STEPS = 400;
        std::array<Ring, STEPS + 1> table;
        std::array<float, STEPS + 1> sum;
        for (int i = 0; i <= STEPS; i++)
        {
            const float angle = 0.5f * core::PI * i / STEPS;
            const float turned = i == STEPS ? MAX_TURN :
                std::min(MAX_TURN, get_turn(angle));
            table[i] = { angle, turned };
            sum[i] = angle + 0.4f * turned;
        }
        int j = 0;
        for (int i = 0; i < RINGS; i++)
        {
            const float wanted = sum[STEPS] * i / (RINGS - 1);
            while (j < STEPS - 1 && sum[j + 1] < wanted)
                j++;
            const float f = std::max(0.0f, std::min(1.0f, (wanted - sum[j]) /
                std::max(1e-6f, sum[j + 1] - sum[j])));
            (*rings)[i].m_angle = table[j].m_angle +
                (table[j + 1].m_angle - table[j].m_angle) * f;
            (*rings)[i].m_turn = table[j].m_turn +
                (table[j + 1].m_turn - table[j].m_turn) * f;
        }
    }   // getRings

    // ------------------------------------------------------------------------
    /** Light that went around for long is dimmer. */
    float getBrightness(float turned)
    {
        return 1.0f - 0.45f * smooth((turned - core::PI) / (MAX_TURN - core::PI));
    }   // getBrightness

    // ------------------------------------------------------------------------
    /** Debug: MK_PANORAMA="x y z, x y z" shows the six sides of a cube around
     *  each place, one after the other, to make the pictures for the mouths. */
    const char* getPanoramaPlace()
    {
        static const char* place = testEnv("MK_PANORAMA");
        return place;
    }   // getPanoramaPlace
}   // namespace

// ============================================================================
/** A picture of a whole world on a grid that is computed for each frame. */
class TrackWormhole::ViewMesh : public NoCopy
{
private:
    std::shared_ptr<SP::SPDynamicDrawCall> m_draw_call;
    scene::IMeshSceneNode* m_node;
    int   m_num_vertices;
    float m_last_u;
    bool  m_is_used;

    // ------------------------------------------------------------------------
    void add(const Vec3& position, float u, float v, video::SColor color)
    {
        if (m_num_vertices >= MAX_VERTICES)
            return;
        const int i = m_num_vertices++;
        const core::vector3df p = position.toIrrVector();
        if (m_draw_call || irr_driver->getVideoDriver()->getDriverType() ==
            video::EDT_VULKAN)
        {
            video::S3DVertexSkinnedMesh& vertex = m_draw_call ?
                m_draw_call->getSPMVertex()[i] :
                ((video::S3DVertexSkinnedMesh*)m_node->getMesh()
                ->getMeshBuffer(0)->getVertices())[i];
            vertex.m_position = p;
            vertex.m_color = color;
            vertex.m_all_uvs[0] = MiniGLM::toFloat16(u);
            vertex.m_all_uvs[1] = MiniGLM::toFloat16(v);
        }
        else
        {
            video::S3DVertex& vertex = ((video::S3DVertex*)m_node->getMesh()
                ->getMeshBuffer(0)->getVertices())[i];
            vertex.Pos = p;
            vertex.Color = color;
            vertex.TCoords = core::vector2df(u, v);
        }
    }   // add

public:
    // ------------------------------------------------------------------------
    ViewMesh(const std::string& picture)
        : m_node(NULL), m_num_vertices(0), m_last_u(0.0f), m_is_used(false)
    {
        Material* material = material_manager->getMaterial(picture);
        if (CVS->isGLSL())
        {
            m_draw_call = std::make_shared<SP::SPDynamicDrawCall>(
                scene::EPT_TRIANGLE_STRIP,
                SP::SPShaderManager::get()->getSPShader("alphablend_dynamic"),
                material);
            m_draw_call->getVerticesVector().resize(MAX_VERTICES);
            for (video::S3DVertexSkinnedMesh& v : m_draw_call->getVerticesVector())
                v.m_normal = 0x1FF << 10;
            m_draw_call->setVisible(false);
            SP::addDynamicDrawCall(m_draw_call);
            return;
        }
        std::vector<uint16_t> indices;
        indices.reserve((MAX_VERTICES - 2) * 3);
        for (int i = 0; i + 2 < MAX_VERTICES; i++)
        {
            indices.push_back((uint16_t)i);
            indices.push_back((uint16_t)(i + 1));
            indices.push_back((uint16_t)(i + 2));
        }
        const bool is_vulkan =
            irr_driver->getVideoDriver()->getDriverType() == video::EDT_VULKAN;
        scene::IMeshBuffer* buffer = NULL;
        if (is_vulkan)
        {
            buffer = new GE::GEVulkanDynamicSPMBuffer();
            video::S3DVertexSkinnedMesh v;
            v.m_normal = 0x1FF << 10;
            std::vector<video::S3DVertexSkinnedMesh> vertices(MAX_VERTICES, v);
            buffer->append(vertices.data(), vertices.size(), indices.data(),
                indices.size());
        }
        else
        {
            buffer = new scene::SMeshBuffer();
            video::S3DVertex v;
            v.Normal = core::vector3df(0, 1, 0);
            std::vector<video::S3DVertex> vertices(MAX_VERTICES, v);
            buffer->append(vertices.data(), vertices.size(), indices.data(),
                indices.size());
        }
        video::SMaterial& m = buffer->getMaterial();
        material->setMaterialProperties(&m, buffer);
        m.setTexture(0, material->getTexture());
        m.BackfaceCulling = false;
        if (is_vulkan)
        {
            m.MaterialType =
                GE::GEMaterialManager::getIrrMaterialType("alphablend");
        }
        else
        {
            m.MaterialType = video::EMT_SOLID;
            m.Lighting = false;
        }
        buffer->setHardwareMappingHint(scene::EHM_STREAM);
        buffer->recalculateBoundingBox();
        scene::SMesh* mesh = new scene::SMesh();
        mesh->addMeshBuffer(buffer);
        mesh->setBoundingBox(buffer->getBoundingBox());
        buffer->drop();
        m_node = static_cast<scene::IMeshSceneNode*>(
            irr_driver->addMesh(mesh, "wormhole"));
        mesh->drop();
        m_node->setVisible(false);
    }   // ViewMesh
    // ------------------------------------------------------------------------
    ~ViewMesh()
    {
        if (m_draw_call)
            m_draw_call->removeFromSP();
        if (m_node)
            irr_driver->removeNode(m_node);
    }   // ~ViewMesh
    // ------------------------------------------------------------------------
    void begin()                                       { m_num_vertices = 0; }
    // ------------------------------------------------------------------------
    /** \param direction Where the light comes from in the other world.
     *  \param is_first, is_last If it is at an end of a strip. */
    void addVertex(const Vec3& position, const Vec3& direction, float brightness,
                   float alpha, bool is_first, bool is_last)
    {
        float u = 0.5f + std::atan2(direction.getX(), direction.getZ()) /
            (2.0f * core::PI);
        // Not backwards through the whole picture at its left and right edges
        if (!is_first)
            u += std::floor(m_last_u - u + 0.5f);
        m_last_u = u;
        const float v = 0.5f - std::asin(std::max(-1.0f, std::min(1.0f,
            direction.getY()))) / core::PI;
        const u32 c = (u32)(255.0f * brightness);
        const video::SColor color((u32)(255.0f * alpha), c, c, c);
        // Edges of strips are doubled, so that nothing is drawn between them
        if (is_first)
            add(position, u, v, color);
        add(position, u, v, color);
        if (is_last)
            add(position, u, v, color);
    }   // addVertex
    // ------------------------------------------------------------------------
    void end()
    {
        m_is_used = m_num_vertices > 0;
        if (!m_is_used)
            return;
        if (m_draw_call)
        {
            m_draw_call->setUpdateOffset(0);
            m_draw_call->recalculateBoundingBox();
            return;
        }
        scene::IMesh* mesh = m_node->getMesh();
        scene::IMeshBuffer* buffer = mesh->getMeshBuffer(0);
        buffer->recalculateBoundingBox();
        buffer->setDirtyOffset(0, scene::EBT_VERTEX);
        mesh->setBoundingBox(buffer->getBoundingBox());
    }   // end
    // ------------------------------------------------------------------------
    /** Each camera only sees its own meshes. */
    void show(bool is_shown)
    {
        if (m_draw_call)
            m_draw_call->setVisible(is_shown && m_is_used);
        if (m_node)
            m_node->setVisible(is_shown && m_is_used);
    }   // show
};   // ViewMesh

// ============================================================================
TrackWormhole::TrackWormhole(const XMLNode& node)
             : m_passage(node)
{
    node.get("view-from", &m_picture_from);
    node.get("view-to",   &m_picture_to);
}   // TrackWormhole

// ----------------------------------------------------------------------------
TrackWormhole::~TrackWormhole()
{
}   // ~TrackWormhole

// ----------------------------------------------------------------------------
/** Finds where a camera is on the way through.
 *  \param way Metres from the front of the first sphere, 0 at all of its surface.
 *  \param beside How far it is from the middle of the way.
 *  \return False if it is in one of the worlds and not inside of a mouth. */
bool TrackWormhole::findInside(const Vec3& eye, float* way, Vec3* beside) const
{
    const float length = m_passage.getLength(), radius = m_passage.getRadius();
    for (int i = WormholePassage::WORLD_FROM; i <= WormholePassage::WORLD_TO; i++)
    {
        *way = m_passage.getWay(eye, (WormholePassage::Place)i, beside);
        const float behind = i == WormholePassage::WORLD_FROM ? *way :
            i == WormholePassage::WORLD_TO ? length - *way : 0.5f * length;
        if (beside->length() < INSIDE_RADIUS - 0.5f && behind > FADE_START &&
            (i == WormholePassage::PASSAGE || behind < 2.0f * radius + SIGHT))
        {
            // The sphere begins later beside the axis. In the middle it doesn't matter
            const float b = std::min(beside->length(), 0.95f * radius);
            const float front = radius - std::sqrt(radius * radius - b * b);
            const float half = 0.5f * length;
            const float k = half / (half - front);
            *way = *way < half ? (*way - front) * k :
                                 length - (length - *way - front) * k;
            if (*way > 0.0f && *way < length)
                return true;
        }
    }
    return false;
}   // findInside

// ----------------------------------------------------------------------------
/** From 0 where only the real world is seen to 1 in the passage. */
float TrackWormhole::getInsideShare(float way) const
{
    return std::max(0.0f, std::min(1.0f,
        (std::min(way, m_passage.getLength() - way) - FADE_START) /
        (FADE_END - FADE_START)));
}   // getInsideShare

// ----------------------------------------------------------------------------
/** The world behind a mouth, for a camera in front of it. Light that meets the sphere
 *  goes through the throat and leaves the other sphere at the same place, mirrored along
 *  the axis. When the camera gets to the sphere, this is the same as drawInside. It is
 *  drawn on the back of the sphere, so karts and the road are seen to go in.
 *  \param is_to Which mouth it is.
 *  \param all All mouths that this camera sees. A nearer one hides this one. */
void TrackWormhole::drawOutside(ViewMesh* mesh, const Vec3& eye, bool is_to,
                                const std::vector<Mouth>& all) const
{
    const Vec3& axis = m_passage.getAxis();
    const float radius = m_passage.getRadius();
    const Vec3 offset = eye - m_passage.getMouth(is_to);
    if (offset.length() > MAX_DISTANCE || std::fabs(offset.getY()) > MAX_HEIGHT)
        return;
    const float distance = std::max(offset.length(), 1.001f * radius);
    auto mirror = [&axis](const Vec3& v) { return v - axis * (2.0f * v.dot(axis)); };
    const Vec3 here  = offset.normalized() * -1.0f;
    const Vec3 there = mirror(here) * -1.0f;
    // Between the direction that the camera sees and that to the centre
    auto get_seen = [=](float angle)
        { return std::asin(std::min(1.0f, radius * std::sin(angle) / distance)); };
    // Transparent things aren't sorted, so what is behind a nearer mouth is left out
    auto is_hidden = [&](const Vec3& direction)
    {
        for (const Mouth& mouth : all)
        {
            if (mouth.m_distance >= offset.length() - 0.1f)
                continue;
            const float sine = mouth.m_radius / mouth.m_distance;
            if (sine >= 1.0f || direction.dot(mouth.m_centre - eye) >
                mouth.m_distance * std::sqrt(1.0f - sine * sine))
                return true;
        }
        return false;
    };
    std::array<Ring, RINGS> rings;
    getRings(&rings, [&](float angle)
        { return 2.0f * angle - get_seen(angle) + THROAT * std::tan(angle); });

    Vec3 side, up;
    getSides(here, &side, &up);
    for (int i = 0; i + 1 < RINGS; i++)
    {
        for (int j = 0; j <= SEGMENTS; j++)
        {
            const float a = 2.0f * core::PI * j / SEGMENTS;
            const Vec3 aside = side * std::cos(a) + up * std::sin(a);
            const Vec3 aside_there = mirror(aside);
            for (int k = i; k <= i + 1; k++)
            {
                const Ring& ring = rings[k];
                const float seen = get_seen(ring.m_angle);
                const float reach = std::max(MIN_DISTANCE, distance *
                    std::cos(seen) + radius * std::cos(ring.m_angle));
                const Vec3 direction = here * std::cos(seen) + aside * std::sin(seen);
                mesh->addVertex(eye + direction * reach,
                    there * std::cos(ring.m_turn) + aside_there * std::sin(ring.m_turn),
                    getBrightness(ring.m_turn), is_hidden(direction) ? 0.0f : 1.0f,
                    j == 0 && k == i,
                    j == SEGMENTS && k == i + 1);
            }
        }
    }
}   // drawOutside

// ----------------------------------------------------------------------------
/** One of the two worlds, for a camera inside of the wormhole.
 *  \param along, from_axis See findInside.
 *  \param is_ahead True for the world behind the second mouth. */
void TrackWormhole::drawInside(ViewMesh* mesh, const Vec3& eye, float along,
                               const Vec3& from_axis, bool is_ahead) const
{
    const Vec3& axis = m_passage.getAxis();
    const float length = m_passage.getLength(), radius = m_passage.getRadius();
    const float progress = std::max(0.0f, std::min(1.0f, along / length));
    // The world shows itself through the rest of the throat
    const float rest = THROAT * (is_ahead ? 1.0f - progress : progress);
    // At the ends, the world on this side is the real one
    const bool is_other = is_ahead == (progress < 0.5f);
    const float alpha = is_other ? 1.0f : smooth(getInsideShare(along));
    if (alpha <= 0.0f)
        return;
    std::array<Ring, RINGS> rings;
    getRings(&rings, [rest](float angle)
        { return angle + rest * std::tan(angle); });

    // How far the camera is beside the axis is kept in the throat as an angle, and
    // the direction outwards changes on the way, see drawMouth
    Vec3 beside = from_axis / radius;
    if (beside.length() > 0.95f)
        beside *= 0.95f / beside.length();
    auto get_outwards = [&](float f)
    {
        return Vec3(axis * std::sqrt(1.0f - beside.length2()) +
                    beside * (2.0f * f - 1.0f)).normalized();
    };
    const float sign = is_ahead ? 1.0f : -1.0f;
    // No ripples at the ends, where the real world is seen
    const float ripples = smooth(4.0f * progress) * smooth(4.0f - 4.0f * progress);
    const Vec3 here  = get_outwards(progress) * sign;
    const Vec3 there = get_outwards(is_ahead ? 1.0f : 0.0f) * sign;

    // Everything of the other world is hidden by a tube around the road
    const float first = std::min(0.5f * length, along - SIGHT);
    const float last  = std::max(0.5f * length, along + SIGHT);
    const float depth = std::min(along, length - along);
    const float sphere = 1.0f - smooth(depth / (0.8f * radius));
    const Vec3 from_mouth = from_axis +
        axis * (progress < 0.5f ? along - radius : along - length + radius);
    auto get_reach = [&](const Vec3& direction)
    {
        const float speed = direction.dot(axis);
        float reach = 1000.0f;
        if (std::fabs(speed) > 0.001f)
            reach = ((speed > 0.0f ? last : first) - along) / speed;
        const Vec3 away = direction - axis * speed;
        const float a = away.length2(), b = away.dot(from_axis);
        const float c = from_axis.length2() - INSIDE_RADIUS * INSIDE_RADIUS;
        if (a > 1e-6f && c < 0.0f)
            reach = std::min(reach, (-b + std::sqrt(b * b - a * c)) / a);
        if (is_other && sphere > 0.0f)
        {
            // At first it is on the back of the sphere, as in drawOutside
            const float d = from_mouth.dot(direction);
            const float back = -d + std::sqrt(std::max(0.0f, d * d -
                from_mouth.length2() + radius * radius));
            reach += (back - reach) * sphere;
        }
        return std::max(MIN_DISTANCE, reach);
    };

    Vec3 side, up;
    getSides(here, &side, &up);
    for (int i = 0; i + 1 < RINGS; i++)
    {
        for (int j = 0; j <= SEGMENTS; j++)
        {
            const float a = 2.0f * core::PI * j / SEGMENTS;
            const Vec3 aside = side * std::cos(a) + up * std::sin(a);
            const Vec3 aside_there = turn(aside, here, there);
            for (int k = i; k <= i + 1; k++)
            {
                const Ring& ring = rings[k];
                const Vec3 direction = here * std::cos(ring.m_angle) +
                    aside * std::sin(ring.m_angle);
                // Where this direction meets the wall
                const float sine = std::sin(ring.m_angle);
                const float wall = along + sign * std::min(80.0f,
                    INSIDE_RADIUS * std::cos(ring.m_angle) / std::max(0.01f, sine));
                const float wave = ripples * sine * sine * std::sin(2.0f *
                    core::PI * wall / RIPPLE_LENGTH + sign * 3.0f * a);
                const float turned = ring.m_turn + RIPPLE_TURN * wave;
                mesh->addVertex(eye + direction * get_reach(direction),
                    there * std::cos(turned) + aside_there * std::sin(turned),
                    getBrightness(ring.m_turn) * (1.0f - RIPPLE_SHADE *
                    (ripples * sine * sine - wave)), alpha,
                    j == 0 && k == i,
                    j == SEGMENTS && k == i + 1);
            }
        }
    }
}   // drawInside

// ----------------------------------------------------------------------------
/** Computes what each camera sees now.
 *  \param all All wormholes of the track. */
void TrackWormhole::updateGraphics(
    const std::vector<std::shared_ptr<TrackWormhole> >& all)
{
    const unsigned int count = Camera::getNumCameras();
    while (m_meshes.size() < count)
    {
        m_meshes.emplace_back();
        m_meshes.back().m_from.reset(new ViewMesh(m_picture_from));
        m_meshes.back().m_to.reset(new ViewMesh(m_picture_to));
    }
    for (unsigned int i = 0; i < count; i++)
    {
        ViewMesh* mesh_from = m_meshes[i].m_from.get();
        ViewMesh* mesh_to   = m_meshes[i].m_to.get();
        mesh_from->begin();
        mesh_to->begin();
        const Vec3 eye(Camera::getCamera(i)->getCameraSceneNode()->getPosition());
        float way;
        Vec3 beside;
        if (!getPanoramaPlace())
        {
            if (findInside(eye, &way, &beside))
            {
                drawInside(mesh_from, eye, way, beside, false);
                drawInside(mesh_to,   eye, way, beside, true);
            }
            else
            {
                std::vector<Mouth> mouths;
                for (const auto& wormhole : all)
                    wormhole->addMouths(eye, &mouths);
                // Each mouth shows the world of the other one
                drawOutside(mesh_to,   eye, false, mouths);
                drawOutside(mesh_from, eye, true,  mouths);
            }
        }
        mesh_from->end();
        mesh_to->end();
    }
}   // updateGraphics

// ----------------------------------------------------------------------------
/** Called before the picture of each camera is drawn. */
void TrackWormhole::selectCamera(unsigned int camera_id)
{
    for (unsigned int i = 0; i < m_meshes.size(); i++)
    {
        m_meshes[i].m_from->show(i == camera_id);
        m_meshes[i].m_to->show(i == camera_id);
    }
}   // selectCamera

// ----------------------------------------------------------------------------
/** Adds the mouths that a camera sees. If it is in one, that has the strength 0, and
 *  nothing else is seen through it. The lens in spacetime_effects.frag
 *  bends the light of the world around them. */
void TrackWormhole::addMouths(const Vec3& eye, std::vector<Mouth>* mouths) const
{
    if (getPanoramaPlace())
        return;
    float way;
    Vec3 beside;
    const bool is_inside = findInside(eye, &way, &beside);
    for (bool is_to : { false, true })
    {
        const Vec3& centre = m_passage.getMouth(is_to);
        const float distance = eye.distance(centre);
        const float strength = is_inside ? 0.0f : smooth((distance - m_passage.getRadius() -
            LENS_END) / (LENS_START - LENS_END));
        if (distance < MAX_DISTANCE &&
            std::fabs(eye.getY() - centre.getY()) < MAX_HEIGHT)
        {
            mouths->push_back({ centre, m_passage.getRadius(), strength *
                smooth((MAX_DISTANCE - distance) / 100.0f), distance });
        }
    }
}   // addMouths

// ----------------------------------------------------------------------------
/** Sets the two nearest mouths as the lenses of the next picture. */
void TrackWormhole::showMouths(std::vector<Mouth> mouths)
{
    std::sort(mouths.begin(), mouths.end(), [](const Mouth& a, const Mouth& b)
        { return a.m_distance < b.m_distance; });
    std::array<float, 12> data = {{ 0.0f }};
    for (size_t i = 0; i < std::min<size_t>(mouths.size(), 2); i++)
    {
        const Mouth& mouth = mouths[i];
        if (mouth.m_strength <= 0.0f)
            break;
        for (int j = 0; j < 3; j++)
            data[4 * i + j] = mouth.m_centre[j];
        data[4 * i + 3] = mouth.m_radius;
        data[8 + i] = mouth.m_strength;
        data[10] = std::min(1.0f, FRINGE / std::sqrt(mouth.m_radius));
    }
    SP::setTrackMouths(data.data());
}   // showMouths

// ----------------------------------------------------------------------------
/** Debug: moves the camera for MK_PANORAMA. The sides are +z, +x, -z, -x, up and
 *  down, and each stays for 12 frames. The first one stays longer.
 *  \return True if that is used. */
bool TrackWormhole::updateTestCamera()
{
    if (!getPanoramaPlace() || Camera::getNumCameras() == 0)
        return false;
    static int frame = 0;
    static std::vector<core::vector3df> places;
    if (places.empty())
    {
        for (const std::string& s : StringUtils::split(
            std::string(getPanoramaPlace()), ','))
        {
            core::vector3df p;
            sscanf(s.c_str(), "%f %f %f", &p.X, &p.Y, &p.Z);
            places.push_back(p);
        }
    }
    const int count = 6 * (int)places.size();
    const int picture = std::max(0, std::min(count - 1, (frame - 60) / 12));
    const int side = picture % 6;
    if (frame >= 60 && frame < 60 + 12 * count && (frame - 60) % 12 == 8)
    {
        Log::info("TrackWormhole", "Panorama %d", picture);
        irr_driver->requestScreenshot();
    }
    frame++;
    const core::vector3df eye = places[picture / 6];
    const core::vector3df sides[6] = { core::vector3df(0, 0, 1),
        core::vector3df(1, 0, 0), core::vector3df(0, 0, -1),
        core::vector3df(-1, 0, 0), core::vector3df(0, 1, 0),
        core::vector3df(0, -1, 0) };
    scene::ICameraSceneNode* node = Camera::getCamera(0)->getCameraSceneNode();
    node->setPosition(eye);
    node->setTarget(eye + sides[side] * 10.0f);
    // Upwards and downwards, +z is at the bottom and at the top
    node->setUpVector(side == 4 ? core::vector3df(0, 0, -1) :
        side == 5 ? core::vector3df(0, 0, 1) : core::vector3df(0, 1, 0));
    node->setFOV(0.5f * core::PI);
    node->setAspectRatio(1.0f);
    node->setNearValue(0.3f);
    node->updateAbsolutePosition();
    return true;
}   // updateTestCamera

#endif
