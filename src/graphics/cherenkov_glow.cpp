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

#include "graphics/cherenkov_glow.hpp"

#include "graphics/irr_driver.hpp"
#include "graphics/sp/sp_base.hpp"
#include "karts/abstract_kart.hpp"

#include <ISceneNode.h>

#include <algorithm>
#include <cmath>

using namespace irr;

namespace
{
    constexpr int   MAX_CONES = 5;
    constexpr int   LINES = 14, LINE_POINTS = 8;
    constexpr int   RINGS = 5, RING_POINTS = 25;
    constexpr int   MAX_VERTICES = MAX_CONES *
        (LINES * 4 * (LINE_POINTS + 1) + RINGS * 4 * (RING_POINTS + 1));
    constexpr float LENGTH = 8.0f;

    // ------------------------------------------------------------------------
    /** The glow starts softly when a kart gets faster than light. */
    float getStrength(const SP::FastKart& kart)
    {
        const float f =
            std::min(1.0f, std::max(0.0f, (kart.m_beta - 1.0f) / 0.25f));
        // The own cone surrounds the camera
        return f * f * (3.0f - 2.0f * f) * (kart.m_is_own ? 0.35f : 1.0f);
    }   // getStrength
}   // namespace

// ----------------------------------------------------------------------------
CherenkovGlow::CherenkovGlow()
             : m_time(0.0f), m_mesh(MAX_VERTICES), m_light(NULL)
{
}   // CherenkovGlow

// ----------------------------------------------------------------------------
CherenkovGlow::~CherenkovGlow()
{
#ifndef SERVER_ONLY
    if (m_light)
        irr_driver->removeNode(m_light);
#endif
}   // ~CherenkovGlow

// ----------------------------------------------------------------------------
/** Called once per frame. */
void CherenkovGlow::update(float dt)
{
#ifndef SERVER_ONLY
    m_time = std::fmod(m_time + dt, 1000.0f);
    const std::vector<SP::FastKart>& karts = SP::getFastKarts();
    if (karts.empty())
    {
        m_mesh.hide();
        updateLight(NULL);
        return;
    }
    m_mesh.begin();
    const SP::FastKart* strongest = NULL;
    for (size_t i = 0; i < karts.size() && i < (size_t)MAX_CONES; i++)
    {
        addCone(karts[i]);
        if (!strongest || getStrength(karts[i]) > getStrength(*strongest))
            strongest = &karts[i];
    }
    m_mesh.end();
    updateLight(strongest);
#endif
}   // update

// ----------------------------------------------------------------------------
void CherenkovGlow::addCone(const SP::FastKart& kart)
{
    const float strength = getStrength(kart);
    const float speed = kart.m_velocity.length();
    if (strength <= 0.0f || speed < 0.1f)
        return;
    const btVector3 forward = kart.m_velocity / speed;
    // The camera moves with the own kart, so its last image is too old
    const btVector3 position = kart.m_is_own ?
        btVector3(kart.m_kart->getSmoothedXYZ()) : kart.m_position;
    const btVector3 apex = position + btVector3(0.0f, 0.45f, 0.0f) +
        forward * (kart.m_kart->getKartLength() * 0.5f + 0.3f);
    btVector3 right = forward.cross(btVector3(0.0f, 1.0f, 0.0f));
    if (right.length2() < 1e-4f)
        right = btVector3(1.0f, 0.0f, 0.0f);
    right.normalize();
    const btVector3 up = right.cross(forward);

    // Light gets as far as 1 / beta of the way of the kart
    const float sine = std::min(0.9f, 1.0f / kart.m_beta);
    const float cosine = std::sqrt(1.0f - sine * sine);
    auto get = [&](float distance, float angle)->core::vector3df
    {
        const btVector3 p = apex - forward * (distance * cosine) +
            (right * std::cos(angle) + up * std::sin(angle)) *
            (distance * sine);
        return core::vector3df(p.x(), p.y(), p.z());
    };
    // Mostly blue and ultraviolet
    const video::SColorf BLUE(0.08f, 0.32f, 1.0f);
    const video::SColorf BRIGHT(0.45f, 0.85f, 1.0f);

    // The surface of the cone
    for (int i = 0; i < LINES; i++)
    {
        const float angle = 2.0f * core::PI * i / LINES;
        m_ribbon.clear();
        for (int j = 0; j < LINE_POINTS; j++)
        {
            const float f = (float)j / (LINE_POINTS - 1);
            const float fade = (1.0f - f) * (1.0f - f);
            GlowMesh::Point p;
            p.m_position = get(f * LENGTH, angle);
            // Neighbors overlap, which gives an even glow
            p.m_half_width = 0.03f +
                f * LENGTH * sine * 2.0f * core::PI / LINES * 0.9f;
            p.m_color = GlowMesh::mix(BLUE, BRIGHT, fade * fade * 0.6f);
            p.m_color.r *= fade;
            p.m_color.g *= fade;
            p.m_color.b *= fade;
            m_ribbon.push_back(p);
        }
        m_mesh.addRibbon(m_ribbon, 0.30f * strength);
    }
    // Wave fronts, which are left behind by the kart
    for (int i = 0; i < RINGS; i++)
    {
        const float f = std::fmod((float)i / RINGS + m_time * 0.8f, 1.0f);
        const float fade = std::min(1.0f, f * 6.0f) * (1.0f - f) * (1.0f - f);
        m_ribbon.clear();
        for (int j = 0; j < RING_POINTS; j++)
        {
            GlowMesh::Point p;
            p.m_position =
                get(f * LENGTH, 2.0f * core::PI * j / (RING_POINTS - 1));
            p.m_half_width = 0.04f + 0.10f * f;
            p.m_color = BRIGHT;
            m_ribbon.push_back(p);
        }
        m_mesh.addRibbon(m_ribbon, 0.75f * fade * strength);
    }
}   // addCone

// ----------------------------------------------------------------------------
/** The brightest cone lights the road around it.
 *  \param kart NULL to turn the light off. */
void CherenkovGlow::updateLight(const SP::FastKart* kart)
{
#ifndef SERVER_ONLY
    if (!kart)
    {
        if (m_light)
            m_light->setVisible(false);
        return;
    }
    const btVector3 p = (kart->m_is_own ?
        btVector3(kart->m_kart->getSmoothedXYZ()) : kart->m_position) +
        btVector3(0.0f, 0.8f, 0.0f) - kart->m_velocity.normalized();
    const core::vector3df position(p.x(), p.y(), p.z());
    if (!m_light)
    {
        m_light = irr_driver->addLight(position, /*energy*/0.35f,
            /*radius*/7.0f, 0.15f, 0.4f, 1.0f);
    }
    if (!m_light)
        return;
    m_light->setVisible(getStrength(*kart) > 0.1f);
    m_light->setPosition(position);
    m_light->updateAbsolutePosition();
#endif
}   // updateLight
