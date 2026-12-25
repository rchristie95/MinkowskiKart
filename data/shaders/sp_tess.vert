layout(location = 0) in vec3 i_position;

#if defined(Converts_10bit_Vector)
layout(location = 1) in vec4 i_normal_orig;
#else
layout(location = 1) in vec4 i_normal;
#endif

layout(location = 2) in vec4 i_color;
layout(location = 3) in vec2 i_uv;
layout(location = 4) in vec2 i_uv_two;

#if defined(Converts_10bit_Vector)
layout(location = 5) in vec4 i_tangent_orig;
#else
layout(location = 5) in vec4 i_tangent;
#endif

layout(location = 8) in vec3 i_origin;
layout(location = 9) in vec4 i_rotation;
layout(location = 10) in vec4 i_scale;
layout(location = 11) in vec2 i_texture_trans;
layout(location = 12) in ivec2 i_misc_data;
layout(location = 13) in vec3 i_velocity;

#stk_include "utils/get_world_location.vert"
#stk_include "utils/relativity_visual.vert"

out vec3 v_tangent;
out vec3 v_bitangent;
out vec3 v_normal;
out vec2 v_uv;
out vec2 v_uv_two;
out vec4 v_color;
out vec4 v_world_position;
out vec3 v_world_normal;
out float v_hue_change;
out vec3 v_velocity;
out float v_disable_relativity_visual;

void main()
{
#if defined(Converts_10bit_Vector)
    vec4 i_normal = convert10BitVector(i_normal_orig);
    vec4 i_tangent = convert10BitVector(i_tangent_orig);
#endif

    vec3 raw_world_offset = rotateVector(i_rotation, i_position * i_scale.xyz);
    v_world_position = vec4(i_origin + raw_world_offset, 1.0);
    // Wheels of karts, see getWheelTwist
    vec3 axle = rotateVector(i_rotation, vec3(1.0, 0.0, 0.0));
    float wheel_twist = getWheelTwist(raw_world_offset, i_origin, axle,
        i_velocity, i_scale.w, i_misc_data.x);
    if (wheel_twist != 0.0)
        v_world_position.xyz = i_origin +
            turnAroundAxle(raw_world_offset, axle, wheel_twist);
    v_world_position.xyz = contractMovingObject(v_world_position.xyz,
        i_origin, i_velocity, i_scale.w);
    v_world_normal = rotateVector(i_rotation, i_normal.xyz);
    v_tangent = rotateVector(i_rotation, i_tangent.xyz);
    if (wheel_twist != 0.0)
    {
        v_world_normal = turnAroundAxle(v_world_normal, axle, wheel_twist);
        v_tangent = turnAroundAxle(v_tangent, axle, wheel_twist);
    }
    v_bitangent = cross(v_world_normal, v_tangent) * i_tangent.w;

    v_normal = v_world_normal;

    v_uv = vec2(i_uv.x + (i_texture_trans.x * i_normal.w),
        i_uv.y + (i_texture_trans.y * i_normal.w));
    v_uv_two = i_uv_two;

    v_color = i_color.zyxw;
    v_color.rgb *= getKartDopplerTint(i_scale.w);
    v_color.a = getMarkedAlpha(v_color.a, i_scale.w);
    v_hue_change = float(i_misc_data.y) * 0.01;
    v_velocity = i_velocity;
    v_disable_relativity_visual = i_scale.w;
    
    // We don't set gl_Position here as it will be set by the Tessellation Evaluation shader
    gl_Position = v_world_position;
}
