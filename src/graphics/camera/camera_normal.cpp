//
//  MinkowskiKart - a fun racing game with go-kart
//  Copyright (C) 2004-2015 Steve Baker <sjbaker1@airmail.net>
//  Copyright (C) 2006-2015 MinkowskiKart-Team, Steve Baker
//
//  This program is free software; you can redistribute it and/or
//  modify it under the terms of the GNU General Public License
//  as published by the Free Software Foundation; either version 3
//  of the License, or (at your option) any later version.
//
//  This program is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU General Public License for more details.
//
//  You should have received a copy of the GNU General Public License
//  along with this program; if not, write to the Free Software
//  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

#include "graphics/camera/camera_normal.hpp"

#include "audio/sfx_manager.hpp"
#include "config/stk_config.hpp"
#include "config/user_config.hpp"
#include "graphics/irr_driver.hpp"
#include "graphics/sp/sp_base.hpp"
#include "input/device_manager.hpp"
#include "input/input_manager.hpp"
#include "input/multitouch_device.hpp"
#include "karts/abstract_kart.hpp"
#include "karts/explosion_animation.hpp"
#include "karts/kart.hpp"
#include "karts/kart_model.hpp"
#include "karts/kart_properties.hpp"
#include "karts/rescue_animation.hpp"
#include "karts/skidding.hpp"
#include "karts/swallowed_animation.hpp"
#include "modes/soccer_world.hpp"
#include "modes/tutorial_world.hpp"
#include "physics/btKart.hpp"
#include "physics/triangle_mesh.hpp"
#include "race/race_manager.hpp"
#include "graphics/relativistic_vfx.hpp"
#include "relativity/relativity_math.hpp"
#include "tracks/terrain_info.hpp"
#include "tracks/track.hpp"
#include "tracks/track_object_manager.hpp"
#include "utils/test_env.hpp"
#include <array>
#include <limits>
#include <string>
#include <vector>

std::vector<Vec3> CameraNormal::m_tv_cameras;
float CameraNormal::m_tv_min_delta2 = 9.0f;  // distance min to change camera
float CameraNormal::m_tv_cooldown_default = 0.4f;  // time to change camera

