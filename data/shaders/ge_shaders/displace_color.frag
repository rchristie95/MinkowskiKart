layout(binding = 0) uniform sampler2D u_displace_mask;
layout(binding = 2) uniform sampler2D u_displace_color;
layout(binding = 3) uniform sampler2D u_depth;
layout(binding = 4) uniform sampler2D u_glow;
layout(binding = 5) uniform sampler2D u_gbuffer_normal;

layout(location = 0) in vec2 f_uv;

layout(location = 0) out vec4 o_color;

// What is in this frame, see GEVulkanDrawCall::renderDisplaceColor
const int HAS_DISPLACE = 1;
const int HAS_GLOW = 2;
layout(push_constant) uniform Constants
{
    int m_flags;
} u_push_constants;

// False in the pipeline for frames without any black hole, wormhole, wave of time
// dilation, warp bubble or laser. The effects would do nothing then, but their code
// alone makes the shader slower.
layout(constant_id = 6) const bool u_spacetime_effects = true;

// Number of samples of the effects: 0 = low, 1 = medium, 2 = high
#ifndef GE_QUALITY
#define GE_QUALITY 2
#endif
#ifdef TILED_GPU
// Mobile GPUs pay heavily for wide gathers at the full resolution
#undef GE_QUALITY
#define GE_QUALITY 0
#endif

#include "utils/camera.glsl"
#include "utils/global_light_data.glsl"
#include "utils/relativity_bridge.glsl"
#include "../utils/relativity_visual.vert"
#include "../utils/displace_utils.frag"
#include "../utils/decodeNormal.frag"

#define GRAV_WAVE_DELAY u_camera.m_grav_wave_delay
#include "../utils/slow_light.frag"

// The skybox is aberrated by the observer's relativistic motion
// (skybox.frag bends each view ray with transformObserverRayToWorldDirection),
// so the sun baked into the sky swings as the observer's beta changes. The
// god-ray / lens-flare sun, however, is projected straight from its world
// position - without that aberration it ignores the warp and slides around
// like a foreground object. Aberrate the sun position the exact same way the
// rest of the scene geometry is (same observer-frame mapping, same distance)
// so the glow stays locked onto the sky sun. A no-op when relativity visuals
// are disabled, so non-relativistic behaviour is unchanged.
vec3 relativisticSunWorldPos()
{
    return applyRelativisticVisualPosition(
        vec4(u_camera.m_godrays_pos.xyz, 1.0)).xyz;
}

// Screen-space post effects, ported from the SP/OpenGL pipeline so both
// renderers look identical:
// - black hole gravitational lensing  (tonemap.frag)
// - wormhole lensing + Einstein ring  (tonemap.frag)
// - compactification screen warp      (compactification.frag)
// - motion blur                       (motion_blur.frag)

// Blurs reach over the edge of the picture. Without this they would get the colours of
// the opposite edge, or of the other player in split screen.
vec2 keepInView(vec2 px)
{
    return clamp(px, u_camera.m_viewport.xy + 0.5,
        u_camera.m_viewport.xy + u_camera.m_viewport.zw - 0.5);
}

vec3 sampleScene(vec2 px)
{
    return texture(u_displace_color, keepInView(px) / u_camera.m_screensize).rgb;
}

float sceneLuma(vec3 c)
{
    return dot(c, vec3(0.2126, 0.7152, 0.0722));
}

// View-space position reconstruction from the depth buffer (irrlicht
// convention: +z forward, like the SP/OpenGL post shaders).
vec3 viewPosAt(vec2 px)
{
    vec2 vp_xy = u_camera.m_viewport.xy;
    vec2 vp_wh = u_camera.m_viewport.zw;
    vec2 ndc = ((px - vp_xy) / vp_wh) * 2.0 - 1.0;
    float z = texture(u_depth, px / u_camera.m_screensize).x;
    vec4 clip = vec4(ndc, z, 1.0);
    vec4 view_pos = u_camera.m_inverse_projection_matrix * clip;
    return view_pos.xyz / view_pos.w;
}

// ---- Anti-aliasing (FXAA, standing in for the SP/OpenGL MLAA option) ----
vec3 antialiasScene(vec2 px)
{
    vec3 rgbM  = sampleScene(px);
    vec3 rgbNW = sampleScene(px + vec2(-1.0, -1.0));
    vec3 rgbNE = sampleScene(px + vec2( 1.0, -1.0));
    vec3 rgbSW = sampleScene(px + vec2(-1.0,  1.0));
    vec3 rgbSE = sampleScene(px + vec2( 1.0,  1.0));

    float lumaM  = sceneLuma(rgbM);
    float lumaNW = sceneLuma(rgbNW);
    float lumaNE = sceneLuma(rgbNE);
    float lumaSW = sceneLuma(rgbSW);
    float lumaSE = sceneLuma(rgbSE);

    float luma_min = min(lumaM, min(min(lumaNW, lumaNE), min(lumaSW, lumaSE)));
    float luma_max = max(lumaM, max(max(lumaNW, lumaNE), max(lumaSW, lumaSE)));
    if (luma_max - luma_min < max(0.0312, luma_max * 0.125))
        return rgbM;

    vec2 dir = vec2(-((lumaNW + lumaNE) - (lumaSW + lumaSE)),
                    ((lumaNW + lumaSW) - (lumaNE + lumaSE)));
    float dir_reduce = max((lumaNW + lumaNE + lumaSW + lumaSE) * 0.03125,
                           1.0 / 128.0);
    float rcp_dir_min = 1.0 / (min(abs(dir.x), abs(dir.y)) + dir_reduce);
    dir = clamp(dir * rcp_dir_min, vec2(-8.0), vec2(8.0));

    vec3 rgbA = 0.5 * (sampleScene(px + dir * (1.0 / 3.0 - 0.5)) +
                       sampleScene(px + dir * (2.0 / 3.0 - 0.5)));
    vec3 rgbB = rgbA * 0.5 + 0.25 * (sampleScene(px + dir * -0.5) +
                                     sampleScene(px + dir * 0.5));
    float lumaB = sceneLuma(rgbB);
    if (lumaB < luma_min || lumaB > luma_max)
        return rgbA;
    return rgbB;
}

