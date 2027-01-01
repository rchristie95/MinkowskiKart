// Black holes with their accretion disks and lasers, warp bubbles, and the wave of
// time dilation, for displace_color.frag (Vulkan) and tonemap.frag (OpenGL).
// They have to provide u_camera, u_depth, u_gbuffer_normal, sceneLuma, viewPosAt,
// sampleScene, DecodeNormal, relativity_visual.vert and slow_light.frag. Colours
// are the ones after the tone mapping. LENS_REDUCTION is 0 for the real strength of
// all distortions, and 1 for none. The shadows, disks and rings always stay, because
// they show where the danger is.

#define LENS_STRENGTH (1.0 - LENS_REDUCTION)

// Moves the source of light that is bent towards the pixel where it is seen
vec2 reduceLens(vec2 source, vec2 px)
{
    return mix(source, px, LENS_REDUCTION);
}

// Some lenses show the scene without the other screen effects. If they hardly bend
// it anymore, the normal picture is used instead.
float getLensShare()
{
    return min(1.0, 4.0 * LENS_STRENGTH);
}

// ---- Black hole accretion ----
// The spin of each black hole is in m_black_hole_spins. Without spin it is a
// Schwarzschild black hole: its shadow is round, its glow is the same on both
// sides, and nothing is dragged around it. With spin it is a Kerr black hole.
// Visuals for the thrown black hole powerup: an inclined accretion disk
// (the iconic Interstellar look) built in a screen-space frame aligned to
// the disk's real orientation, with a gravitationally lensed top arc,
// relativistic Doppler beaming and a thin photon ring. The gameplay
// position/radius are untouched; everything here is additive on top of the
// existing screen-space lensing.
//
// Cheap value noise + fbm for the procedural accretion plasma.
float bhHash(vec2 p)
{
    return fract(sin(dot(p, vec2(41.31, 289.17))) * 43758.5453);
}
float bhNoise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(bhHash(i), bhHash(i + vec2(1.0, 0.0)), f.x),
               mix(bhHash(i + vec2(0.0, 1.0)), bhHash(i + vec2(1.0, 1.0)),
               f.x), f.y);
}
float bhFbm(vec2 p)
{
    float v = 0.0, amp = 0.5;
    for (int i = 0; i < 4; i++)
    {
        v += amp * bhNoise(p);
        p *= 2.02;
        amp *= 0.5;
    }
    return v;
}

// bhBlackbody(): cheap blackbody-locus colour from a normalised temperature
// t01 in [0,1]. 0 = cool deep-red outer rim, ~0.6 = orange/white-hot,
// 1 = blue-white inner edge. Brighter than 1.0 in the hot range so the inner
// disk blooms on the tonemapped target. Piecewise fit avoids the cost of a
// full Planck integral while keeping the physical hot->cool hue ordering.
vec3 bhBlackbody(float t01)
{
    t01 = clamp(t01, 0.0, 1.0);
    vec3 c0 = vec3(0.75, 0.10, 0.02);   // coolest rim (deep red)
    vec3 c1 = vec3(1.20, 0.45, 0.10);   // orange
    vec3 c2 = vec3(1.35, 1.18, 0.88);   // white-hot
    vec3 c3 = vec3(1.05, 1.20, 1.55);   // blue-white inner edge
    if (t01 < 0.40)
        return mix(c0, c1, t01 / 0.40);
    if (t01 < 0.75)
        return mix(c1, c2, (t01 - 0.40) / 0.35);
    return mix(c2, c3, (t01 - 0.75) / 0.25);
}

// diskSample(): brightness/colour of the equatorial disk annulus sampled in
// the disk's local screen frame. a = along the disk (major axis), b =
// across it (minor axis, already un-squashed by the inclination). doppler
// is +1 on the approaching (boosted) side, -1 on the receding side.
//
// Physical model (thin relativistic accretion disk, evaluated analytically so
// it runs in the post-process budget — no per-pixel geodesic march):
//  - Shakura-Sunyaev effective temperature  T(r) ~ r^-3/4 (1-sqrt(r_in/r))^1/4
//    mapped through bhBlackbody() for the hue (hot blue-white in, red rim).
//  - Keplerian orbital speed beta(r) ~ r^-1/2, capped for stability.
//  - Relativistic Doppler factor D = 1/(gamma(1 - beta*cos_los)) plus a
//    gravitational redshift g = sqrt(1 - r_s/r); the combined shift blue/red
//    shifts the temperature and drives bolometric beaming I_obs ~ shift^4
//    (the "headlight effect" — approaching side bright/blue, receding dim/red).
// The churning plasma is procedural: domain-warped fbm scrolled by the same
// Keplerian flow (Omega ~ r^-3/2) so inner annuli visibly shear faster.
// spin is from 0 to 1, and doppler is already multiplied with it. phase is the time
// multiplied with the spin and its direction.
vec3 diskSample(float a, float b, float doppler, float spin, float phase,
                out float bright)
{
    // Inner edge (~ISCO) in R_E units: orbits with the spin are stable closer to
    // the horizon
    float DISK_IN = mix(1.75, 1.3, spin);
    const float DISK_OUT = 3.6;   // nominal outer radius
    float rho = sqrt(a * a + b * b);
    bright = 0.0;
    // Wide guard: the outer envelope is a long exponential tail, so cut off
    // only far out where it has already faded to nothing (no hard ring).
    if (rho < DISK_IN * 0.6 || rho > DISK_OUT * 2.4)
        return vec3(0.0);
    float t = u_camera.m_postfx_flags2.w;
    float phi = atan(b, a);

    // Procedural plasma scrolled by the Keplerian angular rate Omega ~ r^-3/2
    // (so v ~ r^-1/2). Same handedness so it never reverses; low-frequency so
    // it boils smoothly instead of strobing. Slow inward drift on top.
    float r_phys  = max(rho, DISK_IN);
    float omega   = 1.6 * pow(r_phys / DISK_IN, -1.5);
    float u = phi + phase * omega;           // along-orbit coordinate
    float v = rho * 0.8 - t * 0.16;          // slow inward drift
    // Sample the noise on a slowly orbiting ring (seamless around the disk).
    vec2 tc = vec2(cos(u), sin(u)) * (1.2 + rho * 0.5) + vec2(0.0, v);
    float warp = bhFbm(tc * 1.1);
    float turb = bhFbm(tc * 2.0 + warp * 1.0);
    // Keep a base level so the brightness modulation never drops to zero
    // (which read as flicker); the noise rides on top.
    turb = mix(0.55, turb, 0.8);

    // Radial envelope: soft turbulent inner ramp, then a long exponential
    // outer tail so the disk fades out smoothly with no fixed-size hard
    // boundary.
    float inner = smoothstep(DISK_IN * 0.6, DISK_IN * 1.08, rho + turb * 0.45);
    float outer = exp(-pow(max(rho - DISK_IN, 0.0) / (DISK_OUT - DISK_IN),
                  1.25) * 1.35);
    float env = inner * outer;
    // Strong plasma but with a solid base so it doesn't flicker dark.
    float prof = env * (0.7 + 1.0 * turb);

    // --- Relativistic shading ---------------------------------------------
    // Shakura-Sunyaev effective temperature, remapped to a 0..1 ramp.
    float t_ss   = pow(r_phys / DISK_IN, -0.75) *
                   pow(max(1.0 - sqrt(DISK_IN / r_phys), 0.0), 0.25);
    float temp01 = clamp(t_ss * 1.35, 0.0, 1.0);

    // Keplerian orbital speed (fraction of c), capped for numerical stability.
    float beta   = clamp(0.55 * sqrt(DISK_IN / r_phys), 0.0, 0.85);
    float gamma  = 1.0 / sqrt(max(1.0 - beta * beta, 1e-3));
    // Relativistic Doppler factor along the projected line of sight, and the
    // gravitational redshift climbing out of the well near the inner edge.
    float D      = 1.0 / (gamma * (1.0 - beta * doppler));
    float g_grav = sqrt(max(1.0 - DISK_IN / (r_phys + DISK_IN * 0.5), 0.05));
    float shift  = D * g_grav;               // >1 boosted/blue, <1 dim/red

    // Blue/red-shift the temperature, then colour it on the blackbody locus.
    float temp_obs = clamp(temp01 * (0.6 + 0.4 * shift), 0.0, 1.0);
    vec3  col = bhBlackbody(temp_obs);
    // Hotter cores in the bright turbulent knots.
    col = mix(col, vec3(1.4, 1.34, 1.25), clamp((turb - 0.6) * 1.5, 0.0, 0.6));

    // Bolometric beaming (headlight effect), with a dim floor so the receding
    // side still reads all the way round rather than vanishing.
    float beam = clamp(pow(shift, 4.0), 0.3, 4.0);
    bright = max(prof, 0.0) * beam;
    return col;
}