namespace
{

// Near-plane probe (shared by old and new pipelines)
const float RELATIVITY_CLOSE_CHASE_DEFAULT_NEAR_PLANE       = 0.05f;
const float RELATIVITY_CLOSE_CHASE_MIN_NEAR_PLANE           = 0.02f;
const float RELATIVITY_CLOSE_CHASE_NEAR_PLANE_PROBE_DISTANCE = 0.75f;

// Relativity close-chase camera geometry. The camera is fixed to the kart like on
// a rigid stick: it always turns with the kart, and at once.
const float RC_FORWARD_OFFSET = -2.0f;   // 2 m behind kart centre
const float RC_HEIGHT         = 1.0f;    // 1 m above kart centre
const float RC_TARGET_FORWARD = 5.0f;    // look-at point ahead of the kart (m)
const float RC_TARGET_HEIGHT  = 0.5f;    // and its height (m)
// The other views: a drone above the kart, and the eyes of the driver
const float RC_DRONE_BASE     = 0.75f;   // height without its angle (m)
const float RC_COCKPIT_PITCH  = 0.20f;   // the driver looks down a bit (rad)
const float RC_CLEARANCE      = 0.34f;   // minimum distance from apparent road
const float RC_STEEP_EXTRA    = 0.36f;   // extra clearance on steep normals (m)
const float RC_TELEPORT       = 10.0f;   // no smoothing if the kart moves this far (m)
const float RC_MIN_UP_OFFSET      = 0.95f;
// With the option for a steady camera: how long the view needs to follow a bump (s)
const float RC_STEADY_TIME        = 0.15f;
// Where gravity is tilted along the road: how long the view needs to follow (s)
const float GRAVITY_TILT_TIME         = 0.35f;
// If the player doesn't want to fall into black holes, the camera keeps this distance
// from their centre (m), and needs this time to get there (s)
const float BLACK_HOLE_DISTANCE   = 6.0f;
const float BLACK_HOLE_TIME       = 0.3f;

const float RESCUE_DROPOFF_DISTANCE_BOOST = 3.25f;
const float RESCUE_DROPOFF_HEIGHT_BOOST   = 2.25f;
const float RESCUE_DROPOFF_PITCH_BOOST    = 14.0f * DEGREE_TO_RAD;
const float RESCUE_DROPOFF_FOV_BOOST      = 0.32f;
const float RESCUE_BASE_CAMERA_BLEND      = 0.38f;
// After a big impact: largest angle in radians, and how fast it stops (1/s)
const float SHAKE_ANGLE                   = 0.035f;
const float SHAKE_DECAY                   = 4.5f;
// How far the player can turn the view up or down, in radians
const float LOOK_MAX_PITCH                = 1.2f;
// Close enough to stay in the undistorted region around the kart
const float RESCUE_FORWARD_OFFSET         = -2.75f;
const float RESCUE_HEIGHT                 = 1.65f;
const float RESCUE_TARGET_HEIGHT          = 1.2f;
const float FIXED_CLOSE_CHASE_MIN_DISTANCE = 2.4f;

float clamp01(float value)
{
    return std::max(0.0f, std::min(value, 1.0f));
}   // clamp01

bool useRelativityCloseChase(Camera::Mode mode)
{
    return Relativity::isEnabled() && mode == Camera::CM_NORMAL;
}   // useRelativityCloseChase

btVector3 toBt(const core::vector3df& v)
{
    return btVector3(v.X, v.Y, v.Z);
}   // toBt

core::vector3df normalizedOrDefault(const core::vector3df& v,
                                    const core::vector3df& fallback)
{
    if (v.getLengthSQ() <= 1.0e-6f)
        return fallback;

    core::vector3df result(v);
    result.normalize();
    return result;
}   // normalizedOrDefault

btVector3 normalizedOrDefault(const btVector3& v, const btVector3& fallback)
{
    if (v.length2() <= btScalar(1.0e-6f))
        return fallback;

    btVector3 result(v);
    result.normalize();
    return result;
}   // normalizedOrDefault

bool castDriveableSurfaceRay(const btVector3& from, const btVector3& to,
                             btVector3* hit_point, btVector3* hit_normal)
{
    Track* track = Track::getCurrentTrack();
    if (!track)
        return false;

    const Material* material = NULL;
    btVector3 point(0.0f, 0.0f, 0.0f);
    btVector3 normal(0.0f, 1.0f, 0.0f);

    bool hit = track->getTriangleMesh().castRay(from, to, &point, &material,
                                                &normal, true);
    TrackObjectManager* object_manager = track->getTrackObjectManager();
    if (object_manager)
    {
        hit = object_manager->castRay(from, to, &point, &material, &normal,
                                      true) || hit;
    }

    if (!hit)
        return false;

    if (normal.length2() <= btScalar(1.0e-6f))
        normal = btVector3(0.0f, 1.0f, 0.0f);
    else
        normal.normalize();

    if (hit_point)
        *hit_point = point;
    if (hit_normal)
        *hit_normal = normal;
    return true;
}   // castDriveableSurfaceRay

bool castCameraSurfaceRay(const Kart* observer_kart,
                          const btVector3& observer_position,
                          const btVector3& from,
                          const btVector3& to,
                          btVector3* hit_point,
                          btVector3* hit_normal)
{
    if (Relativity::isEnabled() && observer_kart)
    {
        Relativity::ApparentSurfaceHit hit;
        if (!Relativity::castApparentDriveableRay(observer_kart,
            observer_position, from, to, &hit, true))
        {
            return false;
        }

        if (hit_point)
            *hit_point = hit.m_apparent_point;
        if (hit_normal)
        {
            *hit_normal = normalizedOrDefault(
                hit.m_apparent_normal, btVector3(0.0f, 1.0f, 0.0f));
        }
        return true;
    }

    return castDriveableSurfaceRay(from, to, hit_point, hit_normal);
}   // castCameraSurfaceRay

float getSurfaceAwareNearPlane(const core::vector3df& eye_position,
                               const core::vector3df& view_direction)
{
    const btVector3 from = toBt(eye_position);
    const btVector3 to = from + toBt(normalizedOrDefault(
        view_direction, core::vector3df(0.0f, 0.0f, 1.0f))) *
        RELATIVITY_CLOSE_CHASE_NEAR_PLANE_PROBE_DISTANCE;

    btVector3 hit_point;
    btVector3 hit_normal;
    if (!castDriveableSurfaceRay(from, to, &hit_point, &hit_normal))
        return RELATIVITY_CLOSE_CHASE_DEFAULT_NEAR_PLANE;

    const float hit_distance = (hit_point - from).length();
    return std::max(RELATIVITY_CLOSE_CHASE_MIN_NEAR_PLANE,
                    std::min(RELATIVITY_CLOSE_CHASE_DEFAULT_NEAR_PLANE,
                             hit_distance * 0.5f));
}   // getSurfaceAwareNearPlane

float getCameraSurfaceAwareNearPlane(const Kart* observer_kart,
                                     const btVector3& eye_position,
                                     const btVector3& view_direction)
{
    const btVector3 direction =
        normalizedOrDefault(view_direction, btVector3(0.0f, 0.0f, 1.0f));
    const btVector3 to = eye_position +
        direction * RELATIVITY_CLOSE_CHASE_NEAR_PLANE_PROBE_DISTANCE;

    btVector3 hit_point;
    btVector3 hit_normal;
    if (!castCameraSurfaceRay(observer_kart, eye_position, eye_position, to,
                              &hit_point, &hit_normal))
    {
        return RELATIVITY_CLOSE_CHASE_DEFAULT_NEAR_PLANE;
    }

    const float hit_distance = (hit_point - eye_position).length();
    return std::max(RELATIVITY_CLOSE_CHASE_MIN_NEAR_PLANE,
                    std::min(RELATIVITY_CLOSE_CHASE_DEFAULT_NEAR_PLANE,
                             hit_distance * 0.5f));
}   // getCameraSurfaceAwareNearPlane

float getSmoothAlpha(float dt, float time_constant)
{
    if (time_constant <= 1.0e-4f)
        return 1.0f;
    return clamp01(1.0f - expf(-dt / time_constant));
}   // getSmoothAlpha

/** During a rescue more of the track is seen, but not if the player wants a steady
 *  camera, since a changing field of view can make people sick.
 *  \return Factor for the field of view. */
float getRescueFov(float blend)
{
    return UserConfigParams::m_steady_camera ? 1.0f :
        1.0f + RESCUE_DROPOFF_FOV_BOOST * blend;
}   // getRescueFov

/** Returns the transform of a scene node as it is drawn, but without its scale. */
core::matrix4 getUnscaledTransform(const scene::ISceneNode* node)
{
    core::matrix4 transform;
    transform.setRotationDegrees(node->getRotation());
    transform.setTranslation(node->getPosition());
    return transform;
}   // getUnscaledTransform

void enforceRelativityCameraClearance(const Kart* observer_kart,
                                      const btVector3& kart_anchor,
                                      const btVector3& support_forward,
                                      const btVector3& support_right,
                                      const btVector3& support_up,
                                      btVector3* position)
{
    if (!observer_kart || !position)
        return;

    btVector3 hit_point;
    btVector3 hit_normal;
    if (castCameraSurfaceRay(observer_kart, *position, kart_anchor, *position,
                             &hit_point, &hit_normal))
    {
        const float normal_y = fabsf(hit_normal.getY());
        const float steepness = 1.0f - clamp01(normal_y);
        const float clearance = RC_CLEARANCE + RC_STEEP_EXTRA * steepness;
        const float support_clearance = ((*position) - hit_point).dot(support_up);
        if (support_clearance < clearance)
            *position += support_up * (clearance - support_clearance);
    }

    const btVector3 from = *position + support_up * 0.08f;
    const std::array<btVector3, 5> probes = {{
        -support_up * 2.1f,
        support_forward * 0.55f - support_up * 1.6f,
        support_forward * 0.25f + support_right * 0.40f - support_up * 1.5f,
        support_forward * 0.25f - support_right * 0.40f - support_up * 1.5f,
        -support_forward * 0.20f - support_up * 1.3f
    }};

    for (size_t i = 0; i < probes.size(); i++)
    {
        if (!castCameraSurfaceRay(observer_kart, *position, from,
                                  *position + probes[i],
                                  &hit_point, &hit_normal))
        {
            continue;
        }

        const float normal_y = fabsf(hit_normal.getY());
        const float steepness = 1.0f - clamp01(normal_y);
        const float clearance = RC_CLEARANCE + RC_STEEP_EXTRA * steepness;
        const float support_clearance = ((*position) - hit_point).dot(support_up);
        if (support_clearance < clearance)
            *position += support_up * (clearance - support_clearance);
    }
}   // enforceRelativityCameraClearance

/** Logs whether the road hides the kart, and the distance to the road. */
void logRescueCamera(const AbstractKart* kart, const btVector3& position,
                     float blend)
{
    const btTransform t = kart->getSmoothedTrans();
    const btVector3 anchor = t(btVector3(0.0f, 0.5f, 0.0f));
    btVector3 hit;
    const bool hidden = castDriveableSurfaceRay(anchor, position, &hit, NULL);
    float nearest = 3.0f;
    for (int i = 0; i < 6; i++)
    {
        const btVector3 direction =
            t.getBasis().getColumn(i / 2) * (i % 2 ? 3.0f : -3.0f);
        if (castDriveableSurfaceRay(position, position + direction, &hit, NULL))
            nearest = std::min(nearest, (float)(hit - position).length());
    }
    Log::info("RescueCamera", "blend %.2f hidden %d nearest %.2f away %.2f "
        "height %.2f", blend, hidden ? 1 : 0, nearest,
        (position - t.getOrigin()).length(),
        (position - t.getOrigin()).dot(t.getBasis().getColumn(1)));
}   // logRescueCamera

Vec3 getCameraTargetOffset(float above_kart)
{
    return Vec3(0.0f, above_kart, 0.0f);
}   // getCameraTargetOffset

Vec3 clampOffsetToRelativityBubble(const Vec3& offset)
{
    if (!Relativity::isEnabled())
        return offset;

    const float relativity_camera_max_offset =
        Relativity::getWarpBubbleRadius() - 0.25f;
    const float length = offset.length();
    if (length <= relativity_camera_max_offset || length <= 0.0001f)
        return offset;

    return offset * (relativity_camera_max_offset / length);
}   // clampOffsetToRelativityBubble

}   // anonymous namespace

// ============================================================================
/** Relativity close-chase camera — v2 rebuilt for turning-uphill clipping.
 *
 *  Five anti-clipping measures layered together:
 *
 *  1. SMOOTHED HEADING — The camera placement heading is smoothed
 *     independently so turns don't cause the desired position to snap to a
 *     new location.  Without this, the exp-smooth takes a straight-line
 *     shortcut through the inside of the turn — right through rising terrain.
 *
 *  2. FAN-OF-RAYS terrain probe — Five rays spread from the kart toward the
 *     camera region (centre, left, right, high-left, high-right).  On a
 *     curved uphill the road surface may flank the direct kart→camera line;
 *     a single ray misses it, but the fan catches it.
 *
 *  3. SURFACE-NORMAL-AWARE clearance — On steep terrain, the fixed Y-axis
 *     clearance is supplemented by a component along the surface normal.
 *     This scales clearance with slope steepness so the camera lifts higher
 *     on steeper uphills where clipping risk is greatest.
 *
 *  4. SWEPT-PATH collision (CCD for the camera) — After smoothing, a ray is
 *     cast from the previous frame's camera position to the new one.  If
 *     terrain lies on this path the camera is pushed above the hit point.
 *     This is equivalent to the report's Continuous Collision Detection
 *     applied to camera movement.
 *
 *  5. VOLUMETRIC post-smooth probe — After smoothing, rays are cast not just
 *     downward but also forward-down and to each side-down.  On a curved
 *     section the terrain can be beside or ahead of the camera, not below it.
 */
