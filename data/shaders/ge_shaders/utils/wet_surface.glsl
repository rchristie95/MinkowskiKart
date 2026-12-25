// Rain makes the ground darker and shiny. Walls and steep slopes stay dry, and
// grass hardly shines, because its blades point in all directions.
// There are no puddles, because their pattern would need the position in the
// world: at high speed the relativistic view is distorted, so a pattern from
// the visible position would slide over the road.
void makeWet(inout vec3 diffuse_color, inout vec3 pbr, vec3 world_normal)
{
    float wet = u_camera.m_wetness * smoothstep(0.6, 0.95, world_normal.y);
    if (wet <= 0.0)
        return;
    float brightness = max(max(diffuse_color.r, diffuse_color.g), 0.001);
    float grass = smoothstep(-0.02, 0.12,
        (diffuse_color.g - diffuse_color.r) / brightness);
    diffuse_color *= 1.0 - 0.25 * wet;
    pbr.x = max(pbr.x, mix(0.5, 0.12, grass) * wet);
}
