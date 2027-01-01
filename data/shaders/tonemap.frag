uniform sampler2D tex;
uniform sampler2D dtex;
uniform sampler2D diffuse_color;
uniform sampler2D ntex;
uniform float vignette_weight;
uniform float lens_reduction;

out vec4 FragColor;

#stk_include "utils/getCIEXYZ.frag"
#stk_include "utils/getRGBfromCIEXxy.frag"
#stk_include "utils/doppler_mark.frag"
#stk_include "utils/relativity_color.frag"
#stk_include "utils/relativity_visual.vert"
#stk_include "utils/decodeNormal.frag"

// The same names as in camera.glsl, for spacetime_effects.frag
struct EffectCamera
{
    mat4 m_view_matrix;
    mat4 m_projection_matrix;
    mat4 m_inverse_view_matrix;
    mat4 m_inverse_projection_matrix;
    mat4 m_projection_view_matrix;
    mat4 m_previous_pv_matrix;
    vec4 m_viewport;
    vec2 m_screensize;
    vec4 m_relativity_observer_pos;
    vec4 m_black_holes[4];
    vec4 m_black_hole_lasers[4];
    vec4 m_black_hole_spins[4];
    vec4 m_fall[2];
    vec4 m_mouths[3];
    vec4 m_warp_bubbles[6];
    vec4 m_grav_wave;
    vec4 m_grav_wave_light;
    vec4 m_grav_wave_calm[3];
    vec4 m_grav_wave_exit[4];
    vec4 m_compactification;
    vec4 m_postfx_flags2;
    vec4 m_beauty_params;
};
EffectCamera u_camera;

void initEffectCamera()
{
    u_camera.m_view_matrix = u_view_matrix;
    u_camera.m_projection_matrix = u_projection_matrix;
    u_camera.m_inverse_view_matrix = u_inverse_view_matrix;
    u_camera.m_inverse_projection_matrix = u_inverse_projection_matrix;
    u_camera.m_projection_view_matrix = u_projection_view_matrix;
    u_camera.m_viewport = vec4(0.0, 0.0, u_screen);
    u_camera.m_screensize = u_screen;
    u_camera.m_relativity_observer_pos = u_relativity_observer_pos;
    u_camera.m_black_holes = u_black_holes;
    u_camera.m_grav_wave = u_grav_wave;
    u_camera.m_grav_wave_light = u_grav_wave_light;
    u_camera.m_grav_wave_calm = u_grav_wave_calm;
    u_camera.m_grav_wave_exit = u_grav_wave_exit;
#ifdef UBO_DISABLED
    u_camera.m_previous_pv_matrix = u_projection_view_matrix;
    for (int i = 0; i < 4; i++)
    {
        u_camera.m_black_hole_lasers[i] = vec4(0.0);
        u_camera.m_black_hole_spins[i] = vec4(0.0);
    }
    u_camera.m_fall[0] = u_camera.m_fall[1] = vec4(0.0);
    for (int i = 0; i < 3; i++)
        u_camera.m_mouths[i] = vec4(0.0);
    for (int i = 0; i < 6; i++)
        u_camera.m_warp_bubbles[i] = vec4(0.0);
    u_camera.m_compactification = vec4(0.0);
    u_camera.m_postfx_flags2 = vec4(0.0);
    u_camera.m_beauty_params = vec4(2.2, 1.06, 0.22, 0.0);
#else
    u_camera.m_previous_pv_matrix = u_previous_projection_view_matrix;
    u_camera.m_black_hole_lasers = u_black_hole_lasers;
    u_camera.m_black_hole_spins = u_black_hole_spins;
    u_camera.m_fall = u_fall;
    u_camera.m_mouths = u_mouths;
    u_camera.m_warp_bubbles = u_warp_bubbles;
    u_camera.m_compactification = vec4(0.0, u_kart_position.xyz);
    u_camera.m_postfx_flags2 = vec4(0.0, 0.0, u_effect_params.x,
        u_kart_position.w);
    u_camera.m_beauty_params = vec4(u_effect_params.yzw, 0.0);
#endif
}

