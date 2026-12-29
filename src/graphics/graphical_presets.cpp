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

#include "graphics/graphical_presets.hpp"

#include "config/user_config.hpp"
#include "graphics/central_settings.hpp"
#include "graphics/irr_driver.hpp"
#include "graphics/shader.hpp"
#include "graphics/shader_files_manager.hpp"
#include "graphics/sp/sp_base.hpp"
#include "graphics/sp/sp_shader_manager.hpp"
#include "guiengine/engine.hpp"
#include "guiengine/message_queue.hpp"
#include "guiengine/modaldialog.hpp"
#include "modes/profile_world.hpp"
#include "modes/world.hpp"
#include "race/race_manager.hpp"
#include "states_screens/options/options_screen_video.hpp"
#include "states_screens/state_manager.hpp"
#include "utils/log.hpp"
#include "utils/string_utils.hpp"
#include "utils/translation.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>

#ifndef SERVER_ONLY
#include <ge_main.hpp>
#include <ge_vulkan_driver.hpp>
#include <IrrlichtDevice.h>
#include <SDL.h>
#ifdef WIN32
#include <windows.h>
#else
#include <unistd.h>
extern char** environ;
#endif
#endif

namespace GraphicalPresets
{
    bool init_done = false;
    std::vector<GFXPreset> gfx_presets;
    std::vector<BlurPreset> blur_presets;
    std::vector<ScaleRttsCustomPreset> scale_rtts_presets;

    // --------------------------------------------------------------------------------------------
    void initPresets()
    {
        if (init_done)
            return;

        // All levels have dynamic lights: black holes, wormholes and other
        // effects of power-ups are drawn by that part of the renderer.
        // The render scale is not part of them, it depends on the screen.

        // For graphics chips without memory of their own
        gfx_presets.push_back // Low
        ({
            true /* light */, 0 /* shadow */, false /* bloom */, false /* lightshaft */,
            true /* glow */, true /* mlaa */, false /* ssao */, false /* light scatter */,
            true /* animatedCharacters */, 1 /* particles */, 1 /* image_quality */,
            true /* degraded IBL */, 2 /* Geometry Detail */, false /* PCSS */, false /* ssr */,
            false /* motionblur */, false /* depth of field */, 0 /* shader quality */
        });

        // Shadows and light effects with few samples
        gfx_presets.push_back // Medium
        ({
            true /* light */, 1024 /* shadow */, true /* bloom */, true /* lightshaft */,
            true /* glow */, true /* mlaa */, false /* ssao */, false /* light scatter */,
            true /* animatedCharacters */, 2 /* particles */, 1 /* image_quality */,
            false /* degraded IBL */, 3 /* Geometry Detail */, false /* PCSS */, true /* ssr */,
            false /* motionblur */, false /* depth of field */, 1 /* shader quality */
        });

        // Nearly everything, without the most expensive blur and shadows
        gfx_presets.push_back // High
        ({
            true /* light */, 2048 /* shadow */, true /* bloom */, true /* lightshaft */,
            true /* glow */, true /* mlaa */, true /* ssao */, true /* light scatter */,
            true /* animatedCharacters */, 2 /* particles */, 2 /* image_quality */,
            false /* degraded IBL */, 4 /* Geometry Detail */, false /* PCSS */, true /* ssr */,
            true /* motionblur */, false /* depth of field */, 2 /* shader quality */
        });

        // The same as the default values in user_config.hpp
        gfx_presets.push_back // Ultra
        ({
            true /* light */, 2048 /* shadow */, true /* bloom */, true /* lightshaft */,
            true /* glow */, true /* mlaa */, true /* ssao */, true /* light scatter */,
            true /* animatedCharacters */, 2 /* particles */, 2 /* image_quality */,
            false /* degraded IBL */, 5 /* Geometry Detail */, true /* PCSS */, true /* ssr */,
            true /* motionblur */, true /* depth of field */, 2 /* shader quality */
        });

        blur_presets.push_back // Level 0
        ({
            false /* motionblur */, false /* depth of field */
        });
    
        blur_presets.push_back // Level 1
        ({
            true  /* motionblur */, false /* depth of field */
        });
    
        blur_presets.push_back // Level 2
        ({
            true  /* motionblur */, true  /* depth of field */
        });
    
        scale_rtts_presets.push_back({ 0.3f });
        scale_rtts_presets.push_back({ 0.35f });
        scale_rtts_presets.push_back({ 0.4f });
        scale_rtts_presets.push_back({ 0.45f });
        scale_rtts_presets.push_back({ 0.5f });
        scale_rtts_presets.push_back({ 0.55f });
        scale_rtts_presets.push_back({ 0.6f });
        scale_rtts_presets.push_back({ 0.65f });
        scale_rtts_presets.push_back({ 0.7f });
        scale_rtts_presets.push_back({ 0.75f });
        scale_rtts_presets.push_back({ 0.8f });
        scale_rtts_presets.push_back({ 0.85f });
        scale_rtts_presets.push_back({ 0.9f });
        scale_rtts_presets.push_back({ 0.95f });
        scale_rtts_presets.push_back({ 1.0f });
        scale_rtts_presets.push_back({ 1.25f });
        scale_rtts_presets.push_back({ 1.5f });
        scale_rtts_presets.push_back({ 2.0f });

        init_done = true;
    }   // initPresets

