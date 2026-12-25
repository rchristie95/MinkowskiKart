#include "utils/camera.glsl"
#include "utils/relativity_bridge.glsl"
#include "utils/spm_data.glsl"
#include "utils/spm_layout.vert"
#include "../utils/get_world_location.vert"
#include "../utils/relativity_visual.vert"

layout(push_constant) uniform Constants
{
    vec3 m_wind_direction;
    // [position, motion], motion = heading + 256 * speed in 1/16 m/s, with the
    // heading in 1/256 of a full turn. Negative: unused
    vec4 m_karts[6];
} u_push_constants;

// Grass and flags bend away from a passing kart, are dragged along by the air,
// and swing back behind it.
vec3 getKartWind(vec3 position)
{
    vec2 wind = vec2(0.0);
    for (int i = 0; i < 6; i++)
    {
        vec4 kart = u_push_constants.m_karts[i];
        if (kart.w < 0.0)
            break;
        vec3 to_plant = position - kart.xyz;
        float speed = floor(kart.w / 256.0) / 16.0;
        float heading = mod(kart.w, 256.0) * (6.2831853 / 256.0);
        vec2 forward = vec2(sin(heading), cos(heading));
        float along = dot(to_plant.xz, forward);
        vec2 side = to_plant.xz - forward * along;
        float side_distance = length(side);
        // 0 next to the kart, 1 where it was 1.2 seconds ago
        float behind = clamp(-along / (1.2 * speed + 0.5), 0.0, 1.0);
        float strength = (1.0 - smoothstep(1.0, 5.0, side_distance)) *
            (1.0 - smoothstep(0.0, 1.2, along)) *
            (1.0 - smoothstep(2.5, 5.0, abs(to_plant.y))) *
            speed / (speed + 2.0);
        float swing = cos(behind * 9.0) * (1.0 - behind) * (1.0 - behind);
        wind += (side / max(side_distance, 0.05) * 0.9 + forward * 1.2) *
            (strength * swing);
    }
    return vec3(wind.x, 0.0, wind.y);
}

void main()
{
    vec3 offset = sin(u_push_constants.m_wind_direction * (v_position.y * 0.1));
    offset += vec3(cos(u_push_constants.m_wind_direction) * 0.7);

    if (v_color.r > 0.0 && u_push_constants.m_karts[0].w >= 0.0)
    {
        offset += getKartWind(getWorldPosition(
            u_object_buffer.m_objects[gl_InstanceIndex].m_translation,
            u_object_buffer.m_objects[gl_InstanceIndex].m_rotation,
            u_object_buffer.m_objects[gl_InstanceIndex].m_scale,
            v_position).xyz);
    }

    vec4 raw_world_position = getWorldPosition(
        u_object_buffer.m_objects[gl_InstanceIndex].m_translation + offset *
        v_color.r,
        u_object_buffer.m_objects[gl_InstanceIndex].m_rotation,
        u_object_buffer.m_objects[gl_InstanceIndex].m_scale, v_position);

    // Apply relativistic light-travel-time + aberration correction.
    vec3 i_velocity    = u_object_buffer.m_objects[gl_InstanceIndex].m_velocity.xyz;
    float disable_rel  = u_object_buffer.m_objects[gl_InstanceIndex].m_velocity.w;
    float visual_fade  = getRelativisticVisualFade(raw_world_position.xyz,
                             i_velocity, disable_rel);
    vec4 v_world_position = applyRelativisticVisualPosition(raw_world_position,
                                i_velocity, visual_fade);

    f_world_position = v_world_position;
    gl_Position = u_camera.m_projection_view_matrix * v_world_position;
    f_vertex_color = vec4(1.0);
    f_uv = v_uv;
    f_uv_two = v_uv_two;
    f_material_id = u_object_buffer.m_objects[gl_InstanceIndex].m_material_id;
#ifdef BIND_MESH_TEXTURES_AT_ONCE
    if (f_material_id < 0)
        f_material_id = u_material_ids.m_material_id[gl_DrawIDARB];
#endif
    f_hue_change = u_object_buffer.m_objects[gl_InstanceIndex].m_hue_change;
#ifdef PBR_ENABLED
    f_normal = normalize(rotateVector(
        u_object_buffer.m_objects[gl_InstanceIndex].m_rotation, v_normal.xyz));
#endif
}