void CameraNormal::updateRelativityCamera(float dt)
{
    if (!m_kart) return;
    Kart* kart = dynamic_cast<Kart*>(m_kart);
    if (!kart) return;

    const btVector3 kart_pos = kart->getSmoothedTrans().getOrigin();
    if ((kart_pos - m_rc_kart_pos).length2() > RC_TELEPORT * RC_TELEPORT)
        m_rc_initialized = false;
    m_rc_kart_pos = kart_pos;
    btMatrix3x3 basis = kart->getSmoothedTrans().getBasis();
    const int preset = UserConfigParams::m_camera_present;
    const bool in_cockpit = preset == Camera::CP_COCKPIT && kart->getNode();
    // Other players of a split screen race would see a driver without a head
    if (in_cockpit && m_rescue_camera_blend == 0.0f &&
        RaceManager::get()->getNumLocalPlayers() <= 1)
        kart->getKartModel()->hideHead();
    if (in_cockpit)
    {
        // The driver leans and skids with what is drawn of the kart
        const core::matrix4 model = getUnscaledTransform(kart->getNode());
        for (int i = 0; i < 3; i++)
        {
            for (int j = 0; j < 3; j++)
                basis[i][j] = model[j * 4 + i];
        }
    }
    btVector3 support_right = basis.getColumn(0);
    btVector3 support_up = basis.getColumn(1);
    btVector3 support_forward = basis.getColumn(2);
    if (UserConfigParams::m_steady_camera)
    {
        // An option for people who get motion sick: the view follows bumps and rolls
        // slowly, and in the cockpit it doesn't lean with the driver. It still
        // turns at once, since a delay there would make steering harder. The
        // horizon isn't fixed to the world, because some roads turn over.
        const btMatrix3x3& kart_basis = kart->getSmoothedTrans().getBasis();
        support_up = kart_basis.getColumn(1);
        // Not if the kart turns over, there would be no direction to look to
        if (m_rc_initialized && m_rc_up.dot(support_up) > btScalar(0.3f))
        {
            support_up = normalizedOrDefault(m_rc_up.lerp(support_up,
                getSmoothAlpha(Relativity::getFrameTime(), RC_STEADY_TIME)),
                support_up);
        }
        support_forward = kart_basis.getColumn(2);
        support_forward = normalizedOrDefault(support_forward -
            support_up * support_forward.dot(support_up), support_forward);
        support_right = support_up.cross(support_forward);
    }
    if (!m_rc_initialized)
        m_rc_motion = btVector3(0.0f, 0.0f, 0.0f);
    m_rc_initialized = true;
    if (!m_gravity_tilt.isZero())
    {
        const btMatrix3x3 tilted = getTiltedBasis(btMatrix3x3(
            support_right.getX(), support_up.getX(), support_forward.getX(),
            support_right.getY(), support_up.getY(), support_forward.getY(),
            support_right.getZ(), support_up.getZ(), support_forward.getZ()));
        support_right   = tilted.getColumn(0);
        support_up      = tilted.getColumn(1);
        support_forward = tilted.getColumn(2);
    }
    m_rc_forward = support_forward;
    m_rc_up = support_up;

    // The stick, and where the camera looks to as the player sees it
    btVector3 stick, view;
    if (in_cockpit)
    {
        const btVector3 eye = kart->getKartProperties()->getCockpitEye();
        stick = toBt(kart->getNode()->getPosition()) + basis * eye - kart_pos;
        view = support_forward * cosf(RC_COCKPIT_PITCH) -
            support_up * sinf(RC_COCKPIT_PITCH);
    }
    else if (preset == Camera::CP_STANDARD || preset == Camera::CP_COCKPIT)
    {
        stick = support_forward * RC_FORWARD_OFFSET + support_up * RC_HEIGHT;
        view = support_forward * (RC_TARGET_FORWARD - RC_FORWARD_OFFSET) +
            support_up * (RC_TARGET_HEIGHT - RC_HEIGHT);
    }
    else
    {
        const float angle =
            UserConfigParams::m_camera_forward_up_angle * DEGREE_TO_RAD;
        stick = support_up * (RC_DRONE_BASE + m_distance * tanf(angle)) -
            support_forward * m_distance;
        view = (support_forward * cosf(angle) - support_up * sinf(angle)) * 7.0f;
    }
    const float back = (float)stick.dot(support_forward);
    btVector3 desired = kart_pos + stick;

    // "Camera on a stick": a rigid boom comoving with the kart Lorentz-
    // contracts in the world frame, so the chase offset's component parallel
    // to the velocity shrinks by 1/gamma. Without this the kart's apparent
    // (retarded + aberrated) image sits at its proper distance gamma*L and
    // recedes as speed grows, which reads as the camera zooming out.
    {
        const Relativity::RelativisticState& rstate =
            kart->getRelativisticState();
        const btScalar speed2 = rstate.m_coordinate_velocity.length2();
        if (rstate.m_gamma > 1.0001 && speed2 > btScalar(0.01f))
        {
            btVector3 v_dir = quatRotate(kart->getTurnSinceStep(true),
                rstate.m_coordinate_velocity / btSqrt(speed2));
            // A bump changes the direction suddenly. Smoothed like the view, see
            // getSmoothedVisualDirection.
            if (m_rc_motion.dot(v_dir) > btScalar(0.0f))
            {
                const float blend =
                    std::min(0.40f, 0.16f + (float)rstate.m_beta * 0.22f);
                v_dir = normalizedOrDefault(m_rc_motion.lerp(v_dir, 1.0f -
                    powf(1.0f - blend, Relativity::getFrameTime() * 60.0f)),
                    v_dir);
            }
            m_rc_motion = v_dir;
            const btScalar inv_gamma = btScalar(1.0 / rstate.m_gamma);
            auto contractOffset = [&](const btVector3& offset)
            {
                const btVector3 parallel = v_dir * offset.dot(v_dir);
                return (offset - parallel) + parallel * inv_gamma;
            };
            desired = kart_pos + contractOffset(desired - kart_pos);
        }
        else
        {
            m_rc_motion = btVector3(0.0f, 0.0f, 0.0f);
        }
    }

    const btVector3 kart_anchor =
        kart_pos + support_up * 0.28f + support_forward * 0.08f;

    btVector3 next_pos = desired;
    // Nothing gets between the driver and the kart
    if (!in_cockpit)
    {
        enforceRelativityCameraClearance(kart, kart_anchor, support_forward,
                                         support_right, support_up, &next_pos);

        const float forward_offset = (next_pos - kart_pos).dot(support_forward);
        if (forward_offset < back)
            next_pos += support_forward * (back - forward_offset);

        const float up_offset = (next_pos - kart_pos).dot(support_up);
        if (up_offset < RC_MIN_UP_OFFSET)
            next_pos += support_up * (RC_MIN_UP_OFFSET - up_offset);

        enforceRelativityCameraClearance(kart, kart_anchor, support_forward,
                                         support_right, support_up, &next_pos);
    }

    m_rc_pos = next_pos;
    // A camera that had to go up looks down a bit more
    view -= support_up * (next_pos - desired).dot(support_up);
    m_rc_target = next_pos + view;

    // Compactification tilt: smoothly lock the camera to the horizon when
    // the Calabi-Yau strip-stretch VFX is active.  The shader stretches a
    // thin horizontal band centred on the screen. The target already sits at
    // camera eye height, so we blend the look-at target from
    // desired_tgt toward a far point directly along support_forward at
    // camera eye height, making the view direction parallel to the track
    // surface so the horizon sits at screen centre.
    if (RelativisticVFXManager::get())
    {
        const CompactificationVFX *cvfx =
            RelativisticVFXManager::get()->getCompactification(kart->getWorldKartId());
        if (cvfx && cvfx->active && cvfx->strength > 0.0f)
        {
            // Horizon target: 100 m straight ahead along the track plane,
            // at the same height as the camera eye.
            const btVector3 horizon_tgt = m_rc_pos + support_forward * 100.0f;
            m_rc_target = m_rc_target.lerp(horizon_tgt, cvfx->strength);
        }
    }

    m_rc_target += getShake() * (m_rc_target - m_rc_pos).length();

    m_camera->setPosition(core::vector3df(
        m_rc_pos.getX(), m_rc_pos.getY(), m_rc_pos.getZ()));
    m_camera->setTarget(core::vector3df(
        m_rc_target.getX(), m_rc_target.getY(), m_rc_target.getZ()));
    m_camera->setUpVector(core::vector3df(
        support_up.getX(), support_up.getY(), support_up.getZ()));
}   // updateRelativityCamera