    // --------------------------------------------------------------------------------------------
    /* This function returns the currently active GFX preset, if any. If custom settings are
    * currently used, it returns -1. It does NOT check the active renderer. */
    int findCurrentGFXPreset()
    {
        for (unsigned int l = 0; l < gfx_presets.size(); l++)
        {
            if (gfx_presets[l].animatedCharacters == UserConfigParams::m_animated_characters &&
                gfx_presets[l].particles          == UserConfigParams::m_particles_effects   &&
                gfx_presets[l].image_quality      == getImageQuality()                       &&
                gfx_presets[l].bloom              == UserConfigParams::m_bloom               &&
                gfx_presets[l].glow               == UserConfigParams::m_glow                &&
                gfx_presets[l].lights             == UserConfigParams::m_dynamic_lights      &&
                gfx_presets[l].lightshaft         == UserConfigParams::m_light_shaft         &&
                gfx_presets[l].mlaa               == UserConfigParams::m_mlaa                &&
                gfx_presets[l].shadows            == UserConfigParams::m_shadows_resolution  &&
                gfx_presets[l].ssao               == UserConfigParams::m_ssao                &&
                gfx_presets[l].light_scatter      == UserConfigParams::m_light_scatter       &&
                gfx_presets[l].degraded_ibl       == UserConfigParams::m_degraded_IBL        &&
                gfx_presets[l].geometry_detail    == UserConfigParams::m_geometry_level      &&
                gfx_presets[l].pc_soft_shadows    == UserConfigParams::m_pcss                &&
                gfx_presets[l].ssr                == UserConfigParams::m_ssr                 &&
                gfx_presets[l].motionblur         == UserConfigParams::m_motionblur          &&
                gfx_presets[l].dof                == UserConfigParams::m_dof                 &&
                gfx_presets[l].shader_quality     == UserConfigParams::m_shader_quality      &&
                !UserConfigParams::m_vk_debug_ao)
            {
                return (l + 1);
            }
        }
        return -1;
    }   // findCurrentGFXPreset

    // --------------------------------------------------------------------------------------------
    void applyGFXPreset(int level)
    {
        level--;
        level = std::min((int)gfx_presets.size() - 1, std::max(0, level));
        UserConfigParams::m_animated_characters = gfx_presets[level].animatedCharacters;
        UserConfigParams::m_particles_effects = gfx_presets[level].particles;
        setImageQuality(gfx_presets[level].image_quality);
        UserConfigParams::m_bloom              = gfx_presets[level].bloom;
        UserConfigParams::m_glow               = gfx_presets[level].glow;
        UserConfigParams::m_dynamic_lights     = gfx_presets[level].lights;
        UserConfigParams::m_light_shaft        = gfx_presets[level].lightshaft;
        UserConfigParams::m_mlaa               = gfx_presets[level].mlaa;
        UserConfigParams::m_shadows_resolution = gfx_presets[level].shadows;
        UserConfigParams::m_ssao               = gfx_presets[level].ssao;
        UserConfigParams::m_light_scatter      = gfx_presets[level].light_scatter;
        UserConfigParams::m_degraded_IBL       = gfx_presets[level].degraded_ibl;
        UserConfigParams::m_geometry_level     = gfx_presets[level].geometry_detail;
        UserConfigParams::m_pcss               = gfx_presets[level].pc_soft_shadows;
        UserConfigParams::m_ssr                = gfx_presets[level].ssr;
        UserConfigParams::m_motionblur         = gfx_presets[level].motionblur;
        UserConfigParams::m_dof                = gfx_presets[level].dof;
        UserConfigParams::m_shader_quality     = gfx_presets[level].shader_quality;
        // The experimental ambient occlusion of Vulkan is in no preset
        UserConfigParams::m_vk_debug_ao        = false;
    }   // applyGFXPreset

