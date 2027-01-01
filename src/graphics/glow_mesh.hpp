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

#ifndef HEADER_GLOW_MESH_HPP
#define HEADER_GLOW_MESH_HPP

#include "utils/no_copy.hpp"

#include <SColor.h>
#include <vector3d.h>

#include <memory>
#include <vector>

namespace SP { class SPDynamicDrawCall; }
namespace irr
{
    namespace scene { class IMeshSceneNode; }
}

/** A mesh of glowing ribbons and flares, which is built again in each frame. It
 *  adds light to what is behind it, and works with all renderers. Everything
 *  is one triangle strip in world coordinates.
 *  \ingroup graphics
 */
class GlowMesh : public NoCopy
{
public:
    struct Point
    {
        irr::core::vector3df m_position;
        float                m_half_width;
        irr::video::SColorf  m_color;
    };

private:
    const unsigned int   m_max_vertices;
    /** Vertices used in this frame. */
    unsigned int         m_num_vertices;
    /** If there was anything to draw in the last frame. */
    bool                 m_is_used;
    /** Position of the camera, which ribbons and flares face. */
    irr::core::vector3df m_eye;

    std::shared_ptr<SP::SPDynamicDrawCall> m_draw_call;
    irr::scene::IMeshSceneNode *m_node;

public:
         GlowMesh(unsigned int max_vertices);
        ~GlowMesh();
    void begin();
    void begin(const irr::core::vector3df& eye);
    void addVertex(const irr::core::vector3df& position,
                   const irr::video::SColorf& color, float brightness);
    void addRibbon(const std::vector<Point>& ribbon, float brightness);
    void addFlare(const irr::core::vector3df& position, float size,
                  const irr::video::SColorf& color, float brightness,
                  float angle);
    void end();
    void hide();
    void show(bool is_shown);
    const irr::core::vector3df& getEye() const                { return m_eye; }
    static irr::video::SColorf mix(const irr::video::SColorf& a,
                                   const irr::video::SColorf& b, float f);
};   // GlowMesh

#endif