// ---- Contrast-adaptive sharpening (AMD CAS style) ----
// Recovers the crispness FXAA blurs away; the adaptive weight backs off in
// already-contrasty regions so edges don't ring.
vec3 casSharpen(vec2 px, vec3 center)
{
    vec3 up    = sampleScene(px + vec2( 0.0, -1.0));
    vec3 down  = sampleScene(px + vec2( 0.0,  1.0));
    vec3 left  = sampleScene(px + vec2(-1.0,  0.0));
    vec3 right = sampleScene(px + vec2( 1.0,  0.0));
    // Scalar (luma-driven) weight: per-channel weights tint high-contrast
    // edges with rainbow speckles.
    float l_up = sceneLuma(up), l_down = sceneLuma(down);
    float l_left = sceneLuma(left), l_right = sceneLuma(right);
    float l_c = sceneLuma(center);
    float mn = min(min(l_up, l_down), min(min(l_left, l_right), l_c));
    float mx = max(max(l_up, l_down), max(max(l_left, l_right), l_c));
    float amp = sqrt(clamp(min(mn, 1.0 - mx) / max(mx, 1e-3), 0.0, 1.0));
    // Sharpness knob from the settings (x0.01)
    float w = amp * (-u_camera.m_beauty_params.w);
    vec3 sharpened = (center + (up + down + left + right) * w) /
        (1.0 + 4.0 * w);
    // Anti-ringing: never exceed the local neighbourhood's range, so
    // aliased high-contrast edges don't sparkle.
    vec3 lo = min(min(up, down), min(min(left, right), center));
    vec3 hi = max(max(up, down), max(max(left, right), center));
    return clamp(sharpened, lo, hi);
}

// ---- Bloom ----
// Single-pass approximation of the SP/OpenGL bloom chain (bright-pass with a
// smoothstep threshold, gaussian pyramid at 512/256/128, weighted re-blend).
// Operates on the tonemapped output, so the threshold targets near-white
// pixels rather than the >1 HDR range the GL bright-pass uses.
vec3 brightPass(vec3 c)
{
    // The GL chain bright-passes HDR values > 1; on this tonemapped LDR
    // input only near-clipped pixels count as highlights. (An
    // inverse-tonemap bright-pass was tried and rejected: it explodes on
    // near-white texture detail and the sparse gather turns it into
    // sparkle.)
    return c * smoothstep(0.90, 1.0, sceneLuma(c));
}

vec3 bloomGather(vec2 px)
{
    // Pixel radii scaled to the viewport so the halo size tracks resolution
    // like the GL fixed-size 512/256/128 pyramid does.
    float s = u_camera.m_viewport.w / 540.0;
    vec3 accum = brightPass(sampleScene(px)) * 0.5;
    const vec2 DIRS[8] = vec2[](
        vec2(1.0, 0.0), vec2(0.7071, 0.7071), vec2(0.0, 1.0),
        vec2(-0.7071, 0.7071), vec2(-1.0, 0.0), vec2(-0.7071, -0.7071),
        vec2(0.0, -1.0), vec2(0.7071, -0.7071));
#if GE_QUALITY < 2
    // Four evenly-spaced directions at two radii retain a soft halo while
    // cutting this effect from 25 scene reads to 9.
    for (int i = 0; i < 8; i += 2)
    {
        accum += brightPass(sampleScene(px + DIRS[i] * (5.0 * s))) * 0.25;
        accum += brightPass(sampleScene(px + DIRS[i] * (13.0 * s))) * 0.125;
    }
    // Total weight 0.5 + 4*(0.375) = 2.0
    return accum * (0.25 / 2.0);
#else
    for (int i = 0; i < 8; i++)
    {
        accum += brightPass(sampleScene(px + DIRS[i] * (4.0 * s))) * 0.25;
        accum += brightPass(sampleScene(px + DIRS[i] * (9.0 * s))) * 0.125;
        accum += brightPass(sampleScene(px + DIRS[i] * (16.0 * s))) * 0.0625;
    }
    // Total weight 0.5 + 8*(0.4375) = 4.0
    return accum * (0.25 / 4.0);
#endif
}

