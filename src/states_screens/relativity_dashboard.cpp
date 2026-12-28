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

#ifndef SERVER_ONLY

#include "states_screens/relativity_dashboard.hpp"

#include "graphics/2dutils.hpp"
#include "graphics/central_settings.hpp"
#include "graphics/irr_driver.hpp"
#include "guiengine/engine.hpp"
#include "guiengine/scalable_font.hpp"
#include "io/file_manager.hpp"
#include "karts/abstract_kart.hpp"
#include "karts/controller/kart_control.hpp"
#include "karts/kart.hpp"
#include "karts/kart_properties.hpp"
#include "modes/world.hpp"
#include "race/race_manager.hpp"
#include "relativity/relativity_math.hpp"
#include "utils/constants.hpp"
#include "utils/string_utils.hpp"
#include "utils/translation.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <IVideoDriver.h>
#include <SMaterial.h>

using namespace irr;

namespace HUDShapes
{
// ----------------------------------------------------------------------------
static video::ITexture* g_white = NULL;

// ----------------------------------------------------------------------------
/** Finds the texture of drawPolygon. This can be slow, because some skins search
 *  their folders for each icon. So it is done once before the shapes are drawn,
 *  and not for each of them. It is not kept for longer, since textures can be
 *  reloaded. */
void prepareDrawing()
{
    g_white = irr_driver->getTexture(FileManager::GUI_ICON, "hud_white.png");
}   // prepareDrawing

// ----------------------------------------------------------------------------
static void drawFan(video::ITexture* texture,
                    std::vector<video::S3DVertex>& vertices)
{
    const unsigned int count = (unsigned int)vertices.size();
    if (!texture || count < 3)
        return;

    // Only polygons that are clockwise on the screen are visible
    float area = 0.0f;
    for (unsigned int i = 0; i < count; i++)
    {
        const core::vector3df& a = vertices[i].Pos;
        const core::vector3df& b = vertices[(i + 1) % count].Pos;
        area += a.X * b.Y - b.X * a.Y;
    }
    if (area < 0.0f)
        std::reverse(vertices.begin(), vertices.end());

    std::vector<u16> indices(count);
    for (unsigned int i = 0; i < count; i++)
        indices[i] = (u16)i;

    if (CVS->isGLSL())
    {
        // transparent.frag has multiplied the color by alpha already
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    }
    else
    {
        video::SMaterial m;
        m.setTexture(0, texture);
        m.MaterialType = video::EMT_TRANSPARENT_ALPHA_CHANNEL;
        irr_driver->getVideoDriver()->setMaterial(m);
    }
    draw2DVertexPrimitiveList(texture, vertices.data(), count, indices.data(),
        count - 2, video::EVT_STANDARD, scene::EPT_TRIANGLE_FAN);
    if (CVS->isGLSL())
        glDisable(GL_BLEND);
}   // drawFan

// ----------------------------------------------------------------------------
void drawTexturedPolygon(video::ITexture* texture, const Points& points,
                         const Points& uvs, const video::SColor& color)
{
    std::vector<video::S3DVertex> vertices;
    for (unsigned int i = 0; i < points.size(); i++)
    {
        vertices.push_back(video::S3DVertex(points[i].X, points[i].Y, 0.0f,
            0.0f, 0.0f, 0.0f, color, uvs[i].X, uvs[i].Y));
    }
    drawFan(texture, vertices);
}   // drawTexturedPolygon

// ----------------------------------------------------------------------------
void drawPolygon(const Points& points,
                 const std::vector<video::SColor>& colors)
{
    std::vector<video::S3DVertex> vertices;
    for (unsigned int i = 0; i < points.size(); i++)
    {
        vertices.push_back(video::S3DVertex(points[i].X, points[i].Y, 0.0f,
            0.0f, 0.0f, 0.0f, colors[i], 0.5f, 0.5f));
    }
    drawFan(g_white, vertices);
}   // drawPolygon

// ----------------------------------------------------------------------------
void drawPolygon(const Points& points, const video::SColor& color)
{
    drawPolygon(points, std::vector<video::SColor>(points.size(), color));
}   // drawPolygon

// ----------------------------------------------------------------------------
/** Draws the border of a convex polygon.
 *  \param width Width of the line, which is inside of the polygon. */
void drawOutline(const Points& points, float width, const video::SColor& color)
{
    core::vector2df center(0.0f, 0.0f);
    for (const core::vector2df& p : points)
        center += p;
    center /= (float)points.size();

    Points inner;
    for (const core::vector2df& p : points)
    {
        const core::vector2df d = center - p;
        const float length = d.getLength();
        inner.push_back(length > width ? p + d * (width / length) : center);
    }
    for (unsigned int i = 0; i < points.size(); i++)
    {
        const unsigned int j = (i + 1) % points.size();
        const Points quad = { points[i], points[j], inner[j], inner[i] };
        drawPolygon(quad, color);
    }
}   // drawOutline

// ----------------------------------------------------------------------------
/** Returns the part of a convex polygon that is in a rectangle. */
Points clip(const Points& points, const core::rectf& area)
{
    Points result = points;
    for (int side = 0; side < 4; side++)
    {
        // Positive if the point is on the visible side
        auto distance = [&area, side](const core::vector2df& p)->float
        {
            switch (side)
            {
            case 0:  return p.X - area.UpperLeftCorner.X;
            case 1:  return area.LowerRightCorner.X - p.X;
            case 2:  return p.Y - area.UpperLeftCorner.Y;
            default: return area.LowerRightCorner.Y - p.Y;
            }
        };
        Points input;
        input.swap(result);
        for (unsigned int i = 0; i < input.size(); i++)
        {
            const core::vector2df& a = input[i];
            const core::vector2df& b = input[(i + 1) % input.size()];
            const float da = distance(a), db = distance(b);
            if (da >= 0.0f)
                result.push_back(a);
            if ((da >= 0.0f) != (db >= 0.0f))
                result.push_back(a + (b - a) * (da / (da - db)));
        }
    }
    return result;
}   // clip

// ----------------------------------------------------------------------------
Points ellipse(const core::vector2df& center, float radius_x, float radius_y,
                unsigned int count)
{
    Points result;
    for (unsigned int i = 0; i < count; i++)
    {
        const float angle = 2.0f * M_PI * i / count;
        result.push_back(core::vector2df(center.X + radius_x * cosf(angle),
                                         center.Y + radius_y * sinf(angle)));
    }
    return result;
}   // ellipse

// ----------------------------------------------------------------------------
static Points roundedBox(const core::vector2df& upper_left,
                          const core::vector2df& size, float radius)
{
    Points result;
    for (int corner = 0; corner < 4; corner++)
    {
        const core::vector2df center(
            upper_left.X + (corner == 1 || corner == 2 ? size.X - radius : radius),
            upper_left.Y + (corner >= 2 ? size.Y - radius : radius));
        for (int i = 0; i <= 5; i++)
        {
            const float angle = M_PI * (1.0f + 0.5f * corner + 0.1f * i);
            result.push_back(core::vector2df(center.X + radius * cosf(angle),
                                             center.Y + radius * sinf(angle)));
        }
    }
    return result;
}   // roundedBox
}   // namespace HUDShapes