    // --------------------------------------------------------------------------------------------
    core::stringw getPresetName(int preset)
    {
        switch (preset)
        {
        case PRESET_LOW:    return _C("Graphics level", "Low");
        case PRESET_MEDIUM: return _C("Graphics level", "Medium");
        case PRESET_HIGH:   return _C("Graphics level", "High");
        case PRESET_ULTRA:  return _C("Graphics level", "Ultra");
        //I18N: custom video settings
        default:            return _("Custom");
        }
    }   // getPresetName

    // --------------------------------------------------------------------------------------------
    /** Returns the render scale as a percentage. */
    core::stringw getScaleName(float scale)
    {
        return core::stringw((int)(scale * 100.0f + 0.5f)) + L"%";
    }   // getScaleName

    // --------------------------------------------------------------------------------------------
    int getImageQuality()
    {
        // If high definition texture is true, the max texture size is 2048. Else, it's 512.
        if (UserConfigParams::m_anisotropic == 4 &&
            (UserConfigParams::m_high_definition_textures & 0x01) == 0x00 &&
            UserConfigParams::m_hq_mipmap == false)
            return 0;
        if (UserConfigParams::m_anisotropic == 16 &&
            (UserConfigParams::m_high_definition_textures & 0x01) == 0x00 &&
            UserConfigParams::m_hq_mipmap == false)
            return 1;
        if (UserConfigParams::m_anisotropic == 16 &&
            (UserConfigParams::m_high_definition_textures & 0x01) == 0x01 &&
            UserConfigParams::m_hq_mipmap == true)
            return 2;
        return 1;
    }   // getImageQuality

    // --------------------------------------------------------------------------------------------
    /* This function updates the user config parameters to a new config level.
    * It does NOT ensure that the new parameters are properly applied. */
    void setImageQuality(int quality)
    {
        assert (quality >= 0 && quality <= 2);
        UserConfigParams::m_anisotropic              = (quality >= 1) ? 16   : 4;
        UserConfigParams::m_high_definition_textures = (quality >= 2) ? 0x03 : 0x02;
        UserConfigParams::m_hq_mipmap                = (quality >= 2) ? true : false;
    }   // setImageQuality

    // --------------------------------------------------------------------------------------------
    /** Returns the render scale with which a screen with native_pixels needs at
     *  most target_pixels. It is one of the values of the options screen, and not
     *  below 50%, because the picture gets too blurred then. */
    float getScaleForPixels(float target_pixels, float native_pixels, float max_scale)
    {
        float scale = max_scale;
        if (native_pixels > 0.0f)
            scale = std::min(scale, std::sqrt(target_pixels / native_pixels));
        scale = std::max(scale, 0.5f);
        return std::floor(scale * 20.0f + 0.001f) / 20.0f;
    }   // getScaleForPixels

