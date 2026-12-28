uniform sampler2D tex;
uniform vec2 sunpos;

#define SAMPLES 12

const float decaystep = 0.88;

out vec4 FragColor;

void main()
{
	vec2 uv = 4. * gl_FragCoord.xy / u_screen;
	vec2 texc = uv;
	vec2 tosun = sunpos - texc;

//	if (dot(tosun, tosun) > 0.49) discard;

	vec2 dist = tosun * 1.0/(float(SAMPLES) * 1.12);

	vec3 col = min(texture(tex, texc).xyz, vec3(1.0));
	float decay = 1.0;

	for (int i = 0; i < SAMPLES; i++) {
		texc += dist;
		// The texture repeats, which would show the sun again and again. And a
		// very bright sun must not turn into a row of white discs.
		vec3 here = any(greaterThan(abs(texc - 0.5), vec2(0.5))) ? vec3(0.0) :
			min(texture(tex, texc).xyz, vec3(1.0));
		here *= decay;
		col += here;
		decay *= decaystep;
	}

	// About as bright as the rays of ge_shaders/displace_color.frag. Those are
	// added after the tone mapping, but these before it, so undo its curve.
	FragColor = vec4(0.5 * pow(col * 0.2, vec3(2.2)), 1.0);
}
