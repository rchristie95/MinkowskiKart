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

#include "items/photon_wave.hpp"

#include "config/stk_config.hpp"
#include "graphics/central_settings.hpp"
#include "graphics/irr_driver.hpp"
#include "graphics/light.hpp"
#include "guiengine/engine.hpp"
#include "karts/abstract_kart.hpp"
#include "relativity/relativity_math.hpp"

#include <ILightSceneNode.h>
#include <IVideoDriver.h>

#include <algorithm>
#include <cmath>

using namespace irr;

namespace
{
    /** Points along the wave, and for the thin line behind a packet. */
    constexpr int   WAVE_POINTS = 128;
    constexpr int   TAIL_POINTS = 16;
    constexpr int   MAX_SPARKS = 90;
    constexpr unsigned MAX_VERTICES = 2800;
    /** Length of a wave without a Doppler shift. */
    constexpr float WAVELENGTH = 2.2f;
    constexpr float PACKET_LENGTH = 7.0f;
    constexpr float SPARK_TIME = 0.65f;
    constexpr int   PULSES = 4;

    const video::SColorf ELECTRIC(0.25f, 0.62f, 1.0f);
    const video::SColorf MAGNETIC(1.0f, 0.72f, 0.20f);
    const video::SColorf WHITE(1.0f, 1.0f, 1.0f);

    // ------------------------------------------------------------------------
    /** Always the same numbers, so that the random numbers which decide about
     *  the race are not touched by an effect. */
    float getNoise(int i, int channel)
    {
        const float x = std::sin(i * 12.9898f + channel * 78.233f) * 43758.547f;
        return (x - std::floor(x)) * 2.0f - 1.0f;
    }   // getNoise
}   // namespace

// ----------------------------------------------------------------------------
/** Returns how much the frequency of light changes between two karts. More
 *  than 1 is a blueshift, i.e. the karts approach each other.
 */
float PhotonWave::getDoppler(const AbstractKart* from, const AbstractKart* to)
{
    if (!from || !to || from == to || !Relativity::isEnabled())
        return 1.0f;
    const float c_light = Relativity::getCurrentCLight(from);
    Vec3 direction = to->getXYZ() - from->getXYZ();
    if (!(c_light > 0.0f) || direction.length2() < 0.01f)
        return 1.0f;
    direction.normalize();
    Vec3 beta_from = Vec3(from->getVelocity() / c_light);
    Vec3 beta_to   = Vec3(to->getVelocity() / c_light);
    // Karts can be faster than light for a moment, which has no Doppler factor
    for (Vec3* beta : { &beta_from, &beta_to })
    {
        if (beta->length() > 0.99f)
            *beta *= 0.99f / beta->length();
    }
    const float emitted  = std::sqrt(1.0f - beta_from.length2()) /
                           (1.0f - beta_from.dot(direction));
    const float observed = (1.0f - beta_to.dot(direction)) /
                           std::sqrt(1.0f - beta_to.length2());
    const float doppler = emitted * observed;
    return std::isfinite(doppler) ?
        std::min(8.0f, std::max(0.125f, doppler)) : 1.0f;
}   // getDoppler

// ----------------------------------------------------------------------------
/** Returns a color after a Doppler shift: violet and blue for a blueshift,
 *  orange and red for a redshift.
 */
video::SColorf PhotonWave::tint(const video::SColorf& neutral, float doppler)
{
    const float shift = std::log(std::max(doppler, 0.01f));
    const float amount = std::min(1.0f, std::fabs(shift) / 0.7f);
    if (shift > 0.0f)
        return GlowMesh::mix(neutral, GlowMesh::mix(video::SColorf(0.12f, 0.35f, 1.0f),
            video::SColorf(0.55f, 0.15f, 1.0f), amount), amount * 0.9f);
    return GlowMesh::mix(neutral, GlowMesh::mix(video::SColorf(1.0f, 0.50f, 0.08f),
        video::SColorf(1.0f, 0.08f, 0.04f), amount), amount * 0.9f);
}   // tint

// ----------------------------------------------------------------------------
/** Returns the color in which green light (550 nm) arrives, e.g. red (650 nm)
 *  for a Doppler factor of 0.85, and blue (460 nm) for 1.2.
 */
