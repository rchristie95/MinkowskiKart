layout(binding = 0) uniform sampler2D u_hdr;
layout(binding = 1) uniform sampler2D u_color;

layout(location = 0) out vec4 o_color;

#include "utils/camera.glsl"
#include "utils/constants_utils.glsl"
#include "utils/doppler_view.glsl"

#include "../utils/filmic_color.frag"

void main()
{
    vec3 hdr = gradeColor(filmicToneMap(
        texelFetch(u_hdr, ivec2(gl_FragCoord.xy), 0).xyz));

    // Apply Doppler colour shift when relativistic visuals are active.
    // How fast the light of moving objects oscillates
    float glow = texelFetch(u_color, ivec2(gl_FragCoord.xy), 0).w;
    o_color = vec4(applyDopplerShift(hdr, getPixelDirection(), glow), 1.0);
}