struct BlackHoleProjection
{
    bool valid;
    vec3 apparent_pos;
    vec2 screen;
    vec2 ndc;
    float radius_px;
    float view_z;
    vec2 minor_axis;
    vec2 major_axis;
    vec2 bright_dir;    // to the right, seen along the road
    float inclination;
    float spin;         // -1 to 1
    float phase;        // of the disk
    vec3 catch_up;      // upwards if karts are at the horizon, otherwise 0
};

// Built once per output fragment in main and reused by the lens, emission,
// flare and trail paths.  Besides guaranteeing identical coordinates, this
// avoids repeating the observer transform for every one of the trail taps.
BlackHoleProjection g_black_hole_projection[4];
float g_black_hole_visibility[4];

bool bhFinite(vec2 v)
{
    return !any(isnan(v)) && !any(isinf(v));
}

bool projectBlackHolePoint(vec3 world_pos, out vec3 apparent_pos,
                           out vec4 clip, out vec2 screen)
{
    // Black-hole post effects use a stable observer-frame anchor.  Deliberately
    // omit projectile-velocity retardation: fired black holes can transiently
    // exceed the configurable c_light, whereas observer aberration is smooth
    // over the complete options-menu beta range.
    apparent_pos = applyRelativisticVisualPosition(
        vec4(world_pos, 1.0), vec3(0.0), 1.0).xyz;
    clip = u_camera.m_projection_view_matrix * vec4(apparent_pos, 1.0);
    if (clip.w <= 0.001 || clip.z <= 0.0 || any(isnan(clip)) || any(isinf(clip)))
        return false;

    vec2 ndc = clip.xy / clip.w;
    screen = u_camera.m_viewport.xy +
        (ndc * 0.5 + 0.5) * u_camera.m_viewport.zw;
    return bhFinite(screen);
}

BlackHoleProjection projectBlackHole(int index)
{
    BlackHoleProjection bh;
    bh.valid = false;
    bh.apparent_pos = vec3(0.0);
    bh.screen = vec2(0.0);
    bh.ndc = vec2(0.0);
    bh.radius_px = 2.0;
    bh.view_z = 0.0;
    bh.minor_axis = vec2(0.0, 1.0);
    bh.major_axis = vec2(-1.0, 0.0);
    bh.bright_dir = vec2(1.0, 0.0);
    bh.inclination = 0.42;
    bh.spin = clamp(u_camera.m_black_hole_spins[index].x, -1.0, 1.0);
    bh.phase = u_camera.m_black_hole_spins[index].y;
    bh.catch_up = vec3(0.0);
    vec2 catch_up = u_camera.m_black_hole_spins[index].zw;
    if (catch_up.x > 0.5)
    {
        // See SP::getBlackHoleSpins
        catch_up.x -= 2.0;
        vec3 n = vec3(catch_up.x, 1.0 - abs(catch_up.x) - abs(catch_up.y),
            catch_up.y);
        float below = max(-n.y, 0.0);
        n.x += n.x < 0.0 ? below : -below;
        n.z += n.z < 0.0 ? below : -below;
        bh.catch_up = normalize(n);
    }

    float radius = u_camera.m_black_holes[index].w;
    if (radius <= 0.001)
        return bh;

    vec3 raw_pos = u_camera.m_black_holes[index].xyz;

    // The black-hole post effect follows the active camera hemisphere.  A
    // physically rearward hole must not be aberrated into the forward view by
    // this screen-space approximation; when rear view is selected the camera
    // turns around, this depth becomes positive, and the same hole is visible
    // normally.  Keep the centre a small fraction of its radius ahead of the
    // camera plane so a crossing sphere cannot generate an enormous fallback
    // projection for one frame.
    float raw_view_z = (u_camera.m_view_matrix * vec4(raw_pos, 1.0)).z;
    if (raw_view_z <= max(0.05, radius * 0.25))
        return bh;

    vec4 center_clip;
    if (!projectBlackHolePoint(raw_pos, bh.apparent_pos, center_clip, bh.screen))
        return bh;

    bh.ndc = center_clip.xy / center_clip.w;
    vec4 center_view = u_camera.m_view_matrix * vec4(bh.apparent_pos, 1.0);
    bh.view_z = center_view.z;

    vec3 cam_right = vec3(u_camera.m_view_matrix[0][0],
                          u_camera.m_view_matrix[1][0],
                          u_camera.m_view_matrix[2][0]);
    vec3 rim_pos;
    vec4 rim_clip;
    vec2 rim_screen;
    bool rim_valid = projectBlackHolePoint(raw_pos + cam_right * radius,
        rim_pos, rim_clip, rim_screen);
    float projected_radius = 0.0;
    if (rim_valid)
        projected_radius = length(rim_screen - bh.screen);

    // Near the camera plane the transformed rim can cross behind the camera
    // even though the centre is visible.  A camera-space offset gives a finite
    // perspective fallback and keeps the effect alive rather than producing a
    // NaN, a one-frame flash, or a disappearing ring.
    if (!rim_valid || isnan(projected_radius) || isinf(projected_radius) ||
        projected_radius < 0.001)
    {
        vec4 fallback_clip = u_camera.m_projection_matrix *
            (center_view + vec4(radius, 0.0, 0.0, 0.0));
        if (fallback_clip.w > 0.001 && !any(isnan(fallback_clip)) &&
            !any(isinf(fallback_clip)))
        {
            vec2 fallback_screen = u_camera.m_viewport.xy +
                (fallback_clip.xy / fallback_clip.w * 0.5 + 0.5) *
                u_camera.m_viewport.zw;
            projected_radius = length(fallback_screen - bh.screen);
        }
    }
    float radius_limit = 2.0 * max(u_camera.m_viewport.z,
                                   u_camera.m_viewport.w);
    bh.radius_px = clamp(projected_radius, 2.0, radius_limit);

    vec3 up_pos;
    vec4 up_clip;
    vec2 up_screen;
    if (projectBlackHolePoint(raw_pos + vec3(0.0, radius, 0.0),
        up_pos, up_clip, up_screen))
    {
        vec2 minor = up_screen - bh.screen;
        if (dot(minor, minor) > 1e-8)
            bh.minor_axis = normalize(minor);
    }
    bh.major_axis = vec2(-bh.minor_axis.y, bh.minor_axis.x);

    vec3 cam_pos = u_camera.m_inverse_view_matrix[3].xyz;
    vec3 to_bh = bh.apparent_pos - cam_pos;
    float to_bh_len2 = dot(to_bh, to_bh);
    if (to_bh_len2 > 1e-8)
        to_bh *= inversesqrt(to_bh_len2);
    else
        to_bh = vec3(0.0, 0.0, 1.0);
    bh.inclination = clamp(abs(to_bh.y), 0.42, 0.85);

    vec3 bright_world = cross(vec3(0.0, 1.0, 0.0), to_bh);
    if (dot(bright_world, bright_world) > 1e-8)
    {
        bright_world = normalize(bright_world);
        vec3 bright_pos;
        vec4 bright_clip;
        vec2 bright_screen;
        if (projectBlackHolePoint(raw_pos + bright_world * radius,
            bright_pos, bright_clip, bright_screen))
        {
            vec2 bright_delta = bright_screen - bh.screen;
            if (dot(bright_delta, bright_delta) > 1e-8)
                bh.bright_dir = normalize(bright_delta);
        }
    }
    // The angle in the disk increases from the right to the top, no matter where
    // the origin of the screen is
    if (dot(bh.major_axis, bh.bright_dir) < 0.0)
        bh.major_axis = -bh.major_axis;

    bh.valid = true;
    return bh;
}