    // --------------------------------------------------------------------------------------------
    /** Makes the renderer use the current graphics settings.
     *  \param force_reload_texture Reload textures even if their size is the same.
     *  \param update_images False if the image quality (textures) is not updated.
     */
    void applyToRenderer(bool force_reload_texture, bool update_images)
    {
#ifndef SERVER_ONLY
        // The engine keeps the values it uses, so what changed is known from them
        GE::GEConfig* config = GE::getGEConfig();
        const GE::GEConfig old = *config;
        config->m_shader_quality = UserConfigParams::m_shader_quality;
        OptionsScreenVideo::setSSR();
        // As in IrrDriver::initDevice, OpenGL reads the rest from the user config
        const video::E_DRIVER_TYPE type = GE::getDriver()->getDriverType();
        if (type == video::EDT_VULKAN || type == video::EDT_METAL)
        {
            config->m_pbr = UserConfigParams::m_dynamic_lights;
            config->m_ibl = !UserConfigParams::m_degraded_IBL;
            config->m_pcss = UserConfigParams::m_pcss;
            config->m_glow = UserConfigParams::m_glow;
            config->m_shadow_map_size = UserConfigParams::m_dynamic_lights ?
                (int)UserConfigParams::m_shadows_resolution : 0;
            config->m_render_scale = UserConfigParams::m_scale_rtts_factor;
        }

        const bool quality_changed = config->m_shader_quality != old.m_shader_quality;
        if (GE::GEVulkanDriver* vk = GE::getVKDriver())
        {
            // The type of the reflections and the scale change the size of the
            // images to draw to, the lights and the quality change the shaders
            const bool scale = config->m_render_scale != old.m_render_scale ||
                config->m_screen_space_reflection_type != old.m_screen_space_reflection_type;
            const bool shaders = config->m_pbr != old.m_pbr || quality_changed;
            const bool ibl = config->m_ibl != old.m_ibl;
            // The shadow map is created together with the draw calls
            if (scale || shaders || ibl ||
                config->m_shadow_map_size != old.m_shadow_map_size)
                vk->updateDriver(scale, shaders, ibl);
        }
        else if (quality_changed && update_images && CVS->isGLSL())
        {
            // The files contain the value
            SP::SPShaderManager::get()->unloadAll();
            ShaderBase::killShaders();
            ShaderFilesManager::getInstance()->removeAllShaderFiles();
            SP::SPShaderManager::get()->initAll();
        }
        if (update_images)
            OptionsScreenVideo::updateImageQuality(force_reload_texture);
#endif
    }   // applyToRenderer

    // ============================================================================================
    // The automatic choice
    // ============================================================================================
#ifndef SERVER_ONLY
    /** False in tests, servers and races that are started from the command line. */
    static bool g_automatic = false;
    /** If the window has to fill the screen because this is the first start. */
    static bool g_fullscreen_start = false;
    /** Duration of the measured frames in seconds. */
    static std::vector<float> g_frame_times;
    static float g_measured_time = 0.0f;
    /** Sum of the times of the graphics card in ms, and from how many frames. */
    static float g_gpu_time = 0.0f;
    static unsigned g_gpu_frames = 0;
    /** Time in the current race without pauses. */
    static float g_race_time = 0.0f;
    static unsigned g_measured_players = 0;
    static bool g_was_racing = false;

    /** Goal of the automatic choice. */
    static const float TARGET_FPS = 60.0f;
    /** The start of a race is not measured: textures and shaders are still loaded. */
    static const float SKIPPED_RACE_TIME = 5.0f;
    static const float MIN_MEASURED_TIME = 15.0f;
    static const float MAX_MEASURED_TIME = 90.0f;

    enum DeviceType { DEVICE_SOFTWARE, DEVICE_INTEGRATED, DEVICE_SMALL, DEVICE_NORMAL,
                      DEVICE_BIG };

    // --------------------------------------------------------------------------------------------
    /** Tests need the same settings on each computer. They are started with a
     *  directory of their own or with one of the MK_... variables. */
    static bool isTestRun()
    {
        if (getenv("SUPERTUXKART_SAVEDIR"))
            return true;
#ifdef WIN32
        bool found = false;
        LPWCH variables = GetEnvironmentStringsW();
        for (LPWCH v = variables; v && *v && !found; v += wcslen(v) + 1)
            found = wcsncmp(v, L"MK_", 3) == 0;
        if (variables)
            FreeEnvironmentStringsW(variables);
        return found;
#else
        for (char** v = environ; v && *v; v++)
        {
            if (strncmp(*v, "MK_", 3) == 0)
                return true;
        }
        return false;
#endif
    }   // isTestRun

    // --------------------------------------------------------------------------------------------
    static bool isSteamDeck()
    {
        const char* deck = getenv("SteamDeck");
        return deck && strcmp(deck, "1") == 0;
    }   // isSteamDeck

