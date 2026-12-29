#ifndef RELATIVITY_VISUALS_ENABLED
#define RELATIVITY_VISUALS_ENABLED
bool relativityVisualsEnabled()
{
    return u_relativity_params.x > 0.5;
}
#endif

vec4 applyRelativisticVisualPosition(vec4 world_position, vec3 object_velocity,
                                     float visual_fade);

float getRelativisticVisualFade(vec3 world_position, vec3 object_velocity)
{
    if (!relativityVisualsEnabled())
        return 0.0;
    return 1.0;
}

float getRelativisticVisualFade(vec3 world_position, vec3 object_velocity,
                                float disable_relativity_visual)
{
    if (disable_relativity_visual > 0.5)
        return 0.0;

    return getRelativisticVisualFade(world_position, object_velocity);
}

vec3 getRelativityBetaVector()
{
    return u_relativity_beta.xyz;
}

float getRelativityCLight()
{
    return max(u_relativity_beta.w, 0.0);
}

float getRelativityGamma()
{
    return max(u_relativity_params.z, 1.0);
}

float getRelativityInverseGamma()
{
    float inv_gamma = u_relativity_params.w;
    return inv_gamma > 0.0 ? inv_gamma : 1.0;
}

// Observed frequency of the light of a moving object divided by the emitted one,
// or 0 if it is not known. relativity_flag is -1 - doppler for karts and
// projectiles, and 0.25 + log2(doppler) / 25 for other objects, which are not
// contracted. See getDopplerFlag in sp_base.cpp.
float getObjectDoppler(float relativity_flag)
{
    if (relativity_flag < -1.01)
        return -1.0 - relativity_flag;
    if (relativity_flag > 0.1 && relativity_flag < 0.4)
        return exp2((relativity_flag - 0.25) * 25.0);
    return 0.0;
}

// Tells the fragment shader the frequency by adding a number to the alpha of the
// vertex color, see doppler_mark.frag.
float getMarkedAlpha(float alpha, float relativity_flag)
{
    float doppler = getObjectDoppler(relativity_flag);
    if (doppler < 0.01 || !relativityVisualsEnabled() ||
        u_relativity_params.y < 1.0005 || u_relativity_params.y > 2.5)
        return alpha;
    float steps = floor(log2(doppler) * 10.0 + 0.5);
    float mark = abs(steps) < 0.5 ? 49.0 : clamp(steps + 25.0, 1.0, 48.0);
    return min(alpha, 1.0) + 2.0 * mark;
}

// Without advanced lighting there is no final pass that shifts the colors. Then
// only moving objects are tinted. This is not the real spectrum, and it is
// limited, so that karts can still be recognised.
// If the colors of light are turned off, only karts that are frozen at the horizon
// of a black hole have a frequency. Their last light glows red.
vec3 getKartDopplerTint(float relativity_flag)
{
    float doppler = getObjectDoppler(relativity_flag);
    if (doppler < 0.01 || !relativityVisualsEnabled() ||
        (u_relativity_params.y > 1.0005 && u_relativity_params.y < 2.5))
        return vec3(1.0);
    if (u_relativity_params.y < 1.0005)
        return mix(vec3(1.0), vec3(2.6, 0.5, 0.1),
                   clamp(-log2(doppler), 0.0, 1.0));
    float shift = clamp(log2(doppler), -1.3, 1.3);
    return exp2(shift * vec3(0.05, 0.5, 1.05));
}

// Lorentz contraction of an object that moves with object_velocity, if
// relativity_flag is -1 or less. The mesh has the length measured on the object itself, but
// positions in the world frame are needed here. Everything is contracted around
// origin, and the CPU already contracted origin around the centre of the whole
// object. Same as Relativity::contractMovingOffset.
// In the frame of the winner (see PhotoFinish) the flag is 2 + the length of the
// object along its velocity, because the view matrix contracts everything.
vec3 contractMovingObject(vec3 world_position, vec3 origin,
                          vec3 object_velocity, float relativity_flag)
{
    float c_light = max(u_relativity_beta.w, 0.0);
    float speed2 = dot(object_velocity, object_velocity);
    if (relativity_flag > 2.0 && speed2 > 1e-6)
        return world_position + object_velocity * (relativity_flag - 3.0) *
            (dot(object_velocity, world_position - origin) / speed2);
    if (relativity_flag > -0.5 || !relativityVisualsEnabled() ||
        c_light <= 1e-6 || speed2 < 1e-6)
        return world_position;
    float beta2 = min(speed2 / (c_light * c_light), 0.998);
    float factor = (1.0 - sqrt(1.0 - beta2)) / speed2;
    vec3 offset = world_position - origin;
    return world_position - object_velocity *
        (dot(object_velocity, offset) * factor);
}

