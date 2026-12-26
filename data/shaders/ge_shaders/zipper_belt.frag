layout(location = 0) in vec4 f_vertex_color;
layout(location = 1) in vec2 f_uv;
layout(location = 3) flat in int f_material_id;
layout(location = 5) in vec3 f_normal;
layout(location = 8) in vec4 f_world_position;
layout(location = 9) in float f_facing;

layout(location = 0) out vec4 o_color;

#include "utils/sample_mesh_texture.glsl"
#include "../utils/zipper_belt.frag"
#ifdef PBR_ENABLED
#include "utils/handle_pbr.glsl"
#include "../utils/encode_normal.frag"
#include "../utils/doppler_mark.frag"
layout(location = 1) out vec4 o_normal;
#else
#include "utils/camera.glsl"
#endif

void main()
{
    vec2 uv = getBeltUV(f_uv, f_vertex_color, f_world_position.xyz -
        u_camera.m_relativity_observer_pos.xyz, u_camera.m_relativity_beta.w,
        u_camera.m_relativity_params.x > 0.5);
    vec3 belt_color = sampleMeshTexture0(f_material_id, uv).rgb;
    vec3 diffuse_color;
    vec3 pbr;
    shadeZipperBelt(belt_color, f_uv, f_vertex_color, diffuse_color, pbr);
#ifndef PBR_ENABLED
    o_color = vec4(diffuse_color, 1.0);
#else
    vec3 normal = normalize(f_normal);
    if (f_facing < 0.0)
        normal = -normal;
    if (u_deferred)
    {
        o_color = vec4(diffuse_color, packGlow(
            u_camera.m_relativity_params.y, pbr.z, 1.0));
        o_normal.xy = EncodeNormal(normal);
        o_normal.zw = pbr.xy;
    }
    else
    {
        o_color = vec4(handlePBR(diffuse_color, pbr, f_world_position, normal),
            1.0);
    }
#endif
}