using namespace HUDShapes;

namespace
{
// All sizes are for a screen of 800x450 pixels.
const float DASHBOARD_WIDTH  = 186.0f;
const float DASHBOARD_HEIGHT = 161.0f;
const float DASHBOARD_MARGIN = 7.0f;

const video::SColor CYAN  (255,  90, 225, 255);
const video::SColor AMBER (255, 255, 190,  70);
const video::SColor WHITE (255, 235, 245, 255);
const video::SColor GREEN (255, 110, 255, 170);
const video::SColor PANEL (205,   8,  13,  24);
const video::SColor RECESS(230,   2,   5,  12);
const video::SColor BORDER(255,  52,  84, 116);

// ----------------------------------------------------------------------------
video::SColor mix(const video::SColor& a, const video::SColor& b, float f)
{
    f = core::clamp(f, 0.0f, 1.0f);
    return video::SColor(
        (u32)(a.getAlpha() + ((float)b.getAlpha() - a.getAlpha()) * f),
        (u32)(a.getRed()   + ((float)b.getRed()   - a.getRed()  ) * f),
        (u32)(a.getGreen() + ((float)b.getGreen() - a.getGreen()) * f),
        (u32)(a.getBlue()  + ((float)b.getBlue()  - a.getBlue() ) * f));
}   // mix

// ----------------------------------------------------------------------------
/** Moves a value towards its target, independently of the frame rate. */
float approach(float value, float target, float rate, float dt)
{
    return target + (value - target) * expf(-rate * dt);
}   // approach

// ----------------------------------------------------------------------------
std::string formatNumber(double value, int max_decimals)
{
    const int decimals = value >= 99.95 ? 0 : max_decimals;
    char s[32];
    snprintf(s, sizeof(s), "%.*f", decimals, value);
    return s;
}   // formatNumber

// ----------------------------------------------------------------------------
std::string formatClock(double time)
{
    const int hundredths = (int)(std::max(0.0, time) * 100.0 + 0.001);
    char s[32];
    snprintf(s, sizeof(s), "%02d:%02d.%02d", hundredths / 6000,
             hundredths / 100 % 60, hundredths % 100);
    return s;
}   // formatClock
}   // namespace