video::SColorf PhotonWave::getSpectralColor(float doppler)
{
    // Outside of this range it would be invisible
    const float wavelength = std::min(680.0f, std::max(410.0f,
        550.0f / std::max(doppler, 0.01f)));
    static const struct { float m_wavelength; float m_rgb[3]; } COLORS[] =
    {
        { 410.0f, { 0.50f, 0.10f, 1.00f } }, { 440.0f, { 0.20f, 0.15f, 1.00f } },
        { 465.0f, { 0.05f, 0.40f, 1.00f } }, { 490.0f, { 0.05f, 0.90f, 1.00f } },
        { 510.0f, { 0.10f, 1.00f, 0.45f } }, { 550.0f, { 0.55f, 1.00f, 0.10f } },
        { 580.0f, { 1.00f, 0.92f, 0.08f } }, { 610.0f, { 1.00f, 0.50f, 0.05f } },
        { 645.0f, { 1.00f, 0.10f, 0.05f } }, { 680.0f, { 0.85f, 0.02f, 0.02f } }
    };
    int i = 0;
    while (i < 8 && wavelength > COLORS[i + 1].m_wavelength)
        i++;
    const float f = (wavelength - COLORS[i].m_wavelength) /
        (COLORS[i + 1].m_wavelength - COLORS[i].m_wavelength);
    const float* a = COLORS[i].m_rgb;
    const float* b = COLORS[i + 1].m_rgb;
    return video::SColorf(a[0] + (b[0] - a[0]) * f, a[1] + (b[1] - a[1]) * f,
                          a[2] + (b[2] - a[2]) * f);
}   // getSpectralColor

// ----------------------------------------------------------------------------
PhotonWave::PhotonWave()
          : m_time(0.0f), m_scatter_time(-1.0f), m_mesh(MAX_VERTICES),
            m_light(NULL)
{
}   // PhotonWave

// ----------------------------------------------------------------------------
PhotonWave::~PhotonWave()
{
#ifndef SERVER_ONLY
    if (m_light)
        irr_driver->removeNode(m_light);
#endif
}   // ~PhotonWave

// ----------------------------------------------------------------------------
void PhotonWave::hide()
{
#ifndef SERVER_ONLY
    m_mesh.hide();
    if (m_light)
        m_light->setVisible(false);
#endif
    m_last_wave.clear();
}   // hide

// ----------------------------------------------------------------------------
/** Moves the light that the photon throws on the road and on karts. */
void PhotonWave::updateLight(const core::vector3df& position,
                             const video::SColorf& color, float energy)
{
#ifndef SERVER_ONLY
    if (GUIEngine::isNoGraphics())
        return;
    if (!m_light)
    {
        m_light = irr_driver->addLight(position, energy, /*radius*/8.0f,
            color.r, color.g, color.b);
    }
    if (!m_light)
        return;
    m_light->setVisible(energy > 0.01f);
    m_light->setPosition(position);
    m_light->updateAbsolutePosition();
    if (CVS->isGLSL())
    {
        LightNode* light = static_cast<LightNode*>(m_light);
        light->setColor(color.r, color.g, color.b);
        light->setEnergy(energy);
    }
    else
    {
        video::SLight& light =
            static_cast<scene::ILightSceneNode*>(m_light)->getLightData();
        light.DiffuseColor = video::SColorf(color.r, color.g, color.b, 1.0f);
        if (irr_driver->getVideoDriver()->getDriverType() == video::EDT_VULKAN)
            light.Attenuation.X = energy;
    }
#endif
}   // updateLight