// ----------------------------------------------------------------------------
void CameraNormal::shift(const Vec3& before, const Vec3& shift)
{
    Camera::shift(before, shift);
    if (m_rc_kart_pos.distance(before) > 60.0f)
        return;
    m_rc_pos            += shift;
    m_rc_kart_pos       += shift;
    m_rc_target         += shift;
    m_unturned_target   += shift;
    m_waiting_position  += shift;
    m_kart_position     += shift;
}   // shift

// ----------------------------------------------------------------------------
/** Moves the relativity camera up and turns it to the kart and the helicopter
 *  during a rescue. The road never gets between the camera and the kart.
 */
void CameraNormal::addRescueView()
{
    Kart* kart = dynamic_cast<Kart*>(m_kart);
    if (!kart) return;

    float weight = clamp01(m_rescue_camera_blend / RESCUE_BASE_CAMERA_BLEND);
    weight = weight * weight * (3.0f - 2.0f * weight);

    const btVector3 kart_pos = kart->getSmoothedTrans().getOrigin();
    btVector3 position = m_rc_pos.lerp(kart_pos +
        m_rc_forward * RESCUE_FORWARD_OFFSET + m_rc_up * RESCUE_HEIGHT, weight);
    const btVector3 target = m_rc_target.lerp(
        kart_pos + m_rc_up * RESCUE_TARGET_HEIGHT, weight);

    const btVector3 anchor = kart_pos + m_rc_up * 0.5f;
    btVector3 hit_point;
    if (castCameraSurfaceRay(kart, position, anchor, position, &hit_point,
                             NULL))
    {
        const btVector3 boom = position - anchor;
        const float length = boom.length();
        const float free_length = (hit_point - anchor).length() - RC_CLEARANCE;
        if (length > 0.01f)
            position = anchor + boom * (std::max(0.0f, free_length) / length);
    }

    m_camera->setPosition(Vec3(position).toIrrVector());
    m_camera->setTarget(Vec3(target).toIrrVector());
}   // addRescueView

// ----------------------------------------------------------------------------
/** Where gravity is tilted along the road, the view is tilted with it: what the
 *  driver feels as level also looks level, and a level road goes down. */
void CameraNormal::updateGravityTilt()
{
    const btVector3 tilt = m_kart->getTerrainInfo()->getGravityTilt();
    if (tilt.isZero() && m_gravity_tilt.isZero())
        return;
    // After a jump of the camera there is nothing to follow
    m_gravity_tilt = m_rc_initialized || !useRelativityCloseChase(getMode()) ?
        m_gravity_tilt.lerp(tilt, getSmoothAlpha(Relativity::getFrameTime(),
                                                 GRAVITY_TILT_TIME)) : tilt;
    if (tilt.isZero() && m_gravity_tilt.length2() < 1.0e-8f)
        m_gravity_tilt.setZero();
}   // updateGravityTilt

// ----------------------------------------------------------------------------
/** \param basis The directions of the kart.
 *  \return The same, but its up is against the tilted gravity. */
btMatrix3x3 CameraNormal::getTiltedBasis(const btMatrix3x3& basis) const
{
    const btVector3 axis = m_gravity_tilt.cross(basis.getColumn(1));
    const btScalar sine = axis.length();
    if (sine < btScalar(1.0e-4f))
        return basis;
    return btMatrix3x3(btQuaternion(axis / sine, btAsin(sine))) * basis;
}   // getTiltedBasis

// ----------------------------------------------------------------------------
/** The shake fades out in all modes of the camera. */
void CameraNormal::updateShake()
{
    if (m_shake <= 0.01f)
    {
        m_shake = 0.0f;
        return;
    }
    const float frame_time = Relativity::getFrameTime();
    m_shake_time += frame_time;
    m_shake *= expf(-SHAKE_DECAY * frame_time);
}   // updateShake

// ----------------------------------------------------------------------------
/** How far the shake moves a target at a distance of 1 m. */
btVector3 CameraNormal::getShake() const
{
    return (m_rc_up * sinf(m_shake_time * 61.0f) +
        m_rc_up.cross(m_rc_forward) * sinf(m_shake_time * 47.0f + 1.0f)) *
        (SHAKE_ANGLE * m_shake *
         clamp01((float)UserConfigParams::m_camera_shake / 100.0f));
}   // getShake

// ----------------------------------------------------------------------------
/** Shakes the cameras after a big impact, the more the closer it is. */
void CameraNormal::shakeAll(const Vec3& position, float max_distance)
{
    for (unsigned int i = 0; i < getNumCameras(); i++)
    {
        CameraNormal* camera = dynamic_cast<CameraNormal*>(getCamera(i));
        if (!camera)
            continue;
        const Vec3 eye(camera->getCameraSceneNode()->getPosition());
        const float strength = 1.0f - eye.distance(position) / max_distance;
        if (strength > camera->m_shake)
        {
            camera->m_shake      = strength;
            camera->m_shake_time = 0.0f;
        }
    }
}   // shakeAll

// ----------------------------------------------------------------------------
/** Returns if the player can look around with this camera. */
bool CameraNormal::canLookAround()
{
    if (getType() != CM_TYPE_NORMAL || !m_kart)
        return false;
    // Whoever looks back wants to see what is behind the kart, and from above
    // there is no direction to turn to.
    return TutorialWorld::isShowingDemo() ||
        (getMode() != CM_REVERSE && getMode() != CM_SPECTATOR_TOP_VIEW);
}   // canLookAround

// ----------------------------------------------------------------------------
/** Turns the view of the player to the right and up (in radians). It stays
 *  turned until resetLook is called. */
void CameraNormal::turnLook(float yaw, float pitch)
{
    m_look_yaw   = std::remainder(m_look_yaw + yaw, 2.0f * (float)M_PI);
    m_look_pitch = std::max(-LOOK_MAX_PITCH,
                            std::min(m_look_pitch + pitch, LOOK_MAX_PITCH));
}   // turnLook

// ----------------------------------------------------------------------------
/** The player looks ahead again. */
void CameraNormal::resetLook()
{
    m_look_yaw   = 0.0f;
    m_look_pitch = 0.0f;
}   // resetLook

// ----------------------------------------------------------------------------
/** The player can look around: the camera stays where it is, and only its target
 *  moves. The target must have been set in this frame.
 */
void CameraNormal::addLook()
{
    // While a power-up is demonstrated, the keys turn the view as well
    float key_yaw, key_pitch;
    if (TutorialWorld::getLookKeys(&key_yaw, &key_pitch))
        turnLook(key_yaw, key_pitch);
    if ((m_look_yaw == 0.0f && m_look_pitch == 0.0f) || !canLookAround())
        return;

    const btVector3 position = toBt(m_camera->getPosition());
    const btVector3 view = toBt(m_camera->getTarget()) - position;
    const btVector3 up = normalizedOrDefault(toBt(m_camera->getUpVector()),
                                             btVector3(0.0f, 1.0f, 0.0f));
    const btVector3 ahead = normalizedOrDefault(view - up * view.dot(up),
                                                btVector3(0.0f, 0.0f, 1.0f));
    const btVector3 right = up.cross(ahead);
    const float length = view.length();
    // The camera may already be tilted
    const float max_pitch = 85.0f * DEGREE_TO_RAD;
    float pitch = m_look_pitch + atan2f(view.dot(up), view.dot(ahead));
    pitch = std::max(-max_pitch, std::min(pitch, max_pitch));
    const btVector3 direction =
        (ahead * cosf(m_look_yaw) + right * sinf(m_look_yaw)) * cosf(pitch) +
        up * sinf(pitch);
    m_camera->setTarget(Vec3(position + direction * length).toIrrVector());
}   // addLook