// ----------------------------------------------------------------------------
void RelativityDashboard::drawBox(float x, float y, float w, float h,
                                  float radius, const video::SColor& color,
                                  const video::SColor* border) const
{
    const Points box = roundedBox(toScreen(x, y),
        core::vector2df(w * m_scale, h * m_scale), radius * m_scale);
    drawPolygon(box, color);
    if (border)
        drawOutline(box, std::max(1.0f, 1.1f * m_scale), *border);
}   // drawBox

// ----------------------------------------------------------------------------
/** Draws a text with digits that consist of seven segments.
 *  \return The width of the text. */
float RelativityDashboard::drawDigits(const std::string& text, float x,
                                      float y, float height,
                                      const video::SColor& color) const
{
    // Bits: top, upper right, lower right, bottom, lower left, upper left,
    // middle
    static const int SEGMENTS[10] =
        { 0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f };
    const float width = 0.52f * height;
    const float t     = 0.15f * height;      // Thickness of the segments
    const float gap   = 0.02f * height;
    const float slant = 0.08f;

    auto draw = [&](const Points& shape, float left)
    {
        Points points;
        for (const core::vector2df& p : shape)
        {
            points.push_back(toScreen(left + p.X + (height - p.Y) * slant,
                                      y + p.Y));
        }
        drawPolygon(points, color);
    };
    auto horizontal = [&](float top)->Points
    {
        const float a = 0.5f * t + gap, b = width - 0.5f * t - gap;
        const float h = 0.5f * t;
        return { core::vector2df(a, top + h),     core::vector2df(a + h, top),
                 core::vector2df(b - h, top),     core::vector2df(b, top + h),
                 core::vector2df(b - h, top + t), core::vector2df(a + h, top + t) };
    };
    auto vertical = [&](float left, float top)->Points
    {
        const float a = top + 0.5f * t + gap;
        const float b = top + 0.5f * (height - t) + 0.5f * t - gap;
        const float h = 0.5f * t;
        return { core::vector2df(left + h, a),     core::vector2df(left + t, a + h),
                 core::vector2df(left + t, b - h), core::vector2df(left + h, b),
                 core::vector2df(left, b - h),     core::vector2df(left, a + h) };
    };
    auto dot = [&](float top)->Points
    {
        return { core::vector2df(0, top), core::vector2df(t, top),
                 core::vector2df(t, top + t), core::vector2df(0, top + t) };
    };

    const float start = x;
    const float middle = 0.5f * (height - t);
    for (const char c : text)
    {
        if (c == '.' || c == ':')
        {
            if (c == '.')
                draw(dot(height - t), x);
            else
            {
                draw(dot(0.28f * height - 0.5f * t), x);
                draw(dot(0.72f * height - 0.5f * t), x);
            }
            x += t + 0.12f * height;
            continue;
        }
        const int segments = c >= '0' && c <= '9' ? SEGMENTS[c - '0']
                           : c == '-' ? 0x40 : 0;
        if (segments & 0x01) draw(horizontal(0.0f), x);
        if (segments & 0x02) draw(vertical(width - t, 0.0f), x);
        if (segments & 0x04) draw(vertical(width - t, middle), x);
        if (segments & 0x08) draw(horizontal(height - t), x);
        if (segments & 0x10) draw(vertical(0.0f, middle), x);
        if (segments & 0x20) draw(vertical(0.0f, 0.0f), x);
        if (segments & 0x40) draw(horizontal(middle), x);
        x += width + 0.12f * height;
    }
    return x - start - 0.12f * height;
}   // drawDigits