#define u_depth dtex
#define u_gbuffer_normal ntex
#ifdef UBO_DISABLED
#define NO_WAVE_LATENESS
#else
#define GRAV_WAVE_DELAY u_grav_wave_delay
#endif

float sceneLuma(vec3 c)
{
    return dot(c, vec3(0.299, 0.587, 0.114));
}

vec3 viewPosAt(vec2 px)
{
    vec2 uv = px / u_screen;
    vec4 p = u_inverse_projection_matrix *
        vec4(vec3(uv, texture(dtex, uv).x) * 2.0 - 1.0, 1.0);
    return p.xyz / p.w;
}

#stk_include "utils/filmic_color.frag"

// Color shift for the direction from which the light at uv comes
vec3 shiftScene(vec3 c, vec2 uv)
{
    vec4 view = u_inverse_projection_matrix * vec4(uv * 2.0 - 1.0, 1.0, 1.0);
    vec3 eyedir = normalize((u_inverse_view_matrix *
        vec4(view.xyz / view.w, 0.0)).xyz);
    return applyDopplerShift(c, eyedir, texture(diffuse_color, uv).w);
}

// The picture before any effect of this shader
vec3 sampleScene(vec2 px)
{
    vec2 uv = px / u_screen;
    return shiftScene(gradeColor(filmicToneMap(texture(tex, uv).rgb)), uv);
}

#stk_include "utils/slow_light.frag"
// The option for the strength of distortions
#define LENS_REDUCTION lens_reduction
#stk_include "utils/spacetime_effects.frag"

