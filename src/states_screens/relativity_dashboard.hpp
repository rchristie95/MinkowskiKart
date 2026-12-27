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

#ifndef HEADER_RELATIVITY_DASHBOARD_HPP
#define HEADER_RELATIVITY_DASHBOARD_HPP

#include <ITexture.h>
#include <rect.h>
#include <SColor.h>
#include <vector2d.h>

#include <map>
#include <string>
#include <vector>

class AbstractKart;

/** Simple untextured shapes for the race gui. */
namespace HUDShapes
{
    typedef std::vector<irr::core::vector2df> Points;

    /** Has to be called each time before some of these shapes are drawn. */
    void prepareDrawing();
    /** Draws a convex polygon, with one colour for each vertex. */
    void drawPolygon(const Points& points,
                     const std::vector<irr::video::SColor>& colors);
    void drawPolygon(const Points& points, const irr::video::SColor& color);
    void drawTexturedPolygon(irr::video::ITexture* texture,
                             const Points& points, const Points& uvs,
                             const irr::video::SColor& color);
    void drawOutline(const Points& points, float width,
                     const irr::video::SColor& color);
    Points clip(const Points& points, const irr::core::rectf& area);
    Points ellipse(const irr::core::vector2df& center, float radius_x,
                    float radius_y, unsigned int count = 48);
}   // namespace HUDShapes

/** The dashboard in the bottom right corner of the view of a player. It shows
 *  the speed as fraction of the speed of light (beta) as a bar, the speed and
 *  the speed of light, the time and the driven distance on the track and for
 *  the driver, the position in the race on a moving tape, and the nitro as liquid in a tank.
 */
class RelativityDashboard
{
private:
    /** Animated values, for each kart. */
    struct State
    {
        /** The position that is currently in the centre of the tape. */
        float m_position;
        float m_beta;
        float m_fuel;
        /** Inclination of the surface of the liquid, and its change. */
        float m_slosh;
        float m_slosh_speed;
        float m_last_speed;
        float m_time;
    };
    std::map<int, State> m_states;

    /** Upper left corner and scaling of the dashboard. */
    irr::core::vector2df m_origin;
    float m_scale = 0.0f;

    irr::core::vector2df toScreen(float x, float y) const
    {
        return irr::core::vector2df(m_origin.X + x * m_scale,
                                    m_origin.Y + y * m_scale);
    }
    void drawBox(float x, float y, float w, float h, float radius,
                 const irr::video::SColor& color,
                 const irr::video::SColor* border = NULL) const;
    float drawDigits(const std::string& text, float x, float y, float height,
                     const irr::video::SColor& color) const;
    void drawLabel(const irr::core::stringw& text, float x, float y,
                   float height) const;
    void drawTape(const AbstractKart* kart, State* state, float dt) const;
    void drawBeta(float beta) const;
    void drawTank(const AbstractKart* kart, const State& state) const;

public:
    void reset()                                       { m_states.clear(); }
    /** Upper left corner on the screen of the last drawn dashboard. */
    const irr::core::vector2df& getOrigin() const       { return m_origin; }
    void draw(const AbstractKart* kart, const irr::core::recti& viewport,
              const irr::core::vector2df& scaling, float dt,
              double track_time, double kart_time,
              double track_distance, double kart_distance);
};   // RelativityDashboard

#endif
