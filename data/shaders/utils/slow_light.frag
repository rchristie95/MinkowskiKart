// The region of slow time behind a wave of time dilation, for both renderers. It
// is the same as in TimeDilationWaveProjectile::computeLapse, with the numbers of
// TimeDilationWave in relativistic_vfx.hpp.

// 0 in a calm zone, 1 outside of it. offset is relative to its start, and driven
// is how far the owner has to drive to that start.
float getCalmFactor(vec3 offset, float end, vec4 calm[3], float driven)
{
    if (calm[0].w <= 0.0 || end < driven)
        return 1.0;
    float closest = 1.0e10;
    float start = 0.4 * end;
    vec3 from = vec3(0.0);
    for (int i = 0; i < 3; i++)
    {
        vec3 line = calm[i].xyz - from;
        float len = max(length(line), 0.01);
        float a = max(start - driven, 0.0);
        float b = i < 2 ? min(end - driven, len) : end - driven;
        if (a <= b)
        {
            vec3 direction = line / len;
            float along = clamp(dot(offset - from, direction), a, b);
            closest = min(closest, distance(offset - from, direction * along));
        }
        driven += len;
        from = calm[i].xyz;
    }
    float radius = 5.0 + 0.15 * end;
    return smoothstep(radius, radius + 4.0, closest);
}

// Black holes slow down the front. GRAV_WAVE_DELAY is how far it is behind an
// undisturbed one: vec4[160] for 64 directions with 10 distances each.
#ifndef NO_WAVE_LATENESS
float getWaveDelayAt(int sector, int step)
{
    int i = (sector % 64) * 10 + step;
    return GRAV_WAVE_DELAY[i / 4][i % 4];
}
#endif

// See TimeDilationWaveProjectile::Delay::get. Here it is smooth between the
// directions.
float getWaveLateness(vec3 offset)
{
#ifdef NO_WAVE_LATENESS
    return 0.0;
#else
    if (offset.x == 0.0 && offset.z == 0.0)
        return 0.0;
    float sector = atan(offset.x, offset.z) * (64.0 / 6.2831853);
    if (sector < 0.0)
        sector += 64.0;
    int i = int(sector);
    float f = sector - float(i);
    float s = min(length(offset) * (10.0 / 75.0), 10.0);
    int next = min(int(s), 9);
    float before = next == 0 ? 0.0 :
        mix(getWaveDelayAt(i, next - 1), getWaveDelayAt(i + 1, next - 1), f);
    float after = mix(getWaveDelayAt(i, next), getWaveDelayAt(i + 1, next), f);
    return mix(before, after, s - float(next));
#endif
}

// How far the wave has to go to a place. It can take a way through a wormhole.
float getWaveDistance(vec3 offset, vec4 exit[4])
{
    float d = length(offset) + getWaveLateness(offset);
    return exit[0].w > 0.0 ?
        min(d, exit[0].w + distance(offset, exit[0].xyz)) : d;
}

// How much slower time passes there: 0 (not at all) to 0.5 (half as fast).
// offset is the position relative to the origin of the wave, which has the given
// age and speed. calm has the points of the way of its calm zone and its top speed.
// exit is the end of a wormhole relative to the origin, with the way to the other
// end (0 = none), and the calm zone there.
// The front is where fronts pass right now, from 0 to 1.
float getTimeSlowdown(vec3 offset, float age, float speed, vec4 calm[3],
                      vec4 exit[4], out float front)
{
    float d = getWaveDistance(offset, exit);
    float inside = age - d / speed;
    // The strength depends on the way without the delay
    float late = getWaveLateness(offset);
    if (d >= length(offset) + late)
        d = length(offset);
    // Without a calm zone it is the one of the lesson, which doesn't end
    float left = calm[0].w > 0.0 ? 3.0 - inside : 1.0;
    front = 0.0;
    if (inside <= 0.0 || left <= 0.0 || d >= 75.0)
        return 0.0;
    float edge = smoothstep(0.0, 0.15, inside) * smoothstep(0.0, 0.15, left);
    float strength = 0.5 * (1.0 - d / 75.0);
    float end = calm[0].w * age;
    strength *= getCalmFactor(offset, end, calm, 0.0);
    if (exit[0].w > 0.0)
    {
        strength *= getCalmFactor(offset - exit[0].xyz, end,
                                  vec4[3](exit[1], exit[2], exit[3]), exit[0].w);
    }
    front = 4.0 * edge * (1.0 - edge) * strength * 2.0;
    return strength * edge;
}

// Shows the region by a slight violet tint, which can't be confused with a
// Doppler shift, and a thin line where it starts or ends
vec3 shadeSlowTime(vec3 color, float slowdown, float front)
{
    float luma = dot(color, vec3(0.299, 0.587, 0.114));
    color = mix(color, luma * vec3(0.95, 0.72, 1.35), slowdown * 0.9);
    return color + (0.1 + luma) * vec3(0.25, 0.2, 0.45) * front;
}
