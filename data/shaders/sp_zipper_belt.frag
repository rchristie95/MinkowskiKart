in vec4 color;
in vec3 normal;
in vec2 uv;
in vec4 world_position;

layout(location = 0) out vec4 o_diffuse_color;
layout(location = 1) out vec4 o_normal_color;

#stk_include "utils/doppler_mark.frag"
#stk_include "utils/encode_normal.frag"
#stk_include "utils/sp_texture_sampling.frag"
#stk_include "utils/zipper_belt.frag"

void main(void)
{
    vec2 belt_uv = getBeltUV(uv, color, world_position.xyz -
        u_relativity_observer_pos.xyz, u_relativity_beta.w,
        u_relativity_params.x > 0.5);
    vec3 belt_color = sampleTextureLayer0(belt_uv).rgb;
    vec3 diffuse_color;
    vec3 surface;
    shadeZipperBelt(belt_color, uv, color, diffuse_color, surface);

#if defined(Advanced_Lighting_Enabled)
    o_diffuse_color = vec4(diffuse_color, packGlow(u_relativity_params.y,
        surface.z, 1.0));
    o_normal_color.xy = EncodeNormal(normalize(normal));
    o_normal_color.zw = surface.xy;
#else
    o_diffuse_color = vec4(diffuse_color, 1.0);
#endif

}