// ----------------------------------------------------------------------------
void RelativityDashboard::drawLabel(const core::stringw& text, float x,
                                    float y, float height) const
{
    gui::ScalableFont* font = GUIEngine::getSmallFont();
    const float old_scale = font->getScale();
    font->setScale(1.0f);
    const float font_height = (float)font->getDimension(L"X").Height;
    font->setScale(height * 1.5f * m_scale / font_height);
    const core::vector2df p = toScreen(x, y - 0.25f * height);
    const core::dimension2du size = font->getDimension(text.c_str());
    font->draw(text, core::recti((int)p.X, (int)p.Y, (int)p.X + size.Width,
                                 (int)p.Y + size.Height),
               video::SColor(255, 150, 180, 205), false, false, NULL,
               true/*ignore RTL*/);
    font->setScale(old_scale);
}   // drawLabel

// ----------------------------------------------------------------------------
/** Draws a tape with all positions like in a race broadcast, which moves so
 *  that the current position is below the pointer. In battles it shows the
 *  lives or points. */
void RelativityDashboard::drawTape(const AbstractKart* kart, State* state,
                                   float dt) const
{
    const World* world = World::getWorld();
    if (!world->shouldDrawSpeedometerDigit())
        return;
    const float x = 8.0f, y = 8.0f, w = 134.0f, h = 28.0f, step = 40.0f;
    // Size of the squares of the chequered edges
    const float square = 2.5f;

    const std::pair<int, video::SColor> digit =
        world->getSpeedometerDigit(kart);
    if (fabsf(state->m_position - digit.first) > 8.0f)
        state->m_position = (float)digit.first;
    state->m_position = approach(state->m_position, (float)digit.first, 5.0f,
                                 dt);

    const core::rectf window(toScreen(x, y), toScreen(x + w, y + h));
    auto fill = [&](float x0, float y0, float x1, float y1,
                    const video::SColor& color)
    {
        const Points box = { toScreen(x0, y0), toScreen(x1, y0),
                             toScreen(x1, y1), toScreen(x0, y1) };
        drawPolygon(HUDShapes::clip(box, window), color);
    };
    fill(x, y, x + w, y + h, video::SColor(255, 16, 18, 24));

    const float center = x + 0.5f * w;
    const float middle = y + 0.5f * h;
    const video::SColor white(255, 240, 240, 240);
    // Chequered edges, which move with the tape
    float offset = fmodf(state->m_position * step, 2.0f * square);
    if (offset < 0.0f)
        offset += 2.0f * square;
    for (float left = x - offset; left < x + w; left += 2.0f * square)
    {
        for (int row = 0; row < 2; row++)
        {
            const float a = left + row * square;
            const float upper = y + row * square;
            const float lower = y + h - (2 - row) * square;
            fill(a, upper, a + square, upper + square, white);
            fill(a, lower, a + square, lower + square, white);
        }
    }

    // Highlight the current position
    const float half = 15.0f, slant = 3.0f;
    drawPolygon({ toScreen(center - half + slant, y + 2.0f * square),
                  toScreen(center + half + slant, y + 2.0f * square),
                  toScreen(center + half - slant, y + h - 2.0f * square),
                  toScreen(center - half - slant, y + h - 2.0f * square) },
                video::SColor(255, 205, 20, 35));

    const bool is_rank = RaceManager::get()->isLinearRaceMode() ||
                         RaceManager::get()->isTutorialMode();
    // Only lives can't be negative, a kart that hits itself loses a point
    const int first = is_rank ? 1 : RaceManager::get()->getMinorMode() ==
                      RaceManager::MINOR_MODE_3_STRIKES ? 0 : -9999;
    // The other kart of the tutorial doesn't take part in a race
    const int last  = RaceManager::get()->isTutorialMode() ? 1 :
                      is_rank ? (int)world->getNumKarts() : 9999;
    const int around = (int)floorf(state->m_position + 0.5f);
    gui::ScalableFont* font = GUIEngine::getHighresDigitFont();
    font->setScale(1.0f);
    const float font_height = (float)font->getDimension(L"0").Height;
    const core::recti clip((int)window.UpperLeftCorner.X,
                           (int)window.UpperLeftCorner.Y,
                           (int)window.LowerRightCorner.X,
                           (int)window.LowerRightCorner.Y);
    for (int i = around - 2; i <= around + 2; i++)
    {
        if (i < first || i > last)
            continue;
        const float distance = fabsf(i - state->m_position);
        // The current number is larger, and they fade out at both ends
        const float near_center = std::max(0.0f, 1.0f - distance);
        font->setScale((15.0f + 7.0f * near_center) * m_scale / font_height);
        video::SColor color = i == digit.first ? digit.second : white;
        color.setAlpha((u32)(255.0f *
            core::clamp((1.55f - distance) * 2.0f, 0.0f, 1.0f) *
            (0.6f + 0.4f * near_center)));
        const core::vector2df p =
            toScreen(center + (i - state->m_position) * step, middle);
        const core::recti pos((int)p.X, (int)p.Y, (int)p.X, (int)p.Y);
        font->draw(StringUtils::toWString(i), pos, color, true, true, &clip,
                   true/*ignore RTL*/);
    }
    font->setScale(1.0f);

    // Both ends are darker
    for (int side = 0; side < 2; side++)
    {
        const float edge  = side ? x + w : x;
        const float inner = side ? x + w - 34.0f : x + 34.0f;
        const video::SColor dark(235, 5, 8, 14), clear(0, 5, 8, 14);
        const Points box = { toScreen(edge, y), toScreen(inner, y),
                             toScreen(inner, y + h), toScreen(edge, y + h) };
        drawPolygon(box, { dark, clear, clear, dark });
    }
    // The pointer
    const video::SColor yellow(255, 255, 205, 40);
    drawPolygon({ toScreen(center - 4.0f, y - 2.0f), toScreen(center + 4.0f, y - 2.0f),
                  toScreen(center, y + 4.5f) }, yellow);
    drawPolygon({ toScreen(center - 4.0f, y + h + 2.0f), toScreen(center, y + h - 4.5f),
                  toScreen(center + 4.0f, y + h + 2.0f) }, yellow);
}   // drawTape