// ---- Depth of field ----
// Direct port of the SP/OpenGL dof.frag (41-tap bokeh disc, focal depth 10,
// range 100, blended back by the same depth ramp).
vec3 applyDOF(vec3 col_in, vec2 px)
{
    const float FOCAL_DEPTH = 10.0;
    const float MAX_BLUR = 1.0;
    const float RANGE = 100.0;

    float depth = viewPosAt(px).z;
    float blur = clamp(abs(depth - FOCAL_DEPTH) / RANGE, -MAX_BLUR, MAX_BLUR);
    float focus = clamp(max(1.1666 - (depth / 240.0), depth - 2000.0),
                        0.0, 1.0);

    // Most road and kart pixels are close enough to the focal region that
    // the expensive bokeh gather would be blended away. Avoid paying for it.
    if (focus >= 0.995 || abs(blur) < 0.002)
        return col_in;

    // GL taps at uv + dir * (10 / screen) * blur, i.e. dir * 10 * blur px.
    float o = 10.0 * blur;
    vec3 col = col_in;

    const vec2 TAPS[16] = vec2[](
        vec2(0.0, 0.4), vec2(0.15, 0.37), vec2(0.29, 0.29),
        vec2(-0.37, 0.15), vec2(0.4, 0.0), vec2(0.37, -0.15),
        vec2(0.29, -0.29), vec2(-0.15, -0.37), vec2(0.0, -0.4),
        vec2(-0.15, 0.37), vec2(-0.29, 0.29), vec2(0.37, 0.15),
        vec2(-0.4, 0.0), vec2(-0.37, -0.15), vec2(-0.29, -0.29),
        vec2(0.15, -0.37));
#if GE_QUALITY == 0
    // An 8-tap disc is a good compromise at a reduced render scale.
    // It preserves visible defocus without the 40 reads of the best quality.
    for (int i = 0; i < 16; i += 2)
        col += sampleScene(px + TAPS[i] * o);
    col /= 9.0;
#elif GE_QUALITY == 1
    // The sky has few details, so there every second one is enough
    int tap_step =
        texture(u_depth, px / u_camera.m_screensize).x >= 1.0 ? 2 : 1;
    for (int i = 0; i < 16; i += tap_step)
        col += sampleScene(px + TAPS[i] * o);
    col /= float(16 / tap_step + 1);
#else
    for (int i = 0; i < 16; i++)
        col += sampleScene(px + TAPS[i] * o);

    const vec2 TAPS9[8] = vec2[](
        vec2(0.15, 0.37), vec2(-0.37, 0.15), vec2(0.37, -0.15),
        vec2(-0.15, -0.37), vec2(-0.15, 0.37), vec2(0.37, 0.15),
        vec2(-0.37, -0.15), vec2(0.15, -0.37));
    for (int i = 0; i < 8; i++)
        col += sampleScene(px + TAPS9[i] * (o * 0.9));

    const vec2 TAPS7[8] = vec2[](
        vec2(0.29, 0.29), vec2(0.4, 0.0), vec2(0.29, -0.29),
        vec2(0.0, -0.4), vec2(-0.29, 0.29), vec2(-0.4, 0.0),
        vec2(-0.29, -0.29), vec2(0.0, 0.4));
    for (int i = 0; i < 8; i++)
    {
        col += sampleScene(px + TAPS7[i] * (o * 0.7));
        col += sampleScene(px + TAPS7[i] * (o * 0.4));
    }

    col /= 41.0;
#endif
    return col_in * focus + col * (1.0 - focus);
}

// ---- Track god rays / light shafts ----
// Single-pass approximation of the SP/OpenGL PostProcessing::renderGodRays
// chain (sun interposer sphere -> godfade mask -> radial blur toward the sun
// -> additive blend at the track opacity). The source term is an analytic
// glow disc at the projected lightshaft position, depth-masked so scenery
// occludes the sun, marched radially with the same decay style as
// godray.frag. Computed at the (possibly black-hole-warped) sample position
// so gravitational lensing smears the sun glow exactly like it does on GL.
vec3 godRays(vec2 px)
{
    float opacity = u_camera.m_godrays_pos.w;
    if (opacity <= 0.001)
        return vec3(0.0);

    // Aberrate the sun like the sky so the shaft origin tracks the warp.
    vec3 sun_world = relativisticSunWorldPos();
    vec4 sun_clip = u_camera.m_projection_view_matrix *
        vec4(sun_world, 1.0);
    if (sun_clip.w <= 0.001 || sun_clip.z <= 0.0)
        return vec3(0.0);

    vec2 vp_xy = u_camera.m_viewport.xy;
    vec2 vp_wh = u_camera.m_viewport.zw;
    vec2 sun_ndc = sun_clip.xy / sun_clip.w;
    vec2 sun_screen = vp_xy + (sun_ndc * 0.5 + 0.5) * vp_wh;
    // Occlusion is tested in view space: raw depth01 is so non-linear that
    // any fixed epsilon lets distant walls pass (shafts leaked through
    // geometry). A tight linear-depth margin keeps the test sharp; the old
    // ~20-unit interposer radius was so generous that track sitting between
    // the camera and the central sun failed to occlude, so the shafts bled
    // straight through it.
    float sun_vz = (u_camera.m_view_matrix *
        vec4(sun_world, 1.0)).z;
    float sun_margin = 3.0;

    // Project the interposer's world radius to pixels (robust to FOV/aspect).
    vec3 cam_right = vec3(u_camera.m_view_matrix[0][0],
                          u_camera.m_view_matrix[1][0],
                          u_camera.m_view_matrix[2][0]);
    vec4 rim_clip = u_camera.m_projection_view_matrix *
        applyRelativisticVisualPosition(vec4(u_camera.m_godrays_pos.xyz +
             cam_right * u_camera.m_godrays_color.w, 1.0));
    vec2 rim_ndc = rim_clip.xy / max(rim_clip.w, 0.001);
    vec2 rim_screen = vp_xy + (rim_ndc * 0.5 + 0.5) * vp_wh;
    float R_px = max(length(rim_screen - sun_screen), 4.0);

    // Skip pixels far outside the shaft range to keep the pass cheap.
    float px_dist = length(px - sun_screen);
    if (px_dist > R_px * 14.0)
        return vec3(0.0);

    // Hard occlusion gate: probe a small disc at the sun's (aberrated) screen
    // centre. When scene geometry sits in front of it - e.g. the track band
    // between the camera and the central sun - the sun is hidden, so suppress
    // the shafts entirely instead of letting the screen-space march leak them
    // around the occluder and bleed through the track.
    float sun_vis = 0.0;
    float r_occ = 0.01 * vp_wh.y;
#if GE_QUALITY == 0
    const int OCCLUSION_TAPS = 4;
#else
    const int OCCLUSION_TAPS = 8;
#endif
    for (int k = 0; k < OCCLUSION_TAPS; k++)
    {
        float a = float(k) * (6.283185307 / float(OCCLUSION_TAPS));
        vec2 t = clamp(sun_screen + vec2(cos(a), sin(a)) * r_occ,
                       vp_xy, vp_xy + vp_wh);
        if (viewPosAt(t).z >= sun_vz - sun_margin)
            sun_vis += 1.0 / float(OCCLUSION_TAPS);
    }
    if (sun_vis <= 0.001)
        return vec3(0.0);

#if GE_QUALITY == 0
    const int N = 12;
    // The sum of the weights is the same as with 24 steps: sqrt(0.90) per step.
    const float DECAY = 0.9486832981;
    const float GAIN = 0.30;
#elif GE_QUALITY == 1
    const int N = 16;
    // As with 24 steps over the same distance: 0.90 to the power of 24 / 16
    const float DECAY = 0.8538149682;
    const float GAIN = 0.44;
#else
    const int N = 24;
    const float DECAY = 0.90;
    const float GAIN = 0.30;
#endif
    // Like godray.frag, march most of the way toward the sun.
    vec2 step_px = (sun_screen - px) / (float(N) * 1.12);
    vec2 cur = px;
    float decay = 1.0;
    float accum = 0.0;
    for (int i = 0; i < N; i++)
    {
        cur += step_px;
        vec2 sample_px = clamp(cur, vp_xy, vp_xy + vp_wh);
        // Scene in front of the sun (view space) blocks the shaft; sky
        // pixels unproject to the far plane and always pass.
        if (viewPosAt(sample_px).z >= sun_vz - sun_margin)
        {
            float r = length(sample_px - sun_screen) / R_px;
            accum += exp(-r * r * 2.0) * decay;
        }
        decay *= DECAY;
    }

    // Normalised march sum peaks around ~9 at the disc centre; the gain maps
    // that to roughly the additive brightness the GL chain produces.
    return u_camera.m_godrays_color.rgb * (accum * GAIN * opacity * sun_vis);
}