// ============================================================================
/** Constructor for the normal camera. This is the only camera constructor
 *  except for the base class that takes a camera type as parameter. This is
 *  because debug and end camera use the normal camera as their base class.
 *  \param type The type of the camera that is created (can be CM_TYPE_END
 *         or CM_TYPE_DEBUG).
 *  \param camera_index Index of this camera.
 *  \param Kart Pointer to the kart for which this camera is used.
 */
CameraNormal::CameraNormal(Camera::CameraType type,  int camera_index,
                           AbstractKart* kart)
            : Camera(type, camera_index, kart), m_camera_offset(0., 0., 0.)
{
    m_distance = kart ? UserConfigParams::m_camera_distance : 1000.0f;
    m_ambient_light = Track::getCurrentTrack()->getDefaultAmbientColor();

    // TODO: Put these values into a config file
    //       Global or per split screen zone?
    //       Either global or per user (for instance, some users may not like
    //       the extra camera rotation so they could set m_rotation_range to
    //       zero to disable it for themselves).
    m_tv_current_index = -1;
    m_tv_switch_cooldown = 0.0f;
    m_tv_min_delta2 = 9.0f;
    m_tv_cooldown_default = 0.4f;
    m_position_speed = 8.0f;
    m_target_speed   = 10.0f;
    m_rotation_range = 0.4f;
    m_rotation_range = 0.0f;
    m_kart_position  = btVector3(0, 0, 0);
    m_kart_rotation  = btQuaternion(0, 0, 0, 1);
    m_last_smooth_mode = Mode::CM_NORMAL;
    m_rc_pos         = btVector3(0, 0, 0);
    m_rc_kart_pos    = btVector3(0, 0, 0);
    m_rc_motion      = btVector3(0, 0, 0);
    m_gravity_tilt   = btVector3(0, 0, 0);
    m_rc_target      = btVector3(0, 0, 0);
    m_rc_heading     = 0.0f;
    m_rc_forward     = btVector3(0, 0, 1);
    m_rc_up          = btVector3(0, 1, 0);
    m_rc_initialized = false;
    m_in_black_hole  = false;
    m_shake          = 0.0f;
    m_shake_time     = 0.0f;
    m_waiting_position = btVector3(0, 0, 0);
    m_is_waiting     = false;
    m_rescue_camera_blend = 0.0f;
    m_unturned_target = btVector3(0, 0, 0);
    m_has_unturned_target = false;
    resetLook();
    reset();
    m_camera->setNearValue(1.0f);

    restart();
}   // Camera

//-----------------------------------------------------------------------------
/** Moves the camera smoothly from the current camera position (and target)
 *  to the new position and target.
 *  \param dt Delta time,
 *  \param smooth Updates the camera if true, only calculate smooth state parameter if false
 *  \param if false, the camera instantly moves to the endpoint, or else it smoothly moves
 */
void CameraNormal::moveCamera(float dt, bool smooth, float above_kart,
                              float cam_angle, float distance)
{
    if(!m_kart) return;

    Kart *kart = dynamic_cast<Kart*>(m_kart);
    if (smooth && kart->isFlying())
    {
        Vec3 vec3 = m_kart->getSmoothedXYZ() + Vec3(sinf(m_kart->getHeading()) * -4.0f,
            0.5f,
            cosf(m_kart->getHeading()) * -4.0f);
        m_camera->setTarget(m_kart->getSmoothedXYZ().toIrrVector());
        m_camera->setPosition(vec3.toIrrVector());
        return;
    }   // kart is flying

    core::vector3df current_position = m_camera->getPosition();
    const Skidding *ks = m_kart->getSkidding();
    float skid_factor = ks->getVisualSkidRotation();

    float skid_angle = asinf(skid_factor);

    // Distance of camera from kart in x and z plane. Keep it fixed: changing
    // the chase distance with speed is disorienting on relativistic tracks.
    float camera_distance = distance;
    if ((getMode() == CM_NORMAL || getMode() == CM_FALLING) &&
        camera_distance < 0.0f)
    {
        camera_distance = -std::max(fabsf(camera_distance),
                                    FIXED_CLOSE_CHASE_MIN_DISTANCE);
    }

    float tan_up = 0;
    if (cam_angle > 0) tan_up = tanf(cam_angle) * distance;

    // Defines how far camera should be from player kart.
    float vertical_offset = 0.85f - tan_up;

    Vec3 wanted_camera_offset(camera_distance * sinf(skid_angle / 2),
        vertical_offset,
        camera_distance * cosf(skid_angle / 2));
    wanted_camera_offset = clampOffsetToRelativityBubble(wanted_camera_offset);
    float delta = dt / std::max(dt, float(UserConfigParams::m_camera_forward_smooth_position));
    float delta2 = dt / std::max(dt, float(UserConfigParams::m_camera_forward_smooth_rotation));

    delta = irr::core::clamp(delta, 0.0f, 1.0f);
    delta2 = irr::core::clamp(delta2, 0.0f, 1.0f);

    btTransform btt = m_kart->getSmoothedTrans();
    m_kart_position = btt.getOrigin();
    btQuaternion q1, q2;
    q1 = m_kart_rotation.normalized();
    q2 = btt.getRotation().normalized();
    if (dot(q1, q2) < 0.0f)
        q2 = -q2;

    m_kart_rotation = q1.slerp(q2, delta2);

    btt.setOrigin(m_kart_position);
    btt.setRotation(q1);

    m_camera_offset = clampOffsetToRelativityBubble(m_camera_offset);
    Vec3 kart_camera_position_with_offset = btt(m_camera_offset);
    m_camera_offset += (wanted_camera_offset - m_camera_offset) * delta;
    m_camera_offset = clampOffsetToRelativityBubble(m_camera_offset);

    // next target
    Vec3 current_target = btt(getCameraTargetOffset(above_kart));
    // new required position of camera
    current_position = kart_camera_position_with_offset.toIrrVector();

    if (smooth)
    {
        if(getMode()!=CM_FALLING)
            m_camera->setPosition(current_position);
        m_camera->setTarget(current_target.toIrrVector());//set new target
    }
    assert(!std::isnan(m_camera->getPosition().X));
    assert(!std::isnan(m_camera->getPosition().Y));
    assert(!std::isnan(m_camera->getPosition().Z));

}   // moveCamera

//-----------------------------------------------------------------------------
void CameraNormal::restart()
{
    resetLook();
    m_has_unturned_target = false;
    m_is_waiting = false;
    m_shake = 0.0f;
    if (m_kart)
    {
        btTransform btt = m_kart->getSmoothedTrans();
        const Vec3& up = btt.getBasis().getColumn(1);

        m_camera->setUpVector(up.toIrrVector());
        m_kart_position = btt.getOrigin();
        m_kart_rotation = btt.getRotation();

        if (useRelativityCloseChase(getMode()))
        {
            // New pipeline seeds itself on first update(); just reset the flag.
            m_rc_initialized = false;
            return;
        }

        float offset_z = -std::max(m_distance, FIXED_CLOSE_CHASE_MIN_DISTANCE);
        float offset_y = -offset_z * tanf(UserConfigParams::m_camera_forward_up_angle * DEGREE_TO_RAD);
        m_camera_offset = irr::core::vector3df(0., offset_y + 1.0f, offset_z);
        m_camera_offset = clampOffsetToRelativityBubble(m_camera_offset);
    }
}   // restart

//-----------------------------------------------------------------------------
/** Determine the camera settings for the current frame.
 *  \param above_kart How far above the camera should aim at.
 *  \param cam_angle  Angle above the kart plane for the camera.
 *  \param sideway Sideway movement of the camera.
 *  \param distance Distance from kart.
 *  \param cam_roll_angle Roll camera for gyroscope steering effect.
 */