// Changes an offset from the centre so that the edge of the shadow is at the length
// R_E. Light that moves along with a Kerr black hole gets closer to it without
// falling in, so the shadow is flat on the side that approaches and is shifted to the
// other side. Without spin it is round.
vec2 roundShadow(vec2 d, BlackHoleProjection bh)
{
    float x = dot(d, bh.bright_dir);
    float k = x * bh.spin > 0.0 ? 1.0 / (1.0 - 0.42 * abs(bh.spin)) :
                                  1.0 / (1.0 + 0.10 * abs(bh.spin));
    return d + bh.bright_dir * (x * (k - 1.0));
}

// Keep the stable shared black-hole projection, but let genuinely nearer
// geometry cover the post effect.  The G-buffer normal is the rasterized
// surface normal, so this classification does not amplify depth discontinuity
// noise like reconstructing a normal from neighbouring depth texels did.
// Upward-facing track/terrain remains part of the background being lensed;
// upright foreground geometry (karts, walls and props) occludes it.
float blackHoleSurfaceVisibility(vec2 px, BlackHoleProjection bh,
                                 float world_radius)
{
    vec2 sample_px = clamp(px, u_camera.m_viewport.xy,
        u_camera.m_viewport.xy + u_camera.m_viewport.zw - vec2(1.0));
    vec2 uv = sample_px / u_camera.m_screensize;
    float depth = texture(u_depth, uv).x;
    if (depth >= 1.0)
        return 1.0;

    vec3 surface_pos = viewPosAt(sample_px);
    if (dot(bh.catch_up, bh.catch_up) > 0.5)
    {
        // Karts are seen in front of the shadow, frozen at the horizon. Everything
        // else that is so close to it is the road below.
        vec3 offset = (u_camera.m_inverse_view_matrix *
            vec4(surface_pos, 1.0)).xyz - bh.apparent_pos;
        if (length(offset) < 1.7 * world_radius &&
            dot(offset, bh.catch_up) > -0.8 * world_radius)
            return 0.0;
    }
    if (surface_pos.z >= bh.view_z - world_radius * 10.0)
        return 1.0;

    vec3 world_normal = DecodeNormal(texture(u_gbuffer_normal, uv).xy);
    float upward = max(world_normal.y, 0.0);
    return smoothstep(0.25, 0.55, upward);
}

// bhEmissionAt(): raw additive emission (disk + lensed arcs + photon ring)
// of every active black hole, evaluated at an arbitrary screen pixel. Kept
// separate from the compression/flare so the motion-trail can resample it
// along the hole's screen-space velocity.
vec3 bhEmissionAt(vec2 px)
{
    vec3 emission = vec3(0.0);
    vec2 vp_wh = u_camera.m_viewport.zw;
    for (int i = 0; i < 4; i++)
    {
        BlackHoleProjection bh = g_black_hole_projection[i];
        if (!bh.valid)
            continue;
        float foreground_visibility = g_black_hole_visibility[i];
        if (foreground_visibility <= 0.001)
            continue;
        vec2 bh_screen = bh.screen;
        float R_E = bh.radius_px;

        vec2 d = px - bh_screen;
        float rr = length(d) / R_E;
        // Reach past the disk's long outer tail (see diskSample) so it isn't
        // clipped to a hard circle.
        if (rr > 9.0)
            continue;
        // Fade the disk when the hole is almost on top of the camera: the
        // shadow then fills the screen and the pure lensing should take
        // over (otherwise the disk math degenerates into a bright ring).
        float close_fade = 1.0 - smoothstep(0.32, 0.5, R_E / vp_wh.y);
        if (close_fade <= 0.0)
            continue;

        // Disk orientation on screen: project the disk's world normal
        // (equatorial plane -> world up) to get the minor (across) axis.
        vec2 minor = bh.minor_axis;
        vec2 major = bh.major_axis;

        // Inclination: 0 edge-on, 1 face-on. Clamped so the disk always
        // reads as a clear ellipse (never a degenerate edge-on line).
        float incl = bh.inclination;

        // Local disk coordinates (un-squash the across axis by inclination).
        float a = dot(d, major) / R_E;
        float b = dot(d, minor) / R_E;
        // The disk orbits with the spin about world up, so the approaching
        // (Doppler-boosted) side is a stable world direction projected to
        // screen - it tracks smoothly as the camera moves instead of flipping.
        float doppler = dot(d / max(length(d), 1e-3), bh.bright_dir) * bh.spin;
        // For everything that follows the edge of the shadow
        rr = length(roundShadow(d, bh)) / R_E;
        float dwarm = clamp(doppler * 0.5 + 0.5, 0.0, 1.0);

        vec3 bh_em = vec3(0.0);

        // Primary (direct) disk image: the inclined annulus ellipse.
        float bd;
        vec3 dcol = diskSample(a, b / incl, doppler, abs(bh.spin), bh.phase,
                               bd);
        bh_em += dcol * bd;

        // Lensed arcs: the far side of the disk is bent up and over the top
        // of the shadow, the near underside under the bottom. Warm bands
        // hugging the shadow edge along the minor (vertical) axis.
        float vert = b / max(rr, 1e-3);            // +1 top, -1 bottom
        float arc_band = exp(-pow((rr - 1.22) * 3.0, 2.0));
        float top_arc = arc_band * smoothstep(0.0, 0.55, vert) * 1.35;
        float bot_arc = arc_band * smoothstep(0.1, 0.7, -vert) * 0.8;
        vec3 arc_warm = mix(vec3(1.15, 0.55, 0.18), vec3(1.4, 1.3, 1.15),
            dwarm);
        bh_em += arc_warm * (top_arc + bot_arc) * mix(0.6, 1.7, dwarm);

        // Photon ring / Einstein ring: thin bright circle at the shadow edge,
        // Doppler-tinted. Widened, boosted and azimuthally modulated (same
        // 0.85 + 0.15*cos(2*theta) profile as the wormhole) so the rim reads
        // as a luminous lensed ring rather than a flat hoop.
        float theta_r = atan(d.y, d.x);
        float mod_az  = 0.85 + 0.15 * cos(theta_r * 2.0);
        float ring = exp(-pow((rr - 1.04) * 9.0, 2.0));
        vec3 ring_col = mix(vec3(1.1, 0.8, 0.5), vec3(1.45, 1.35, 1.15), dwarm);
        bh_em += ring_col * ring * mod_az * mix(0.8, 2.1, dwarm);

        emission += bh_em * close_fade * foreground_visibility;
    }
    return emission;
}