// Turns a vector around the axle of a wheel, forwards if angle is positive
vec3 turnAroundAxle(vec3 vector, vec3 axle, float angle)
{
    vec3 along = axle * dot(axle, vector);
    return along + (vector - along) * cos(angle) +
        cross(axle, vector) * sin(angle);
}

// How far a point of a rolling wheel has to be turned around its axle, because
// the light of different points of the wheel that is seen at the same time was
// emitted at different times. In the frame of the axle the wheel is a circle
// that turns with v / radius (it rolls on the road without slipping), so only
// the distance of each point to the observer matters there. For somebody at the
// side of the road this bends the spokes and moves them together at the top,
// where the wheel is faster than the kart. offset is the position relative to
// the centre of the wheel without contraction. wheel is 8192 + 10000 * radius,
// negated when driving backwards. Smaller and larger numbers are not wheels.
float getWheelTwist(vec3 offset, vec3 origin, vec3 axle,
                        vec3 object_velocity, float relativity_flag, int wheel)
{
    float radius = (abs(float(wheel)) - 8192.0) * 0.0001;
    float c_light = getRelativityCLight();
    float speed2 = dot(object_velocity, object_velocity);
    if (radius < 0.005 || radius > 0.8 || relativity_flag > -0.5 ||
        !relativityVisualsEnabled() || c_light <= 1e-6 || speed2 < 1e-6)
        return 0.0;
    float beta2 = min(speed2 / (c_light * c_light), 0.998);
    float gamma = 1.0 / sqrt(1.0 - beta2);
    // The observer in the frame of the axle
    vec3 observer = u_relativity_observer_pos.xyz - origin;
    observer += object_velocity *
        ((gamma - 1.0) * dot(object_velocity, observer) / speed2);
    float centre_distance = length(observer);
    float rolling_beta = length(object_velocity -
        axle * dot(axle, object_velocity)) * sqrt(beta2 / speed2);
    float k = rolling_beta / (wheel < 0 ? -radius : radius);
    // Newton's method, because turning a point changes its distance, too
    float angle = 0.0;
    for (int i = 0; i < 5; i++)
    {
        vec3 point = turnAroundAxle(offset, axle, angle);
        vec3 to_point = point - observer;
        float to_distance = max(length(to_point), 1e-4);
        float error = angle + k * (dot(point, point) -
            2.0 * dot(point, observer)) / (to_distance + centre_distance);
        float slope = 1.0 + k * dot(to_point, cross(axle, point)) / to_distance;
        angle = clamp(angle - error / max(slope, 0.05), -3.2, 3.2);
    }
    return angle;
}

// NOTE: apart from moving rigid objects, whose meshes are first converted to the
// world frame above, this pipeline applies no explicit Lorentz contraction
// to positions, normals or tangents. What a camera photographs is fully
// described by retarded (emission-time) positions plus aberration of the
// incoming ray directions (Terrell-Penrose); coordinate contraction is a
// simultaneity statement and adding it on top double-counts the effect.
// Light transport happens in the world frame, so lighting keeps world normals.

vec3 worldDirectionToObserverDirection(vec3 world_direction)
{
    vec3 beta_vector = getRelativityBetaVector();
    float beta2 = dot(beta_vector, beta_vector);
    if (!relativityVisualsEnabled() || beta2 < 1e-6)
        return world_direction;

    float gamma = getRelativityGamma();
    float beta_dot = dot(beta_vector, world_direction);
    float denominator = 1.0 + beta_dot;
    if (abs(denominator) < 1e-5)
        return world_direction;

    vec3 observer_direction =
        world_direction / gamma +
        (((gamma / (gamma + 1.0)) * beta_dot) + 1.0) * beta_vector;

    observer_direction /= denominator;
    float dir_length2 = dot(observer_direction, observer_direction);
    if (dir_length2 < 1e-8)
        return world_direction;
    return observer_direction * inversesqrt(dir_length2);
}

