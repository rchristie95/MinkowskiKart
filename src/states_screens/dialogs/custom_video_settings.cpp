//  MinkowskiKart - a fun racing game with go-kart
//  Copyright (C) 2009-2015 Marianne Gagnon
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

#include "states_screens/dialogs/custom_video_settings.hpp"

#include "config/user_config.hpp"
#include "graphics/graphical_presets.hpp"
#include "guiengine/widgets/check_box_widget.hpp"
#include "guiengine/widgets/ribbon_widget.hpp"
#include "guiengine/widgets/spinner_widget.hpp"
#include "states_screens/options/options_screen_video.hpp"
#include "states_screens/state_manager.hpp"
#include "graphics/central_settings.hpp"
#include "graphics/irr_driver.hpp"
#include "main_loop.hpp"
#include "utils/string_utils.hpp"
#include "utils/translation.hpp"

#include <IGUIEnvironment.h>
#ifndef SERVER_ONLY
#include <ge_main.hpp>
#include <ge_vulkan_driver.hpp>
#endif

using namespace GUIEngine;
using namespace irr;
using namespace irr::core;
using namespace irr::gui;

// -----------------------------------------------------------------------------

CustomVideoSettingsDialog::CustomVideoSettingsDialog(const float w, const float h) :
        ModalDialog(w, h)
{
    loadFromFile("custom_video_settings.stkgui");
    updateActivation("");
}

// -----------------------------------------------------------------------------

CustomVideoSettingsDialog::~CustomVideoSettingsDialog()
{
}

// -----------------------------------------------------------------------------