// Screen-space velocity of the black hole nearest to px, from camera
// reprojection (previous projection*view). Drives the disk's ghost trail:
// as the kart sweeps the hole across the screen the luminous disk smears
// behind its motion.
vec2 bhScreenVelocity(vec2 px, out float trail_radius)
{
    vec2 vp_xy = u_camera.m_viewport.xy;
    vec2 vp_wh = u_camera.m_viewport.zw;
    float best = 1e9;
    vec2 vel = vec2(0.0);
    trail_radius = 0.0;
    for (int i = 0; i < 4; i++)
    {
        BlackHoleProjection bh = g_black_hole_projection[i];
        if (!bh.valid)
            continue;
        if (g_black_hole_visibility[i] <= 0.001)
            continue;
        vec2 cur = bh.screen;
        vec4 prev_clip = u_camera.m_previous_pv_matrix *
            vec4(bh.apparent_pos, 1.0);
        if (prev_clip.w <= 0.001 || prev_clip.z <= 0.0 ||
            any(isnan(prev_clip)) || any(isinf(prev_clip)))
            continue;
        vec2 prev = vp_xy +
            (prev_clip.xy / prev_clip.w * 0.5 + 0.5) * vp_wh;
        if (!bhFinite(prev))
            continue;
        float dsc = length(px - cur) / bh.radius_px;
        if (dsc < best)
        {
            best = dsc;
            vel = cur - prev;
            trail_radius = bh.radius_px;
        }
    }
    return vel;
}

// Warm anamorphic lens flare emitted by the accretion disk, so the hole
// reads as a genuine light source. Ghost sprites stride along the line from
// the hole through the screen centre, tinted by the disk and faded by depth
// occlusion; strength shares the lens-flare settings knob.
vec3 bhLensFlare(vec2 px)
{
    float knob = u_camera.m_postfx_flags2.z;
    if (knob <= 0.001)
        return vec3(0.0);
    vec2 vp_xy = u_camera.m_viewport.xy;
    vec2 vp_wh = u_camera.m_viewport.zw;
    vec2 center = vp_xy + vp_wh * 0.5;
    vec3 flare = vec3(0.0);

    for (int i = 0; i < 4; i++)
    {
        BlackHoleProjection bh = g_black_hole_projection[i];
        if (!bh.valid)
            continue;
        float foreground_visibility = g_black_hole_visibility[i];
        if (foreground_visibility <= 0.001)
            continue;
        vec2 bh_ndc = bh.ndc;
        if (abs(bh_ndc.x) > 1.2 || abs(bh_ndc.y) > 1.2)
            continue;
        vec2 bh_screen = bh.screen;

        // Fade the flare out as the hole fills the screen (the disk fades
        // too at point-blank range) and as it nears the screen edge.
        float R_E = bh.radius_px;
        float close_fade = 1.0 - smoothstep(0.30, 0.5, R_E / vp_wh.y);
        float edge = (1.0 - smoothstep(0.9, 1.2, abs(bh_ndc.x))) *
            (1.0 - smoothstep(0.9, 1.2, abs(bh_ndc.y)));
        float vis = close_fade * edge * foreground_visibility;
        if (vis <= 0.0)
            continue;

        vec2 axis = center - bh_screen;
        vec3 warm = vec3(1.25, 0.7, 0.3);
        vec3 f = vec3(0.0);
        // A few ghosts mirrored along the flare axis.
        const vec4 G[4] = vec4[](
            vec4(0.30, 0.05, 0.18, 0.0),
            vec4(0.62, 0.028, 0.14, 0.6),
            vec4(1.15, 0.07, 0.10, 0.2),
            vec4(1.55, 0.04, 0.07, 0.8));
        for (int g = 0; g < 4; g++)
        {
            vec2 gp = bh_screen + axis * G[g].x;
            float sz = G[g].y * vp_wh.y;
            float d = length(px - gp) / sz;
            float shape = exp(-d * d * 1.8);
            vec3 gc = mix(warm, warm.bgr, G[g].w);
            f += gc * (shape * G[g].z);
        }
        // Soft halo right at the hole + faint anamorphic streak.
        float hd = length(px - bh_screen);
        f += warm * exp(-pow(hd / (0.045 * vp_wh.y), 2.0)) * 0.10;
        vec2 dp = px - bh_screen;
        float streak = exp(-pow(dp.y / (0.004 * vp_wh.y), 2.0)) *
            exp(-pow(dp.x / (0.16 * vp_wh.x), 2.0));
        f += vec3(1.3, 1.0, 0.7) * streak * 0.14;

        flare += f * vis;
    }
    return flare * knob;
}

