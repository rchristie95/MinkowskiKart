// The moving belt of a zipper pad, for both renderers. See ZipperBelts::createNode
// in zipper_belts.cpp for the vertex data:
// uv      x: lanes from the left side, y: periods of the pattern on the belt
// packed_belt  r: half of the width / 16 m, g: length / 32 m, b: periods per
//              second / 16, a: 0 at the start of the pad, 1 at its end
// The number of periods already contains the Lorentz contraction of the belt.

float getBeltLanes(vec4 packed_belt)
{
    return max(floor(packed_belt.r * 10.0 + 0.5), 1.0);
}

// What is seen now left the belt when it had not moved as far. So the segments of
// a belt that moves away look shorter, and longer if it approaches.
// relative_position is the visible position relative to the observer: the view of
// a fast observer changes directions, but not distances.
vec2 getBeltUV(vec2 uv, vec4 packed_belt, vec3 relative_position, float c_light,
               bool light_delay)
{
    if (light_delay && c_light > 1e-3)
        uv.y += packed_belt.b * 16.0 * length(relative_position) / c_light;
    return uv;
}

// 1 if value is below limit, with a smooth edge of the size of a pixel
float beltBelow(float limit, float value, float pixel)
{
    return clamp((limit - value) / max(pixel, 1e-4) + 0.5, 0.0, 1.0);
}

// Adds the parts which don't move: rails at both sides, and plates with a comb at
// the ends, where the belt comes out of the ground and disappears again.
// surface is the gloss, metalness and glow
void shadeZipperBelt(vec3 belt_color, vec2 uv, vec4 packed_belt, out vec3 color,
                     out vec3 surface)
{
    float half_width = packed_belt.r * 16.0;
    float belt_length = packed_belt.g * 32.0;
    float across = clamp(uv.x / getBeltLanes(packed_belt), 0.0, 1.0);
    // Distances in m, measured from the left side, the next side and the next end
    float left = across * 2.0 * half_width;
    float side = min(left, 2.0 * half_width - left);
    float along = clamp(packed_belt.a, 0.0, 1.0);
    float end = min(along, 1.0 - along) * belt_length;
    float side_pixel = fwidth(left);
    float end_pixel = fwidth(along) * belt_length;

    // Everything on the belt that is more red than blue is an arrow
    float arrow = smoothstep(0.06, 0.25, belt_color.r - belt_color.b);
    color = belt_color;
    surface = vec3(0.3, 0.0, 0.35 * arrow);

    const vec3 METAL = vec3(0.20, 0.21, 0.23);
    const vec3 AMBER = vec3(1.0, 0.36, 0.03);
    const vec3 CYAN = vec3(0.05, 0.62, 0.80);

    float plate_length = min(0.45, 0.12 * belt_length);
    float tooth = abs(fract(left * 5.0) - 0.5) * 2.0;
    // Far away the teeth are only an average
    tooth = mix(tooth, 0.5, clamp(side_pixel * 5.0, 0.0, 1.0));
    float plate = beltBelow(plate_length * (0.65 + 0.35 * tooth), end, end_pixel);
    float line = plate * beltBelow(0.12 * plate_length,
        abs(end - 0.45 * plate_length), end_pixel);
    color = mix(color, METAL, plate);
    surface = mix(surface, vec3(0.55, 0.6, 0.0), plate);
    color = mix(color, AMBER, line);
    surface = mix(surface, vec3(0.3, 0.0, 0.25), line);

    float rail_width = min(0.24, 0.12 * half_width);
    float rail = beltBelow(rail_width, side, side_pixel);
    float light = beltBelow(0.18 * rail_width, abs(side - 0.62 * rail_width),
        side_pixel);
    color = mix(color, METAL, rail);
    surface = mix(surface, vec3(0.55, 0.6, 0.0), rail);
    color = mix(color, CYAN, light);
    surface = mix(surface, vec3(0.3, 0.0, 0.45), light);
}
