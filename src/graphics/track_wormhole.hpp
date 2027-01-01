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

#ifndef HEADER_TRACK_WORMHOLE_HPP
#define HEADER_TRACK_WORMHOLE_HPP

#include "tracks/wormhole_passage.hpp"
#include "utils/no_copy.hpp"
#include "utils/vec3.hpp"

#include <memory>
#include <string>
#include <vector>

class Camera;
class XMLNode;

/** Shows a wormhole that is a part of a track, see WormholePassage. From outside, its
 *  mouths look like those of the power-up, only larger: they are lenses that bend the
 *  light of the world around them. The larger, the weaker are their coloured fringes.
 *  The other world is seen through them, smaller and with all of its directions.
 *  While a camera goes through, one world shrinks behind it and the other one opens in
 *  front, as in "Visualizing Interstellar's Wormhole" (James, von Tunzelmann, Franklin
 *  and Thorne, 2015).
 *
 *  <wormhole ... view-from="a.jpg" view-to="b.jpg"/>
 *
 *  The views are pictures of all directions from the centres of the mouths (longitude
 *  and latitude, +z in the middle, +x to the right of it).
 * \ingroup graphics
 */
class TrackWormhole : public NoCopy
{
public:
    /** What a camera sees of a mouth. */
    struct Mouth
    {
        Vec3  m_centre;
        float m_radius, m_strength, m_distance;
    };
private:
    class ViewMesh;

    WormholePassage m_passage;
    std::string     m_picture_from, m_picture_to;

    /** The pictures of both worlds, for each camera. */
    struct CameraMeshes
    {
        std::unique_ptr<ViewMesh> m_from, m_to;
    };
    std::vector<CameraMeshes> m_meshes;

    bool  findInside(const Vec3& eye, float* way, Vec3* beside) const;
    float getInsideShare(float way) const;
    void  drawOutside(ViewMesh* mesh, const Vec3& eye, bool is_to,
                      const std::vector<Mouth>& all) const;
    void  drawInside(ViewMesh* mesh, const Vec3& eye, float along,
                     const Vec3& from_axis, bool is_ahead) const;

public:
         TrackWormhole(const XMLNode& node);
        ~TrackWormhole();
    void  updateGraphics(const std::vector<std::shared_ptr<TrackWormhole> >& all);
    void selectCamera(unsigned int camera_id);
    void addMouths(const Vec3& eye, std::vector<Mouth>* mouths) const;
    static void showMouths(std::vector<Mouth> mouths);
    static bool updateTestCamera();
};   // TrackWormhole

#endif
