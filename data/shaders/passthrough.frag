uniform sampler2D tex;

// Not computed with gl_FragCoord: that is wrong by one row in split screen if the height
// of the window is odd
in vec2 view_uv;

out vec4 FragColor;

void main()
{
    FragColor = texture(tex, view_uv);
}