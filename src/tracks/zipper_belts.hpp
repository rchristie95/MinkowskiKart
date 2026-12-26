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

#ifndef HEADER_ZIPPER_BELTS_HPP
#define HEADER_ZIPPER_BELTS_HPP

#include "utils/no_copy.hpp"
#include "utils/vec3.hpp"

#include <array>
#include <set>
#include <vector>

namespace irr
{
    namespace scene { class IMesh; class IMeshBuffer; class ISceneNode; }
}
using namespace irr;

class Material;

/**
  * \brief The zipper pads on the ground are moving walkways. This class finds the
  *  pads of a track, whatever they are made of, and knows in which direction and
  *  how fast their belts move. It also replaces the pictures of the pads with
  *  belts that visibly move with this speed.
  * \ingroup tracks
  */
class ZipperBelts : public NoCopy
{
public:
    struct Belt
    {
        /** The middle of the pad, on its surface. */
        Vec3            m_centre;
        /** The direction in which the belt moves. */
        Vec3            m_direction;
        Vec3            m_normal;
        /** Points to one side of the belt. */
        Vec3            m_side;
        float           m_half_width;
        float           m_half_length;
        const Material *m_material;
    };   // struct Belt

private:
    typedef std::array<Vec3, 3> Triangle;

    /** Triangles that belong together, e.g. one pad of a mesh with all pads. */
    struct Patch
    {
        std::vector<Triangle> m_triangles;
        std::vector<Triangle> m_normals;
        /** The first index of each triangle in the mesh buffer. */
        std::vector<unsigned> m_first_indices;
        /** How the position changes with the texture coordinates. */
        Vec3                  m_along_u, m_along_v;
        const Material       *m_material;
        scene::ISceneNode    *m_node;
        scene::IMeshBuffer   *m_mesh_buffer;
    };   // struct Patch

    std::vector<Belt>  m_belts;

    /** What is drawn for each belt. */
    std::vector<Patch> m_pictures;

    /** The nodes in which pads were already searched. */
    std::set<scene::ISceneNode*> m_known_nodes;

#ifndef SERVER_ONLY
    /** The scene nodes of the moving belts. */
    struct Node
    {
        scene::ISceneNode *m_node;
        scene::IMesh      *m_mesh;
        const Material    *m_material;
        /** Periods of the pattern that pass a point of the road per second. */
        float              m_frequency;
    };   // struct Node
    std::vector<Node>  m_nodes;

    /** The speed of light for which the nodes were made. */
    float              m_c_light;
    float              m_max_beta;

    void createNodes();
    void removeNodes();
    void hidePictures(scene::ISceneNode *node);
    void dimLights(scene::ISceneNode *node) const;
    static void hidePatch(const Patch &patch);
    static void updateIndices(scene::IMeshBuffer *mb);
#endif

    static scene::IMesh* getMesh(scene::ISceneNode *node);
    static const Material* getMaterial(scene::IMeshBuffer *mb,
                                       unsigned first_index);
    static void findPatches(scene::ISceneNode *node, scene::IMeshBuffer *mb,
                            const Material *material,
                            std::vector<Patch> *patches);
    static bool makeBelt(const Patch &patch, Belt *belt);

public:
                 ZipperBelts();
                ~ZipperBelts();
    void         addNode(scene::ISceneNode *node);
    void         addAllNodes(scene::ISceneNode *node);
    void         createGraphics();
    void         removeGraphics();
    void         updateGraphics();
    const Belt*  getBelt(const Vec3 &xyz, const Vec3 &up) const;
    static float getSpeed(const Material *material);
};   // class ZipperBelts

#endif
