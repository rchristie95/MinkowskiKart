// The Doppler shift of the realistic effect for the pixel that is drawn, see
// doppler_mark.frag.

#include "relativity_bridge.glsl"
#include "../../utils/doppler_mark.frag"
#include "../../utils/relativity_color.frag"

vec3 getPixelDirection()
{
    // With split screen every player has a part of the screen
    vec2 ndc = (gl_FragCoord.xy - u_camera.m_viewport.xy) /
        u_camera.m_viewport.zw * 2.0 - vec2(1.0);
    vec4 world_far = u_camera.m_inverse_projection_view_matrix *
        vec4(ndc, 1.0, 1.0);
    return normalize(world_far.xyz / world_far.w -
        u_relativity_observer_pos.xyz);
}

// Transparent surfaces are drawn after the pass that shifts everything else
vec3 shiftTransparentColor(vec3 color, float vertex_alpha)
{
    float strength = u_relativity_params.y;
    if (!isGlowPacked(strength))
        return color;
    return applyDopplerShift(color, getPixelDirection(),
        packGlow(strength, 0.0, vertex_alpha));
}