// ----------------------------------------------------------------------------
/** Draws a bar that is full at the speed of light. */
void RelativityDashboard::drawBeta(float beta) const
{
    drawLabel(StringUtils::utf8ToWide("\xce\xb2"), 9.0f, 42.0f, 11.0f);

    const float x = 21.0f, y = 42.0f, w = 121.0f, h = 13.0f;
    const int cells = 22;
    const float step = w / cells;
    for (int i = 0; i < cells; i++)
    {
        const float f = (i + 0.5f) / cells;
        const video::SColor color = f < 0.6f
            ? mix(CYAN, video::SColor(255, 150, 110, 255), f / 0.6f)
            : mix(video::SColor(255, 150, 110, 255),
                  video::SColor(255, 255, 60, 110), (f - 0.6f) / 0.35f);
        const float left = x + i * step;
        auto cell = [&](float width, const video::SColor& c)
        {
            const float slant = 2.0f;
            drawPolygon({ toScreen(left + slant, y),
                          toScreen(left + slant + width, y),
                          toScreen(left + width, y + h),
                          toScreen(left, y + h) }, c);
        };
        cell(step - 1.2f, mix(RECESS, color, 0.16f));
        const float filled = core::clamp(beta * cells - i, 0.0f, 1.0f);
        if (filled > 0.02f)
            cell((step - 1.2f) * filled, color);
    }
}   // drawBeta

