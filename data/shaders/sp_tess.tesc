layout(vertices = 3) out;

in vec3 v_tangent[];
in vec3 v_bitangent[];
in vec3 v_normal[];
in vec2 v_uv[];
in vec2 v_uv_two[];
in vec4 v_color[];
in vec4 v_world_position[];
in vec3 v_world_normal[];
in float v_hue_change[];
in vec3 v_velocity[];
in float v_disable_relativity_visual[];

out vec3 tc_tangent[];
out vec3 tc_bitangent[];
out vec3 tc_normal[];
out vec2 tc_uv[];
out vec2 tc_uv_two[];
out vec4 tc_color[];
out vec4 tc_world_position[];
out vec3 tc_world_normal[];
out float tc_hue_change[];
out vec3 tc_velocity[];
out float tc_disable_relativity_visual[];

#stk_include "utils/relativity_visual.vert"
#stk_include "utils/patch_visibility.vert"

// As in ge_shaders/ge_tess.tesc
#if defined(GE_QUALITY) && GE_QUALITY == 0
const float TARGET_EDGE_LENGTH_NEAR = 0.3;
const float MAX_TESS_LEVEL = 16.0;
#elif defined(GE_QUALITY) && GE_QUALITY == 1
const float TARGET_EDGE_LENGTH_NEAR = 0.2;
const float MAX_TESS_LEVEL = 32.0;
#else
const float TARGET_EDGE_LENGTH_NEAR = 0.1;
const float MAX_TESS_LEVEL = 64.0;
#endif
const float FULL_TESSELLATION_RADIUS = 10.0;

float getDistanceToEdge(vec3 point, vec3 pA, vec3 pB)
{
    vec3 edge = pB - pA;
    float edge_l2 = dot(edge, edge);
    if (edge_l2 <= 1e-8)
    {
        return length(point - pA);
    }

    float t = clamp(dot(point - pA, edge) / edge_l2, 0.0, 1.0);
    return length(point - (pA + edge * t));
}

float getTessLevel(vec3 pA, vec3 pB)
{
    float edge_l = length(pB - pA);
    float dist = getDistanceToEdge(u_relativity_bubble.xyz, pA, pB);
    // Unbounded adaptive falloff: rather than cutting tessellation off at a
    // fixed radius (which left huge far triangles rigidly warped, e.g. an
    // ocean plane), the target edge length grows linearly with distance, so
    // geometry keeps subdividing everywhere, just coarser further away.
    // The level depends only on the edge endpoints and the bubble centre, so
    // patches sharing an edge agree on its level and no cracks appear.
    float target_edge = TARGET_EDGE_LENGTH_NEAR *
        max(1.0, dist / FULL_TESSELLATION_RADIUS) /
        getWarpAmplification(pA, pB);
    return clamp(edge_l / target_edge, 1.0, MAX_TESS_LEVEL);
}

void main()
{
    tc_tangent[gl_InvocationID] = v_tangent[gl_InvocationID];
    tc_bitangent[gl_InvocationID] = v_bitangent[gl_InvocationID];
    tc_normal[gl_InvocationID] = v_normal[gl_InvocationID];
    tc_uv[gl_InvocationID] = v_uv[gl_InvocationID];
    tc_uv_two[gl_InvocationID] = v_uv_two[gl_InvocationID];
    tc_color[gl_InvocationID] = v_color[gl_InvocationID];
    tc_world_position[gl_InvocationID] = v_world_position[gl_InvocationID];
    tc_world_normal[gl_InvocationID] = v_world_normal[gl_InvocationID];
    tc_hue_change[gl_InvocationID] = v_hue_change[gl_InvocationID];
    tc_velocity[gl_InvocationID] = v_velocity[gl_InvocationID];
    tc_disable_relativity_visual[gl_InvocationID] =
        v_disable_relativity_visual[gl_InvocationID];
    // Apple's OpenGL driver culls patches whose TCS does not write gl_Position.
    gl_out[gl_InvocationID].gl_Position = gl_in[gl_InvocationID].gl_Position;

    if (gl_InvocationID == 0)
    {
        vec3 p0 = v_world_position[0].xyz;
        vec3 p1 = v_world_position[1].xyz;
        vec3 p2 = v_world_position[2].xyz;

        if (isPatchInvisible(p0, p1, p2, v_velocity[0],
            v_disable_relativity_visual[0]))
        {
            gl_TessLevelOuter[0] = 0.0;
            gl_TessLevelOuter[1] = 0.0;
            gl_TessLevelOuter[2] = 0.0;
            gl_TessLevelInner[0] = 0.0;
            return;
        }

        float level0 = getTessLevel(p1, p2);
        float level1 = getTessLevel(p2, p0);
        float level2 = getTessLevel(p0, p1);

        gl_TessLevelOuter[0] = level0;
        gl_TessLevelOuter[1] = level1;
        gl_TessLevelOuter[2] = level2;
        gl_TessLevelInner[0] = max(max(level0, level1), level2);
    }
}
