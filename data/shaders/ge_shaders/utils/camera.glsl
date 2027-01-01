layout(std140, set = 1, binding = 0) uniform CameraBuffer
{
    mat4 m_view_matrix;
    mat4 m_projection_matrix;
    mat4 m_inverse_view_matrix;
    mat4 m_inverse_projection_matrix;
    mat4 m_projection_view_matrix;
    mat4 m_inverse_projection_view_matrix;
    vec4 m_viewport;
    vec2 m_screensize;
    float m_wetness;                // of the ground: 0 = dry, 1 = rain
    float m_sky_dimming;            // of the light of the sky box: 0 = none, 1 = dark
    // Relativistic visual parameters (match GEVulkanCameraUBO / buildRelativityUBOTail)
    vec4 m_relativity_params;       // [item_active, doppler_active, gamma, inv_gamma]
    vec4 m_relativity_beta;         // [bx, by, bz, c_light]
    vec4 m_relativity_observer_pos; // [ox, oy, oz, scanner_active]
    vec4 m_relativity_bubble;       // [bubble.xyz, warp_radius]
    vec4 m_black_holes[4];          // [wx, wy, wz, radius] (radius=0 = slot inactive)
    vec4 m_wormhole;                // [wx, wy, wz, radius] (radius=0 = inactive)
    vec4 m_grav_wave;               // [origin.xyz, speed] (speed=0 = inactive)
    vec4 m_grav_wave_light;        // [see getGravWave in sp_base.cpp, .w = age]
    vec4 m_grav_wave_calm[3];      // 3x [point on the way of its calm zone, .w of the first = top speed]
    vec4 m_grav_wave_exit[4];      // [end of a wormhole relative to the origin, way to it (0 = none)], 3x calm zone
    // Screen-space post effect parameters (displace_color.frag)
    mat4 m_previous_pv_matrix;      // previous frame projection*view
    vec4 m_motion_blur;             // [boost_amount, exposure, blur_limit, 1 - strength of distortions]
    vec4 m_compactification;        // [strength, apparent kart position]
    // Track god rays / light shafts (matches the SP/OpenGL renderGodRays sun)
    vec4 m_godrays_pos;             // [x, y, z, opacity] (opacity=0 = inactive)
    vec4 m_godrays_color;           // [r, g, b, world_radius]
    // Post effect toggles mirroring the SP/OpenGL advanced pipeline options
    vec4 m_postfx_flags;            // [bloom, ssao, dof, antialias]
    // Sun shadow mapping: world position -> shadow atlas [uv.xy, depth01],
    // near cascade then far cascade
    mat4 m_sun_shadow_matrix;
    vec4 m_shadow_params;           // [depth range (0=off), pcss, texel, penumbra]
    // Second post effect block: [glow, scatter_density, lens_flare, time_s]
    vec4 m_postfx_flags2;
    mat4 m_sun_shadow_matrix_far;
    vec4 m_shadow_params_far;       // [depth range, split distance, texel, penumbra]
    // Post-processing style knobs: [exposure, saturation, vignette, sharpness]
    vec4 m_beauty_params;
    // Lenses of warp bubbles: [x, y, radius (all in pixels), distance]
    // (radius=0 = this and all following are inactive)
    vec4 m_warp_bubbles[6];
    // Start of the laser beam to each black hole: [wx, wy, wz, brightness]. Another
    // one comes from the opposite side.
    // (brightness=0 = no beam)
    vec4 m_black_hole_lasers[4];
    // How far the front of m_grav_wave is behind an undisturbed one, for 64
    // directions with 10 distances each
    vec4 m_grav_wave_delay[160];
    // Of each black hole: [spin from -1 (left) to 1, phase of its disk, upwards if
    // there are karts at its horizon (see SP::getBlackHoleSpins)]
    vec4 m_black_hole_spins[4];
    // If the camera is in a black hole: [direction to the centre of the shadow in the
    // world, its angle], [strength, swirl, flash, distance of what is in it, too]
    vec4 m_fall[2];
    // Mouths of the wormholes of the track: 2 times [wx, wy, wz, radius] (radius=0 =
    // inactive), [strength of both, strength of the fringes, 0]
    vec4 m_mouths[3];
} u_camera;
