// Final colors, for Vulkan and OpenGL. Needs u_camera.m_beauty_params: exposure,
// saturation and vignette.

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

// Subtle corner darkening; aspect-softened so it reads as a gentle
// photographic falloff rather than an oval frame. Strength from the
// settings knob. uv: 0 to 1
float getVignette(vec2 uv)
{
    vec2 q = uv * 2.0 - 1.0;
    q.x *= 0.85;
    float r = length(q) * 0.7071;
    return 1.0 - u_camera.m_beauty_params.z * smoothstep(0.55, 1.0, r);
}