// ----------------------------------------------------------------------------
/** Draws the nitro as liquid in the tank of a rocket. */
void RelativityDashboard::drawTank(const AbstractKart* kart,
                                   const State& state) const
{
    const float x = 150.0f, w = 28.0f, top = 20.0f, bottom = 139.0f;
    const float center = x + 0.5f * w, radius = 0.5f * w;
    const bool burning = kart->getControls().getNitro() ||
                         kart->isOnMinNitroTime();
    const video::SColor metal(255, 126, 146, 166), dark_metal(255, 66, 82, 100);

    // Flame, engine, fins and tip of the rocket
    if (burning && state.m_fuel > 0.0f)
    {
        const float length = 9.0f + 2.5f * sinf(state.m_time * 47.0f)
                           + 1.5f * sinf(state.m_time * 31.0f);
        const video::SColor hot(255, 255, 240, 170), cold(0, 255, 90, 20);
        drawPolygon({ toScreen(center - 5.5f, bottom + 6.0f),
                      toScreen(center + 5.5f, bottom + 6.0f),
                      toScreen(center, bottom + 6.0f + length) },
                    { hot, hot, cold });
    }
    drawPolygon({ toScreen(center - 4.0f, bottom - 2.0f), toScreen(center + 4.0f, bottom - 2.0f),
                  toScreen(center + 6.5f, bottom + 6.0f), toScreen(center - 6.5f, bottom + 6.0f) },
                dark_metal);
    for (int side = -1; side <= 1; side += 2)
    {
        drawPolygon({ toScreen(center + side * (radius - 2.0f), bottom - 24.0f),
                      toScreen(center + side * (radius + 4.0f), bottom - 5.0f),
                      toScreen(center + side * (radius + 4.0f), bottom + 7.0f),
                      toScreen(center + side * (radius - 5.0f), bottom - 3.0f) },
                    video::SColor(255, 190, 50, 50));
    }
    drawPolygon({ toScreen(center, top - 12.0f), toScreen(center + 8.0f, top + 4.0f),
                  toScreen(center - 8.0f, top + 4.0f) },
                video::SColor(255, 190, 50, 50));

    // The glass tank
    const Points tank = roundedBox(toScreen(x, top),
        core::vector2df(w * m_scale, (bottom - top) * m_scale),
        (radius - 1.0f) * m_scale);
    drawPolygon(tank, RECESS);

    // Upper and lower end of the inside at a distance from the center
    const float wall = 2.2f, inside = radius - wall;
    auto roundedEnd = [inside](float dx)->float
    {
        return inside - sqrtf(std::max(0.0f, inside * inside - dx * dx));
    };
    const float in_top = top + wall, in_bottom = bottom - wall;
    auto surface = [&](float dx)->float
    {
        const float wave = 0.9f * sinf(state.m_time * 3.1f + dx * 0.42f)
                         + 0.5f * sinf(state.m_time * 5.3f - dx * 0.71f);
        const float level = in_bottom - state.m_fuel * (in_bottom - in_top);
        return level + state.m_slosh * dx + wave;
    };

    if (state.m_fuel > 0.004f)
    {
        const video::SColor light = burning ? video::SColor(255, 255, 225, 120)
                                            : video::SColor(255, 255, 170, 50);
        const video::SColor deep  = burning ? video::SColor(255, 255, 95, 30)
                                            : video::SColor(255, 205, 45, 25);
        const int columns = 16;
        for (int i = 0; i < columns; i++)
        {
            const float a = inside * (2.0f * i / columns - 1.0f);
            const float b = inside * (2.0f * (i + 1) / columns - 1.0f);
            const float bottom_a = in_bottom - roundedEnd(a);
            const float bottom_b = in_bottom - roundedEnd(b);
            const float top_a = core::clamp(surface(a), in_top + roundedEnd(a), bottom_a);
            const float top_b = core::clamp(surface(b), in_top + roundedEnd(b), bottom_b);
            auto color = [&](float py)->video::SColor
            {
                return mix(light, deep, (py - in_top) / (in_bottom - in_top));
            };
            drawPolygon({ toScreen(center + a, top_a), toScreen(center + b, top_b),
                          toScreen(center + b, bottom_b), toScreen(center + a, bottom_a) },
                        { color(top_a), color(top_b), color(bottom_b), color(bottom_a) });
            // Bright line on the surface
            if (bottom_a - top_a > 1.5f && bottom_b - top_b > 1.5f)
            {
                drawPolygon({ toScreen(center + a, top_a), toScreen(center + b, top_b),
                              toScreen(center + b, top_b + 1.5f),
                              toScreen(center + a, top_a + 1.5f) },
                            video::SColor(210, 255, 245, 205));
            }
        }

        // Bubbles, more and faster while the nitro is used
        const int bubbles = burning ? 9 : 4;
        for (int i = 0; i < bubbles; i++)
        {
            const float speed = (burning ? 1.1f : 0.28f) * (1.0f + 0.13f * i);
            const float phase = state.m_time * speed + i * 0.37f;
            const float height = phase - floorf(phase);
            const float dx = inside * 0.62f * sinf(i * 2.4f + state.m_time * 0.8f);
            const float from = in_bottom - 4.0f;
            const float to   = surface(dx) + 2.5f;
            if (from - to < 4.0f)
                continue;
            const float size = 0.8f + 0.35f * (i % 3);
            drawPolygon(ellipse(toScreen(center + dx, from + (to - from) * height),
                                size * m_scale, size * m_scale, 10),
                        video::SColor(150, 255, 245, 215));
        }
    }

    // Amount that is needed for a challenge
    if (RaceManager::get()->getCoinTarget() > 0)
    {
        const float target = std::min(1.0f,
            (float)RaceManager::get()->getCoinTarget()
            / kart->getKartProperties()->getNitroMax());
        const float ty = in_bottom - target * (in_bottom - in_top);
        drawPolygon({ toScreen(x, ty - 0.8f), toScreen(x + w, ty - 0.8f),
                      toScreen(x + w, ty + 0.8f), toScreen(x, ty + 0.8f) }, GREEN);
    }

    // Reflection on the glass
    drawPolygon({ toScreen(x + 5.0f, top + 13.0f), toScreen(x + 8.0f, top + 10.0f),
                  toScreen(x + 8.0f, bottom - 14.0f), toScreen(x + 5.0f, bottom - 16.0f) },
                { video::SColor(120, 255, 255, 255), video::SColor(120, 255, 255, 255),
                  video::SColor(25, 255, 255, 255), video::SColor(25, 255, 255, 255) });
    drawOutline(tank, 1.6f * m_scale, metal);
}   // drawTank