void CustomVideoSettingsDialog::beforeAddingWidgets()
{
#ifndef SERVER_ONLY
    getWidget<CheckBoxWidget>("animated_characters")
        ->setState(UserConfigParams::m_animated_characters);
    getWidget<CheckBoxWidget>("dof")->setState(UserConfigParams::m_dof);
    
    SpinnerWidget* particles_effects = getWidget<SpinnerWidget>("particles_effects");
    assert(particles_effects != NULL);
    particles_effects->addLabel(_C("Particle effects", "Disabled"));
    particles_effects->addLabel(_C("Particle effects", "Important only"));
    particles_effects->addLabel(_C("Particle effects", "Enabled"));
    particles_effects->setValue(UserConfigParams::m_particles_effects);

    SpinnerWidget* geometry_level = getWidget<SpinnerWidget>("geometry_detail");
    geometry_level->addLabel(_C("Geometry level", "Very low"));
    geometry_level->addLabel(_C("Geometry level", "Low"));
    geometry_level->addLabel(_C("Geometry level", "Medium"));
    geometry_level->addLabel(_C("Geometry level", "High"));
    geometry_level->addLabel(_C("Geometry level", "Very high"));
    geometry_level->addLabel(_C("Geometry level", "Ultra high"));
    geometry_level->setValue(UserConfigParams::m_geometry_level);

    SpinnerWidget* filtering = getWidget<SpinnerWidget>("image_quality");
    filtering->addLabel(_C("Image quality", "Very low"));
    filtering->addLabel(_C("Image quality", "Low"));
    filtering->addLabel(_C("Image quality", "High"));
    filtering->setValue(GraphicalPresets::getImageQuality());

    SpinnerWidget* shadows = getWidget<SpinnerWidget>("shadows");
    shadows->addLabel(_C("Shadows", "Disabled"));   // 0
    shadows->addLabel(_C("Shadows", "Low"));        // 1
    shadows->addLabel(_C("Shadows", "Medium"));     // 2
    shadows->addLabel(_C("Shadows", "High"));       // 3
    shadows->addLabel(_C("Shadows", "Very high"));  // 4
    shadows->setValue(UserConfigParams::m_shadows_resolution == 2048 ?
                      (UserConfigParams::m_pcss ? 4 : 3) :
                      UserConfigParams::m_shadows_resolution == 1024 ? 2 :
                      UserConfigParams::m_shadows_resolution ==  512 ? 1 : 0);

    // Vulkan post-processing style knobs (scaled integers, see
    // user_config.hpp)
    getWidget<SpinnerWidget>("vk_exposure")
        ->setValue(UserConfigParams::m_vk_exposure);
    getWidget<SpinnerWidget>("vk_saturation")
        ->setValue(UserConfigParams::m_vk_saturation);
    getWidget<SpinnerWidget>("vk_vignette")
        ->setValue(UserConfigParams::m_vk_vignette);
    getWidget<SpinnerWidget>("vk_sharpness")
        ->setValue(UserConfigParams::m_vk_sharpness);
    getWidget<SpinnerWidget>("vk_flare")
        ->setValue(UserConfigParams::m_vk_flare);

    getWidget<CheckBoxWidget>("dynamiclight")->setState(UserConfigParams::m_dynamic_lights);
    getWidget<CheckBoxWidget>("lightshaft")->setState(UserConfigParams::m_light_shaft);
    getWidget<CheckBoxWidget>("ibl")->setState(!UserConfigParams::m_degraded_IBL);
    getWidget<CheckBoxWidget>("motionblur")->setState(UserConfigParams::m_motionblur);
    getWidget<CheckBoxWidget>("mlaa")->setState(UserConfigParams::m_mlaa);
    getWidget<CheckBoxWidget>("glow")->setState(UserConfigParams::m_glow);
    // Under Vulkan the ambient-occlusion checkbox drives the experimental GE
    // AO path (m_vk_debug_ao); under OpenGL it drives the SP SSAO (m_ssao).
    {
        const bool vk_cfg =
            std::string(UserConfigParams::m_render_driver) == "vulkan";
        getWidget<CheckBoxWidget>("ssao")->setState(vk_cfg ?
            UserConfigParams::m_vk_debug_ao : UserConfigParams::m_ssao);
    }
    getWidget<CheckBoxWidget>("ssr")->setState(UserConfigParams::m_ssr);
    getWidget<CheckBoxWidget>("bloom")->setState(UserConfigParams::m_bloom);
    getWidget<CheckBoxWidget>("lightscattering")->setState(UserConfigParams::m_light_scatter);
    if (CVS->isEXTTextureCompressionS3TCUsable())
    {
        getWidget<CheckBoxWidget>("texture_compression")->setState(UserConfigParams::m_texture_compression);
    }
    else
    {
        CheckBoxWidget* cb_tex_cmp = getWidget<CheckBoxWidget>("texture_compression");
        cb_tex_cmp->setState(false);
        cb_tex_cmp->setActive(false);
    }

    GUIEngine::SpinnerWidget* rds = getWidget<GUIEngine::SpinnerWidget>("render_driver");
    assert( rds != NULL );

    rds->m_properties[PROP_WRAP_AROUND] = "true";
    rds->clearLabels();
#if defined(__APPLE__)
    // macOS: OpenGL 4.1 is deprecated. Offer MoltenVK (the polished default,
    // stored as "vulkan") vs the EXPERIMENTAL native Metal backend (stored as
    // "metal"). The display labels are mapped to those stored driver strings in
    // processEvent so the many m_render_driver == "vulkan" checks keep working.
    rds->addLabel("MoltenVK");
    rds->addLabel("Metal");
    rds->setValue(std::string(UserConfigParams::m_render_driver) == "metal" ? 1 : 0);
#else
    rds->addLabel("OpenGL");
    rds->addLabel("Vulkan");
    const int rd_count = 2;
    bool found = false;
    for (int i = 0; i < rd_count; i++)
    {
        std::string rd = StringUtils::wideToUtf8(rds->getStringValueFromID(i).make_lower());
        if (std::string(UserConfigParams::m_render_driver) == rd)
        {
            rds->setValue(i);
            found = true;
            break;
        }
    }
    if (!found)
    {
        rds->addLabel(StringUtils::utf8ToWide(UserConfigParams::m_render_driver));
        rds->setValue(rd_count);
    }
#endif
    rds->setActive(StateManager::get()->getGameState() != GUIEngine::INGAME_MENU);
#endif
} // beforeAddingWidgets

// -----------------------------------------------------------------------------

// On macOS the render-driver spinner shows "MoltenVK"/"Metal"; map those display
// labels to the stored driver strings ("vulkan"/"metal") so the many
// m_render_driver == "vulkan" checks across the codebase keep working. On other
// platforms the (lower-cased) label already is the driver string.
static std::string mapRenderDriverLabel(const std::string& label_lower)
{
#if defined(__APPLE__)
    if (label_lower == "moltenvk") return "vulkan";
    if (label_lower == "metal")    return "metal";
#endif
    return label_lower;
}   // mapRenderDriverLabel