void CameraNormal::getCameraSettings(Mode mode,
                                     float *above_kart, float *cam_angle,
                                     float *sideway, float *distance,
                                     bool *smoothing, float *cam_roll_angle)
{
    switch(mode)
    {
    case CM_NORMAL:
    case CM_FALLING:
        {
            *above_kart = 0.75f;
            *cam_angle = UserConfigParams::m_camera_forward_up_angle * DEGREE_TO_RAD;
            *distance = -m_distance;
            float steering = m_kart->getSteerPercent()
                           * (1.0f + (m_kart->getSkidding()->getSkidFactor()
                                      - 1.0f)/2.3f );
            // quadratically to dampen small variations (but keep sign)
            float dampened_steer = fabsf(steering) * steering;
            *sideway             = -m_rotation_range*dampened_steer*0.5f;
            *smoothing           = UserConfigParams::m_camera_forward_smooth_position != 0.
                                || UserConfigParams::m_camera_forward_smooth_rotation != 0.;
            *cam_roll_angle      = 0.0f;
            if (UserConfigParams::m_multitouch_controls == MULTITOUCH_CONTROLS_GYROSCOPE)
            {
                MultitouchDevice* device = input_manager->getDeviceManager()->getMultitouchDevice();
                if (device)
                {
                    *cam_roll_angle = device->getOrientation();
                }
            }
            break;
        }   // CM_FALLING
    case CM_REVERSE: // Same as CM_NORMAL except it looks backwards
        {
            *above_kart = 0.75f;
            *cam_angle  = UserConfigParams::m_camera_backward_up_angle * DEGREE_TO_RAD;
            *sideway    = 0;
            *distance   = UserConfigParams::m_camera_backward_distance;
            *smoothing  = false;
            *cam_roll_angle = 0.0f;
            if (UserConfigParams::m_multitouch_controls == MULTITOUCH_CONTROLS_GYROSCOPE)
            {
                MultitouchDevice* device = input_manager->getDeviceManager()->getMultitouchDevice();
                if (device)
                {
                    *cam_roll_angle = -device->getOrientation();
                }
            }
            break;
        }
    case CM_CLOSEUP: // Lower to the ground and closer to the kart
        {
            *above_kart = 0.75f;
            *cam_angle  = 20.0f*DEGREE_TO_RAD;
            *sideway    = m_rotation_range
                        * m_kart->getSteerPercent()
                        * m_kart->getSkidding()->getSkidFactor();
            *distance   = -0.5f*m_distance;
            *smoothing  = false;
            *cam_roll_angle = 0.0f;
            if (UserConfigParams::m_multitouch_controls == MULTITOUCH_CONTROLS_GYROSCOPE)
            {
                MultitouchDevice* device = input_manager->getDeviceManager()->getMultitouchDevice();
                if (device)
                {
                    *cam_roll_angle = -device->getOrientation();
                }
            }
            break;
        }
    case CM_LEADER_MODE:
        {
            *above_kart = 0.0f;
            *cam_angle  = 40*DEGREE_TO_RAD;
            *sideway    = 0;
            *distance   = 2.0f*m_distance;
            *smoothing  = true;
            *cam_roll_angle = 0.0f;
            break;
        }
    case CM_SPECTATOR_SOCCER:
        {
            *above_kart = 0.0f;
            *cam_angle  = UserConfigParams::m_spectator_camera_angle*DEGREE_TO_RAD;
            *sideway    = 0;
            *distance   = -UserConfigParams::m_spectator_camera_distance;
            *smoothing  = true;
            *cam_roll_angle = 0.0f;
            break;
        }
    case CM_SPECTATOR_TOP_VIEW:
        {
            *above_kart = 0.0f;
            *cam_angle  = 0;
            *sideway    = 0;
            *distance   = UserConfigParams::m_spectator_camera_distance;
            *smoothing  = true;
            *cam_roll_angle = 0.0f;
            break;
        }
    case CM_SPECTATOR_TV:
        {
            *above_kart = 0.0f;
            *cam_angle  = UserConfigParams::m_spectator_camera_angle*DEGREE_TO_RAD;
            *sideway    = 0;
            *distance   = -UserConfigParams::m_spectator_camera_distance;
            *smoothing  = true;
            *cam_roll_angle = 0.0f;
            break;
        }
    case CM_SIMPLE_REPLAY:
        // TODO: Implement
        break;
    }

}   // getCameraSettings

//-----------------------------------------------------------------------------
/** A kart that fell into a black hole takes its camera with it, until the black hole
 *  evaporates. If the view from the inside can't be drawn, or if the player doesn't
 *  want it, the camera stands still and looks at the black hole.
 *  \return False if the kart is not in a black hole. */
bool CameraNormal::updateInBlackHole()
{
    SwallowedAnimation* fall = SwallowedAnimation::get(m_kart);
    if (!fall)
    {
        if (m_in_black_hole)
        {
            m_in_black_hole = false;
            m_camera->setUpVector(core::vector3df(0.0f, 1.0f, 0.0f));
        }
        return false;
    }
    m_in_black_hole = true;
    // Afterwards the usual camera starts from the direction of the kart
    m_rc_initialized = false;
    m_is_waiting = false;
    m_has_unturned_target = false;
    m_rescue_camera_blend = 0.0f;
    m_camera->setFOV(getBaseFov());
#ifndef SERVER_ONLY
    if (SP::hasBlackHoleInside())
    {
        btVector3 eye = toBt(m_camera->getPosition());
        btVector3 target = toBt(m_camera->getTarget());
        btVector3 up = toBt(m_camera->getUpVector());
        float near_value = 1.0f;
        fall->updateCamera(&eye, &target, &up, &near_value);
        m_camera->setPosition(Vec3(eye).toIrrVector());
        m_camera->setTarget(Vec3(target).toIrrVector());
        m_camera->setUpVector(Vec3(up).toIrrVector());
        m_camera->setNearValue(near_value);
        return true;
    }
#endif
    if (!UserConfigParams::m_black_hole_inside_view)
    {
        // It is close to the camera, or around it if it came from behind
        const btVector3 centre = fall->getCentre();
        const btVector3 up = m_kart->getSmoothedTrans().getBasis().getColumn(1);
        const btVector3 position = toBt(m_camera->getPosition());
        const btVector3 away = position - centre;
        if (away.length() < BLACK_HOLE_DISTANCE)
        {
            const btVector3 level = normalizedOrDefault(away - up * away.dot(up),
                -m_kart->getSmoothedTrans().getBasis().getColumn(2));
            const btVector3 from = centre + up * 0.5f;
            btVector3 way = (level * 0.9f + up * 0.45f) * BLACK_HOLE_DISTANCE;
            btVector3 hit_point;
            // Not into a wall
            if (castDriveableSurfaceRay(from, from + way * 1.1f, &hit_point, NULL))
            {
                way *= std::min(1.0f, 0.8f * (float)(hit_point - from).length() /
                    (float)way.length());
            }
            const btVector3 goal = from + way;
            if ((goal - centre).length2() > away.length2())
            {
                m_camera->setPosition(Vec3(position.lerp(goal, getSmoothAlpha(
                    Relativity::getFrameTime(), BLACK_HOLE_TIME))).toIrrVector());
            }
        }
        m_camera->setUpVector(Vec3(up).toIrrVector());
    }
    m_camera->setTarget(fall->getCentre().toIrrVector());
    return true;
}   // updateInBlackHole

//-----------------------------------------------------------------------------
/** Called once per time frame to move the camera to the right position.
 *  \param dt Time step.
 */