// ----------------------------------------------------------------------------
void PhotonWave::update(float dt, const State& state)
{
    if (GUIEngine::isNoGraphics() || isBroken())
        return;
    m_time += dt;
    m_state = state;
    m_last_wave.clear();

    core::vector3df along = state.m_end - state.m_start;
    const float length = along.getLength();
    if (length < 0.05f)
    {
        hide();
        return;
    }
    along /= length;
    core::vector3df sideways = along.crossProduct(core::vector3df(0, 1, 0));
    if (sideways.getLengthSQ() < 1e-4f)
        sideways = core::vector3df(1, 0, 0);
    sideways.normalize();
    const core::vector3df upwards = sideways.crossProduct(along);

    // A blueshift shortens the wave. Keep enough points for each period.
    const float shift = std::min(2.2f, std::max(0.45f, state.m_doppler));
    const float wave_length = std::max(WAVELENGTH / shift,
        state.m_attached ? length / 12.0f : 0.8f);
    // Faster waves than this would only flicker
    const float phase_speed = std::min(state.m_c_light, wave_length * 5.0f);

    const float packet = std::min(length,
        PACKET_LENGTH * (state.m_flare ? 1.3f : 1.0f));
    const float first = state.m_attached ? 0.0f : length - packet;
    float amplitude = state.m_flare ? 0.62f : 0.45f;
    // The wave becomes taut when it is stretched
    if (state.m_attached)
        amplitude *= 1.0f - 0.6f * state.m_stretch;

    const video::SColorf electric = tint(ELECTRIC, state.m_doppler);
    const video::SColorf magnetic = tint(MAGNETIC, state.m_doppler);

    m_mesh.begin();

    // Pulses of light are exchanged in both directions
    float pulses[PULSES];
    float flash_start = 0.0f, flash_end = 0.0f;
    if (state.m_attached)
    {
        const float rate = std::min(2.0f, std::max(0.6f,
            state.m_c_light / length));
        for (int i = 0; i < PULSES; i++)
        {
            float t = m_time * rate + (float)i / PULSES;
            t -= std::floor(t);
            const bool forwards = i % 2 == 0;
            pulses[i] = (forwards ? t : 1.0f - t) * length;
            const float arrival = std::max(0.0f, (t - 0.85f) / 0.15f);
            float& flash = forwards ? flash_end : flash_start;
            flash = std::max(flash, arrival * arrival);
        }
    }

    for (int wave = 0; wave < 2; wave++)
    {
        const core::vector3df& axis = wave == 0 ? upwards : sideways;
        const video::SColorf& color = wave == 0 ? electric : magnetic;
        const float size = amplitude * (wave == 0 ? 1.0f : 0.75f);
        // First the soft glow, then the narrow core
        for (int layer = 0; layer < 2; layer++)
        {
            m_ribbon.clear();
            for (int i = 0; i < WAVE_POINTS; i++)
            {
                const float t = (float)i / (WAVE_POINTS - 1);
                const float s = first + (length - first) * t;
                float envelope;
                if (state.m_attached)
                {
                    // Both ends stay at the karts
                    envelope = std::min(1.0f, std::min(s, length - s) / 1.5f);
                }
                else
                {
                    envelope = std::sin(core::PI * t);
                    envelope *= envelope;
                }
                float pulse = 0.0f;
                for (int j = 0; state.m_attached && j < PULSES; j++)
                {
                    const float d = (s - pulses[j]) / 0.7f;
                    pulse += std::exp(-d * d);
                }
                pulse = std::min(1.0f, pulse);
                const float phase = 2.0f * core::PI *
                    (s - phase_speed * m_time) / wave_length;
                GlowMesh::Point p;
                p.m_position = state.m_start + along * s +
                    axis * (std::sin(phase) * size * envelope);
                float light = state.m_attached ?
                    0.45f + 0.25f * state.m_stretch + 0.6f * pulse : envelope;
                light = std::min(1.0f, light);
                // Not in the way of the driver
                light *= std::min(1.0f, 0.15f + s / 3.0f);
                p.m_half_width = layer == 0 ? 0.15f + 0.10f * pulse :
                    0.028f + 0.02f * pulse;
                p.m_color = layer == 0 ? color :
                    GlowMesh::mix(color, WHITE, 0.15f + 0.5f * pulse);
                p.m_color.r *= light;
                p.m_color.g *= light;
                p.m_color.b *= light;
                m_ribbon.push_back(p);
            }
            if (layer == 0)
                m_last_wave.insert(m_last_wave.end(), m_ribbon.begin(),
                    m_ribbon.end());
            m_mesh.addRibbon(m_ribbon, layer == 0 ? 0.26f : 0.62f);
        }
    }

    if (!state.m_attached)
    {
        // A faint line to the kart that fired, and a star in the packet
        m_ribbon.clear();
        for (int i = 0; i < TAIL_POINTS && first > 0.1f; i++)
        {
            const float t = (float)i / (TAIL_POINTS - 1);
            GlowMesh::Point p;
            p.m_position = state.m_start + along * ((first + packet * 0.4f) * t);
            p.m_half_width = 0.03f;
            p.m_color = electric;
            m_ribbon.push_back(p);
        }
        m_mesh.addRibbon(m_ribbon, 0.28f);
        const core::vector3df centre =
            state.m_start + along * (length - packet * 0.5f);
        const float beat = 1.0f + 0.12f * std::sin(m_time * 23.0f);
        m_mesh.addFlare(centre, (state.m_flare ? 1.7f : 0.95f) * beat, electric,
            state.m_flare ? 0.55f : 0.45f, m_time * 0.7f);
        updateLight(centre, electric, state.m_flare ? 0.8f : 0.5f);
    }
    else
    {
        m_mesh.addFlare(state.m_start, 0.25f + 0.35f * flash_start, electric,
            0.15f + 0.25f * flash_start, m_time * 0.7f);
        m_mesh.addFlare(state.m_end, 0.45f + 1.0f * flash_end, electric,
            0.25f + 0.45f * flash_end, m_time * 0.7f);
        updateLight(state.m_end, electric, 0.2f + 0.5f * flash_end);
    }
    m_mesh.end();
}   // update

