// zipper_belt.metal - native-Metal port of data/shaders/ge_shaders/zipper_belt.frag
// and data/shaders/utils/zipper_belt.frag, see there for explanations.
//
// The moving belt of a zipper pad. Not tested. The normals are not turned
// around for back faces, because spm.metal has no f_facing.

#include <metal_stdlib>
using namespace metal;

#include "shared/ge_metal_bindings.h"
#include "common/sample_mesh_texture.h"
#ifdef PBR_ENABLED
#include "shared/handle_pbr.h"
#include "common/encode_normal.h"
#include "common/doppler_mark.h"
#endif

struct FragIn
{
    float4 frag_coord [[position]];
    float4 f_vertex_color   [[user(locn0)]];
    float2 f_uv             [[user(locn1)]];
    int    f_material_id    [[user(locn3)]] [[flat]];
#ifdef PBR_ENABLED
    float3 f_normal         [[user(locn5)]];
#endif
    float4 f_world_position [[user(locn8)]];
};

struct FragOut
{
    float4 o_color  [[color(0)]];
#ifdef PBR_ENABLED
    float4 o_normal [[color(1)]];
#endif
};

static float getBeltLanes(float4 packed_belt)
{
    return max(floor(packed_belt.r * 10.0 + 0.5), 1.0);
}

// What is seen now left the belt when it had not moved as far. So the segments of
// a belt that moves away look shorter, and longer if it approaches.
// relative_position is the visible position relative to the observer: the view of
// a fast observer changes directions, but not distances.
static float2 getBeltUV(float2 uv, float4 packed_belt, float3 relative_position, float c_light,
               bool light_delay)
{
    if (light_delay && c_light > 1e-3)
        uv.y += packed_belt.b * 16.0 * length(relative_position) / c_light;
    return uv;
}

// 1 if value is below limit, with a smooth edge of the size of a pixel
static float beltBelow(float limit, float value, float pixel)
{
    return clamp((limit - value) / max(pixel, 1e-4) + 0.5, 0.0, 1.0);
}

// Adds the parts which don't move: rails at both sides, and plates with a comb at
// the ends, where the belt comes out of the ground and disappears again.
// surface is the gloss, metalness and glow
static void shadeZipperBelt(float3 belt_color, float2 uv, float4 packed_belt, thread float3& color,
                     thread float3& surface)
{
    float half_width = packed_belt.r * 16.0;
    float belt_length = packed_belt.g * 32.0;
    float across = clamp(uv.x / getBeltLanes(packed_belt), 0.0, 1.0);
    // Distances in m, measured from the left side, the next side and the next end
    float left = across * 2.0 * half_width;
    float side = min(left, 2.0 * half_width - left);
    float along = clamp(packed_belt.a, 0.0, 1.0);
    float end = min(along, 1.0 - along) * belt_length;
    float side_pixel = fwidth(left);
    float end_pixel = fwidth(along) * belt_length;

    // Everything on the belt that is more red than blue is an arrow
    float arrow = smoothstep(0.06, 0.25, belt_color.r - belt_color.b);
    color = belt_color;
    surface = float3(0.3, 0.0, 0.35 * arrow);

    const float3 METAL = float3(0.20, 0.21, 0.23);
    const float3 AMBER = float3(1.0, 0.36, 0.03);
    const float3 CYAN = float3(0.05, 0.62, 0.80);

    float plate_length = min(0.45, 0.12 * belt_length);
    float tooth = abs(fract(left * 5.0) - 0.5) * 2.0;
    // Far away the teeth are only an average
    tooth = mix(tooth, 0.5, clamp(side_pixel * 5.0, 0.0, 1.0));
    float plate = beltBelow(plate_length * (0.65 + 0.35 * tooth), end, end_pixel);
    float line = plate * beltBelow(0.12 * plate_length,
        abs(end - 0.45 * plate_length), end_pixel);
    color = mix(color, METAL, plate);
    surface = mix(surface, float3(0.55, 0.6, 0.0), plate);
    color = mix(color, AMBER, line);
    surface = mix(surface, float3(0.3, 0.0, 0.25), line);

    float rail_width = min(0.24, 0.12 * half_width);
    float rail = beltBelow(rail_width, side, side_pixel);
    float light = beltBelow(0.18 * rail_width, abs(side - 0.62 * rail_width),
        side_pixel);
    color = mix(color, METAL, rail);
    surface = mix(surface, float3(0.55, 0.6, 0.0), rail);
    color = mix(color, CYAN, light);
    surface = mix(surface, float3(0.3, 0.0, 0.45), light);
}

fragment FragOut zipper_belt_main(
    FragIn in [[stage_in]],
#ifdef BIND_MESH_TEXTURES_AT_ONCE
    constant GEMeshTextures& mesh_textures [[buffer(GE_MTL_BUF_MESH_TEXTURES)]],
    sampler mesh_sampler                   [[sampler(GE_MTL_TEX_MESH0)]]
#else
    texture2d<float> f_mesh_texture_0 [[texture(GE_MTL_TEX_MESH0 + 0)]],
    sampler          f_mesh_sampler_0 [[sampler(GE_MTL_TEX_MESH0 + 0)]]
#endif
    ,
    constant GECameraBuffer&      u_camera       [[buffer(GE_MTL_BUF_CAMERA)]]
#ifdef PBR_ENABLED
    ,
    constant GEGlobalLightBuffer& u_global_light [[buffer(GE_MTL_BUF_GLOBAL_LIGHT)]],
    texturecube<float> u_diffuse          [[texture(GE_MTL_TEX_IBL_DIFFUSE)]],
    sampler            u_diffuse_sampler  [[sampler(GE_MTL_TEX_IBL_DIFFUSE)]],
    texturecube<float> u_specular         [[texture(GE_MTL_TEX_IBL_SPECULAR)]],
    sampler            u_specular_sampler [[sampler(GE_MTL_TEX_IBL_SPECULAR)]]
#endif
    )
{
    FragOut out;

    float2 uv = getBeltUV(in.f_uv, in.f_vertex_color,
        in.f_world_position.xyz - u_camera.m_relativity_observer_pos.xyz,
        u_camera.m_relativity_beta.w, u_camera.m_relativity_params.x > 0.5);
#ifdef BIND_MESH_TEXTURES_AT_ONCE
    float3 belt_color =
        sampleMeshTexture0(mesh_textures, mesh_sampler, in.f_material_id, uv).rgb;
#else
    float3 belt_color =
        sampleMeshTexture0(f_mesh_texture_0, f_mesh_sampler_0, in.f_material_id, uv).rgb;
#endif
    float3 diffuse_color;
    float3 pbr;
    shadeZipperBelt(belt_color, in.f_uv, in.f_vertex_color, diffuse_color, pbr);

#ifndef PBR_ENABLED
    out.o_color = float4(diffuse_color, 1.0);
#else
    float3 normal = normalize(in.f_normal);
    if (u_deferred)
    {
        out.o_color = float4(diffuse_color, packGlow(
            u_camera.m_relativity_params.y, pbr.z, 1.0, in.frag_coord.xy));
        out.o_normal.xy = EncodeNormal(normal);
        out.o_normal.zw = pbr.xy;
    }
    else
    {
        out.o_color = float4(handlePBR(diffuse_color, pbr, in.f_world_position,
            normal, u_camera, u_global_light,
            u_diffuse, u_diffuse_sampler, u_specular, u_specular_sampler),
            1.0);
    }
#endif

    return out;
}
