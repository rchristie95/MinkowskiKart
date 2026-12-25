// doppler_mark.h - MSL port of data/shaders/utils/doppler_mark.frag
#ifndef GE_METAL_DOPPLER_MARK_H
#define GE_METAL_DOPPLER_MARK_H

#include <metal_stdlib>
using namespace metal;

// Remembers for the final pass which pixels show moving objects, and the change
// of the frequency of their light. The final pass shifts the colors of the whole
// picture, but it only knows how the observer moves. Tinting the surface first
// wouldn't help: a kart at the speed of the observer must not change at all, and
// one shift can't undo another one with only three colors.
//
// getMarkedAlpha in relativity_visual.h adds two times a number to the alpha
// of the vertex color, which nothing else uses for solid surfaces:
//   0       not moving, the final pass uses the movement of the observer
//   1 - 48  log2(observed / emitted frequency) from -2.4 to 2.3 in steps of 0.1
//   49      the same frequency, e.g. the kart of the player
// While the realistic Doppler effect is active, the channel for the glow of a
// surface contains both (as a number from 0 to 255):
//   0   - 127  not moving, glow in 128 steps
//   128 - 159  the same frequency, glow in 32 steps
//   160 - 207  number 1 - 48, no glow
//   208 - 255  number 1 - 48 in steps of 2, glow of 0.5 and then of 1
// Other values of the glow are mixed from neighboring pixels.

inline float getDopplerMark(float alpha)
{
    return floor(alpha * 0.5 + 0.25);
}

// The alpha of the vertex color without the number
inline float getUnmarkedAlpha(float alpha)
{
    return alpha - 2.0 * getDopplerMark(alpha);
}

// strength is u_relativity_params.y. Above 1 the effect is the realistic one, and
// 3 means that there is no final pass.
inline bool isGlowPacked(float strength)
{
    return strength > 1.0005 && strength < 2.5;
}

inline float packGlow(float strength, float glow, float alpha,
                      float2 frag_coord)
{
    if (!isGlowPacked(strength))
        return glow;
    glow = clamp(glow, 0.0, 1.0);
    float mark = getDopplerMark(alpha);
    if (mark < 0.5)
        return floor(glow * 127.0 + 0.5) / 255.0;
    if (mark > 48.5)
        return (128.0 + floor(glow * 31.0 + 0.5)) / 255.0;
    float noise = fract(52.9829189 *
        fract(dot(frag_coord, float2(0.06711056, 0.00583715))));
    float level = min(floor(glow * 2.0 + noise * 0.999), 2.0);
    if (level < 0.5)
        return (159.0 + mark) / 255.0;
    return (184.0 + 24.0 * level + floor((mark - 1.0) * 0.5)) / 255.0;
}

inline float unpackGlow(float strength, float packed_glow)
{
    if (!isGlowPacked(strength))
        return packed_glow;
    float value = floor(packed_glow * 255.0 + 0.5);
    if (value < 127.5)
        return value / 127.0;
    if (value < 159.5)
        return (value - 128.0) / 31.0;
    if (value < 207.5)
        return 0.0;
    return value < 231.5 ? 0.5 : 1.0;
}

// Observed / emitted frequency, or 0 if the object doesn't move
inline float unpackDoppler(float strength, float packed_glow)
{
    float value = floor(packed_glow * 255.0 + 0.5);
    if (!isGlowPacked(strength) || value < 127.5)
        return 0.0;
    if (value < 159.5)
        return 1.0;
    float steps = value < 207.5 ? value - 184.0 :
        2.0 * (value < 231.5 ? value - 220.0 : value - 244.0);
    return exp2(steps * 0.1);
}

#endif // GE_METAL_DOPPLER_MARK_H