    // --------------------------------------------------------------------------------------------
    /** Returns the name of the graphics card and how fast it probably is. */
    static DeviceType getDeviceType(std::string* name)
    {
        if (GE::GEVulkanDriver* vk = GE::getVKDriver())
        {
            const VkPhysicalDeviceProperties& p = vk->getPhysicalDeviceProperties();
            *name = p.deviceName;
            if (p.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU)
                return DEVICE_SOFTWARE;
            if (p.deviceType != VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU)
                return DEVICE_INTEGRATED;
            // The size of the memory tells small cards from big ones
            VkPhysicalDeviceMemoryProperties memory = {};
            vkGetPhysicalDeviceMemoryProperties(vk->getPhysicalDevice(), &memory);
            VkDeviceSize size = 0;
            for (unsigned i = 0; i < memory.memoryHeapCount; i++)
            {
                if (memory.memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT)
                    size = std::max(size, memory.memoryHeaps[i].size);
            }
            const float gb = (float)size / (1024.0f * 1024.0f * 1024.0f);
            return gb < 2.5f ? DEVICE_SMALL : gb < 11.0f ? DEVICE_NORMAL : DEVICE_BIG;
        }
        if (!CVS->isGLSL())
        {
            *name = "";
            return DEVICE_INTEGRATED;
        }
        // OpenGL doesn't tell the type
        std::string vendor, version;
        irr_driver->getOpenGLData(&vendor, name, &version);
        const std::string n = StringUtils::toLowerCase(*name);
        auto has = [&n](const char* s) { return n.find(s) != std::string::npos; };
        if (has("llvmpipe") || has("swiftshader") || has("gdi generic") ||
            has("microsoft basic"))
            return DEVICE_SOFTWARE;
        // Integrated chips of AMD have no model number like "RX 6600", but some
        // are called "Radeon 780M Graphics"
        if ((has("intel") && !has("arc")) || has("radeon(tm) graphics") ||
            has("radeon graphics") || (has("m graphics") && !has("rx ")) ||
            has("vega 3") || (has("vega 6") && !has("vega 64")) || has("vega 7") ||
            has("vega 8") || has("vega 10") || has("vega 11") || has("custom gpu"))
            return DEVICE_INTEGRATED;
        return DEVICE_NORMAL;
    }   // getDeviceType

    // --------------------------------------------------------------------------------------------
    static float getScreenPixels()
    {
        return (float)irr_driver->getActualScreenSize().getArea();
    }   // getScreenPixels

    // --------------------------------------------------------------------------------------------
    /** Returns the frame rate to reach, which is less than 60 if the screen or the
     *  player doesn't allow more. */
    static float getTargetFPS()
    {
        float fps = TARGET_FPS;
        int display = 0;
        if (GE::getVKDriver())
            display = SDL_GetWindowDisplayIndex(GE::getVKDriver()->getSDLWindow());
        SDL_DisplayMode mode;
        if (display >= 0 && SDL_GetCurrentDisplayMode(display, &mode) == 0 &&
            mode.refresh_rate >= 24)
            fps = std::min(fps, (float)mode.refresh_rate);
        if (UserConfigParams::m_swap_interval == 0)
            fps = std::min(fps, (float)UserConfigParams::m_max_fps);
        return fps;
    }   // getTargetFPS

    // --------------------------------------------------------------------------------------------
    static void clearMeasurement()
    {
        g_frame_times.clear();
        g_measured_time = 0.0f;
        g_gpu_time = 0.0f;
        g_gpu_frames = 0;
        g_measured_players = 0;
    }   // clearMeasurement