// ----------------------------------------------------------------------------
/** Draws the dashboard of a kart.
 *  Simulated times and speeds are converted, see getRaceTimeScale.
 *  \param track_time Time of a clock that rests on the track.
 *  \param kart_time Time of a clock on the kart, i.e. proper time.
 *  \param track_distance Driven distance measured on the track.
 *  \param kart_distance The same distance for the driver, i.e. contracted.
 */
void RelativityDashboard::draw(const AbstractKart* kart,
                               const core::recti& viewport,
                               const core::vector2df& scaling, float dt,
                               double track_time, double kart_time,
                               double track_distance, double kart_distance)
{
    const Kart* sr_kart = dynamic_cast<const Kart*>(kart);
    if (!sr_kart)
        return;

    m_scale = std::min(std::min(scaling.X, scaling.Y),
        std::min(viewport.getWidth()  * 0.45f / DASHBOARD_WIDTH,
                 viewport.getHeight() * 0.6f  / DASHBOARD_HEIGHT));
    const float margin = DASHBOARD_MARGIN * m_scale;
    m_origin = core::vector2df(
        viewport.LowerRightCorner.X - DASHBOARD_WIDTH  * m_scale - margin,
        viewport.LowerRightCorner.Y - DASHBOARD_HEIGHT * m_scale - margin);

    const double speed = sr_kart->getRelativisticState().m_speed;
    // Includes powerups that change the speed of light
    const float c_light = Relativity::getCurrentCLight(kart);
    const float beta = (float)Relativity::betaForSpeed(speed, c_light);
    const float fuel = core::clamp((float)(kart->getEnergy() /
        kart->getKartProperties()->getNitroMax()), 0.0f, 1.0f);

    const int id = kart->getWorldKartId();
    if (m_states.find(id) == m_states.end())
    {
        const float position =
            (float)World::getWorld()->getSpeedometerDigit(kart).first;
        m_states[id] = { position, beta, fuel, 0.0f, 0.0f, (float)speed, 0.0f };
    }
    State& state = m_states[id];
    dt = core::clamp(dt, 0.0f, 0.1f);
    if (dt > 0.0f)
    {
        state.m_time += dt;
        state.m_beta = approach(state.m_beta, beta, 14.0f, dt);
        state.m_fuel = approach(state.m_fuel, fuel, 7.0f, dt);
        // The liquid moves to the outside of a curve, and accelerating or
        // braking makes it swing
        const float acceleration = core::clamp(
            ((float)speed - state.m_last_speed) / dt, -40.0f, 40.0f);
        state.m_last_speed = (float)speed;
        const float curve = kart->getSteerPercent() *
                            std::min(1.0f, (float)speed / 20.0f);
        const float target = 0.42f * curve + 0.007f * acceleration;
        state.m_slosh_speed += (70.0f * (target - state.m_slosh)
                                - 3.5f * state.m_slosh_speed) * dt;
        state.m_slosh = core::clamp(state.m_slosh + state.m_slosh_speed * dt,
                                    -0.8f, 0.8f);
    }

    prepareDrawing();
    drawBox(0.0f, 0.0f, DASHBOARD_WIDTH, DASHBOARD_HEIGHT, 9.0f, PANEL, &BORDER);
    drawTape(kart, &state, dt);
    drawBeta(state.m_beta);

    // Speed and speed of light
    drawBox( 8.0f, 61.0f, 65.0f, 32.0f, 3.0f, RECESS);
    drawBox(77.0f, 61.0f, 65.0f, 32.0f, 3.0f, RECESS);
    //I18N: In the race dashboard, speed of the kart (v). Keep it short!
    drawLabel(_("Speed v"), 12.0f, 63.0f, 7.0f);
    //I18N: In the race dashboard, speed of light (c). Keep it short!
    drawLabel(_("Light c"), 81.0f, 63.0f, 7.0f);
    const double time_scale = Relativity::getRaceTimeScale();
    auto drawSpeed = [this](double value, float x, const video::SColor& color)
    {
        // Large numbers need space for the unit
        const int decimals = value < 99.95 ? 1 : 0;
        const float height = value < 999.5 ? 16.0f : 13.0f;
        const float width = drawDigits(formatNumber(value, decimals), x, 74.0f,
                                       height, color);
        drawLabel(L"m/s", x + width + 3.0f, 74.0f + height - 7.0f, 7.0f);
    };
    drawSpeed(speed / time_scale,   13.0f, CYAN);
    drawSpeed(c_light / time_scale, 82.0f, AMBER);

    // Clocks, and the distance in the same frame of reference
    drawBox( 8.0f, 98.0f, 65.0f, 55.0f, 3.0f, RECESS);
    drawBox(77.0f, 98.0f, 65.0f, 55.0f, 3.0f, RECESS);
    //I18N: In the race dashboard, time of a clock at rest. Keep it short!
    drawLabel(_("Track time"), 12.0f, 101.0f, 7.0f);
    //I18N: In the race dashboard, time of a clock on the kart. Keep it short!
    drawLabel(_("Kart time"), 81.0f, 101.0f, 7.0f);
    drawDigits(formatClock(track_time * time_scale), 12.0f, 116.0f, 13.0f, WHITE);
    drawDigits(formatClock(kart_time * time_scale),  81.0f, 116.0f, 13.0f, GREEN);
    auto drawDistance = [this](double distance, float x,
                               const video::SColor& color)
    {
        const float width =
            drawDigits(formatNumber(distance, 0), x, 136.0f, 10.0f, color);
        drawLabel(L"m", x + width + 4.0f, 139.0f, 7.0f);
    };
    drawDistance(track_distance, 12.0f, WHITE);
    drawDistance(kart_distance,  81.0f, GREEN);

    drawTank(kart, state);
}   // draw

#endif   // !SERVER_ONLY
