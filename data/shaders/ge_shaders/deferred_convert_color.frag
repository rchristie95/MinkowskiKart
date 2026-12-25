layout(binding = 0) uniform sampler2D u_hdr;
layout(binding = 1) uniform sampler2D u_color;

layout(location = 0) out vec4 o_color;

#include "utils/camera.glsl"
#include "utils/constants_utils.glsl"
#include "utils/doppler_view.glsl"

// ACES-fitted filmic tonemap (Narkowicz approximation). The exposure knob
// comes from the settings (default 2.2 puts mid grey where the previous
// rational curve had it); the filmic shoulder rolls highlights off instead
// of clipping them.
vec3 filmicToneMap(vec3 x)
{
    x *= u_camera.m_beauty_params.x;
    return clamp((x * (2.51 * x + 0.03)) /
        (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

// Gentle grade: a touch of S-curve contrast plus the saturation knob.
vec3 gradeColor(vec3 c)
{
    c = mix(c, c * c * (3.0 - 2.0 * c), 0.15);
    float luma = dot(c, vec3(0.2126, 0.7152, 0.0722));
    return clamp(mix(vec3(luma), c, u_camera.m_beauty_params.y), 0.0, 1.0);
}

void main()
{
    vec3 hdr = gradeColor(filmicToneMap(
        texelFetch(u_hdr, ivec2(gl_FragCoord.xy), 0).xyz));

    // Apply Doppler colour shift when relativistic visuals are active.
    // How fast the light of moving objects oscillates
    float glow = texelFetch(u_color, ivec2(gl_FragCoord.xy), 0).w;
    o_color = vec4(applyDopplerShift(hdr, getPixelDirection(), glow), 1.0);
}