    // --------------------------------------------------------------------------------------------
    /** Changes the settings once with the frame times of a race. It isn't known if
     *  pixels or triangles take the time, so both are reduced if the graphics card
     *  is too slow. */
    static void adjustToMeasurement()
    {
        std::sort(g_frame_times.begin(), g_frame_times.end());
        const float fps = (float)g_frame_times.size() / g_measured_time;
        // 5% of the frames are slower than this
        const float slow_fps = 1.0f / g_frame_times[g_frame_times.size() * 95 / 100];
        // What the graphics card could do without waiting for the screen or the
        // processor, 0 if unknown (OpenGL)
        const float gpu_fps = g_gpu_frames > g_frame_times.size() / 2 ?
            1000.0f * (float)g_gpu_frames / g_gpu_time : 0.0f;
        const bool split_screen = g_measured_players > 1;
        clearMeasurement();

        const int old_level = findCurrentGFXPreset();
        const float screen = getScreenPixels();
        if (old_level < PRESET_LOW || screen < 1.0f)
            return;
        const float old_scale = UserConfigParams::m_scale_rtts_factor;
        const float target = getTargetFPS();
        int level = old_level;
        float pixels = old_scale * old_scale * screen;
        // Below 1 if it is too slow. Single slow frames are normal, e.g. if
        // something explodes.
        float speed = std::min(fps / target, slow_fps / (0.6f * target));
        Log::info("GraphicalPresets", "Measured %.0f fps, slow frames %.0f fps, "
            "graphics card %.0f fps, wanted %.0f fps.", fps, slow_fps, gpu_fps, target);

        // Without the time of the graphics card this is only seen without vsync or
        // with a fast screen
        const float possible_fps = gpu_fps > 0.0f ? gpu_fps : fps;
        if (speed < 50.0f / 60.0f && gpu_fps > 1.3f * target)
        {
            // The processor is too slow: fewer objects and particles help, fewer
            // pixels don't
            level = std::max(level - 1, (int)PRESET_LOW);
            pixels = std::max(pixels, (float)UserConfigParams::m_gfx_auto_pixels);
        }
        else if (speed < 50.0f / 60.0f)
        {
            // A level is assumed to save about a quarter of the time
            while (speed < 0.8f && level > PRESET_LOW)
            {
                level--;
                speed *= 1.35f;
            }
            pixels *= std::min(speed, 1.0f);
        }
        else if (!split_screen && possible_fps > 1.6f * TARGET_FPS &&
            slow_fps > 0.75f * target)
        {
            // First a sharper picture
            float spare = possible_fps / (1.25f * TARGET_FPS);
            const float more_pixels = std::min(spare, screen / pixels);
            pixels *= more_pixels;
            spare /= more_pixels;
            if (spare > 1.35f && level < PRESET_ULTRA)
                level++;
            pixels = std::max(pixels, (float)UserConfigParams::m_gfx_auto_pixels);
        }

        const float scale = getScaleForPixels(pixels, screen, 1.0f);
        const bool changed = level != old_level || scale != old_scale;
        // With one player it is faster, then more may be possible
        if (changed || !split_screen)
            UserConfigParams::m_gfx_auto_version = AUTO_ADJUSTED;
        if (changed)
        {
            // The same number of pixels is used with another resolution
            UserConfigParams::m_gfx_auto_pixels = (int)pixels;
            UserConfigParams::m_scale_rtts_factor = scale;
            applyGFXPreset(level);
            applyToRenderer();
            const core::stringw percent = getScaleName(scale);
            const bool better = level > old_level ||
                (level == old_level && scale > old_scale);
            core::stringw msg;
            if (better)
            {
                //I18N: the name of a graphics level and the render resolution, e.g. 85%
                msg = _("Your computer is fast, so the graphics are better now: "
                    "%s, %s resolution. Change it in Options > Graphics.",
                    getPresetName(level), percent);
            }
            else
            {
                //I18N: the name of a graphics level and the render resolution, e.g. 85%
                msg = _("The graphics were reduced so that the game runs smoothly: "
                    "%s, %s resolution. Change it in Options > Graphics.",
                    getPresetName(level), percent);
            }
            MessageQueue::add(MessageQueue::MT_GENERIC, msg);
            Log::info("GraphicalPresets", "Changed preset %i to %i, render scale "
                "%.2f to %.2f.", old_level, level, old_scale, scale);
        }
        user_config->saveConfig();
    }   // adjustToMeasurement

    // --------------------------------------------------------------------------------------------
    /** Measures the frames of the first race and changes the settings after it. */
    static void measureRace(float frame_time)
    {
        World* world = World::getWorld();
        if (!world)
        {
            g_was_racing = false;
            g_race_time = 0.0f;
            if (g_measured_time >= MIN_MEASURED_TIME &&
                StateManager::get()->getGameState() == GUIEngine::MENU)
                adjustToMeasurement();
            return;
        }
        if (world->isStartPhase())
            g_race_time = 0.0f;

        const RaceManager* rm = RaceManager::get();
        const RaceManager::MinorRaceModeType mode = rm->getMinorMode();
        const bool racing = world->getPhase() == WorldStatus::RACE_PHASE &&
            mode != RaceManager::MINOR_MODE_OVERWORLD &&
            mode != RaceManager::MINOR_MODE_CUTSCENE &&
            mode != RaceManager::MINOR_MODE_TUTORIAL &&
            !rm->isBenchmarking() && !ProfileWorld::isProfileMode() &&
            !GUIEngine::ModalDialog::isADialogActive() &&
            irr_driver->getDevice()->isWindowActive() &&
            // The picture has to be sent through the network
            !(GE::getVKDriver() && GE::getVKDriver()->isRemoteScreen());
        // The first frame after a pause contains the pause
        const bool was_racing = g_was_racing;
        g_was_racing = racing;
        if (!racing || !was_racing)
            return;
        g_race_time += frame_time;
        // Very long frames are e.g. a window that is moved
        if (g_race_time < SKIPPED_RACE_TIME || frame_time > 0.5f ||
            g_measured_time >= MAX_MEASURED_TIME)
            return;
        g_frame_times.push_back(frame_time);
        g_measured_time += frame_time;
        const float gpu_time = GE::getLastGPUTime();
        if (gpu_time > 0.0f)
        {
            g_gpu_time += gpu_time;
            g_gpu_frames++;
        }
        g_measured_players = std::max(g_measured_players, rm->getNumLocalPlayers());
    }   // measureRace