vec3 kerrAccretion(vec2 px)
{
    // Ghost trail: smear the disk emission along the hole's screen velocity
    // (a crisp head plus a decaying after-image), so a moving hole drags a
    // luminous tail instead of looking stapled in place.
    vec3 em = bhEmissionAt(px);
    float trail_radius;
    vec2 vel = bhScreenVelocity(px, trail_radius);
    if (dot(vel, vel) > 0.25)
    {
        const int N = 5;
        const float TRAIL = 4.0;   // frames of smear
        float trail_length = length(vel) * TRAIL;
        if (trail_length > trail_radius && trail_length > 1e-4)
            vel *= trail_radius / trail_length;
        for (int k = 1; k <= N; k++)
        {
            float t = float(k) / float(N);
            em += bhEmissionAt(px + vel * (t * TRAIL)) * (0.3 * (1.0 - t));
        }
    }

    // The disk is a light source: emit a warm lens flare.
    em += bhLensFlare(px);

    // Compress so the additive plasma keeps detail on this tonemapped
    // input instead of clipping to white.
    return em / (1.0 + sceneLuma(em) * 0.4);
}

// If a surface can be bent by a warp bubble at this depth. Things in front of
// the bubble are not affected, and neither is the kart of the camera, which
// bubbles pass so closely that it would be squashed.
float warpBubbleVisibility(vec2 px, float front, float bubble_z, vec3 own_kart)
{
    vec3 position = viewPosAt(px);
    if (distance(position, own_kart) < 1.4)
        return 0.0;
    return smoothstep(front, bubble_z, position.z);
}

// Light that passes the wall of a warp bubble is bent. The energy density that
// an Alcubierre bubble needs is negative, so unlike a black hole it bends light
// away from itself: scenery from further outside is seen next to the wall. Space
// inside is flat, so the kart and the wall itself are not distorted.
vec2 warpBubbleLens(vec2 px, vec2 frag_px, out float fringe, out vec2 direction)
{
    const float STRENGTH = 0.75;
    const float REACH = 2.8;
    fringe = 0.0;
    direction = vec2(0.0);
    vec2 source = px;
    vec3 own_kart = (u_camera.m_view_matrix *
        vec4(u_camera.m_compactification.yzw, 1.0)).xyz;
    for (int i = 0; i < 6; i++)
    {
        vec4 bubble = u_camera.m_warp_bubbles[i];
        if (bubble.z <= 0.0)
            break;
        vec2 delta = frag_px - bubble.xy;
        float r = length(delta) / bubble.z;
        if (r > REACH || r <= 1.0)
            continue;
        float radius = bubble.z * bubble.w * 2.0 /
            (u_camera.m_viewport.w * max(abs(u_camera.m_projection_matrix[1][1]),
            abs(u_camera.m_projection_matrix[1][0])));
        float front = bubble.w - radius * 1.5;
        float visibility = warpBubbleVisibility(frag_px, front, bubble.w,
            own_kart);
        float bend = STRENGTH * visibility / r * smoothstep(1.0, 1.35, r) *
            (1.0 - smoothstep(1.4, REACH, r));
        if (bend < 0.001)
            continue;
        vec2 outwards = delta / max(length(delta), 0.5);
        vec2 shift = clamp(source + outwards * bend * bubble.z,
            u_camera.m_viewport.xy, u_camera.m_viewport.xy +
            u_camera.m_viewport.zw - vec2(1.0)) - source;
        // Don't pull something in front of the bubble into the background, only
        // go to its edge
        float low = 0.0;
        float high = 1.0;
        for (int j = 0; j < 5; j++)
        {
            float middle = j == 0 ? 1.0 : (low + high) * 0.5;
            if (warpBubbleVisibility(source + shift * middle, front, bubble.w,
                own_kart) <= 0.0)
                high = middle;
            else
                low = middle;
            if (low == 1.0)
                break;
        }
        source += shift * (low * LENS_STRENGTH);
        float amount = low < 1.0 ? 0.0 :
            min(bend * bubble.z * 0.04, 2.5) * LENS_STRENGTH;
        if (amount > fringe)
        {
            fringe = amount;
            direction = outwards;
        }
    }
    return source;
}

// ---- Lasers that feed the black holes ----
// Colour of the blue laser light when its wavelength is longer by 1 / g.
vec3 redshiftedLaser(float g)
{
    float w = 450.0 / max(g, 0.05);
    vec3 c = mix(vec3(0.06, 0.20, 1.0), vec3(0.0, 0.85, 0.95),
        smoothstep(468.0, 495.0, w));
    c = mix(c, vec3(0.10, 1.0, 0.15), smoothstep(495.0, 530.0, w));
    c = mix(c, vec3(1.0, 0.80, 0.0), smoothstep(535.0, 580.0, w));
    c = mix(c, vec3(1.0, 0.12, 0.0), smoothstep(585.0, 630.0, w));
    // Then it is infrared
    return c * (1.0 - smoothstep(680.0, 850.0, w));
}

// Each beam goes straight into the black hole. It is drawn over the picture that
// the lens has made: in front of the hole nothing of it is bent around the
// shadow. Its light gets redder towards the horizon, where nothing is left.
vec3 addBlackHoleLasers(vec3 result, vec2 px)
{
    // Half width in the world, with its glow
    const float WIDTH = 0.04;
    const float NEAR = 0.1;
    // Two for each, from opposite sides of the ring
    for (int beam = 0; beam < 8; beam++)
    {
        int i = beam / 2;
        float brightness = u_camera.m_black_hole_lasers[i].w;
        float radius = u_camera.m_black_holes[i].w;
        if (brightness <= 0.0 || radius <= 0.001)
            continue;
        vec3 source = u_camera.m_black_hole_lasers[i].xyz;
        if (beam % 2 == 1)
            source = 2.0 * u_camera.m_black_holes[i].xyz - source;
        vec3 start = (u_camera.m_view_matrix * applyRelativisticVisualPosition(
            vec4(source, 1.0), vec3(0.0), 1.0)).xyz;
        vec3 end = (u_camera.m_view_matrix * applyRelativisticVisualPosition(
            vec4(u_camera.m_black_holes[i].xyz, 1.0), vec3(0.0), 1.0)).xyz;
        float len = length(end - start);
        // A fast camera sees all of this smaller, also the shadow
        radius *= len / max(
            distance(source, u_camera.m_black_holes[i].xyz), 0.001);
        if (len <= radius)
            continue;
        // Only the part in front of the camera
        float s0 = 0.0, s1 = 1.0 - radius / len;
        vec3 surface = mix(start, end, s1);
        if (max(start.z, surface.z) <= NEAR)
            continue;
        float cut = (NEAR - start.z) / (end.z - start.z);
        if (start.z < NEAR)
            s0 = cut;
        else if (surface.z < NEAR)
            s1 = cut;
        vec3 a = mix(start, end, s0), b = mix(start, end, s1);
        vec4 clip_a = u_camera.m_projection_matrix * vec4(a, 1.0);
        vec4 clip_b = u_camera.m_projection_matrix * vec4(b, 1.0);
        vec2 half_size = 0.5 * u_camera.m_viewport.zw;
        vec2 centre = u_camera.m_viewport.xy + half_size;
        vec2 pa = centre + clip_a.xy / clip_a.w * half_size;
        vec2 pb = centre + clip_b.xy / clip_b.w * half_size;
        vec2 along = pb - pa;
        float t = clamp(dot(px - pa, along) / max(dot(along, along), 1e-4),
            0.0, 1.0);
        float d = length(px - pa - along * t);
        // The same point in space
        float s = t * a.z / mix(b.z, a.z, t);
        vec3 p = mix(a, b, s);
        float width = max(2.5, WIDTH * abs(u_camera.m_projection_matrix[1][1]) *
            half_size.y / p.z);
        if (d > width || viewPosAt(px).z < p.z - 0.15)
            continue;
        float r = length(end - p);
        // sqrt(1 - radius / r) would be exact. The square keeps the beam blue
        // until it is near the horizon.
        float g = sqrt(max(0.0, 1.0 - radius * radius / (r * r)));
        float x = d / width;
        float core = exp(-x * x * 12.0);
        vec3 colour = redshiftedLaser(g);
        float strongest = max(colour.r, max(colour.g, colour.b));
        // It hides what is behind it: blue light on bright sand would be white
        float glow = 0.8 * pow(1.0 - x, 1.3);
        result *= 1.0 - max(glow, core) * strongest;
        result += brightness * mix(colour * glow,
            mix(colour, vec3(strongest), 0.35), core);
    }
    return result;
}