// ---- Sun lens flare ----
// Ghost sprites along the sun -> screen-centre axis plus a faint anamorphic
// streak, faded by how much of the sun disc is actually visible (same
// view-space occlusion test as the god rays). Active under the same gate as
// the god rays (track lightshaft + Light shaft setting).
vec3 lensFlare(vec2 px)
{
    float opacity = u_camera.m_godrays_pos.w;
    if (opacity <= 0.001)
        return vec3(0.0);

    // Aberrate the sun like the sky so the flare tracks the warp (see godRays).
    vec3 sun_world = relativisticSunWorldPos();
    vec4 sun_clip = u_camera.m_projection_view_matrix *
        vec4(sun_world, 1.0);
    if (sun_clip.w <= 0.001 || sun_clip.z <= 0.0)
        return vec3(0.0);

    vec2 vp_xy = u_camera.m_viewport.xy;
    vec2 vp_wh = u_camera.m_viewport.zw;
    vec2 sun_ndc = sun_clip.xy / sun_clip.w;
    if (abs(sun_ndc.x) > 1.1 || abs(sun_ndc.y) > 1.1)
        return vec3(0.0);
    vec2 sun_screen = vp_xy + (sun_ndc * 0.5 + 0.5) * vp_wh;

    vec2 center = vp_xy + vp_wh * 0.5;
    vec2 axis = center - sun_screen;
    vec3 tint = normalize(u_camera.m_godrays_color.rgb + 0.24) * 1.45;
    vec3 flare = vec3(0.0);

    // Ghost sprites mirrored along the axis
    const vec4 GHOSTS[5] = vec4[](
        // [position along axis, size in viewport heights, weight, hue mix]
        vec4(0.45, 0.055, 0.42, 0.0),
        vec4(0.85, 0.032, 0.34, 0.5),
        vec4(1.25, 0.085, 0.28, 0.2),
        vec4(1.65, 0.044, 0.24, 0.8),
        vec4(2.05, 0.120, 0.18, 0.4));
    for (int i = 0; i < 5; i++)
    {
        vec2 ghost_pos = sun_screen + axis * GHOSTS[i].x;
        float size = GHOSTS[i].y * vp_wh.y;
        float d = length(px - ghost_pos) / size;
        float shape = exp(-d * d * 1.8);
        // Alternate between the sun tint and a cooler complementary
        vec3 ghost_col = mix(tint, tint.bgr, GHOSTS[i].w);
        flare += ghost_col * (shape * GHOSTS[i].z);
    }

    // Faint anamorphic streak across the sun
    vec2 dp = px - sun_screen;
    float streak = exp(-pow(dp.y / (0.006 * vp_wh.y), 2.0)) *
        exp(-pow(dp.x / (0.22 * vp_wh.x), 2.0));
    flare += tint * (streak * 0.58);

    // Fade ghosts as the sun leaves the screen edge; overall strength comes
    // from the settings knob (m_postfx_flags2.z).
    float edge_fade = (1.0 - smoothstep(0.85, 1.1, abs(sun_ndc.x))) *
        (1.0 - smoothstep(0.85, 1.1, abs(sun_ndc.y)));
    flare *= edge_fade * opacity * u_camera.m_postfx_flags2.z;

    // Only pay for the occlusion taps where flare would actually show.
    if (dot(flare, vec3(1.0)) < 0.002)
        return vec3(0.0);

    // Soft visibility: fraction of taps around the sun centre that see
    // past-the-sun depth (same tight view-space margin as the god rays, so
    // the flare is killed when the track hides the sun).
    float sun_vz = (u_camera.m_view_matrix *
        vec4(sun_world, 1.0)).z;
    float sun_margin = 3.0;
    float vis = 0.0;
    float r_vis = 0.012 * vp_wh.y;
    const vec2 VIS_TAPS[5] = vec2[](
        vec2(0.0, 0.0), vec2(1.0, 0.0), vec2(-1.0, 0.0),
        vec2(0.0, 1.0), vec2(0.0, -1.0));
    for (int i = 0; i < 5; i++)
    {
        vec2 tap = clamp(sun_screen + VIS_TAPS[i] * r_vis,
            vp_xy, vp_xy + vp_wh);
        if (viewPosAt(tap).z >= sun_vz - sun_margin)
            vis += 0.2;
    }

    return flare * vis;
}

