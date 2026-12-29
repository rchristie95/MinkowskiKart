// relativity_visual.h  (MSL port of data/shaders/utils/relativity_visual.vert)
//
// Terrell-Penrose retarded-position + relativistic aberration used by the
// vertex stage to displace world-space geometry into the observer frame. This
// is the signature visual effect, so the math here is a byte-for-byte port of
// the GLSL: same branch guards, same epsilons, same operation order. GLSL
// inversesqrt() is spelled rsqrt() in MSL (identical semantics). The only
// structural change from GLSL is that the camera UBO is passed explicitly as
// `constant CameraBuffer& u_camera` instead of being a global block; the
// field aliases in relativity_bridge.h make the bodies read identically.
//
// Include order:
//     #include "../shared/relativity_bridge.h"   // CameraBuffer + u_* aliases
//     #include "../common/relativity_visual.h"

#ifndef GE_METAL_RELATIVITY_VISUAL_H
#define GE_METAL_RELATIVITY_VISUAL_H

#include <metal_stdlib>
using namespace metal;

// ---------------------------------------------------------------------------
// Accessors (mirror the GLSL helpers of the same name)
// ---------------------------------------------------------------------------
inline bool relativityVisualsEnabled(constant CameraBuffer& u_camera)
{
    return u_relativity_params.x > 0.5;
}

inline float3 getRelativityBetaVector(constant CameraBuffer& u_camera)
{
    return u_relativity_beta.xyz;
}

inline float getRelativityCLight(constant CameraBuffer& u_camera)
{
    return max(u_relativity_beta.w, 0.0);
}

inline float getRelativityGamma(constant CameraBuffer& u_camera)
{
    return max(u_relativity_params.z, 1.0);
}

inline float getRelativityInverseGamma(constant CameraBuffer& u_camera)
{
    float inv_gamma = u_relativity_params.w;
    return inv_gamma > 0.0 ? inv_gamma : 1.0;
}

// ---------------------------------------------------------------------------
// getRelativisticVisualFade
//
// GLSL had two overloads sharing a name; MSL cannot overload on a trailing
// float alone without ambiguity against the 2-arg form when a default is used,
// so the disable-flag form is named explicitly. Behaviour is identical.
// ---------------------------------------------------------------------------
inline float getRelativisticVisualFade(constant CameraBuffer& u_camera,
                                       float3 world_position,
                                       float3 object_velocity)
{
    if (!relativityVisualsEnabled(u_camera))
        return 0.0;
    return 1.0;
}

inline float getRelativisticVisualFade(constant CameraBuffer& u_camera,
                                       float3 world_position,
                                       float3 object_velocity,
                                       float disable_relativity_visual)
{
    if (disable_relativity_visual > 0.5)
        return 0.0;

    return getRelativisticVisualFade(u_camera, world_position, object_velocity);
}

// ---------------------------------------------------------------------------
// getObjectDoppler, getMarkedAlpha and getKartDopplerTint: color of a moving
// object, see relativity_visual.vert and doppler_mark.h
// ---------------------------------------------------------------------------
inline float getObjectDoppler(float relativity_flag)
{
    if (relativity_flag < -1.01)
        return -1.0 - relativity_flag;
    if (relativity_flag > 0.1 && relativity_flag < 0.4)
        return exp2((relativity_flag - 0.25) * 25.0);
    return 0.0;
}

inline float getMarkedAlpha(constant CameraBuffer& u_camera, float alpha,
                            float relativity_flag)
{
    float doppler = getObjectDoppler(relativity_flag);
    if (doppler < 0.01 || !relativityVisualsEnabled(u_camera) ||
        u_relativity_params.y < 1.0005 || u_relativity_params.y > 2.5)
        return alpha;
    float steps = floor(log2(doppler) * 10.0 + 0.5);
    float mark = abs(steps) < 0.5 ? 49.0 : clamp(steps + 25.0, 1.0, 48.0);
    return min(alpha, 1.0) + 2.0 * mark;
}

