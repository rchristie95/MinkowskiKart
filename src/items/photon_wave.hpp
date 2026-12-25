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

#ifndef HEADER_PHOTON_WAVE_HPP
#define HEADER_PHOTON_WAVE_HPP

#include "graphics/glow_mesh.hpp"
#include "graphics/hit_effect.hpp"
#include "utils/cpp2011.hpp"
#include "utils/no_copy.hpp"

#include <SColor.h>
#include <vector3d.h>

#include <memory>
#include <vector>

namespace irr
{
    namespace scene { class ISceneNode; }
}

class AbstractKart;

/** Draws a photon as an electromagnetic wave: an electric and a magnetic wave
 *  at right angles, tinted by the Doppler shift. While it flies it is a short
 *  wave packet; once it is attached, pulses carry momentum along the wave.
 *  This is only visual, the forces are in RubberBand.
 *  \ingroup items
 */
class PhotonWave : public NoCopy
{
public:
    /** What to draw in this frame. */
    struct State
    {
        /** Where the kart that fired, and the other end, are seen. */
        irr::core::vector3df m_start, m_end;
        /** Observed divided by emitted frequency, 1 without a shift. */
        float m_doppler = 1.0f;
        /** The speed of light in this race. */
        float m_c_light = 1000.0f;
        /** How far the attached wave is stretched, between 0 and 1. */
        float m_stretch = 0.0f;
        bool  m_attached = false;
        /** Fired backwards: a wide flare instead of a narrow packet. */
        bool  m_flare = false;
    };

private:
    struct Spark
    {
        irr::core::vector3df m_position, m_velocity;
        irr::video::SColorf  m_color;
        float                m_life;
    };

    float               m_time;
    /** Age of the sparks, negative before the wave broke. */
    float               m_scatter_time;
    /** The last drawn state, which the sparks start from. */
    State               m_state;
    std::vector<GlowMesh::Point>  m_ribbon;
    std::vector<Spark>  m_sparks;
    /** A sample of the wave that was drawn last, for the sparks. */
    std::vector<GlowMesh::Point>  m_last_wave;
    GlowMesh            m_mesh;
    irr::scene::ISceneNode *m_light;

    void updateLight(const irr::core::vector3df& position,
                     const irr::video::SColorf& color, float energy);

public:
         PhotonWave();
        ~PhotonWave();
    void update(float dt, const State& state);
    void hide();
    bool isBroken() const                     { return m_scatter_time >= 0; }
    /** Lets the wave break up into sparks. */
    void scatter();
    /** Updates the sparks. Returns true once all of them are gone. */
    bool updateSparks(float dt);

    static float getDoppler(const AbstractKart* from, const AbstractKart* to);
    static irr::video::SColorf getSpectralColor(float doppler);
    static irr::video::SColorf tint(const irr::video::SColorf& neutral,
                                    float doppler);
};   // PhotonWave

// ============================================================================
/** Keeps the sparks of a broken wave alive after the photon was deleted. */
class PhotonSparks : public HitEffect
{
private:
    std::unique_ptr<PhotonWave> m_wave;
public:
    PhotonSparks(std::unique_ptr<PhotonWave> wave);
    virtual bool updateAndDelete(int ticks) OVERRIDE;
};   // PhotonSparks

#endif
