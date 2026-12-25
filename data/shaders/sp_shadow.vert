uniform int layer;

layout(location = 0) in vec3 i_position;
layout(location = 3) in vec2 i_uv;
layout(location = 8) in vec3 i_origin;
layout(location = 9) in vec4 i_rotation;
layout(location = 10) in vec4 i_scale;
layout(location = 12) in ivec2 i_misc_data;
layout(location = 13) in vec3 i_velocity;

#stk_include "utils/get_world_location.vert"
#stk_include "utils/relativity_visual.vert"

out vec2 uv;

void main()
{
    vec3 raw_world_offset = rotateVector(i_rotation, i_position * i_scale.xyz);
    vec4 raw_world_position = vec4(i_origin + raw_world_offset, 1.0);
    // Wheels of karts, see getWheelTwist
    vec3 axle = rotateVector(i_rotation, vec3(1.0, 0.0, 0.0));
    float wheel_twist = getWheelTwist(raw_world_offset, i_origin, axle,
        i_velocity, i_scale.w, i_misc_data.x);
    if (wheel_twist != 0.0)
        raw_world_position.xyz = i_origin +
            turnAroundAxle(raw_world_offset, axle, wheel_twist);
    raw_world_position.xyz = contractMovingObject(raw_world_position.xyz,
        i_origin, i_velocity, i_scale.w);
    float relativity_fade = getRelativisticVisualFade(raw_world_position.xyz,
        i_velocity, i_scale.w);
    vec4 world_position = applyRelativisticVisualPosition(raw_world_position,
        i_velocity, relativity_fade);
    uv = i_uv;
    gl_Position = u_shadow_projection_view_matrices[layer] * world_position;
}