// ----------------------------------------------------------------------------
void PhotonWave::scatter()
{
    if (isBroken())
        return;
    m_scatter_time = 0.0f;
    m_sparks.clear();
    const int count = (int)m_last_wave.size();
    for (int i = 0; count > 0 && i < MAX_SPARKS; i++)
    {
        const GlowMesh::Point& p = m_last_wave[i * count / MAX_SPARKS];
        Spark spark;
        spark.m_position = p.m_position;
        spark.m_velocity = core::vector3df(getNoise(i, 0) * 3.0f,
            1.6f + getNoise(i, 1) * 2.2f, getNoise(i, 2) * 3.0f);
        spark.m_color = i * 2 < MAX_SPARKS ?
            tint(ELECTRIC, m_state.m_doppler) :
            tint(MAGNETIC, m_state.m_doppler);
        spark.m_life = SPARK_TIME * (0.7f + 0.3f * getNoise(i, 3));
        m_sparks.push_back(spark);
    }
    if (m_sparks.empty())
        hide();
}   // scatter

// ----------------------------------------------------------------------------
bool PhotonWave::updateSparks(float dt)
{
    if (GUIEngine::isNoGraphics() || m_sparks.empty())
        return true;
    m_scatter_time += dt;
    if (m_scatter_time > SPARK_TIME)
    {
        hide();
        return true;
    }
    m_mesh.begin();
    for (Spark& spark : m_sparks)
    {
        spark.m_velocity.Y -= 7.0f * dt;
        spark.m_position += spark.m_velocity * dt;
        const float fade = 1.0f - m_scatter_time / spark.m_life;
        if (fade <= 0.0f)
            continue;
        m_ribbon.clear();
        for (int i = 0; i < 3; i++)
        {
            GlowMesh::Point p;
            p.m_position = spark.m_position - spark.m_velocity * (0.035f * i);
            p.m_half_width = (0.016f - 0.006f * i) * (0.4f + 0.6f * fade);
            p.m_color = GlowMesh::mix(spark.m_color, WHITE, i == 0 ? 0.6f : 0.1f);
            // The tail fades out
            const float tail = 1.0f - 0.5f * i;
            p.m_color.r *= tail;
            p.m_color.g *= tail;
            p.m_color.b *= tail;
            m_ribbon.push_back(p);
        }
        m_mesh.addRibbon(m_ribbon, fade * 0.8f);
    }
    m_mesh.end();
    updateLight(m_state.m_end, tint(ELECTRIC, m_state.m_doppler),
        0.5f * std::max(0.0f, 1.0f - m_scatter_time / 0.3f));
    return false;
}   // updateSparks

// ============================================================================
PhotonSparks::PhotonSparks(std::unique_ptr<PhotonWave> wave)
            : m_wave(std::move(wave))
{
    m_wave->scatter();
}   // PhotonSparks

// ----------------------------------------------------------------------------
bool PhotonSparks::updateAndDelete(int ticks)
{
    return m_wave->updateSparks(stk_config->ticks2Time(ticks));
}   // updateAndDelete