void main()
{
    initEffectCamera();
    vec2 frag_px = gl_FragCoord.xy;
    initBlackHoles(frag_px);

    // ---- Black holes and warp bubbles bend the light ----
    vec2 src_px = frag_px;
    vec3 fall_tint = lensFall(frag_px, src_px);
    if (fall_tint.r < 0.0)
    {
        FragColor = vec4(addFallFlash(vec3(0.0), frag_px), 1.0);
        return;
    }
    float distortion_strength;
    vec2 fringe_direction;
    float fringe;
    if (lensBlackHoles(frag_px, src_px, distortion_strength, fringe_direction,
        fringe))
    {
        FragColor = vec4(addBlackHoleLasers(kerrAccretion(frag_px), frag_px),
            1.0);
        return;
    }
    float bubble_fringe;
    vec2 bubble_direction;
    src_px = warpBubbleLens(src_px, frag_px, bubble_fringe, bubble_direction);
    if (bubble_fringe > fringe)
    {
        fringe = bubble_fringe;
        fringe_direction = bubble_direction;
    }
    // ---- Wormholes of the track ----
    float mouth_shade;
    src_px = lensTrackMouths(src_px, fringe, fringe_direction, mouth_shade);

    vec2 uv = src_px / u_screen;
    vec4 col = texture(tex, uv);
    if (fringe > 0.01)
    {
        vec2 shift = fringe_direction * fringe;
        col.r = texture(tex, clamp((src_px + shift) / u_screen, 0.0, 1.0)).r;
        col.b = texture(tex, clamp((src_px - shift) / u_screen, 0.0, 1.0)).b;
    }
    // Darken the distorted region near the black hole
    if (distortion_strength > 0.01)
        col.rgb *= 1.0 - distortion_strength * 0.4;

    // ---- Wormhole: Interstellar-style gravitational lensing mouth ----
    //
    // u_wormhole.xyz = world-space mouth centre.
    // u_wormhole.w   = world-space mouth radius (>0 iff active).
    //
    // The mouth is not drawn as coloured geometry. It is made from warped
    // scene samples only, so the visible result reads as folded space rather
    // than a blue or white object. Outside the silhouette we apply the same
    // inverse-square Schwarzschild deflection used by the black hole so
    // stars and scenery smear into arcs around the rim.
    if (u_wormhole.w > 0.01)
    {
        vec4 wh_clip = u_projection_view_matrix * vec4(u_wormhole.xyz, 1.0);
        if (wh_clip.w > 0.001 && wh_clip.z > 0.0)
        {
            // Project the mouth centre to pixel coordinates.
            vec2 wh_ndc    = wh_clip.xy / wh_clip.w;
            vec2 wh_screen = (wh_ndc * 0.5 + 0.5) * u_screen;

            float wh_depth01 = wh_clip.z / wh_clip.w * 0.5 + 0.5;

            // Project a point offset along camera-right by the world radius
            // so we get the actual on-screen silhouette radius in pixels
            // (robust to FOV, distance, and aspect).
            vec3 cam_right = vec3(u_view_matrix[0][0],
                                  u_view_matrix[1][0],
                                  u_view_matrix[2][0]);
            vec4 rim_clip = u_projection_view_matrix
                          * vec4(u_wormhole.xyz + cam_right * u_wormhole.w, 1.0);
            vec2 rim_ndc    = rim_clip.xy / max(rim_clip.w, 0.001);
            vec2 rim_screen = (rim_ndc * 0.5 + 0.5) * u_screen;
            float R_S = max(length(rim_screen - wh_screen), 8.0); // silhouette radius (px)

            vec2  delta = gl_FragCoord.xy - wh_screen;
            float r     = length(delta);
            float R_LENS_OUTER = R_S * 4.0;

            if (r > 0.1 && r < R_LENS_OUTER)
            {
                // Per-pixel occlusion: skip lensing where scene is in front of the wormhole.
                float this_depth = texture(dtex, gl_FragCoord.xy / u_screen).x;
                if (this_depth < wh_depth01 - 0.02) { /* occluded */ }
                else
                {

                vec2  dir  = delta / max(r, 0.001);
                // Gentle static swirl — rotate the sample direction slightly
                // so light appears to flow around the mouth (frame-dragging
                // style). No time uniform available in this pass, so we
                // keep it position-independent.
                float swirl = 0.18 * exp(-pow((r - R_S) / (R_S * 1.2), 2.0));
                float cs = cos(swirl), sn = sin(swirl);
                vec2 swirl_dir = vec2(cs * dir.x - sn * dir.y,
                                      sn * dir.x + cs * dir.y);

                if (r < R_S)
                {
                    // --- Inside the mouth silhouette ---
                    // The RTT of the far end is already composited here via
                    // the rendered sphere mesh. Apply a stereographic-ish
                    // radial compression: rho = sin(0.5*pi*rho_norm).
                    // That pushes peripheral pixels toward the rim and gives
                    // the "porthole into another universe" fisheye, while
                    // leaving the centre near-linear.
                    float rn        = r / R_S;              // 0..1
                    float rn_fisheye = sin(rn * 1.5707963) * 0.98;
                    vec2  inside_pos = reduceLens(
                        wh_screen + swirl_dir * (rn_fisheye * R_S), frag_px);
                    vec2  inside_uv  = clamp(inside_pos / u_screen,
                                             vec2(0.0), vec2(1.0));

                    // Chromatic aberration: sample R/G/B at slightly offset
                    // radii so the rim picks up a wavelength-dependent smear.
                    float ca = 0.012 * (rn * rn);
                    vec2 uv_r = clamp(reduceLens(wh_screen + swirl_dir * (rn_fisheye * R_S * (1.0 + ca)), frag_px) / u_screen, vec2(0.0), vec2(1.0));
                    vec2 uv_b = clamp(reduceLens(wh_screen + swirl_dir * (rn_fisheye * R_S * (1.0 - ca)), frag_px) / u_screen, vec2(0.0), vec2(1.0));
                    vec3 portal_col = vec3(
                        texture(tex, uv_r).r,
                        texture(tex, inside_uv).g,
                        texture(tex, uv_b).b);
                    if (getLensShare() < 1.0)
                        portal_col = mix(col.rgb, portal_col, getLensShare());

                    // Rim darkening — the further out, the more light has to
                    // climb out of the throat. Boosts the Einstein ring pop.
                    float rim_darken = mix(1.0, 0.65, smoothstep(0.55, 1.0, rn));
                    col.rgb = portal_col * rim_darken;
                }
                else
                {
                    // --- Outside the mouth: gravitational lensing of scene ---
                    // Schwarzschild small-angle deflection: the apparent
                    // position of a background pixel is its source position
                    // plus R_E^2 / r along the radial outward direction.
                    // Equivalently, sampling the scene at (r - R_E^2/r) in
                    // the direction from the mouth centre gives the lensed
                    // view. We clamp so rays that would pass through the
                    // throat land on the rim instead of black.
                    float R_E  = R_S * 1.05;                // Einstein ring ~at silhouette
                    float r_src = r - (R_E * R_E) / r;
                    r_src = max(r_src, R_S * 0.02);

                    // Chromatic aberration increasing toward the rim.
                    float ring_dist = abs(r - R_S) / R_S;
                    float ca_out    = 2.0 / max(ring_dist + 0.15, 0.15) *
                                      LENS_STRENGTH;
                    vec2  base_pos  = reduceLens(wh_screen + swirl_dir * r_src,
                                                 frag_px);
                    vec2  lens_uv   = clamp(base_pos / u_screen,
                                            vec2(0.0), vec2(1.0));
                    vec2  uv_r      = clamp((base_pos + dir * ca_out) / u_screen,
                                            vec2(0.0), vec2(1.0));
                    vec2  uv_b      = clamp((base_pos - dir * ca_out) / u_screen,
                                            vec2(0.0), vec2(1.0));
                    vec3 lens_col = vec3(
                        texture(tex, uv_r).r,
                        texture(tex, lens_uv).g,
                        texture(tex, uv_b).b);

                    // Fade back to the direct scene at the outer working
                    // radius so the effect has a graceful edge.
                    float ring_blend = getLensShare() *
                        (1.0 - smoothstep(R_S * 1.0, R_LENS_OUTER, r));
                    col.rgb = mix(col.rgb, lens_col, ring_blend);
                }

                // --- Einstein ring ---
                // Peak brightness exactly at the silhouette, with a soft
                // Gaussian on each side. Slight cyan-to-white gradient to
                // reuse the already warped scene colour instead of adding
                // blue/white glow, so the rim remains made of the scene sample.
                float ring_sigma = R_S * 0.12;
                float ring_n     = (r - R_S) / ring_sigma;
                float ring       = exp(-ring_n * ring_n);
                // Subtle azimuthal modulation so the ring isn't perfectly
                // uniform (mimics the non-uniform energy density of the
                // Interstellar renders).
                float theta  = atan(dir.y, dir.x);
                float mod_az = 0.85 + 0.15 * cos(theta * 2.0);
                float rim_boost = ring * mod_az * 0.45;
                col.rgb = mix(col.rgb, col.rgb * 1.35, rim_boost);
                } // end per-pixel occlusion else
            }
        }
    }
    // -----------------------------------------------------------------

    vec3 result = shiftScene(gradeColor(filmicToneMap(col.rgb)), uv);
    result *= mouth_shade;
    result *= fall_tint;
    result += kerrAccretion(frag_px);
    result = addBlackHoleLasers(result, frag_px);
    result = shadeGravWave(result, frag_px);
    result = addFallFlash(result, frag_px);

    result *= mix(1.0, getVignette(frag_px / u_screen), vignette_weight);

    FragColor = vec4(result, col.a);
}