inline float3 getKartDopplerTint(constant CameraBuffer& u_camera,
                                 float relativity_flag)
{
    float doppler = getObjectDoppler(relativity_flag);
    if (doppler < 0.01 || !relativityVisualsEnabled(u_camera) ||
        (u_relativity_params.y > 1.0005 && u_relativity_params.y < 2.5))
        return float3(1.0);
    if (u_relativity_params.y < 1.0005)
        return mix(float3(1.0), float3(2.6, 0.5, 0.1),
                   clamp(-log2(doppler), 0.0, 1.0));
    float shift = clamp(log2(doppler), -1.3, 1.3);
    return exp2(shift * float3(0.05, 0.5, 1.05));
}

// ---------------------------------------------------------------------------
// contractMovingObject: Lorentz contraction of parts of karts (flag <= -1 or > 2), see
// relativity_visual.vert
// ---------------------------------------------------------------------------
inline float3 contractMovingObject(constant CameraBuffer& u_camera,
                                   float3 world_position, float3 origin,
                                   float3 object_velocity,
                                   float relativity_flag)
{
    float c_light = getRelativityCLight(u_camera);
    float speed2 = dot(object_velocity, object_velocity);
    if (relativity_flag > 2.0 && speed2 > 1e-6)
        return world_position + object_velocity * (relativity_flag - 3.0) *
            (dot(object_velocity, world_position - origin) / speed2);
    if (relativity_flag > -0.5 || !relativityVisualsEnabled(u_camera) ||
        c_light <= 1e-6 || speed2 < 1e-6)
        return world_position;
    float beta2 = min(speed2 / (c_light * c_light), 0.998);
    float factor = (1.0 - sqrt(1.0 - beta2)) / speed2;
    float3 offset = world_position - origin;
    return world_position - object_velocity *
        (dot(object_velocity, offset) * factor);
}

// Turns a vector around the axle of a wheel, forwards if angle is positive
inline float3 turnAroundAxle(float3 vector, float3 axle, float angle)
{
    float3 along = axle * dot(axle, vector);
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
inline float getWheelTwist(constant CameraBuffer& u_camera, float3 offset, float3 origin, float3 axle,
                        float3 object_velocity, float relativity_flag, int wheel)
{
    float radius = (abs(float(wheel)) - 8192.0) * 0.0001;
    float c_light = getRelativityCLight(u_camera);
    float speed2 = dot(object_velocity, object_velocity);
    if (radius < 0.005 || radius > 0.8 || relativity_flag > -0.5 ||
        !relativityVisualsEnabled(u_camera) || c_light <= 1e-6 || speed2 < 1e-6)
        return 0.0;
    float beta2 = min(speed2 / (c_light * c_light), 0.998);
    float gamma = 1.0 / sqrt(1.0 - beta2);
    // The observer in the frame of the axle
    float3 observer = u_relativity_observer_pos.xyz - origin;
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
        float3 point = turnAroundAxle(offset, axle, angle);
        float3 to_point = point - observer;
        float to_distance = max(length(to_point), 1e-4);
        float error = angle + k * (dot(point, point) -
            2.0 * dot(point, observer)) / (to_distance + centre_distance);
        float slope = 1.0 + k * dot(to_point, cross(axle, point)) / to_distance;
        angle = clamp(angle - error / max(slope, 0.05), -3.2, 3.2);
    }
    return angle;
}

// NOTE: this pipeline intentionally applies no explicit Lorentz contraction
// to positions, normals or tangents. What a camera photographs is fully
// described by retarded (emission-time) positions plus aberration of the
// incoming ray directions (Terrell-Penrose); coordinate contraction is a
// simultaneity statement and adding it on top double-counts the effect.
// Light transport happens in the world frame, so lighting keeps world normals.

// ---------------------------------------------------------------------------
// worldDirectionToObserverDirection: relativistic aberration of a unit ray
// ---------------------------------------------------------------------------
inline float3 worldDirectionToObserverDirection(
    constant CameraBuffer& u_camera, float3 world_direction)
{
    float3 beta_vector = getRelativityBetaVector(u_camera);
    float beta2 = dot(beta_vector, beta_vector);
    if (!relativityVisualsEnabled(u_camera) || beta2 < 1e-6)
        return world_direction;

    float gamma = getRelativityGamma(u_camera);
    float beta_dot = dot(beta_vector, world_direction);
    float denominator = 1.0 + beta_dot;
    if (abs(denominator) < 1e-5)
        return world_direction;

    float3 observer_direction =
        world_direction / gamma +
        (((gamma / (gamma + 1.0)) * beta_dot) + 1.0) * beta_vector;

    observer_direction /= denominator;
    float dir_length2 = dot(observer_direction, observer_direction);
    if (dir_length2 < 1e-8)
        return world_direction;
    return observer_direction * rsqrt(dir_length2);
}