// -----------------------------------------------------------------------------

GUIEngine::EventPropagation CustomVideoSettingsDialog::processEvent(const std::string& eventSource)
{
#ifndef SERVER_ONLY
    if (eventSource == "render_driver")
    {
        // We will only update settings if the changed renderer is
        // kept when the players chooses to apply the new config
        // However, we immediately update the GUI to show which
        // advanced settings are available or not with the chosen renderer
        std::string rd = mapRenderDriverLabel(StringUtils::wideToUtf8(
            getWidget<GUIEngine::SpinnerWidget>("render_driver")->getStringValue().make_lower()));
#if defined(__APPLE__)
        // Both MoltenVK and native Metal are GE backends -> same advanced
        // options, so show them enabled (Metal ignores the ones it lacks).
        rd = "vulkan";
#endif
        updateActivation(rd);
    }
    if (eventSource == "buttons")
    {
        const std::string& selection = getWidget<RibbonWidget>("buttons")->
                                    getSelectionIDString(PLAYER_ID_GAME_MASTER);

        if (selection == "apply")
        {
            bool advanced_pipeline = getWidget<CheckBoxWidget>("dynamiclight")->getState();
            bool pbr_changed = false;
            bool ibl_changed = false;
            if (UserConfigParams::m_dynamic_lights != advanced_pipeline)
            {
                pbr_changed = true;
                GE::getGEConfig()->m_pbr = advanced_pipeline;
            }
            UserConfigParams::m_dynamic_lights = advanced_pipeline;

            UserConfigParams::m_dof =
                advanced_pipeline && getWidget<CheckBoxWidget>("dof")->getState();

            UserConfigParams::m_motionblur      =
                advanced_pipeline && getWidget<CheckBoxWidget>("motionblur")->getState();

            if (advanced_pipeline)
            {
                UserConfigParams::m_shadows_resolution =
                    getWidget<SpinnerWidget>("shadows")->getValue() == 1 ?  512 :
                    getWidget<SpinnerWidget>("shadows")->getValue() == 2 ? 1024 :
                    getWidget<SpinnerWidget>("shadows")->getValue() >= 3 ? 2048 : 0;
                UserConfigParams::m_pcss =
                    getWidget<SpinnerWidget>("shadows")->getValue() == 4 ? true : false;
            }
            else
            {
                UserConfigParams::m_shadows_resolution = 0;
            }

            UserConfigParams::m_mlaa =
                advanced_pipeline && getWidget<CheckBoxWidget>("mlaa")->getState();

            // Ambient occlusion: under OpenGL this is the SP SSAO pass
            // (m_ssao); under Vulkan it drives the experimental GE AO path
            // (m_vk_debug_ao, also settable via --enable-vulkan-ao). Write
            // whichever matches the renderer being applied so neither
            // clobbers the other.
            {
#if defined(__APPLE__)
                const bool vk_selected = true;   // MoltenVK + Metal are both GE
#else
                const bool vk_selected = StringUtils::wideToUtf8(
                    getWidget<GUIEngine::SpinnerWidget>("render_driver")
                    ->getStringValue().make_lower()) == "vulkan";
#endif
                const bool ao_on = advanced_pipeline &&
                    getWidget<CheckBoxWidget>("ssao")->getState();
                if (vk_selected)
                    UserConfigParams::m_vk_debug_ao = ao_on;
                else
                    UserConfigParams::m_ssao = ao_on;
            }
            UserConfigParams::m_ssr =
                advanced_pipeline && getWidget<CheckBoxWidget>("ssr")->getState();
            UserConfigParams::m_light_shaft =
                advanced_pipeline && getWidget<CheckBoxWidget>("lightshaft")->getState();

            bool degraded_ibl = !advanced_pipeline || !getWidget<CheckBoxWidget>("ibl")->getState();
            if (UserConfigParams::m_degraded_IBL != degraded_ibl)
            {
                ibl_changed = true;
                GE::getGEConfig()->m_ibl = !degraded_ibl;
                UserConfigParams::m_degraded_IBL = degraded_ibl;
            }

            UserConfigParams::m_glow =
                advanced_pipeline && getWidget<CheckBoxWidget>("glow")->getState();

            UserConfigParams::m_bloom =
                advanced_pipeline && getWidget<CheckBoxWidget>("bloom")->getState();

            UserConfigParams::m_light_scatter =
                advanced_pipeline && getWidget<CheckBoxWidget>("lightscattering")->getState();

            // Vulkan post-processing style knobs
            UserConfigParams::m_vk_exposure =
                getWidget<SpinnerWidget>("vk_exposure")->getValue();
            UserConfigParams::m_vk_saturation =
                getWidget<SpinnerWidget>("vk_saturation")->getValue();
            UserConfigParams::m_vk_vignette =
                getWidget<SpinnerWidget>("vk_vignette")->getValue();
            UserConfigParams::m_vk_sharpness =
                getWidget<SpinnerWidget>("vk_sharpness")->getValue();
            UserConfigParams::m_vk_flare =
                getWidget<SpinnerWidget>("vk_flare")->getValue();

            bool force_reload_texture = getWidget<CheckBoxWidget>("texture_compression")->getState() !=
                UserConfigParams::m_texture_compression;
            UserConfigParams::m_texture_compression =
                getWidget<CheckBoxWidget>("texture_compression")->getState();
            GE::getGEConfig()->m_texture_compression = UserConfigParams::m_texture_compression;

            UserConfigParams::m_particles_effects =
                getWidget<SpinnerWidget>("particles_effects")->getValue();

            UserConfigParams::m_animated_characters =
                getWidget<CheckBoxWidget>("animated_characters")->getState();

            UserConfigParams::m_geometry_level =
                getWidget<SpinnerWidget>("geometry_detail")->getValue();;
            int quality = getWidget<SpinnerWidget>("image_quality")->getValue();

            std::string rd = mapRenderDriverLabel(StringUtils::wideToUtf8(
                getWidget<GUIEngine::SpinnerWidget>("render_driver")->getStringValue().make_lower()));

            bool need_restart = false;
            if (std::string(UserConfigParams::m_render_driver) != rd)
            {
                UserConfigParams::m_render_driver = rd;
                need_restart = true;
            }

            user_config->saveConfig();

            ModalDialog::dismiss();
            OptionsScreenVideo::getInstance()->updateGfxSlider();
            OptionsScreenVideo::getInstance()->updateBlurSlider();
            GE::GEScreenSpaceReflectionType prev_gssrt = GE::getGEConfig()->m_screen_space_reflection_type;
            OptionsScreenVideo::setSSR();
            if (GE::getDriver()->getDriverType() == video::EDT_VULKAN)
            {
                bool need_recreate_swapchain = GE::getGEConfig()->m_screen_space_reflection_type != prev_gssrt;
                if (need_recreate_swapchain || pbr_changed || ibl_changed)
                    GE::getVKDriver()->updateDriver(need_recreate_swapchain, pbr_changed, ibl_changed);
            }
            // sameRestart will have the same effect
            if (!(CVS->isGLSL() && pbr_changed))
            {
                GraphicalPresets::setImageQuality(quality);
                OptionsScreenVideo::updateImageQuality(force_reload_texture);
            }

            if (need_restart)
            {
                // Changing the render driver needs a clean process: the
                // in-process device recreation (fullRestart) leaves state
                // from the previous GE/Vulkan session behind, which e.g.
                // breaks lighting on the next race. The config with the
                // new driver was saved above; relaunch the game.
                main_loop->requestRestart();
            }

            return GUIEngine::EVENT_BLOCK;
        }
        else if (selection == "cancel")
        {
            ModalDialog::dismiss();
            return GUIEngine::EVENT_BLOCK;
        }
    }
    else if (eventSource == "dynamiclight")
    {
        updateActivation("");
    }
#endif
    return GUIEngine::EVENT_LET;
}   // processEvent

