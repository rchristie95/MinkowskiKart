#include "ge_material_manager.hpp"

#include "ge_main.hpp"
#include "ge_vulkan_driver.hpp"

#include "vector3d.h"

#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <unordered_map>

#include "../source/Irrlicht/os.h"

namespace GE
{
// ============================================================================
namespace GEMaterialManager
{
std::vector<
      std::pair<std::string, std::shared_ptr<const GEMaterial> > > g_materials;

// Matches the push constants of grass.vert
struct GrassConstants
{
    irr::core::vector3df m_wind_direction;
    float m_padding;
    float m_karts[MAX_GRASS_KARTS * 4];
};
static_assert(sizeof(GrassConstants) <= 128, "Too large for push constants");

GrassConstants g_grass_constants =
    { {}, 0.0f, { 0, 0, 0, -1, 0, 0, 0, -1, 0, 0, 0, -1,
                  0, 0, 0, -1, 0, 0, 0, -1, 0, 0, 0, -1 } };

float g_wetness = 0.0f;
float g_sky_brightness = 1.0f;

std::unordered_map<std::string, std::shared_ptr<const GEMaterial> > g_mat_map;

std::unordered_map<std::string, irr::video::E_MATERIAL_TYPE> g_mat_id_map;

std::unordered_map<uint32_t, std::string> g_id_mat_map;

std::unordered_map<std::string, std::function<void(uint32_t*, void**)> >
    g_default_push_constants =
    {
        {
            "grass",
            [](uint32_t* size, void** data)
            {
                *size = sizeof(GrassConstants);
                *data = &g_grass_constants;
            }
        },
        {
            "displace",
            [](uint32_t* size, void** data)
            {
                *size = sizeof(getDisplaceDirection());
                *data = getDisplaceDirection().data();
            }
        }
    };
// ============================================================================
}   // GEMaterialManager
// ----------------------------------------------------------------------------
std::string readString(io::IXMLReaderUTF8* xml)
{
    if (xml->read() && xml->getNodeType() == io::EXN_TEXT)
        return xml->getNodeData();
    return "";
}   // readString

// ----------------------------------------------------------------------------
bool readBool(io::IXMLReaderUTF8* xml)
{
    return readString(xml) == "true";
}   // readBool

// ============================================================================
void GEMaterialManager::init()
{
    std::array<std::string, irr::video::EMT_MATERIAL_COUNT> def_mappings = {};
    def_mappings[irr::video::EMT_SOLID] = "solid";
    def_mappings[irr::video::EMT_NORMAL_MAP_SOLID] = "normalmap";
    def_mappings[irr::video::EMT_SOLID_2_LAYER] = "decal";
    def_mappings[irr::video::EMT_TRANSPARENT_ALPHA_CHANNEL_REF] = "alphatest";
    def_mappings[irr::video::EMT_STK_GRASS] = "grass";
    def_mappings[irr::video::EMT_TRANSPARENT_ALPHA_CHANNEL] = "alphablend";
    def_mappings[irr::video::EMT_TRANSPARENT_ADD_COLOR] = "additive";
    uint32_t mapping_cursor = 0;

    g_materials.clear();
    g_mat_map.clear();
    g_mat_id_map.clear();
    g_id_mat_map.clear();
    io::IXMLReaderUTF8* xml =
        getDriver()->getFileSystem()->createXMLReaderUTF8(
        (GE::getShaderFolder() + "shader_settings.xml").c_str());
    if (!xml)
        throw std::runtime_error("Could not load shader_settings.xml");

    while (xml->read())
    {
        if (xml->getNodeType() == io::EXN_ELEMENT &&
            !strcmp(xml->getNodeName(), "setting"))
        {
            GEMaterial settings;
            std::string name = xml->getAttributeValue("name");
            while (xml->read())
            {
                if (xml->getNodeType() == io::EXN_ELEMENT)
                {
                    if (!strcmp(xml->getNodeName(), "properties"))
                    {
                        while (xml->read())
                        {
                            if (xml->getNodeType() == io::EXN_ELEMENT)
                            {
                                const char* node_name = xml->getNodeName();
                                if (!strcmp(node_name, "depth-write"))
                                    settings.m_depth_write = readBool(xml);
                                else if (!strcmp(node_name, "depth-test"))
                                    settings.m_depth_test = readBool(xml);
                                else if (!strcmp(node_name, "backface-culling"))
                                    settings.m_backface_culling = readBool(xml);
                                else if (!strcmp(node_name, "nonpbr-fallback"))
                                    settings.m_nonpbr_fallback = readString(xml);
                                else if (!strcmp(node_name, "alphablend"))
                                    settings.m_alphablend = readBool(xml);
                                else if (!strcmp(node_name, "additive"))
                                    settings.m_additive = readBool(xml);
                                else if (!strcmp(node_name, "srgb-settings"))
                                {
                                    std::string srgb_str = readString(xml);
                                    for (unsigned i = 0; i < std::min(srgb_str.size(),
                                        settings.m_srgb_settings.size()); i++)
                                    {
                                        settings.m_srgb_settings[i] = (srgb_str[i] == 'Y');
                                    }
                                }
                            }
                            else if (xml->getNodeType() == io::EXN_ELEMENT_END &&
                                !strcmp(xml->getNodeName(), "properties"))
                                break;
                        }
                    }
                    else if (!strcmp(xml->getNodeName(), "shaders"))
                    {
                        while (xml->read())
                        {
                            if (xml->getNodeType() == io::EXN_ELEMENT)
                            {
                                const char* node_name = xml->getNodeName();
                                if (!strcmp(node_name, "vertex"))
                                    settings.m_vertex_shader = readString(xml);
                                else if (!strcmp(node_name, "fragment"))
                                    settings.m_fragment_shader = readString(xml);
                                else if (!strcmp(node_name, "depth"))
                                    settings.m_depth_only_fragment_shader = readString(xml);
                                else if (!strcmp(node_name, "skinning-vertex"))
                                    settings.m_skinning_vertex_shader = readString(xml);
                                else if (!strcmp(node_name, "tess-control"))
                                    settings.m_tesc_shader = readString(xml);
                                else if (!strcmp(node_name, "tess-eval"))
                                    settings.m_tese_shader = readString(xml);
                            }
                            else if (xml->getNodeType() == io::EXN_ELEMENT_END &&
                                !strcmp(xml->getNodeName(), "shaders"))
                                break;
                        }
                    }
                }
                else if (xml->getNodeType() == io::EXN_ELEMENT_END &&
                    !strcmp(xml->getNodeName(), "setting"))
                    break;
            }
            if (g_default_push_constants.find(name) !=
                g_default_push_constants.end())
            {
                settings.m_push_constants = g_default_push_constants.at(name);
            }

            bool found = false;
            for (uint32_t i = 0; i < def_mappings.size(); i++)
            {
                if (def_mappings[i] == name)
                {
                    g_mat_id_map[name] = (irr::video::E_MATERIAL_TYPE)i;
                    g_id_mat_map[i] = name;
                    found = true;
                    break;
                }
            }
            if (!found)
            {
                while (mapping_cursor < def_mappings.size() &&
                    !def_mappings[mapping_cursor].empty())
                {
                    mapping_cursor = mapping_cursor + 1;
                }
                if (mapping_cursor < def_mappings.size())
                {
                    g_mat_id_map[name] = (irr::video::E_MATERIAL_TYPE)mapping_cursor;
                    g_id_mat_map[mapping_cursor] = name;
                    def_mappings[mapping_cursor] = name;
                    mapping_cursor = mapping_cursor + 1;
                }
                else
                {
                    char msg[50] = {};
                    snprintf(msg, 50, "Too many materials which exceeded %u.",
                        irr::video::EMT_MATERIAL_COUNT);
                    os::Printer::log("GEMaterialManager", msg);
                    xml->drop();
                    return;
                }
            }
            auto m = std::make_shared<const GEMaterial>(settings);
            g_materials.emplace_back(name, m);
            g_mat_map[name] = m;
        }
    }

    xml->drop();

    // Register a "<name>_2sided" variant for every culling material so mesh
    // buffers whose irrlicht material disables backface culling (e.g. track
    // materials.xml backface-culling="N") can render double-sided like they
    // do in the OpenGL pipeline. These variants share the irr material type
    // of their base material and are selected in GEVulkanDrawCall::getShader.
    std::vector<
        std::pair<std::string, std::shared_ptr<const GEMaterial> > >
        with_variants;
    with_variants.reserve(g_materials.size() * 2);
    for (auto& p : g_materials)
    {
        with_variants.push_back(p);
        if (!p.second->m_backface_culling || p.first == "displace")
            continue;
        GEMaterial copy = *p.second;
        copy.m_backface_culling = false;
        auto m = std::make_shared<const GEMaterial>(copy);
        const std::string variant_name = p.first + "_2sided";
        with_variants.emplace_back(variant_name, m);
        g_mat_map[variant_name] = m;
    }
    g_materials = std::move(with_variants);

    // Register a "<name>_tess" variant for every plain spm.vert material
    // (including the _2sided variants created above). They are selected in
    // GEVulkanDrawCall::getShader when GEConfig::m_adaptive_tessellation is
    // set, so static geometry is adaptively subdivided for smooth
    // relativistic warping. Displace is excluded: its mask/color passes are
    // built from dedicated pipelines that bypass these settings. Skinned
    // draws of these variants are built without the tessellation stages
    // (see GEVulkanDrawCall::createPipeline).
    std::vector<
        std::pair<std::string, std::shared_ptr<const GEMaterial> > >
        with_tess;
    with_tess.reserve(g_materials.size() * 2);
    for (auto& p : g_materials)
    {
        with_tess.push_back(p);
        if (p.second->m_vertex_shader != "spm.vert" ||
            p.first.rfind("displace", 0) == 0)
            continue;
        GEMaterial copy = *p.second;
        copy.m_vertex_shader = "spm_tess.vert";
        copy.m_tesc_shader = "ge_tess.tesc";
        copy.m_tese_shader = "ge_tess.tese";
        auto m = std::make_shared<const GEMaterial>(copy);
        const std::string variant_name = p.first + "_tess";
        with_tess.emplace_back(variant_name, m);
        g_mat_map[variant_name] = m;
    }
    g_materials = std::move(with_tess);
}   // init

// ----------------------------------------------------------------------------
void GEMaterialManager::update()
{
    g_grass_constants.m_wind_direction =
        irr::core::vector3df(1.0f, 0.0f, 0.0f) *
        (getMonoTimeMs() / 1000.0f) * 1.5f;
}   // update

// ----------------------------------------------------------------------------
void GEMaterialManager::setGrassKarts(const float* karts)
{
    memcpy(g_grass_constants.m_karts, karts,
        sizeof(g_grass_constants.m_karts));
}   // setGrassKarts

// ----------------------------------------------------------------------------
void GEMaterialManager::setWetness(float wetness)
{
    g_wetness = wetness;
}   // setWetness

// ----------------------------------------------------------------------------
float GEMaterialManager::getWetness()
{
    return g_wetness;
}   // getWetness

// ----------------------------------------------------------------------------
void GEMaterialManager::setSkyBrightness(float brightness)
{
    g_sky_brightness = brightness;
}   // setSkyBrightness

// ----------------------------------------------------------------------------
float GEMaterialManager::getSkyBrightness()
{
    return g_sky_brightness;
}   // getSkyBrightness

// ----------------------------------------------------------------------------
irr::video::E_MATERIAL_TYPE
          GEMaterialManager::getIrrMaterialType(const std::string& shader_name)
{
    if (g_mat_id_map.find(shader_name) != g_mat_id_map.end())
        return g_mat_id_map.at(shader_name);
    return (irr::video::E_MATERIAL_TYPE)0;
}   // getIrrMaterialType

// ----------------------------------------------------------------------------
const std::string& GEMaterialManager::getShader(irr::video::E_MATERIAL_TYPE mt)
{
    uint32_t id = mt;
    if (g_id_mat_map.find(id) != g_id_mat_map.end())
        return g_id_mat_map.at(id);
    return g_id_mat_map.at(0);
}   // getShader

// ----------------------------------------------------------------------------
std::shared_ptr<const GEMaterial>
                 GEMaterialManager::getMaterial(const std::string& shader_name)
{
    if (g_mat_map.find(shader_name) != g_mat_map.end())
        return g_mat_map.at(shader_name);
    return nullptr;
}   // getMaterial

}