void CameraNormal::update(float dt)
{
    Camera::update(dt);
    if(!m_kart) return;

    m_camera->setNearValue(1.0f);
    updateShake();
    updateGravityTilt();
    if (updateInBlackHole())
        return;
    RescueAnimation* rescue_animation = m_kart->isInRescueAnimation()
        ? static_cast<RescueAnimation*>(m_kart->getKartAnimation()) : NULL;
    const float rescue_target = rescue_animation
        ? std::max(RESCUE_BASE_CAMERA_BLEND,
                   rescue_animation->getDropOffProgress())
        : 0.0f;
    const float rescue_tc = rescue_target > m_rescue_camera_blend
        ? 0.08f : 0.75f;
    m_rescue_camera_blend += (rescue_target - m_rescue_camera_blend) *
        getSmoothAlpha(dt, rescue_tc);
    if (!rescue_animation && m_rescue_camera_blend < 0.01f)
        m_rescue_camera_blend = 0.0f;
    // A kart that fell off the track is followed again when it is rescued
    if (rescue_animation && getMode() == CM_FALLING)
        setMode(CM_NORMAL);

    // Relativity close-chase uses a dedicated pipeline that bypasses all
    // the legacy offset/smoothing machinery (which causes jitter and clipping).
    if (useRelativityCloseChase(getMode()))
    {
        ExplosionAnimation* ea = m_kart->isInExplosionAnimation()
            ? static_cast<ExplosionAnimation*>(m_kart->getKartAnimation())
            : NULL;
        if (!ea || ea->hasResetAlready())
        {
            m_is_waiting = false;
            updateRelativityCamera(dt);
            if (m_rescue_camera_blend > 0.0f)
                addRescueView();
            m_unturned_target = toBt(m_camera->getTarget());
            m_has_unturned_target = true;
            addLook();
        }
        else if (m_has_unturned_target)
        {
            m_rc_initialized = false;
            // The camera waits for the end of the explosion, but the player can
            // still look around. It only follows a kart that is thrown back.
            if (!m_is_waiting)
            {
                m_is_waiting = true;
                m_waiting_position = toBt(m_camera->getPosition());
            }
            btVector3 offset = ea->getThrownOffset();
            btVector3 hit_point;
            // Not into a wall behind it
            if (offset.length2() > 0.01f && castDriveableSurfaceRay(
                m_waiting_position, m_waiting_position + offset * 1.1f,
                &hit_point, NULL))
            {
                offset *= std::min(1.0f, 0.8f *
                    (float)(hit_point - m_waiting_position).length() /
                    (float)offset.length());
            }
            const btVector3 position = m_waiting_position + offset;
            const btVector3 target = m_unturned_target + offset;
            m_camera->setPosition(Vec3(position).toIrrVector());
            m_camera->setTarget(Vec3(target +
                getShake() * (target - position).length()).toIrrVector());
            addLook();
        }
        // Debug: measures how close the camera is to the road
        static const bool test_rescue = testEnv("MK_TEST_RESCUE") != NULL;
        if (test_rescue && m_rescue_camera_blend > 0.0f)
            logRescueCamera(m_kart, toBt(m_camera->getPosition()),
                            m_rescue_camera_blend);
        m_camera->setNearValue(getCameraSurfaceAwareNearPlane(
            dynamic_cast<Kart*>(m_kart), toBt(m_camera->getPosition()),
            toBt(m_camera->getTarget() - m_camera->getPosition())));
        m_camera->setFOV(getBaseFov() *
            getRescueFov(m_rescue_camera_blend));
        return;
    }
    // Start from the direction of the kart, e.g. after looking back
    m_rc_initialized = false;
    m_is_waiting = false;
    m_has_unturned_target = false;

    float above_kart, cam_angle, side_way, distance, cam_roll_angle;
    bool  smoothing;

    getCameraSettings(getMode(), &above_kart, &cam_angle, &side_way,
                                 &distance, &smoothing, &cam_roll_angle);
    if (m_rescue_camera_blend > 0.0f)
    {
        const float b = m_rescue_camera_blend;
        distance *= 1.0f + RESCUE_DROPOFF_DISTANCE_BOOST * b;
        above_kart += RESCUE_DROPOFF_HEIGHT_BOOST * b;
        cam_angle += RESCUE_DROPOFF_PITCH_BOOST * b;
    }

    // Compactification tilt: smoothly level the camera when the Calabi-Yau
    // strip-stretch effect is active.  The shader samples a horizontal band
    // centred on the screen; if the camera is angled down, that band is
    // mostly road surface.  We blend cam_angle and above_kart toward zero
    // as strength rises so the camera looks parallel to the track before
    // the middle strip is selected and stretched.  cvfx->strength is already
    // smoothly ramped 0→1 over ~0.4 s by the VFX manager, so no extra
    // smoothing state is needed here.
    if (RelativisticVFXManager::get())
    {
        const CompactificationVFX *cvfx =
            RelativisticVFXManager::get()->getCompactification(
                m_kart->getWorldKartId());
        if (cvfx && cvfx->active && cvfx->strength > 0.0f)
        {
            const float s = cvfx->strength;   // 0 = normal, 1 = full effect
            cam_angle  *= (1.0f - s);         // tilt toward horizon
            above_kart *= (1.0f - s);         // target point drops to kart level
        }
    }

    // If an explosion is happening, stop moving the camera,
    // but keep it target on the kart.
    ExplosionAnimation* ea = m_kart->isInExplosionAnimation()
        ? static_cast<ExplosionAnimation*>(m_kart->getKartAnimation()) : NULL;
    if (ea && !ea->hasResetAlready())
    {
        // The camera target needs to be 'smooth moved', otherwise
        // there will be a noticable jump in the first frame

        // Aim at the usual same position of the kart (i.e. slightly
        // above the kart).
        // Note: this code is replicated from smoothMoveCamera so that
        // the camera keeps on pointing to the same spot.
        Vec3 current_target =
            m_kart->getSmoothedTrans()(getCameraTargetOffset(above_kart));
        m_camera->setTarget(current_target.toIrrVector());
    }
    else // no kart animation
    {
        if (smoothing)
        {
            m_last_smooth_mode = getMode();
            moveCamera(dt, true, above_kart, cam_angle, distance);
        }

        positionCamera(dt, above_kart, cam_angle, side_way, distance, smoothing, cam_roll_angle);
    }

    if (!smoothing)
    {
        getCameraSettings(m_last_smooth_mode, &above_kart, &cam_angle, &side_way,
                                              &distance, &smoothing, &cam_roll_angle);
        moveCamera(dt, false, above_kart, cam_angle, distance);
    }
    addLook();
    m_camera->setNearValue(1.0f);
    m_camera->setFOV(getBaseFov() *
        getRescueFov(m_rescue_camera_blend));
}   // update

