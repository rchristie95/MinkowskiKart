// doppler_view.h - MSL port of data/shaders/ge_shaders/utils/doppler_view.glsl
// Include shared/relativity_bridge.h first.
#ifndef GE_METAL_DOPPLER_VIEW_H
#define GE_METAL_DOPPLER_VIEW_H

#include "doppler_mark.h"
#include "relativity_color.h"

inline float3 getPixelDirection(constant CameraBuffer& u_camera,
                                float2 frag_coord)
{
    // With split screen every player has a part of the screen
    float2 ndc = (frag_coord - u_camera.m_viewport.xy) /
        u_camera.m_viewport.zw * 2.0 - float2(1.0);
    float4 world_far = u_camera.m_inverse_projection_view_matrix *
        float4(ndc, 1.0, 1.0);
    return normalize(world_far.xyz / world_far.w -
        u_relativity_observer_pos.xyz);
}

// Transparent surfaces are drawn after the pass that shifts everything else
inline float3 shiftTransparentColor(constant CameraBuffer& u_camera,
                                    float2 frag_coord, float3 color,
                                    float vertex_alpha)
{
    float strength = u_relativity_params.y;
    if (!isGlowPacked(strength))
        return color;
    return applyDopplerShift(u_camera, frag_coord, color,
        getPixelDirection(u_camera, frag_coord),
        packGlow(strength, 0.0, vertex_alpha, frag_coord));
}

#endif // GE_METAL_DOPPLER_VIEW_H