// ---- Per-object glow outlines ----
// Port of the SP/OpenGL glow chain: glowing objects were drawn flat-coloured
// into the glow attachment (mask pass); here the silhouettes are blurred and
// added as a halo outside the object (the GL pass excluded the interior via
// a stencil mask).
vec3 glowOutline(vec3 col_in, vec2 px)
{
    vec2 guv = px / u_camera.m_screensize;
    vec4 center = texture(u_glow, guv);
    // Pixel radii scaled to the viewport, like the GL half/quarter pyramid.
    float s = u_camera.m_viewport.w / 540.0;
    const vec2 DIRS[8] = vec2[](
        vec2(1.0, 0.0), vec2(0.7071, 0.7071), vec2(0.0, 1.0),
        vec2(-0.7071, 0.7071), vec2(-1.0, 0.0), vec2(-0.7071, -0.7071),
        vec2(0.0, -1.0), vec2(0.7071, -0.7071));
    vec4 blur = center * 0.25;
    float weight = 0.25;
#if GE_QUALITY == 0
    // Nine reads instead of seventeen; the alternating directions still
    // cover the full circle and the two radii keep the outline broad.
    for (int i = 0; i < 8; i += 2)
#else
    for (int i = 0; i < 8; i++)
#endif
    {
        blur += texture(u_glow,
            keepInView(px + DIRS[i] * (4.0 * s)) / u_camera.m_screensize) * 0.125;
        blur += texture(u_glow,
            keepInView(px + DIRS[i] * (9.0 * s)) / u_camera.m_screensize) * 0.0625;
        weight += 0.1875;
    }
    blur /= weight;
    if (blur.a < 0.004)
        return col_in;
    vec3 glow_col = blur.rgb / max(blur.a, 0.001);
    // glow.frag boosted the colour (x4) and blended with alpha 0.9 * a;
    // keep the halo outside the silhouette like the GL stencil mask did.
    float a = clamp(blur.a * 1.5, 0.0, 1.0) * 0.6 * (1.0 - center.a);
    return mix(col_in, min(glow_col * 2.0, vec3(1.0)), a);
}

// ---- Volumetric light scattering (pointlightscatter.frag port) ----
// For every rendered point light, march the view ray through the light's
// sphere of influence accumulating fog in-scatter, with the same attenuation
// terms as the SP/OpenGL shader. density = 1 / (40 * track fog start); the
// GL pass used a white fog colour and additive blending at half resolution
// followed by a gaussian blur (the march is smooth enough unblurred).
vec3 lightScatter(vec2 px)
{
    float density = u_camera.m_postfx_flags2.y;
    if (density <= 0.0001)
        return vec3(0.0);

    vec3 pixelpos = viewPosAt(px);
    float pixel_len = length(pixelpos);
    if (pixel_len < 0.01)
        return vec3(0.0);
    vec3 eyedir = -normalize(pixelpos);

    vec3 fog = vec3(0.0);
    for (int i = 0; i < u_global_light.m_light_count; i++)
    {
        // Match pbr_light.glsl: scatter around the warped (retarded +
        // aberrated) lamp image, not its unwarped world position.
        vec3 light_pos = (u_camera.m_view_matrix *
            vec4(applyRelativisticVisualPosition(vec4(
            u_global_light.m_lights[i].m_position_radius.xyz, 1.0)).xyz,
            1.0)).xyz;
        // The GL chain blurs its half-res scatter buffer (~20 full-res px),
        // spreading small bright lamp cores into soft orbs. Equivalent here:
        // widen the scattering radius and conserve the in-scattered energy.
        float light_radius = u_global_light.m_lights[i].m_position_radius.w;
        float radius = max(light_radius * 2.0, light_radius + 4.0);
        float energy_scale = (light_radius * light_radius) /
            (radius * radius);
        float t_center = dot(-eyedir, light_pos);
        float t_far = min(t_center + radius, pixel_len);
        float t_near = t_center - radius;
        if (t_far <= max(t_near, 0.0))
            continue;
        // The march adds nothing if the ray doesn't get into the sphere
        vec3 nearest = light_pos + eyedir * clamp(t_center, 0.0, pixel_len);
        if (dot(nearest, nearest) >= radius * radius)
            continue;
        vec3 farthestpoint = -eyedir * t_far;
        vec3 closestpoint = -eyedir * t_near;
        if (closestpoint.z < 1.0)
            closestpoint = vec3(0.0);

#if GE_QUALITY == 0
        const int STEPS = 4;
#elif GE_QUALITY == 1
        const int STEPS = 6;
#else
        const int STEPS = 8;
#endif
        float stepsize = length(farthestpoint - closestpoint) / float(STEPS);
        vec3 light_col =
            u_global_light.m_lights[i].m_color_inverse_square_range.xyz;
        // The GL energy uniform is folded into the GE light colour. The
        // extra gain compensates for compositing post-tonemap (the GL chain
        // accumulates in HDR where the bright cores survive the blur).
        vec3 fog_factor = light_col * density * stepsize * 20.0 *
            energy_scale * 56.0;
        vec3 xpos = farthestpoint;
        vec3 xpos_step = eyedir * stepsize;

        // Spotlight direction (same encoding as deferred_pointlight)
        float sscale =
            u_global_light.m_lights[i].m_direction_scale_offset.z;
        vec3 sdir = vec3(0.0);
        if (sscale != 0.0)
        {
            sdir = vec3(
                u_global_light.m_lights[i].m_direction_scale_offset.xy, 0.0);
            sdir.z = sqrt(max(1.0 - dot(sdir, sdir), 0.0)) * sign(sscale);
            sdir = (u_camera.m_view_matrix * vec4(sdir, 0.0)).xyz;
        }

        for (int j = 0; j < STEPS; j++)
        {
            vec3 light_to_pos = light_pos - xpos;
            float d = length(light_to_pos);
            float l = float(STEPS - j) * stepsize;
            vec3 base_att = fog_factor / (1.0 + d * d) *
                max((radius - d) / radius, 0.0) *
                exp(-density * d) * exp(-density * l);
            if (sscale != 0.0)
            {
                float offset =
                    u_global_light.m_lights[i].m_direction_scale_offset.w;
                float sattenuation = clamp(dot(-sdir,
                    normalize(light_to_pos)) * abs(sscale) + offset,
                    0.0, 1.0);
                base_att *= sattenuation * sattenuation;
            }
            fog += base_att;
            xpos += xpos_step;
        }
    }
    return fog;
}

