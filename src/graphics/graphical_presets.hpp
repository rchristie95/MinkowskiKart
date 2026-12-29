//  MinkowskiKart - a fun racing game with go-kart
//  Copyright (C) 2025 Alayan & MinkowskiKart team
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

#ifndef __HEADER_GRAPHICAL_PRESETS_HPP__
#define __HEADER_GRAPHICAL_PRESETS_HPP__

#include <irrString.h>
#include <string>
#include <vector>

namespace GraphicalPresets
{
    /** The named presets, as used by findCurrentGFXPreset, applyGFXPreset and
     *  --gfx-preset. */
    enum PresetLevel
    {
        PRESET_LOW = 1,
        PRESET_MEDIUM,
        PRESET_HIGH,
        PRESET_ULTRA
    };

    /** Values of UserConfigParams::m_gfx_auto_version. */
    enum AutoState
    {
        /** First start: settings have to be chosen when the graphics card is
         *  known. */
        AUTO_PENDING = -1,
        /** The player chose the settings (or they are from an older version),
         *  they are never changed. */
        AUTO_OFF = 0,
        /** Chosen from the type of the graphics card, not measured yet. */
        AUTO_CHOSEN = 1,
        /** Adjusted once to the speed of a race. */
        AUTO_ADJUSTED = 2
    };

    /** What the game recommends for this graphics card and screen. */
    struct Recommendation
    {
        /** Name of the graphics card. */
        std::string m_device;
        /** One of PresetLevel. */
        int m_preset;
        /** How many pixels the graphics card should draw at most. */
        int m_pixels;
        /** The render scale that follows for the current size of the screen. */
        float m_scale;
    };

    struct GFXPreset
    {
        bool lights;
        int shadows;
        bool bloom;
        bool lightshaft;
        bool glow;
        bool mlaa;
        bool ssao;
        bool light_scatter;
        bool animatedCharacters;
        int particles;
        int image_quality;
        bool degraded_ibl;
        int geometry_detail;
        bool pc_soft_shadows;
        bool ssr;
        bool motionblur;
        /** Depth of field */
        bool dof;
        /** Number of samples in screen effects, see m_shader_quality. */
        int shader_quality;
    };

    struct BlurPreset
    {
        bool motionblur;
        /** Depth of field */
        bool dof;
    };

    struct ScaleRttsCustomPreset
    {
        float value;
    };

    extern bool init_done;
    extern std::vector<GFXPreset> gfx_presets;
    extern std::vector<BlurPreset> blur_presets;
    extern std::vector<ScaleRttsCustomPreset> scale_rtts_presets;

    void initPresets();
    /* The find and apply preset do NOT check for the active renderer! */
    int findCurrentGFXPreset();
    void applyGFXPreset(int preset);
    irr::core::stringw getPresetName(int preset);
    irr::core::stringw getScaleName(float scale);
    int getImageQuality();
    void setImageQuality(int quality);
    float getScaleForPixels(float target_pixels, float native_pixels,
                            float max_scale);
    void applyToRenderer(bool force_reload_texture = false,
                         bool update_images = true);

    /* The automatic choice of the settings */
    void initAutomaticChoice(int argc, char* argv[]);
    bool startsInFullscreen();
    void chooseAtStart();
    void updateAutomaticChoice();
    void setChosenByPlayer(bool scale_chosen);
    Recommendation getRecommendation();
    void applyRecommendation(const Recommendation& recommendation);
}

#endif
