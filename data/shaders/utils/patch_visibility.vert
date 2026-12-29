// Used by the tessellation control shaders of both renderers, after
// relativity_visual.vert.

// How much larger the aberration makes the middle of an edge. An angle grows by
// 1 / (gamma * (1 + beta.d)): most behind the observer, and it shrinks ahead.
// More magnification needs shorter edges to keep the nonlinear warp smooth.
// Depends only on the edge endpoints, so shared edges still agree (no cracks).
float getWarpAmplification(vec3 pA, vec3 pB)
{
    vec3 beta = getRelativityBetaVector();
    if (dot(beta, beta) < 1e-6)
        return 1.0;
    vec3 mid = 0.5 * (pA + pB) - u_relativity_observer_pos.xyz;
    float len2 = dot(mid, mid);
    if (len2 < 1e-6)
        return 8.0;
    vec3 dir = mid * inversesqrt(len2);
    return clamp(1.0 / max(getRelativityGamma() * (1.0 + dot(beta, dir)),
        0.125), 0.5, 8.0);
}

// If no point of a triangle can be on the screen, so that it needs no triangles
// at all. This is not decided from the warped corners, because the middle of a
// warped triangle can be seen when its corners can't. The triangle is in a
// sphere instead, whose directions fill a cone. The aberration makes another
// exact cone out of it and keeps all distances to the observer.
// The near and far plane are not tested, as they differ in OpenGL and Vulkan.
bool isPatchInvisible(vec3 p0, vec3 p1, vec3 p2, vec3 object_velocity,
                      float disable_relativity_visual)
{
    // Left, right, bottom and top side of the visible volume, and the plane of
    // the camera. Points with a positive value are on the visible side.
    mat4 rows = transpose(u_projection_view_matrix);
    vec4 planes[5] = vec4[](rows[3] + rows[0], rows[3] - rows[0],
        rows[3] + rows[1], rows[3] - rows[1], rows[3]);

    vec3 centre = (p0 + p1 + p2) / 3.0;
    float radius = sqrt(max(dot(p0 - centre, p0 - centre),
        max(dot(p1 - centre, p1 - centre), dot(p2 - centre, p2 - centre))));

    vec3 beta = getRelativityBetaVector();
    float beta2 = dot(beta, beta);
    bool warped = getRelativisticVisualFade(centre, object_velocity,
        disable_relativity_visual) > 0.0;
    // Each point of a moving object is seen where it was at another time
    if (warped && dot(object_velocity, object_velocity) > 1e-8)
        return false;

    if (!warped || beta2 < 1e-6)
    {
        float margin = 0.1 + 0.05 * radius;
        for (int i = 0; i < 5; i++)
        {
            float nearest = max(dot(planes[i].xyz, p0), max(
                dot(planes[i].xyz, p1), dot(planes[i].xyz, p2))) + planes[i].w;
            if (nearest < -margin * length(planes[i].xyz))
                return true;
        }
        return false;
    }

    radius = radius * 1.02 + 0.02;
    vec3 observer = u_relativity_observer_pos.xyz;
    vec3 axis = centre - observer;
    float dist = length(axis);
    float gamma = getRelativityGamma();
    // All directions are possible close to the observer. The cone is only exact
    // if gamma belongs to beta, which is not so while the direction is unknown.
    if (dist <= radius * 1.01 ||
        abs(gamma * gamma * (1.0 - beta2) - 1.0) > 0.02)
        return false;
    axis /= dist;
    float cone_sin = radius / dist;
    float cone_cos = sqrt(1.0 - cone_sin * cone_sin);

    // The condition dot(axis, direction) >= cone_cos has the same form for each
    // observer if (cone_cos, axis) is transformed like a four-vector.
    float along = dot(beta, axis);
    vec3 seen_axis = axis + beta *
        (gamma * cone_cos + gamma * gamma / (gamma + 1.0) * along);
    float seen_length = length(seen_axis);
    seen_axis /= seen_length;
    cone_cos = clamp(gamma * (cone_cos + along) / seen_length, -1.0, 1.0);
    cone_sin = min(cone_sin / seen_length, 1.0);

    float margin = 0.05 + 0.01 * dist;
    for (int i = 0; i < 5; i++)
    {
        float plane_length = length(planes[i].xyz);
        // An orthographic camera has no plane in front of it
        if (plane_length < 1e-6)
            continue;
        float c = dot(planes[i].xyz, seen_axis) / plane_length;
        // Cosine between the plane's normal and the nearest direction of the cone
        float reach = c >= cone_cos ? 1.0 :
            c * cone_cos + sqrt(max(1.0 - c * c, 0.0)) * cone_sin;
        reach *= reach > 0.0 ? dist + radius : dist - radius;
        if ((dot(planes[i].xyz, observer) + planes[i].w) / plane_length +
            reach < -margin)
            return true;
    }
    return false;
}