// ---------------------------------------------------------------------------
// transformObserverRayToWorldDirection: inverse aberration (observer -> world)
// ---------------------------------------------------------------------------
inline float3 transformObserverRayToWorldDirection(
    constant CameraBuffer& u_camera, float3 observer_direction)
{
    float observer_length2 = dot(observer_direction, observer_direction);
    if (observer_length2 < 1e-8)
        return observer_direction;

    float3 beta_vector = getRelativityBetaVector(u_camera);
    float beta2 = dot(beta_vector, beta_vector);
    if (!relativityVisualsEnabled(u_camera) || beta2 < 1e-6)
        return observer_direction * rsqrt(observer_length2);

    float3 normalized_direction =
        observer_direction * rsqrt(observer_length2);
    float gamma = getRelativityGamma(u_camera);
    float beta_dot = dot(beta_vector, normalized_direction);
    float denominator = 1.0 - beta_dot;
    if (abs(denominator) < 1e-5)
        return normalized_direction;

    float3 world_direction =
        normalized_direction / gamma +
        (((gamma / (gamma + 1.0)) * beta_dot) - 1.0) * beta_vector;
    world_direction /= denominator;
    float world_length2 = dot(world_direction, world_direction);
    if (world_length2 < 1e-8)
        return normalized_direction;
    return world_direction * rsqrt(world_length2);
}

// ---------------------------------------------------------------------------
// getRelativisticEmissionRelativePosition: retarded (emission-time) position
//
// Solves the light-cone quadratic for the emission time offset and shifts the
// relative position back along the object's velocity to where it was when the
// now-arriving light left it.
// ---------------------------------------------------------------------------
inline float3 getRelativisticEmissionRelativePosition(
    constant CameraBuffer& u_camera, float3 relative,
    float3 object_velocity)
{
    float c_light = getRelativityCLight(u_camera);
    if (!relativityVisualsEnabled(u_camera) || c_light <= 1e-6)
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

    float emission_dt = (-b + sqrt(discriminant)) / a;
    if (emission_dt > 0.0 || emission_dt < -1000.0)
        return relative;

    return relative + object_velocity * emission_dt;
}

// ---------------------------------------------------------------------------
// applyRelativisticVisualPosition: full retarded-position + aberration warp
// ---------------------------------------------------------------------------
inline float4 applyRelativisticVisualPosition(
    constant CameraBuffer& u_camera, float4 world_position,
    float3 object_velocity, float visual_fade)
{
    if (!relativityVisualsEnabled(u_camera) || visual_fade <= 1e-4)
        return world_position;

    float3 relative = world_position.xyz - u_relativity_observer_pos.xyz;
    float distance2 = dot(relative, relative);
    if (distance2 < 1e-6)
        return world_position;

    relative = getRelativisticEmissionRelativePosition(u_camera, relative,
        object_velocity);
    distance2 = dot(relative, relative);
    if (distance2 < 1e-6)
        return float4(u_relativity_observer_pos.xyz, 1.0);

    float distance = sqrt(distance2);
    float3 world_direction = relative / distance;
    float3 observer_direction =
        worldDirectionToObserverDirection(u_camera, world_direction);
    float3 observer_relative = observer_direction * distance;
    float3 blended_relative = mix(relative, observer_relative,
        clamp(visual_fade, 0.0, 1.0));
    return float4(u_relativity_observer_pos.xyz + blended_relative, 1.0);
}

// Convenience overload matching the GLSL zero-velocity default.
inline float4 applyRelativisticVisualPosition(
    constant CameraBuffer& u_camera, float4 world_position)
{
    return applyRelativisticVisualPosition(u_camera, world_position,
        float3(0.0), 1.0);
}

#endif // GE_METAL_RELATIVITY_VISUAL_H