// Has to be called before the other functions for black holes.
void initBlackHoles(vec2 frag_px)
{
    for (int bh_i = 0; bh_i < 4; bh_i++)
    {
        g_black_hole_projection[bh_i] = projectBlackHole(bh_i);
        g_black_hole_visibility[bh_i] =
            g_black_hole_projection[bh_i].valid ?
            blackHoleSurfaceVisibility(frag_px,
                g_black_hole_projection[bh_i],
                u_camera.m_black_holes[bh_i].w) : 0.0;
    }
}

// Bends the light around all black holes: changes src_px, the pixel of the scene
// that is seen at frag_px. chroma_dir and chroma_amt are the direction and the
// size of the colour fringe. Returns true in the shadow.
bool lensBlackHoles(vec2 frag_px, inout vec2 src_px,
                    out float distortion_strength, out vec2 bh_chroma_dir,
                    out float bh_chroma_amt)
{
    vec2 vp_xy = u_camera.m_viewport.xy;
    vec2 vp_wh = u_camera.m_viewport.zw;
    bool in_event_horizon = false;
    distortion_strength = 0.0;
    bh_chroma_dir = vec2(0.0);
    bh_chroma_amt = 0.0;

    // ---- Gravitational lensing from the active black holes ----
    // u_black_holes[i].w = world-space sphere radius (0 = slot inactive).
    // Several black holes can be live at once; apply each in turn on the
    // already-warped source position so the lenses compose.
    for (int bh_i = 0; bh_i < 4; bh_i++)
    {
        if (in_event_horizon)
            break;
        BlackHoleProjection bh = g_black_hole_projection[bh_i];
        float foreground_visibility = g_black_hole_visibility[bh_i];
        if (bh.valid && foreground_visibility > 0.001)
        {
            vec2 bh_screen = bh.screen;
            float R_E = bh.radius_px;
            // Effective lensing reach, pushed well past the shadow so the
            // deflection is as dramatic as the wormhole's. The black shadow
            // itself stays at R_E (the ball); only the warp strengthens.
            // Tunable: raise for stronger bending (recompiles on launch).
            const float BH_LENS_STRENGTH = 2.10;
            float R_L = R_E * BH_LENS_STRENGTH;

            // The visible silhouette belongs to output space and must never
            // inherit a warp accumulated by an earlier lens.  Source space is
            // used only to compose the background lookup below.
            vec2 visible_delta = frag_px - bh_screen;
            float visible_r = length(visible_delta);
            float shadow_r = length(roundShadow(visible_delta, bh));

            // Outer bound scales with the boosted reach so the wider warp
            // isn't clipped; the deflection eases off gradually toward it.
            if (visible_r > 0.5 && visible_r < R_L * 6.0)
            {
                // The silhouette remains in output space.  A stable G-buffer
                // surface mask keeps nearer objects in front without letting
                // the road cut a horizontal seam through the lens.
                // Frame dragging (Kerr): the deflection direction is
                // swirled around the spin axis, strongest near the horizon.
                // Nothing is dragged without spin.
                float handedness = sign(bh.bright_dir.x * bh.minor_axis.y -
                                        bh.bright_dir.y * bh.minor_axis.x);
                float drag = min(0.9 * (R_L * R_L) /
                    (visible_r * visible_r), 0.9) * bh.spin * handedness;
                float cd = cos(drag), sd = sin(drag);
                vec2 visible_dragged = vec2(
                    cd * visible_delta.x - sd * visible_delta.y,
                    sd * visible_delta.x + cd * visible_delta.y);
                if (shadow_r < R_E && foreground_visibility > 0.5)
                {
                    // True shadow (ball-sized) stays pure black.
                    in_event_horizon = true;
                }
                else
                {
                    // Strong Schwarzschild deflection: scene wraps tightly
                    // around the shadow rim (clamped positive like the
                    // wormhole) so a pronounced ring of lensed scenery
                    // smears around the hole.
                    vec2 source_delta = src_px - bh_screen;
                    float source_r = max(length(source_delta), 0.5);
                    vec2 source_dragged = vec2(
                        cd * source_delta.x - sd * source_delta.y,
                        sd * source_delta.x + cd * source_delta.y);
                    float r_src = max(source_r - (R_L * R_L) / source_r,
                        R_E * 0.05);
                    vec2 deflected = bh_screen +
                        (source_dragged / source_r) * r_src;
                    float fade = 1.0 - smoothstep(R_L * 2.5,
                        R_L * 6.0, visible_r);
                    fade *= foreground_visibility;
                    src_px = mix(src_px, deflected, fade * LENS_STRENGTH);
                    distortion_strength = max(distortion_strength,
                        clamp(1.0 - (r_src / (R_L * 2.0)), 0.0, 1.0) *
                        fade);
                    // Chromatic fringe near the rim, at wormhole strength.
                    float ring_dist = abs(shadow_r - R_E) / R_E;
                    float ca = min(2.0 / max(ring_dist + 0.15, 0.15),
                        12.0) * fade;
                    ca = min(ca, max(1.0, R_E * 0.25)) * LENS_STRENGTH;
                    if (ca > bh_chroma_amt)
                    {
                        bh_chroma_amt = ca;
                        bh_chroma_dir = visible_dragged / visible_r;
                    }
                }
                src_px = clamp(src_px, vp_xy, vp_xy + vp_wh);
            }
        }
    }
    return in_event_horizon;
}

// ---- The view from the inside of a black hole ----
// The driver falls towards the shadow below, which gets as large as half of the sky.
// The light from the outside is squeezed into a band around it: it is blue and bright
// along the shadow, and red and dark away from it.