vec3 transformObserverRayToWorldDirection(vec3 observer_direction)
{
    float observer_length2 = dot(observer_direction, observer_direction);
    if (observer_length2 < 1e-8)
        return observer_direction;

    vec3 beta_vector = getRelativityBetaVector();
    float beta2 = dot(beta_vector, beta_vector);
    if (!relativityVisualsEnabled() || beta2 < 1e-6)
        return observer_direction * inversesqrt(observer_length2);

    vec3 normalized_direction =
        observer_direction * inversesqrt(observer_length2);
    float gamma = getRelativityGamma();
    float beta_dot = dot(beta_vector, normalized_direction);
    float denominator = 1.0 - beta_dot;
    if (abs(denominator) < 1e-5)
        return normalized_direction;

    vec3 world_direction =
        normalized_direction / gamma +
        (((gamma / (gamma + 1.0)) * beta_dot) - 1.0) * beta_vector;
    world_direction /= denominator;
    float world_length2 = dot(world_direction, world_direction);
    if (world_length2 < 1e-8)
        return normalized_direction;
    return world_direction * inversesqrt(world_length2);
}

vec4 applyRelativisticVisualPosition(vec4 world_position)
{
    return applyRelativisticVisualPosition(world_position, vec3(0.0), 1.0);
}

vec3 getRelativisticEmissionRelativePosition(vec3 relative,
                                             vec3 object_velocity)
{
    float c_light = getRelativityCLight();
    if (!relativityVisualsEnabled() || c_light <= 1e-6)
        return relative;

    float speed2 = dot(object_velocity, object_velocity);
    if (speed2 <= 1e-8)
        return relative;

    float c2 = c_light * c_light;
    float a = speed2 - c2;
    if (abs(a) < 1e-6)
        return relative;

    float b = dot(relative, object_velocity);
    float c = dot(relative, relative);
    float discriminant = b * b - a * c;
    if (discriminant < 0.0)
        return relative;

    // The equation a*t^2 + 2*b*t + c = 0 has two roots; one retarded (past
    // emission) and one advanced (future). The physical retarded time is the
    // largest negative root — the most recent past emission event. Consider
    // both roots, matching the CPU implementation in relativity_math.cpp.
    float sqrt_disc = sqrt(discriminant);
    float root0 = (-b + sqrt_disc) / a;
    float root1 = (-b - sqrt_disc) / a;
    bool valid0 = root0 <= 0.0 && root0 >= -1000.0;
    bool valid1 = root1 <= 0.0 && root1 >= -1000.0;
    if (!valid0 && !valid1)
        return relative;
    float emission_dt = valid0 && valid1 ?
        max(root0, root1) : (valid0 ? root0 : root1);
    return relative + object_velocity * emission_dt;
}

vec4 applyRelativisticVisualPosition(vec4 world_position, vec3 object_velocity,
                                     float visual_fade)
{
    if (!relativityVisualsEnabled() || visual_fade <= 1e-4)
        return world_position;

    vec3 relative = world_position.xyz - u_relativity_observer_pos.xyz;
    float distance2 = dot(relative, relative);
    if (distance2 < 1e-6)
        return world_position;

    relative = getRelativisticEmissionRelativePosition(relative,
        object_velocity);
    distance2 = dot(relative, relative);
    if (distance2 < 1e-6)
        return vec4(u_relativity_observer_pos.xyz, 1.0);

    float distance = sqrt(distance2);
    vec3 world_direction = relative / distance;
    vec3 observer_direction =
        worldDirectionToObserverDirection(world_direction);
    vec3 observer_relative = observer_direction * distance;
    vec3 blended_relative = mix(relative, observer_relative,
        clamp(visual_fade, 0.0, 1.0));
    return vec4(u_relativity_observer_pos.xyz + blended_relative, 1.0);
}
