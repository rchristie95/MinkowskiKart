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

#include "graphics/light_echo.hpp"

#include "graphics/camera/camera.hpp"
#include "graphics/central_settings.hpp"
#include "graphics/flash_scale.hpp"
#include "graphics/irr_driver.hpp"
#include "graphics/light.hpp"
#include "graphics/sp/sp_base.hpp"
#include "relativity/relativity_math.hpp"

#include <ICameraSceneNode.h>
#include <ILightSceneNode.h>
#include <IVideoDriver.h>

#include <algorithm>

using namespace irr;

namespace
{
    /** How far the light reaches. */
    constexpr float RADIUS = 45.0f;
    constexpr float ENERGY = 1.4f;

    // ------------------------------------------------------------------------
    /** The first camera, or NULL. All cameras see the same light nodes. */
    Camera* getCamera()
    {
        Camera* camera =
            Camera::getNumCameras() > 0 ? Camera::getCamera(0) : NULL;
        return camera && camera->getCameraSceneNode() ? camera : NULL;
    }   // getCamera
}   // namespace

// ----------------------------------------------------------------------------
/** Has to be created when the light of the explosion arrives at the camera. */
LightEcho::LightEcho(const Vec3& origin)
         : m_origin(origin), m_time(0.0), m_path(0.0f), m_light(NULL)
{
#ifndef SERVER_ONLY
    m_time = SP::getDrawnWorldTime();
    // The light on its way to the camera already got that far
    if (Camera* camera = getCamera())
    {
        m_path = (Vec3(camera->getCameraSceneNode()->getPosition()) -
            m_origin).length();
    }
#endif
}   // LightEcho

// ----------------------------------------------------------------------------
LightEcho::~LightEcho()
{
#ifndef SERVER_ONLY
    if (m_light)
        irr_driver->removeNode(m_light);
#endif
}   // ~LightEcho

// ----------------------------------------------------------------------------
/** Called once per frame.
 *  \return False if nothing can be seen any more. */
bool LightEcho::update()
{
#ifndef SERVER_ONLY
    Camera* camera = getCamera();
    const double now = SP::getDrawnWorldTime();
    // A new race, or a rewind
    if (!camera || now < m_time - 1.0)
        return false;
    const float c_light = Relativity::getCurrentCLight(camera->getKart());
    m_path += c_light * (float)std::max(0.0, now - m_time);
    m_time = std::max(m_time, now);

    // The shader compares this with the detour over each surface. Without a
    // detour light arrives together with the image of the explosion.
    const float direct =
        (Vec3(camera->getCameraSceneNode()->getPosition()) - m_origin).length();
    const float detour = std::max(0.05f, m_path - direct);
    if (detour > 2.0f * RADIUS)
        return false;
    // The flash is short, but not so short that the front is hard to see
    const float thickness = std::max(1.5f, c_light * 0.15f);
    const float fade = 1.0f - detour / (2.0f * RADIUS);
    // The surfaces are darker in the lighting model of OpenGL
    const float energy =
        ENERGY * (CVS->isGLSL() ? 3.0f : 1.0f) * fade * fade * getFlashScale();

    const core::vector3df position = m_origin.toIrrVector() +
        core::vector3df(0.0f, 0.6f, 0.0f);
    if (!m_light)
    {
        m_light = irr_driver->addLight(position, energy, RADIUS,
            1.0f, 0.62f, 0.28f);
        if (!m_light)
            return false;
        m_light->updateAbsolutePosition();
    }
    // A negative inner cone marks a shell, see GEVulkanLightHandler
    if (CVS->isGLSL())
    {
        LightNode* light = static_cast<LightNode*>(m_light);
        light->setEnergy(energy);
        light->getSpotlightData().m_inner_cone = -detour;
        light->getSpotlightData().m_outer_cone = thickness;
    }
    else
    {
        video::SLight& light =
            static_cast<scene::ILightSceneNode*>(m_light)->getLightData();
        if (irr_driver->getVideoDriver()->getDriverType() == video::EDT_VULKAN)
        {
            light.Attenuation.X = energy;
            light.InnerCone = -detour;
            light.OuterCone = thickness;
        }
        else
        {
            // No shader for a shell, so only a short flash
            const float flash =
                std::max(0.0f, 1.0f - detour / 8.0f) * getFlashScale();
            light.DiffuseColor =
                video::SColorf(flash, 0.62f * flash, 0.28f * flash, 1.0f);
        }
    }
    return true;
#else
    return false;
#endif
}   // update