// The direction in which a pixel is seen, relative to the camera
vec3 getViewRay(vec2 px)
{
    vec2 ndc = (px - u_camera.m_viewport.xy) / u_camera.m_viewport.zw * 2.0 - 1.0;
    vec4 p = u_camera.m_inverse_projection_matrix * vec4(ndc, 0.5, 1.0);
    return normalize(p.xyz / p.w);
}

// If a pixel belongs to a kart in the same black hole, which is drawn very close to
// the camera
bool isFallingKart(vec2 px)
{
    return length(viewPosAt(px)) < u_camera.m_fall[1].w;
}

// Changes src_px, the pixel of the scene that is seen at frag_px. Returns by what its
// colour has to be multiplied, or a negative number in the shadow.
vec3 lensFall(vec2 frag_px, inout vec2 src_px)
{
    vec4 lens = u_camera.m_fall[1];
    if (u_camera.m_fall[0].w <= 0.0 || isFallingKart(frag_px))
        return vec3(1.0);
    vec3 axis = normalize((u_camera.m_view_matrix *
        vec4(u_camera.m_fall[0].xyz, 0.0)).xyz);
    vec3 ray = getViewRay(frag_px);
    float cosine = clamp(dot(ray, axis), -1.0, 1.0);
    float theta = acos(cosine);
    float b = theta - u_camera.m_fall[0].w;
    if (b < 0.0)
        return vec3(-1.0);

    vec3 aside = ray - axis * cosine;
    aside = dot(aside, aside) > 1e-8 ? normalize(aside) :
        normalize(cross(axis, vec3(0.3, 0.5, 0.8)));
    float swirl = lens.y * lens.x * exp(-b / 0.5) * LENS_STRENGTH;
    aside = aside * cos(swirl) + cross(axis, aside) * sin(swirl);
    float bend = 0.65 * lens.x * exp(-b / 0.28) * LENS_STRENGTH;
    vec2 low = u_camera.m_viewport.xy;
    vec2 size = u_camera.m_viewport.zw;
    // A kart in front of the scene must not be seen twice, so then the light comes
    // from next to it
    for (int i = 0; i < 6; i++)
    {
        float source = theta - bend * (1.0 - float(i) / 6.0);
        vec3 from = axis * cos(source) + aside * sin(source);
        vec4 clip = u_camera.m_projection_matrix * vec4(from, 1.0);
        vec2 uv = clip.xy / max(clip.w, 0.05) * 0.5 + 0.5;
        // Mirrored at the borders of the view
        uv = 1.0 - abs(mod(uv, 2.0) - 1.0);
        src_px = low + clamp(uv, 0.001, 0.999) * size;
        if (!isFallingKart(src_px))
            break;
    }
    float near_shadow = exp(-b / 0.33);
    vec3 tint = mix(vec3(0.62, 0.30, 0.20), vec3(1.5, 1.95, 2.9), near_shadow);
    // The edge of the shadow is smooth
    tint *= smoothstep(0.0, 0.012, b);
    return mix(vec3(1.0), tint, lens.x);
}

// The last changes of the picture for the view from the inside. The black hole
// evaporates in a flash of Hawking radiation.
vec3 addFallFlash(vec3 col, vec2 frag_px)
{
    // The light that falls in with the karts gets bluer and brighter. Without this,
    // dark karts couldn't be seen in front of the shadow.
    float strength = u_camera.m_fall[1].x;
    if (strength > 0.0 && isFallingKart(frag_px))
    {
        vec3 lit = pow(max(col, vec3(0.0)), vec3(0.55)) * vec3(0.92, 1.0, 1.18);
        col = mix(col, lit, strength);
    }
    return mix(col, vec3(0.65, 0.82, 1.25), clamp(u_camera.m_fall[1].z, 0.0, 1.0));
}

vec3 shadeGravWave(vec3 col, vec2 frag_px)
{
    vec2 vp_xy = u_camera.m_viewport.xy;
    vec2 vp_wh = u_camera.m_viewport.zw;
    // ---- Time-dilation gravitational wave (expanding ring) ----
    // u_grav_wave.xyz = world-space origin, .w = speed (0 = inactive).
    // Each point of the road is seen as it was when its light was emitted, so
    // the wave has to be evaluated for that time. The wave starts where the kart
    // fires, and its centre stays there.
    // A spacetime shockwave that rolls outward to 75 m and fades to nothing
    // there; time and light get slower as this ring passes, for a few seconds.
    // Pond-ripple shockwave: concentric sinusoidal waves trailing an expanding
    // front (radius wave_r, 0 -> 75 m). The wave is evaluated in world
    // space on the track surface (reconstructed from depth) so it looks like
    // ripples spreading across a pond; each ripple slope refracts the scene
    // (gravitational lensing) with radial chromatic aberration. Because it
    // fills the whole disturbed disc - not just a thin rim - it is clearly
    // visible even from the centre, where the firing kart sits.
    if (u_camera.m_grav_wave.w > 0.0)
    {
        float scene_depth = texture(u_depth, frag_px / u_camera.m_screensize).x;
        if (scene_depth < 1.0) // ripples live on the ground, not the sky
        {
            vec3 wpos = (u_camera.m_inverse_view_matrix *
                vec4(viewPosAt(frag_px), 1.0)).xyz;
            vec4 light = u_camera.m_grav_wave_light;
            float age = light.w;
            if (relativityVisualsEnabled())
            {
                vec3 eye = u_camera.m_relativity_observer_pos.xyz;
                float eye_distance = distance(wpos, eye);
                // The light that arrives now may have been faster before
                age -= eye_distance < light.x ?
                    eye_distance * light.y / light.x :
                    light.y + (eye_distance - light.x) * light.z;
                wpos = eye + eye_distance *
                    transformObserverRayToWorldDirection(wpos - eye);
            }
            vec3 wave_centre = u_camera.m_grav_wave.xyz;
            float wave_r = u_camera.m_grav_wave.w * age;
            vec3 offset = wpos - wave_centre;
            float d = getWaveDistance(offset, u_camera.m_grav_wave_exit);
            // Out of a wormhole
            if (d < length(offset) + getWaveLateness(offset))
                wave_centre += u_camera.m_grav_wave_exit[0].xyz;

            // only inside the expanding front
            if (age > 0.0 && d < wave_r + 3.0)
            {
                const float K = 6.2831853 / 6.0;        // 6 m wavelength
                float phase = (d - wave_r) * K;          // crests trail the front
                // Amplitude: peaks at the front, ripples decay toward the calm
                // centre, and the whole disturbance dissipates by 75 m.
                float trail     = exp(-max(0.0, wave_r - d) / 22.0);
                float lead      = smoothstep(wave_r + 3.0, wave_r - 1.0, d);
                float edge_fade = clamp(1.0 - wave_r / 75.0, 0.0, 1.0);
                float in_fade   = smoothstep(0.0, 4.0, wave_r);
                float amp = trail * lead * edge_fade * in_fade;
                if (amp > 0.003)
                {
                    // Pond-surface slope drives the refraction; max bend on the
                    // wave flanks, none at crest/trough (like real water).
                    float slope = cos(phase) * amp;
                    // Screen-space radial direction from the wave centre.
                    vec4 oc = u_camera.m_projection_view_matrix *
                        applyRelativisticVisualPosition(vec4(wave_centre, 1.0));
                    vec2 rdir = vec2(0.0, 1.0);
                    if (oc.w > 0.001)
                    {
                        vec2 ondc = oc.xy / oc.w;
                        vec2 osc = vp_xy + (ondc * 0.5 + 0.5) * vp_wh;
                        vec2 v = frag_px - osc;
                        if (dot(v, v) > 1.0) rdir = normalize(v);
                    }
                    // In pixels of a view with 1080 lines, so that it looks the
                    // same with each resolution
                    float bend = vp_wh.y / 1080.0 * LENS_STRENGTH;
                    float disp = slope * 60.0 * bend;     // refraction
                    float ca   = abs(slope) * 28.0 * bend; // chromatic split
                    vec2 base = frag_px + rdir * disp;
                    vec3 refr = vec3(
                        sampleScene(clamp(base + rdir * ca,
                            vp_xy, vp_xy + vp_wh)).r,
                        sampleScene(clamp(base,
                            vp_xy, vp_xy + vp_wh)).g,
                        sampleScene(clamp(base - rdir * ca,
                            vp_xy, vp_xy + vp_wh)).b);
                    col = mix(col, refr,
                        clamp(amp * 2.0, 0.0, 1.0) * getLensShare());
                    // Bluish sheen riding the crests for readability.
                    float crest = max(0.0, sin(phase)) * amp;
                    col += vec3(0.16, 0.28, 0.55) * (crest * 0.9);
                }
                float front;
                float slowdown = getTimeSlowdown(offset, age,
                    u_camera.m_grav_wave.w, u_camera.m_grav_wave_calm,
                    u_camera.m_grav_wave_exit, front);
                col = shadeSlowTime(col, slowdown, front);
            }
        }
    }
    return col;
}

