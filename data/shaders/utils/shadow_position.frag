// Where the shadow maps are read for a surface, without that it shadows itself.
// The margins are those of ge_shaders/utils/sun_shadow.glsl. Needs shadow_res.
// geo_norm: normal of the triangle towards the eye. All in view space.
vec3 getShadowPosition(vec3 pos, vec3 geo_norm, vec3 light_dir, int index)
{
    mat4 m = u_shadow_projection_view_matrices[index];
    // Size of a texel in the world
    float texel = 2.0 /
        (shadow_res * length(vec3(m[0][0], m[1][0], m[2][0])));
    float ndl = clamp(dot(geo_norm, light_dir), 0.05, 1.0);
    float slope = min(sqrt(1.0 - ndl * ndl) / ndl, 10.0);
    vec4 shadow = m * u_inverse_view_matrix * vec4(pos +
        geo_norm * texel * (1.0 + slope) * 1.5 +
        light_dir * (0.06 + texel * slope * 2.0), 1.0);
    return shadow.xyz / shadow.w * 0.5 + 0.5;
}