// -----------------------------------------------------------------------------

void CustomVideoSettingsDialog::updateActivation(const std::string& renderer)
{
#ifndef SERVER_ONLY
    bool light = getWidget<CheckBoxWidget>("dynamiclight")->getState();
    bool real_light = light;
    // Both the Vulkan (MoltenVK) and native Metal backends are GE drivers and
    // expose the same advanced-pipeline options.
    bool vk = GE::getDriver()->getDriverType() == video::EDT_VULKAN ||
              GE::getDriver()->getDriverType() == video::EDT_METAL;
    bool modern_gl = CVS->isGLSL();

    // If showing enabled options for a specific renderer has
    // been requested, prioritize that
    if (renderer == "vulkan")
    {
        vk = true;
        modern_gl = false;
    }
    else if (renderer != "") // OpenGL or DirectX
    {
        vk = false;

        if (renderer == "opengl" && !UserConfigParams::m_force_legacy_device)
            modern_gl = true;
        else
            modern_gl = false;
    }

    // Disable the options for advanced lighting if unavailable for this renderer
    if (!vk && !modern_gl)
    {
        getWidget<CheckBoxWidget>("dynamiclight")->setActive(false);
        light = false;
    }

    if (vk)
    {
        getWidget<CheckBoxWidget>("dynamiclight")->setActive(true);
        light = false;
    }
    // Options implemented by both renderers (the Vulkan side runs them as
    // screen-space ports in displace_color.frag / its post chain).
    getWidget<CheckBoxWidget>("motionblur")->setActive(light || (vk && real_light));
    getWidget<CheckBoxWidget>("dof")->setActive(light || (vk && real_light));
    getWidget<CheckBoxWidget>("mlaa")->setActive(light || (vk && real_light));
    // Ambient occlusion: the SP/OpenGL SSAO pass, or under Vulkan the
    // experimental GE ambient-occlusion path (m_vk_debug_ao). Offered for
    // both renderers whenever the advanced (dynamic-light) pipeline is on.
    getWidget<CheckBoxWidget>("ssao")->setActive(light || (vk && real_light));
    // Vulkan post-processing style knobs (the GL pipeline ignores them)
    getWidget<SpinnerWidget>("vk_exposure")->setActive(light || (vk && real_light));
    getWidget<SpinnerWidget>("vk_saturation")->setActive(light || (vk && real_light));
    getWidget<SpinnerWidget>("vk_vignette")->setActive(light || (vk && real_light));
    getWidget<SpinnerWidget>("vk_sharpness")->setActive(vk && real_light);
    getWidget<SpinnerWidget>("vk_flare")->setActive(light || (vk && real_light));
    getWidget<CheckBoxWidget>("ssr")->setActive(light || (vk && real_light));
    getWidget<CheckBoxWidget>("lightshaft")->setActive(light || (vk && real_light));
    getWidget<CheckBoxWidget>("ibl")->setActive(light || (vk && real_light));
    getWidget<CheckBoxWidget>("bloom")->setActive(light || (vk && real_light));
    // Ported to the Vulkan renderer as dedicated passes: sun shadow mapping
    // (depth-only pass sampled by deferred_pbr.frag with PCF/PCSS),
    // per-object glow (silhouette pass composited in displace_color.frag)
    // and volumetric light scattering (ray march in displace_color.frag).
    // The shadow map resolution applies from the next race under Vulkan.
    getWidget<SpinnerWidget>("shadows")->setActive(light || (vk && real_light));
    getWidget<CheckBoxWidget>("glow")->setActive(light || (vk && real_light));
    getWidget<CheckBoxWidget>("lightscattering")->setActive(light || (vk && real_light));

    // Powerup visuals (black hole / wormhole gravitational lensing and the
    // other relativity effects) are screen-space passes that ride on the
    // advanced lighting pipeline. To stop players from disabling something the
    // powerups depend on, lock every effect that is currently enabled: a
    // checked box is greyed out and can no longer be turned off, while
    // unchecked boxes stay freely toggleable. Run this last so it overrides
    // the renderer-availability setActive() calls above.
    static const char* const s_lock_when_checked[] =
    {
        "dynamiclight", "lightshaft", "ibl", "motionblur", "mlaa", "glow",
        "ssao", "ssr", "bloom", "lightscattering", "dof"
    };
    for (const char* id : s_lock_when_checked)
    {
        CheckBoxWidget* cb = getWidget<CheckBoxWidget>(id);
        if (cb && cb->getState())
            cb->setActive(false);
    }
#endif
}   // updateActivation