// ---- Mouths of the wormholes of the track ----
// How much of the light at px is bent by a mouth whose centre has this distance: all
// behind it, and nothing of what is in front of it
float getBehindMouth(vec2 px, float centre, float radius)
{
    return smoothstep(centre - radius, centre + radius * 0.4, length(viewPosAt(px)));
}

// The pixel in which light from a direction in the world is seen. False if it is behind
// the camera.
bool getPixelOfDirection(vec3 world_direction, out vec2 px)
{
    vec3 seen = mat3(u_camera.m_view_matrix) *
        worldDirectionToObserverDirection(world_direction);
    px = u_camera.m_viewport.xy + (seen.xy / max(seen.z, 0.01) *
        vec2(u_camera.m_projection_matrix[0][0],
             u_camera.m_projection_matrix[1][1]) * 0.5 + 0.5) * u_camera.m_viewport.zw;
    return seen.z > 0.01;
}

// The world around a large mouth of a wormhole is bent at its rim. The world behind it is
// already in the picture, see src/graphics/track_wormhole.cpp, and stays as it is. Tides
// are weaker near a large hole, and so are the coloured fringes. A camera in front of it
// sees karts and the road drive into it, so only what is behind is bent. It ends gradually
// by bending less, not by mixing two pictures. All of this is computed with the directions
// for somebody at rest, because a fast camera sees everything ahead smaller.
// px: from where the light would come without it, returns from where it comes
// shade: changes of the brightness at the rim
// fringe, direction: the ones of the strongest lens so far, in pixels
vec2 lensTrackMouths(vec2 px, inout float fringe, inout vec2 direction,
                     out float shade)
{
    vec2 vp_xy = u_camera.m_viewport.xy;
    vec2 vp_wh = u_camera.m_viewport.zw;
    shade = 1.0;
    // The nearest one is the first one
    for (int i = 0; i < 2; i++)
    {
        vec4 mouth = u_camera.m_mouths[i];
        float power = i == 0 ? u_camera.m_mouths[2].x : u_camera.m_mouths[2].y;
        vec3 centre = mouth.xyz - u_relativity_observer_pos.xyz;
        float beside = dot(centre, centre) - mouth.w * mouth.w;
        if (mouth.w < 0.01 || power <= 0.0 || beside < 0.01)
            continue;
        vec3 ray = vec3(((px - vp_xy) / vp_wh * 2.0 - 1.0) /
            vec2(u_camera.m_projection_matrix[0][0],
                 u_camera.m_projection_matrix[1][1]), 1.0);
        ray = transformObserverRayToWorldDirection(
            transpose(mat3(u_camera.m_view_matrix)) * ray);
        float distance = length(centre);
        vec3 axis = centre / distance;
        float along = dot(ray, axis);
        vec3 aside = ray - axis * along;
        float sine = length(aside);
        if (along < 0.01 || sine < 0.0001)
            continue;
        // Distance from the axis, 1 at the rim of the sphere
        float rim = mouth.w / sqrt(beside);
        float x = sine / along / rim;
        vec2 middle;
        if (x > 4.0 || !getPixelOfDirection(axis, middle))
            continue;
        power *= getBehindMouth(px, distance, mouth.w);
        if (power <= 0.0)
            continue;
        vec2 dir = normalize(px - middle + 0.0001);
        float ring = x - 1.0;
        float own_fringe;
        float dark = 1.0;
        if (x < 1.0)
        {
            own_fringe = 0.012 * x * x * length(px - middle);
            dark = mix(1.0, 0.65, smoothstep(0.55, 1.0, x) * power);
        }
        else
        {
            // What is just behind the rim is stretched around it, and never hides
            float source = 1.01 + ring * ring / (ring + 0.45);
            own_fringe = 2.0 / (ring + 0.15);
            power *= 1.0 - smoothstep(1.0, 4.0, x);
            vec2 bent;
            if (!getPixelOfDirection(normalize(axis + aside / sine * rim *
                mix(x, source, power)), bent))
                continue;
            bent = clamp(reduceLens(bent, px), vp_xy + 0.5, vp_xy + vp_wh - 0.5);
            // A kart in front of it must not be seen twice
            if (getBehindMouth(bent, distance, mouth.w) < 0.5)
                continue;
            px = bent;
        }
        own_fringe *= u_camera.m_mouths[2].z * power * LENS_STRENGTH;
        // No light of one world in the fringes of the other one
        own_fringe = min(own_fringe, abs(ring) * length(px - middle));
        // Less isn't seen, and only makes edges less smooth
        if (own_fringe > max(fringe, 0.3))
        {
            fringe = own_fringe;
            direction = dir;
        }
        float glow = exp(-pow(ring / 0.12, 2.0));
        shade *= mix(1.0, dark * (1.0 + 0.16 * power * glow *
            (0.85 + 0.15 * cos(2.0 * atan(dir.y, dir.x)))), getLensShare());
        // Nothing behind the nearest mouth is seen through it
        if (x < 1.0)
            break;
    }
    return px;
}
