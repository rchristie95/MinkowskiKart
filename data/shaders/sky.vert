#ifdef Explicit_Attrib_Location_Usable
layout(location = 0) in vec3 Position;
#else
in vec3 Position;
#endif

// Place in the view, from 0 to 1
out vec2 view_uv;

void main()
{
    view_uv = Position.xy * 0.5 + 0.5;
    gl_Position = vec4(Position, 1.);
}