    // --------------------------------------------------------------------------------------------
    /** Keeps the number of drawn pixels if the size of the window changes, unless
     *  the player chose the render scale. */
    static void updateScaleForScreen(float frame_time)
    {
        static float known_pixels = 0.0f;
        static float new_pixels = 0.0f;
        static float unchanged_time = 0.0f;
        if (UserConfigParams::m_gfx_auto_pixels <= 0)
            return;
        const float pixels = getScreenPixels();
        if (pixels == known_pixels || pixels < 1.0f)
            return;
        // While a window is resized with the mouse, its size changes all the time
        if (pixels != new_pixels)
        {
            new_pixels = pixels;
            unchanged_time = 0.0f;
        }
        unchanged_time += frame_time;
        if (unchanged_time < 0.5f)
            return;
        // OpenGL can't do it during a race
        if (!GE::getVKDriver() && World::getWorld())
            return;
        known_pixels = pixels;
        // Frames with another size can't be compared
        clearMeasurement();
        const float scale = getScaleForPixels(
            (float)UserConfigParams::m_gfx_auto_pixels, pixels, 1.0f);
        if (scale == UserConfigParams::m_scale_rtts_factor)
            return;
        Log::info("GraphicalPresets", "Render scale %.2f for the new resolution.", scale);
        UserConfigParams::m_scale_rtts_factor = scale;
        applyToRenderer(false/*force_reload_texture*/, false/*update_images*/);
    }   // updateScaleForScreen
#endif

    // --------------------------------------------------------------------------------------------
    /** Decides if settings can be chosen automatically. Call it when the config file
     *  is loaded and before the window is created. */
    void initAutomaticChoice(int argc, char* argv[])
    {
#ifndef SERVER_ONLY
        bool window_given = false;
        g_automatic = !isTestRun();
        for (int i = 1; i < argc; i++)
        {
            const std::string arg = argv[i];
            auto starts = [&arg](const char* s) { return arg.compare(0, strlen(s), s) == 0; };
            // Somebody wants a certain race or no window at all
            if (arg == "-N" || arg == "-R" || arg == "-l" || starts("--no-start-screen") ||
                starts("--race-now") || starts("--profile-") || starts("--benchmark") ||
                starts("--tutorial") || starts("--relativity-lesson") ||
                starts("--powerup-demo") || starts("--cutscene") ||
                starts("--unit-testing") || starts("--history") || starts("--demo-mode") ||
                starts("--no-graphics") || starts("--connect-now") ||
                starts("--auto-connect") || arg.find("-server") != std::string::npos)
                g_automatic = false;
            if (arg == "-w" || arg == "-f" || starts("-s=") || starts("--windowed") ||
                starts("--fullscreen") || starts("--screensize"))
                window_given = true;
        }
#ifdef WIN32
        const bool fullscreen_wanted = true;
#else
        const bool fullscreen_wanted = isSteamDeck();
#endif
        g_fullscreen_start = g_automatic && !window_given && fullscreen_wanted &&
            UserConfigParams::m_gfx_auto_version == AUTO_PENDING;
#endif
    }   // initAutomaticChoice

    // --------------------------------------------------------------------------------------------
    /** Returns true once if the window has to fill the screen at the first start. */
    bool startsInFullscreen()
    {
#ifndef SERVER_ONLY
        const bool result = g_fullscreen_start;
        g_fullscreen_start = false;
        return result;
#else
        return false;
#endif
    }   // startsInFullscreen