// ----------------------------------------------------------------------------
/** Actually sets the camera based on the given parameter.
 *  \param above_kart How far above the camera should aim at.
 *  \param cam_angle  Angle above the kart plane for the camera.
 *  \param sideway Sideway movement of the camera.
 *  \param distance Distance from kart.
 *  \param cam_roll_angle Roll camera for gyroscope steering effect.
*/
void CameraNormal::positionCamera(float dt, float above_kart, float cam_angle,
                           float side_way, float distance, float smoothing,
                           float cam_roll_angle)
{
    Vec3 wanted_position;
    Vec3 wanted_target = m_kart->getSmoothedTrans()
        (getCameraTargetOffset(above_kart));

    float tan_up = tanf(cam_angle);

    // Protection: Ensure TV camera variables are in valid state
    if (m_tv_current_index < 0) m_tv_current_index = 0;
    if (m_tv_switch_cooldown < 0) m_tv_switch_cooldown = 0.0f;

    Camera::Mode mode = getMode();
    if (UserConfigParams::m_reverse_look_use_soccer_cam && getMode() == CM_REVERSE) mode=CM_SPECTATOR_SOCCER;

    switch(mode)
    {
    case CM_SPECTATOR_SOCCER:
        {
            SoccerWorld *soccer_world = dynamic_cast<SoccerWorld*> (World::getWorld());
            if (soccer_world)
            {
                Vec3 ball_pos = soccer_world->getBallPosition();
                Vec3 to_target=(ball_pos-wanted_target);
                wanted_position = wanted_target + Vec3(0,  fabsf(distance)*tan_up+above_kart, 0) + (to_target.normalize() * distance * (getMode() == CM_REVERSE ? -1:1));
                m_camera->setPosition(wanted_position.toIrrVector());
                m_camera->setTarget(wanted_target.toIrrVector());
                return;
            }
            break;
        }
    case CM_SPECTATOR_TOP_VIEW:
        {
            SoccerWorld *soccer_world = dynamic_cast<SoccerWorld*> (World::getWorld());
            if (soccer_world) wanted_target = soccer_world->getBallPosition();
            wanted_position = wanted_target + Vec3(0,  distance+above_kart, 0);
            m_camera->setPosition(wanted_position.toIrrVector());
            m_camera->setTarget(wanted_target.toIrrVector());
            return;
        }
    case CM_SPECTATOR_TV:
        {
            SoccerWorld *soccer_world = dynamic_cast<SoccerWorld*> (World::getWorld());
            if (soccer_world && !m_tv_cameras.empty())
            {
                Vec3 ball_pos = soccer_world->getBallPosition();
                // decrement cooldown
                if (m_tv_switch_cooldown > 0.0f)
                    m_tv_switch_cooldown = std::max(0.0f, m_tv_switch_cooldown - dt);

                // choose the TV camera closest to the ball
                unsigned best = 0;
                float best_d2 = (m_tv_cameras[0] - ball_pos).length2();
                for (unsigned i = 1; i < m_tv_cameras.size(); i++)
                {
                    float d2 = (m_tv_cameras[i] - ball_pos).length2();
                    if (d2 < best_d2)
                    {
                        best = i;
                        best_d2 = d2;
                    }
                }

                // initialize current index on first use
                if (m_tv_current_index < 0 || (unsigned)m_tv_current_index >= m_tv_cameras.size())
                {
                    m_tv_current_index = (int)best;
                    m_tv_switch_cooldown = m_tv_cooldown_default;
                }
                else
                {
                    float current_d2 = (m_tv_cameras[(unsigned)m_tv_current_index] - ball_pos).length2();
                    // Switch only if cooldown elapsed and best is sufficiently better than current
                    if (m_tv_switch_cooldown <= 0.0f && best != (unsigned)m_tv_current_index
                        && best_d2 + m_tv_min_delta2 < current_d2)
                    {
                        m_tv_current_index = (int)best;
                        m_tv_switch_cooldown = m_tv_cooldown_default;
                    }
                }

                wanted_position = m_tv_cameras[(unsigned)m_tv_current_index];
                wanted_target = ball_pos;
                m_camera->setPosition(wanted_position.toIrrVector());
                m_camera->setTarget(wanted_target.toIrrVector());
                return;
            }
            break;
        }
    default: break;
    }

    Vec3 relative_position(side_way,
                           fabsf(distance)*tan_up+above_kart,
                           distance);
    btTransform t=m_kart->getSmoothedTrans();
    if(stk_config->m_camera_follow_skid &&
        m_kart->getSkidding()->getVisualSkidRotation()!=0)
    {
        // If the camera should follow the graphical skid, add the
        // visual rotation to the relative vector:
        btQuaternion q(m_kart->getSkidding()->getVisualSkidRotation(), 0, 0);
        t.setBasis(t.getBasis() * btMatrix3x3(q));
    }
    if (!m_gravity_tilt.isZero())
        t.setBasis(getTiltedBasis(t.getBasis()));
    wanted_position = t(relative_position);
#ifndef SERVER_ONLY
    Kart* relativistic_kart = dynamic_cast<Kart*>(m_kart);
    if (getMode() == CM_REVERSE && relativistic_kart &&
        Relativity::isEnabled())
    {
        // Contracted like the chase camera, see updateRelativityCamera
        const Relativity::RelativisticState& state =
            relativistic_kart->getRelativisticState();
        const btVector3 origin = m_kart->getSmoothedTrans().getOrigin();
        wanted_position = origin + Relativity::contractMovingOffset(
            wanted_position - origin, state.m_coordinate_velocity,
            Relativity::getCurrentCLight(m_kart));
        // On a winding or hilly road the kart is not seen straight behind
        btVector3 seen_target;
        if (SP::getOwnKartSeenFrom(m_kart, wanted_position,
            getCameraTargetOffset(above_kart), &seen_target))
            wanted_target = seen_target;
    }
#endif
    
    if (!smoothing)
    {
        if (getMode()!=CM_FALLING)
            m_camera->setPosition(wanted_position.toIrrVector());
        m_camera->setTarget(wanted_target.toIrrVector());

        if (RaceManager::get()->getNumLocalPlayers() < 2)
        {
            SFXManager::get()->positionListener(m_camera->getPosition(),
                                      wanted_target - m_camera->getPosition(),
                                      Vec3(0, 1, 0),
                                      Vec3(m_kart->getVelocity()));
        }
    }

    Kart *kart = dynamic_cast<Kart*>(m_kart);

    // Rotate the up vector (0,1,0) by the rotation ... which is just column 1
    const Vec3 up = m_gravity_tilt.isZero() ?
        m_kart->getSmoothedTrans().getBasis().getColumn(1) :
        getTiltedBasis(m_kart->getSmoothedTrans().getBasis()).getColumn(1);
    const irr::core::vector3df straight_up = irr::core::vector3df(0, 1, 0);

    if (kart && !kart->isFlying())
    {
        float f = 0.04f;  // weight for new up vector to reduce shaking
        m_camera->setUpVector(        f  * up.toIrrVector() +
                              (1.0f - f) * m_camera->getUpVector());
    }   // kart && !flying
    else
        m_camera->setUpVector(straight_up);

    if (cam_roll_angle != 0.0f)
    {
        btQuaternion q(m_kart->getSmoothedTrans().getBasis().getColumn(2),
            -cam_roll_angle);
        q *= m_kart->getSmoothedTrans().getRotation();
        btMatrix3x3 m(q);
        m_camera->setUpVector(((Vec3)m.getColumn(1)).toIrrVector());
    }
}   // positionCamera

//-----------------------------------------------------------------------------
void CameraNormal::readTVCameras(const XMLNode &root)
{
    m_tv_cameras.clear();
    // Optional configuration on root node
    float min_delta = -1.0f;
    float cooldown = -1.0f;
    root.get("min-delta", &min_delta);     // units; we'll square it for comparisons
    root.get("cooldown", &cooldown);       // seconds
    if (min_delta > 0.0f)
        m_tv_min_delta2 = min_delta * min_delta;
    if (cooldown > 0.0f)
        m_tv_cooldown_default = cooldown;

    for (unsigned int i = 0; i < root.getNumNodes(); i++)
    {
        const XMLNode* n = root.getNode(i);
        if (!n) continue;
        bool is_tv_camera_node = false;
        if (n->getName() == std::string("tv-camera"))
        {
            is_tv_camera_node = true; // legacy child name
        }
        else if (n->getName() == std::string("camera"))
        {
            std::string ctype;
            n->get("type", &ctype);
            if (ctype == "tv-camera")
                is_tv_camera_node = true;
        }
        if (is_tv_camera_node)
        {
            float child_min_delta = -1.0f;
            float child_cooldown = -1.0f;
            n->get("min-delta", &child_min_delta);
            n->get("cooldown", &child_cooldown);
            if (child_min_delta > 0.0f)
                m_tv_min_delta2 = child_min_delta * child_min_delta;
            if (child_cooldown > 0.0f)
                m_tv_cooldown_default = child_cooldown;

            Vec3 p(0,0,0);
            n->get("xyz", &p);
            m_tv_cameras.push_back(p);
        }
    }
} // readTVCameras

void CameraNormal::clearTVCameras()
{
    m_tv_cameras.clear();  // Nettoie les caméras statiques
    
    // Remet à zéro l'état de TOUTES les caméras existantes
    for(unsigned int i = 0; i < Camera::getNumCameras(); i++)
    {
        Camera* camera = Camera::getCamera(i);
        if(camera && camera->getType() == Camera::CM_TYPE_NORMAL)
        {
            CameraNormal* normal_cam = static_cast<CameraNormal*>(camera);
            normal_cam->m_tv_current_index = -1;
            normal_cam->m_tv_switch_cooldown = 0.0f;
        }
    }
} // clearTVCameras
