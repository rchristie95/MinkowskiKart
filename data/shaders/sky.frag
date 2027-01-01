uniform samplerCube tex;

// Not computed with mod(gl_FragCoord.xy, u_screen): that jumps behind the last row of a
// picture with an odd height, and this row then got the smallest mipmap of the sky.
in vec2 view_uv;

out vec4 FragColor;

#stk_include "utils/relativity_visual.vert"

void main(void)
{
    vec3 eyedir = vec3(view_uv, 1.);
    eyedir = 2.0 * eyedir - 1.0;
    vec4 tmp = (u_inverse_projection_matrix * vec4(eyedir, 1.));
    tmp /= tmp.w;
    eyedir = normalize((u_inverse_view_matrix * vec4(tmp.xyz, 0.)).xyz);
    eyedir = transformObserverRayToWorldDirection(eyedir);
    vec4 color = texture(tex, eyedir);
    FragColor = vec4(color.xyz, 1.);
}