    // --------------------------------------------------------------------------------------------
    /** Chooses the settings at the first start, or if there is another graphics card.
     *  Called when the graphics card is known, but before anything is loaded. */
    void chooseAtStart()
    {
#ifndef SERVER_ONLY
        const int state = UserConfigParams::m_gfx_auto_version;
        if (!g_automatic || GUIEngine::isNoGraphics() || state == AUTO_OFF)
            return;
        const Recommendation r = getRecommendation();
        // The names in OpenGL are different, so they can't be compared
        const bool other_device = state != AUTO_PENDING && GE::getVKDriver() &&
            r.m_device != (std::string)UserConfigParams::m_gfx_auto_device;
        if (state != AUTO_PENDING && !other_device)
            return;
        if (state == AUTO_PENDING && isSteamDeck())
        {
            // The screen is small
            UserConfigParams::m_font_size = 4.0f;
        }
        applyRecommendation(r);
        // Textures are loaded later
        SP::setMaxTextureSize();
        applyToRenderer(false/*force_reload_texture*/, false/*update_images*/);
        user_config->saveConfig();
#endif
    }   // chooseAtStart

    // --------------------------------------------------------------------------------------------
    /** Called once per frame, between two frames. */
    void updateAutomaticChoice()
    {
#ifndef SERVER_ONLY
        typedef std::chrono::steady_clock Clock;
        static Clock::time_point last = Clock::now();
        const Clock::time_point now = Clock::now();
        const float frame_time = std::chrono::duration<float>(now - last).count();
        last = now;
        updateScaleForScreen(frame_time);
        if (g_automatic && UserConfigParams::m_gfx_auto_version == AUTO_CHOSEN)
            measureRace(frame_time);
#endif
    }   // updateAutomaticChoice

    // --------------------------------------------------------------------------------------------
    /** The player changed a setting, so nothing is changed automatically any more.
     *  \param scale_chosen If it was the render scale. Otherwise the scale is still
     *  adapted to the size of the screen. */
    void setChosenByPlayer(bool scale_chosen)
    {
        UserConfigParams::m_gfx_auto_version = AUTO_OFF;
        if (scale_chosen)
            UserConfigParams::m_gfx_auto_pixels = 0;
    }   // setChosenByPlayer

    // --------------------------------------------------------------------------------------------
    Recommendation getRecommendation()
    {
        Recommendation r;
        r.m_preset = PRESET_HIGH;
        // About 2560x1440
        r.m_pixels = 3700000;
        r.m_scale = 1.0f;
#ifndef SERVER_ONLY
        switch (getDeviceType(&r.m_device))
        {
        case DEVICE_SOFTWARE:
            r.m_preset = PRESET_LOW;
            r.m_pixels = 500000;
            break;
        case DEVICE_INTEGRATED:
            r.m_preset = PRESET_LOW;
            r.m_pixels = 1300000;
            break;
        case DEVICE_SMALL:
            r.m_preset = PRESET_MEDIUM;
            r.m_pixels = 2100000;
            break;
        case DEVICE_NORMAL:
            break;
        case DEVICE_BIG:
            r.m_preset = PRESET_ULTRA;
            break;
        }
        r.m_scale = getScaleForPixels((float)r.m_pixels, getScreenPixels(), 1.0f);
#endif
        return r;
    }   // getRecommendation

    // --------------------------------------------------------------------------------------------
    /** Stores the recommended settings. They are adjusted once more after the next
     *  race. Call applyToRenderer afterwards. */
    void applyRecommendation(const Recommendation& r)
    {
        applyGFXPreset(r.m_preset);
        UserConfigParams::m_scale_rtts_factor = r.m_scale;
        UserConfigParams::m_gfx_auto_pixels = r.m_pixels;
        UserConfigParams::m_gfx_auto_device = r.m_device;
        UserConfigParams::m_gfx_auto_version = AUTO_CHOSEN;
#ifndef SERVER_ONLY
        clearMeasurement();
#endif
        Log::info("GraphicalPresets", "Chose preset %i and render scale %.2f for %s.",
            r.m_preset, r.m_scale, r.m_device.c_str());
    }   // applyRecommendation
}   // GraphicalPresets