// The option for the strength of distortions
#define LENS_REDUCTION u_camera.m_motion_blur.w
#include "../utils/spacetime_effects.frag"
#include "../utils/filmic_color.frag"

void main()
{
#ifdef PBR_ENABLED
    vec2 vp_xy = u_camera.m_viewport.xy;
    vec2 vp_wh = u_camera.m_viewport.zw;
    vec2 frag_px = gl_FragCoord.xy;

    // Source pixel in the scene colour texture for this output pixel.
    vec2 src_px = frag_px;
    // The blur in the distance is taken from there. Differs for what is seen through a
    // mouth of a wormhole of the track, which also changes the brightness.
    vec2 focus_px = frag_px;
    float mouth_shade = 1.0;
    vec3 fall_tint = vec3(1.0);
    float distortion_strength = 0.0;
    // Chromatic aberration of the lensed background (wormhole-style): radial
    // direction and fringe magnitude of the strongest lensing at this pixel.
    vec2  bh_chroma_dir = vec2(0.0);
    float bh_chroma_amt = 0.0;

    if (u_spacetime_effects)
    {
        initBlackHoles(frag_px);
        fall_tint = lensFall(frag_px, src_px);
        if (fall_tint.r < 0.0)
        {
            o_color = vec4(addFallFlash(vec3(0.0), frag_px), 1.0);
            return;
        }

        bool in_event_horizon = lensBlackHoles(frag_px, src_px,
            distortion_strength, bh_chroma_dir, bh_chroma_amt);
        if (in_event_horizon)
        {
            // Inside the shadow: pure black, but the front rim of the accretion
            // disk (matter between camera and hole) still occludes it.
            o_color = vec4(addBlackHoleLasers(kerrAccretion(frag_px),
                frag_px), 1.0);
            return;
        }

        // ---- Warp bubbles ----
        float bubble_fringe;
        vec2 bubble_direction;
        src_px = warpBubbleLens(src_px, frag_px, bubble_fringe,
            bubble_direction);
        if (bubble_fringe > bh_chroma_amt)
        {
            bh_chroma_amt = bubble_fringe;
            bh_chroma_dir = bubble_direction;
        }

        // ---- Wormholes of the track ----
        vec2 unbent_px = src_px;
        src_px = lensTrackMouths(src_px, bh_chroma_amt, bh_chroma_dir,
            mouth_shade);
        if (src_px != unbent_px)
            focus_px = src_px;
    }

    // ---- Compactification: Calabi-Yau screen warp (banana debuff) ----
    // Maps every output row toward a thin strip around the horizon.
    float compact_strength = u_camera.m_compactification.x;
    if (compact_strength > 0.001)
    {
        const float strip_lo = 31.0 / 64.0;
        const float strip_hi = 33.0 / 64.0;
        float uv_y = (src_px.y - vp_xy.y) / vp_wh.y;
        float y_compacted = mix(strip_lo, strip_hi, uv_y);
        float y_sample = mix(uv_y, y_compacted, compact_strength);
        src_px.y = vp_xy.y + y_sample * vp_wh.y;
    }

    // ---- Displace (heat shimmer etc. from displace materials) ----
    if ((u_push_constants.m_flags & HAS_DISPLACE) != 0)
    {
        vec2 mask = texelFetch(u_displace_mask, ivec2(frag_px), 0).xy;
        if (!(mask.x == 0.0 && mask.y == 0.0))
        {
            vec2 shift = 2.0 * mask - 1.0;
            ivec2 displaced = getDisplaceUV(shift, u_camera.m_viewport,
                u_displace_mask);
            src_px += vec2(displaced) - frag_px;
        }
    }

    // Base scene sample with the SP/OpenGL advanced-pipeline post effects:
    // anti-aliasing, SSAO and bloom, all evaluated at the lens-warped source
    // position so black holes bend them with the rest of the scene.
    vec3 col;
    if (bh_chroma_amt > 0.01)
    {
        // Per-channel radial split of the lensed background: it fringes into
        // colour near the ring, matching the wormhole's chromatic lensing.
        // (AA/CAS skipped for these few near-hole pixels.)
        vec2 ca = bh_chroma_dir * bh_chroma_amt;
        col.r = sampleScene(clamp(src_px + ca, vp_xy, vp_xy + vp_wh)).r;
        col.g = sampleScene(src_px).g;
        col.b = sampleScene(clamp(src_px - ca, vp_xy, vp_xy + vp_wh)).b;
    }
    else
    {
        col = u_camera.m_postfx_flags.w > 0.5 ?
            antialiasScene(src_px) : sampleScene(src_px);
        // Contrast-adaptive sharpening recovers the crispness FXAA removes
        // (tied to the anti-aliasing toggle).
        if (u_camera.m_postfx_flags.w > 0.5)
            col = casSharpen(src_px, col);
    }
    if (u_camera.m_postfx_flags.x > 0.5)
        col += bloomGather(src_px);
    // ---- Track distance fog ----
    // Mirrors combine_diffuse_color.frag: haze toward the track fog colour
    // with density 1 / (40 * fog_start), skipping the skybox.
    if (u_global_light.m_fog_density > 0.0001)
    {
        float fog_z = texture(u_depth, src_px / u_camera.m_screensize).x;
        if (fog_z < 1.0)
        {
            float fog_dist = length(viewPosAt(src_px));
            float fog_f = clamp(1.0 - exp(-u_global_light.m_fog_density *
                fog_dist), 0.0, 1.0);
            col = mix(col, u_global_light.m_fog_color.rgb, fog_f);
        }
    }

    // God rays are evaluated at the lens-warped source position so black
    // holes bend and smear the sun glow along with the rest of the scene.
    // Radial gathering must not composite background sun shafts onto opaque
    // surfaces, even when that surface is beyond the finite source. Test
    // this at the destination, not just at the gather's intermediate taps.
    if (texture(u_depth, src_px / u_camera.m_screensize).r >= 1.0)
        col += godRays(src_px);
    col += lensFlare(src_px);
    // Per-object glow outlines and volumetric light scattering, also at the
    // lens-warped position.
    if (u_camera.m_postfx_flags2.x > 0.5 &&
        (u_push_constants.m_flags & HAS_GLOW) != 0)
        col = glowOutline(col, src_px);
    // The GL chain accumulates the fog in-scatter in HDR before the
    // tonemapper compresses it; here the input is already tonemapped, so
    // soft-clamp the contribution to avoid blown-out fog blobs.
    // The GL chain accumulates the fog in-scatter in HDR before the
    // tonemapper compresses it; here the input is already tonemapped, so
    // soft-clamp the contribution to avoid blown-out fog blobs.
    vec3 scatter = lightScatter(src_px);
    col += scatter / (1.0 + sceneLuma(scatter));

    if (u_spacetime_effects)
    {
        col *= mouth_shade;
        // Darken the distorted region near the black hole.
        if (distortion_strength > 0.01)
            col *= (1.0 - distortion_strength * 0.4);

        col *= fall_tint;

        // Kerr accretion disk, photon ring and lensed arcs (additive, computed
        // at the true pixel direction rather than the lens-warped lookup).
        col += kerrAccretion(frag_px);
        col = addBlackHoleLasers(col, frag_px);
    }

    // ---- Wormhole: Interstellar-style lensing mouth ----
    // u_wormhole.xyz = world-space mouth centre, .w = radius (>0 iff active).
    if (u_spacetime_effects && u_camera.m_wormhole.w > 0.01)
    {
        vec4 wh_clip = u_camera.m_projection_view_matrix *
            vec4(u_camera.m_wormhole.xyz, 1.0);
        if (wh_clip.w > 0.001 && wh_clip.z > 0.0)
        {
            vec2 wh_ndc = wh_clip.xy / wh_clip.w;
            vec2 wh_screen = vp_xy + (wh_ndc * 0.5 + 0.5) * vp_wh;
            float wh_depth01 = wh_clip.z / wh_clip.w;

            vec3 cam_right = vec3(u_camera.m_view_matrix[0][0],
                                  u_camera.m_view_matrix[1][0],
                                  u_camera.m_view_matrix[2][0]);
            vec4 rim_clip = u_camera.m_projection_view_matrix *
                vec4(u_camera.m_wormhole.xyz +
                cam_right * u_camera.m_wormhole.w, 1.0);
            vec2 rim_ndc = rim_clip.xy / max(rim_clip.w, 0.001);
            vec2 rim_screen = vp_xy + (rim_ndc * 0.5 + 0.5) * vp_wh;
            float R_S = max(length(rim_screen - wh_screen), 8.0);

            vec2 delta = frag_px - wh_screen;
            float r = length(delta);
            float R_LENS_OUTER = R_S * 4.0;

            if (r > 0.1 && r < R_LENS_OUTER)
            {
                // Skip lensing only where scene geometry is clearly in front
                // of the whole mouth (view-space compare with a margin that
                // spans the mouth radius), so the road the wormhole sits on
                // does not clip it - matching the black hole.
                float wh_vz = (u_camera.m_view_matrix *
                    vec4(u_camera.m_wormhole.xyz, 1.0)).z;
                bool wh_sky =
                    texture(u_depth, frag_px / u_camera.m_screensize).x >= 1.0;
                if (wh_sky || viewPosAt(frag_px).z >=
                    wh_vz - u_camera.m_wormhole.w * 4.0)
                {
                    vec2 dir = delta / max(r, 0.001);
                    // Gentle static swirl around the mouth.
                    float swirl =
                        0.18 * exp(-pow((r - R_S) / (R_S * 1.2), 2.0));
                    float cs = cos(swirl), sn = sin(swirl);
                    vec2 swirl_dir = vec2(cs * dir.x - sn * dir.y,
                                          sn * dir.x + cs * dir.y);

                    if (r < R_S)
                    {
                        // Inside the mouth: stereographic-ish compression
                        // with chromatic aberration toward the rim.
                        float rn = r / R_S;
                        float rn_fisheye = sin(rn * 1.5707963) * 0.98;
                        vec2 inside_px =
                            wh_screen + swirl_dir * (rn_fisheye * R_S);
                        float ca = 0.012 * (rn * rn);
                        vec2 px_r = wh_screen + swirl_dir *
                            (rn_fisheye * R_S * (1.0 + ca));
                        vec2 px_b = wh_screen + swirl_dir *
                            (rn_fisheye * R_S * (1.0 - ca));
                        inside_px = reduceLens(inside_px, frag_px);
                        px_r = reduceLens(px_r, frag_px);
                        px_b = reduceLens(px_b, frag_px);
                        vec3 portal_col = vec3(
                            sampleScene(clamp(px_r, vp_xy, vp_xy + vp_wh)).r,
                            sampleScene(clamp(inside_px, vp_xy,
                                              vp_xy + vp_wh)).g,
                            sampleScene(clamp(px_b, vp_xy,
                                              vp_xy + vp_wh)).b);
                        if (getLensShare() < 1.0)
                            portal_col = mix(col, portal_col, getLensShare());
                        float rim_darken =
                            mix(1.0, 0.65, smoothstep(0.55, 1.0, rn));
                        col = portal_col * rim_darken;
                    }
                    else
                    {
                        // Outside the mouth: Schwarzschild deflection.
                        float R_E = R_S * 1.05;
                        float r_src = max(r - (R_E * R_E) / r, R_S * 0.02);

                        float ring_dist = abs(r - R_S) / R_S;
                        float ca_out = 2.0 / max(ring_dist + 0.15, 0.15) *
                            LENS_STRENGTH;
                        vec2 base_pos = reduceLens(
                            wh_screen + swirl_dir * r_src, frag_px);
                        vec3 lens_col = vec3(
                            sampleScene(clamp(base_pos + dir * ca_out,
                                vp_xy, vp_xy + vp_wh)).r,
                            sampleScene(clamp(base_pos,
                                vp_xy, vp_xy + vp_wh)).g,
                            sampleScene(clamp(base_pos - dir * ca_out,
                                vp_xy, vp_xy + vp_wh)).b);
                        float ring_blend = getLensShare() *
                            (1.0 - smoothstep(R_S, R_LENS_OUTER, r));
                        col = mix(col, lens_col, ring_blend);
                    }

                    // Einstein ring: peak brightness at the silhouette.
                    float ring_sigma = R_S * 0.12;
                    float ring_n = (r - R_S) / ring_sigma;
                    float ring = exp(-ring_n * ring_n);
                    float theta = atan(dir.y, dir.x);
                    float mod_az = 0.85 + 0.15 * cos(theta * 2.0);
                    float rim_boost = ring * mod_az * 0.45;
                    col = mix(col, col * 1.35, rim_boost);
                }
            }
        }
    }

    // ---- Depth of field (dof.frag port) ----
    // It would show the scene without the changes inside of a black hole
    if (u_camera.m_postfx_flags.z > 0.5 && u_camera.m_fall[0].w <= 0.0)
        col = applyDOF(col, focus_px);

    // ---- Motion blur (reprojection-based, motion_blur.frag) ----
    float boost_amount = u_camera.m_motion_blur.x;
    float exposure = u_camera.m_motion_blur.y;
    if (boost_amount > 0.001 || exposure > 0.001)
    {
        // Shorter blurs (in pixels) are skipped. With the best quality these are
        // only the ones that are too short for the filter of the texture.
#if GE_QUALITY == 0
        const int NB_SAMPLES = 4;
        const float MIN_BLUR = 0.5;
#elif GE_QUALITY == 1
        const int NB_SAMPLES = 6;
        const float MIN_BLUR = 0.5;
#else
        const int NB_SAMPLES = 8;
        const float MIN_BLUR = 1.0 / 256.0;
#endif
        vec2 texcoords = (frag_px - vp_xy) / vp_wh;

        // Reconstruct the world position of this pixel and reproject it
        // with last frame's projection*view to get the blur direction.
        float z = texture(u_depth, frag_px / u_camera.m_screensize).x;
        vec2 ndc = texcoords * 2.0 - 1.0;
        vec4 clip = vec4(ndc, z, 1.0);
        vec4 view_pos = u_camera.m_inverse_projection_matrix * clip;
        view_pos /= view_pos.w;
        vec4 world_pos = u_camera.m_inverse_view_matrix * view_pos;
        vec4 old_clip = u_camera.m_previous_pv_matrix * world_pos;
        old_clip /= old_clip.w;
        vec2 old_texcoords = old_clip.xy * 0.5 + 0.5;

        // The blur of a boost gets stronger towards the borders. Not
        // normalized: avoids a glitch around the centre and scales the blur
        // naturally (see motion_blur.frag).
        vec2 movement = texcoords - old_texcoords;
        vec2 blur_dir = movement * boost_amount *
            max(0.0, length(texcoords - vec2(0.5)) - 0.15);

        // Mild blur at any time, but only towards the borders, where the
        // surroundings move fastest. The road ahead stays sharp.
        vec2 exposed = movement * exposure;
        // The limit is proportional to the speed of the kart, and so is the blur
        float blur_limit = u_camera.m_motion_blur.z;
        exposed *= blur_limit / (blur_limit + length(exposed) + 1e-6);
        exposed *= smoothstep(0.4, 1.1, length(texcoords * 2.0 - 1.0));
        blur_dir += exposed;

        // The kart of the player doesn't move relative to the camera
        vec4 kart_clip = u_camera.m_projection_view_matrix *
            vec4(u_camera.m_compactification.yzw, 1.0);
        if (kart_clip.w > 0.01)
        {
            vec2 to_kart = texcoords - (kart_clip.xy / kart_clip.w * 0.5 + 0.5);
            to_kart.x *= vp_wh.x / vp_wh.y;
            float kart_size = 0.5 *
                abs(u_camera.m_projection_matrix[1][1]) / kart_clip.w;
            blur_dir *= smoothstep(kart_size, 1.8 * kart_size,
                length(to_kart));
        }

        // Only add the difference that the blur makes to the scene, at the
        // position from which the light of this pixel comes. So the lensing of
        // black holes and all other effects above are not lost.
        // There is no blur in the middle of the view, on the kart of the player
        // and as long as the camera stands still.
        vec3 blur = vec3(0.0);
        vec2 blur_px = blur_dir * vp_wh;
        if (dot(blur_px, blur_px) > MIN_BLUR * MIN_BLUR)
        {
            vec2 inc = blur_dir / float(NB_SAMPLES);
            vec2 offset = -0.5 * blur_dir;
            vec3 sharp = sampleScene(src_px);
            float src_z = texture(u_depth, src_px / u_camera.m_screensize).x;
            for (int i = 1; i < NB_SAMPLES; i++)
            {
                vec2 tap_px = clamp(src_px + offset * vp_wh, vp_xy,
                    vp_xy + vp_wh);
                // Something much closer must not leave a ghost on what is behind
                float tap_z =
                    texture(u_depth, tap_px / u_camera.m_screensize).x;
                if (boost_amount > 0.001 ||
                    1.0 - tap_z <= 1.3 * (1.0 - src_z))
                    blur += sampleScene(tap_px) - sharp;
                offset += inc;
            }
        }
        col = max(col + blur / float(NB_SAMPLES), vec3(0.0));
    }

    if (u_spacetime_effects)
    {
        col = shadeGravWave(col, frag_px);
        col = addFallFlash(col, frag_px);
    }

    // ---- Vignette ----
    col *= getVignette((frag_px - vp_xy) / vp_wh);

    o_color = vec4(col, 1.0);
#endif
}
