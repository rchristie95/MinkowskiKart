//
//  MinkowskiKart - a fun racing game with go-kart
//  Copyright (C) 2026 MinkowskiKart-Team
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

#include "relativity/observer_snapshot.hpp"
#include "karts/kart_properties.hpp"
#include "config/stk_config.hpp"

#include "config/user_config.hpp"
#include "karts/abstract_kart.hpp"
#include "karts/kart.hpp"
#include "items/attachment.hpp"
#include "items/photon.hpp"
#include "modes/world.hpp"
#include "relativity/relativity_math.hpp"
#include "utils/log.hpp"
#include "utils/stk_process.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace
{

const btScalar MIN_VISUAL_DIRECTION_LENGTH2 = btScalar(1.0e-6f);
const btScalar MAX_VISUAL_TELEPORT_DISTANCE2 = btScalar(144.0f);

struct VisualMotionFilterState
{
    bool      m_has_position;
    bool      m_has_direction;
    int       m_last_tick;
    btVector3 m_last_observer_position;
    btVector3 m_filtered_direction;

    VisualMotionFilterState()
        : m_has_position(false),
          m_has_direction(false),
          m_last_tick(std::numeric_limits<int>::min()),
          m_last_observer_position(0.0f, 0.0f, 0.0f),
          m_filtered_direction(0.0f, 0.0f, 1.0f)
    {
    }
};   // struct VisualMotionFilterState

// Indexed by world kart ID (stable unsigned int) rather than by pointer, so
// a newly-allocated kart at a reused address cannot inherit stale filter
// state from a previous race. clearAllVisualMotionFilters() is still called
// on race teardown to avoid accumulating dead entries across multi-race sessions.
std::vector<VisualMotionFilterState> g_visual_motion_filters;

struct ObserverVisualStateCacheEntry
{
    bool                            m_valid;
    int                             m_tick;
    bool                            m_true_doppler;
    btVector3                       m_observer_position;
    Relativity::ObserverVisualState m_state;

    ObserverVisualStateCacheEntry()
        : m_valid(false),
          m_tick(std::numeric_limits<int>::min()),
          m_true_doppler(false),
          m_observer_position(0.0f, 0.0f, 0.0f),
          m_state()
    {
    }
};

std::vector<ObserverVisualStateCacheEntry> g_observer_visual_state_cache;

template<typename T>
T& getKartIndexedEntry(std::vector<T>& entries, unsigned int kart_id)
{
    if (kart_id >= entries.size())
        entries.resize(kart_id + 1);
    return entries[kart_id];
}   // getKartIndexedEntry

float clamp01(float value)
{
    if (!std::isfinite((double)value))
        return 0.0f;
    if (value <= 0.0f)
        return 0.0f;
    if (value >= 1.0f)
        return 1.0f;
    return value;
}   // clamp01

bool isFiniteVector(const btVector3& v)
{
    return std::isfinite((double)v.x()) &&
           std::isfinite((double)v.y()) &&
           std::isfinite((double)v.z());
}   // isFiniteVector

btVector3 normalizedOrZero(const btVector3& v)
{
    if (!isFiniteVector(v))
        return btVector3(0.0f, 0.0f, 0.0f);

    const btScalar length2 = v.length2();
    if (length2 <= MIN_VISUAL_DIRECTION_LENGTH2)
        return btVector3(0.0f, 0.0f, 0.0f);

    return v / btSqrt(length2);
}   // normalizedOrZero

btVector3 getSmoothedVisualDirection(const AbstractKart* observer_kart,
                                     const btVector3& observer_position,
                                     const btVector3& coordinate_velocity,
                                     float beta)
{
    VisualMotionFilterState& filter =
        getKartIndexedEntry(g_visual_motion_filters,
                            observer_kart->getWorldKartId());

    // The beta direction comes directly from the kart's physical velocity.
    // dampVerticalMotion was previously applied here, but scaling one axis
    // before normalising tilts the Lorentz axis away from the true velocity
    // direction, which contradicts the filter's stated purpose.
    btVector3 desired_direction = normalizedOrZero(coordinate_velocity);

    // Only advance the temporal filter once per step. This function
    // is called from rendering code, potentially many times per frame (once
    // per warped object); advancing the blend on every call caused the
    // "smoothing" to collapse to the instantaneous direction and made
    // teleport detection dependent on scene complexity.
    const World* world = World::getWorld();
    const int current_tick = world ? world->getTicksSinceStart()
                                   : std::numeric_limits<int>::min();
    // Physics steps and frames don't coincide, so the view has to turn with the
    // frames. Only the experimental warped collisions need the same steps.
    const bool per_frame = !Relativity::useWarpedTrackCollisionPhysics();
    const int current_step = per_frame ? (int)Relativity::getFrameNumber()
                                       : current_tick;
    const bool new_tick = current_step != filter.m_last_tick;

    if (!new_tick)
    {
        if (filter.m_has_direction &&
            isFiniteVector(filter.m_filtered_direction))
        {
            return filter.m_filtered_direction;
        }
        // Fall through and (re)initialise if the cached direction is unusable.
    }

    const Moveable* moveable = dynamic_cast<const Moveable*>(observer_kart);
    if (per_frame && moveable)
    {
        desired_direction = quatRotate(moveable->getTurnSinceStep(true),
                                       desired_direction);
    }

    btScalar observer_step_length2 = btScalar(0.0f);
    if (filter.m_has_position)
    {
        const btVector3 observer_step =
            observer_position - filter.m_last_observer_position;
        observer_step_length2 = observer_step.length2();
    }

    filter.m_last_observer_position = observer_position;
    filter.m_has_position = true;
    filter.m_last_tick    = current_step;

    if (desired_direction.length2() <= MIN_VISUAL_DIRECTION_LENGTH2)
    {
        filter.m_has_direction = false;
        return desired_direction;
    }

    if (!filter.m_has_direction || !isFiniteVector(filter.m_filtered_direction) ||
        observer_step_length2 > MAX_VISUAL_TELEPORT_DISTANCE2)
    {
        filter.m_filtered_direction = desired_direction;
        filter.m_has_direction = true;
        return desired_direction;
    }

    const btVector3 previous_direction =
        normalizedOrZero(filter.m_filtered_direction);
    const btScalar alignment = previous_direction.dot(desired_direction);
    if (alignment < btScalar(-0.35f))
    {
        filter.m_filtered_direction = desired_direction;
        return desired_direction;
    }

    float blend = std::min(0.40f, std::max(0.12f, 0.16f + beta * 0.22f));
    // The same as with 60 frames per second
    if (per_frame)
    {
        blend = 1.0f - powf(1.0f - blend, Relativity::getFrameTime() * 60.0f);
    }
    btVector3 blended = previous_direction * (1.0f - blend) +
                        desired_direction * blend;
    blended = normalizedOrZero(blended);
    if (blended.length2() <= MIN_VISUAL_DIRECTION_LENGTH2)
        blended = desired_direction;

    filter.m_filtered_direction = blended;
    return blended;
}   // getSmoothedVisualDirection

}   // anonymous namespace

namespace Relativity
{

ObserverSnapshot::ObserverSnapshot()
    : m_valid(false),
      m_beta(0.0f),
      m_gamma(1.0f),
      m_view_alignment(0.0f),
      m_forward_intensity(0.0f),
      m_fov_scale(1.0f),
      m_camera_distance_scale(1.0f),
      m_trigger_motion_blur(false)
{
}   // ObserverSnapshot

// ----------------------------------------------------------------------------
ObserverVisualState::ObserverVisualState()
    : m_valid(false),
      m_item_active(false),
      m_doppler_active(false),
      m_doppler_strength(0.0f),
      m_scanner_center_active(false),
      m_c_light(35.0f),
      m_beta(0.0f),
      m_gamma(1.0f),
      m_inverse_gamma(1.0f),
      m_beta_vector(0.0f, 0.0f, 0.0f),
      m_observer_position(0.0f, 0.0f, 0.0f)
{
}   // ObserverVisualState

void ObserverVisualState::setAtRest()
{
    m_beta = 0.0f;
    m_gamma = m_inverse_gamma = 1.0f;
    m_beta_vector = btVector3(0.0f, 0.0f, 0.0f);
}   // setAtRest

// ----------------------------------------------------------------------------
ObserverSnapshot buildObserverSnapshot(const AbstractKart* observer_kart,
                                       const btVector3& view_direction)
{
    ObserverSnapshot snapshot;
    if (!Relativity::isEnabled() || !observer_kart)
        return snapshot;

    const Kart* kart = dynamic_cast<const Kart*>(observer_kart);
    if (!kart)
        return snapshot;

    const RelativisticState& state = kart->getRelativisticState();
    snapshot.m_valid = true;
    snapshot.m_beta = std::min(std::max((float)state.m_beta, 0.0f), 0.999f);
    snapshot.m_gamma = std::max((float)state.m_gamma, 1.0f);

    if (snapshot.m_beta <= 0.0001f)
        return snapshot;

    btVector3 velocity = state.m_coordinate_velocity;
    if (velocity.length2() <= btScalar(1.0e-6f))
        return snapshot;
    velocity.normalize();

    btVector3 view = view_direction;
    if (view.length2() <= btScalar(1.0e-6f))
        view = observer_kart->getSmoothedTrans().getBasis().getColumn(2);
    else
        view.normalize();

    snapshot.m_view_alignment = std::max(-1.0f,
        std::min((float)view.dot(velocity), 1.0f));

    const float forward_alignment = std::max(snapshot.m_view_alignment, 0.0f);
    const float gamma_excess = std::min(snapshot.m_gamma - 1.0f, 2.5f);
    snapshot.m_forward_intensity = clamp01(
        forward_alignment * (0.65f * snapshot.m_beta + 0.20f * gamma_excess));

    snapshot.m_fov_scale = 1.0f + 0.35f * snapshot.m_forward_intensity;
    snapshot.m_camera_distance_scale = 1.0f
        - 0.20f * snapshot.m_forward_intensity;
    snapshot.m_trigger_motion_blur = snapshot.m_forward_intensity > 0.35f;

    return snapshot;
}   // buildObserverSnapshot

// ----------------------------------------------------------------------------
ObserverVisualState buildObserverVisualState(
    const AbstractKart* observer_kart,
    const btVector3& observer_position)
{
    ObserverVisualState visual_state;
    if (!Relativity::isEnabled() || !observer_kart)
        return visual_state;

    const Kart* kart = dynamic_cast<const Kart*>(observer_kart);
    if (!kart)
        return visual_state;

    const unsigned int kart_id = observer_kart->getWorldKartId();
    const World* world = World::getWorld();
    const int current_tick = world ? world->getTicksSinceStart()
                                   : std::numeric_limits<int>::min();
    if (kart_id < g_observer_visual_state_cache.size())
    {
        const ObserverVisualStateCacheEntry& cached =
            g_observer_visual_state_cache[kart_id];
        // The option can be changed while the race is paused
        if (cached.m_valid && cached.m_tick == current_tick &&
            cached.m_true_doppler ==
                UserConfigParams::m_relativity_true_doppler &&
            (cached.m_observer_position - observer_position).length2()
                <= btScalar(1.0e-8f))
        {
            return cached.m_state;
        }
    }

    auto cacheResult = [&](const ObserverVisualState& state)
        -> ObserverVisualState
    {
        ObserverVisualStateCacheEntry& cache =
            getKartIndexedEntry(g_observer_visual_state_cache, kart_id);
        cache.m_valid = true;
        cache.m_tick = current_tick;
        cache.m_true_doppler = UserConfigParams::m_relativity_true_doppler;
        cache.m_observer_position = observer_position;
        cache.m_state = state;
        return state;
    };

    const RelativisticState& state = kart->getRelativisticState();

    // Relativity visuals are always active whenever relativity is enabled: the
    // configured c_light only alternates between the normal and powerup values,
    // it never switches the effect off.
    bool doppler_active = false;
    float doppler_strength = 0.0f;
    if (kart->getBlockedByPhotonTicks() > 0)
    {
        // First the flash of the photon, see RaceGUIBase::drawPhotonInFace,
        // then the realistic Doppler effect
        const float left =
            stk_config->ticks2Time(kart->getBlockedByPhotonTicks());
        const float since = Photon::getTimeSinceHit(kart);
        const float amount = std::min(1.0f, std::min(
            (since - 0.15f) / 0.45f, left / 0.4f));
        if (amount > 0.01f)
        {
            doppler_active = true;
            doppler_strength = 1.0f + amount;
        }
    }

    const Attachment* attachment = kart->getAttachment();
    const bool is_calabi_yau_squash = kart->isSquashed() && attachment &&
        attachment->getType() == Attachment::ATTACH_COMPACTIFICATION;

    if (kart->isSquashed() && !is_calabi_yau_squash)
    {
        doppler_active = true;
        doppler_strength = 1.0f;
    }
    if (attachment && attachment->getType() == Attachment::ATTACH_BOMB)
    {
        doppler_active = true;
        doppler_strength = 1.0f;
    }
    // Always the realistic effect, which also replaces the one of the items.
    // After the finish the camera looks back at the kart, and with a high speed
    // almost everything would be black.
    if (UserConfigParams::m_relativity_true_doppler &&
        !observer_kart->hasFinishedRace())
    {
        doppler_active = true;
        doppler_strength = 2.0f;
    }
    // c_light is observer-local: split-screen karts may be under different
    // time-dilation or warp-bubble effects in the same simulation tick.
    const float c_light = Relativity::getCurrentCLight(observer_kart);
    if (!std::isfinite((double)c_light) || c_light <= 0.0f)
        return cacheResult(visual_state);

    const float beta = std::min(std::max((float)state.m_coordinate_velocity.length() / c_light, 0.0f), 0.999f);
    const float gamma = 1.0f / sqrt(1.0f - beta * beta);
    btVector3 beta_vector = state.m_coordinate_velocity / c_light;

    if (!std::isfinite((double)beta_vector.x()) ||
        !std::isfinite((double)beta_vector.y()) ||
        !std::isfinite((double)beta_vector.z()))
    {
        beta_vector = btVector3(0.0f, 0.0f, 0.0f);
    }

    const btScalar beta_vector_length2 = beta_vector.length2();
    if (beta < 0.0001f || beta_vector_length2 <= btScalar(1.0e-8f))
    {
        // Light from moving karts also needs time to reach an observer at rest
        visual_state.m_valid = true;
        visual_state.m_item_active = true;
        visual_state.m_doppler_active = doppler_active;
        visual_state.m_doppler_strength = doppler_strength;
        visual_state.m_c_light = c_light;
        visual_state.m_observer_position = observer_position;
        return cacheResult(visual_state);
    }

    const btVector3 smoothed_direction = getSmoothedVisualDirection(
        observer_kart, observer_position, state.m_coordinate_velocity, beta);
    if (smoothed_direction.length2() > MIN_VISUAL_DIRECTION_LENGTH2)
    {
        beta_vector = smoothed_direction * beta;
    }
    else
    {
        const btScalar beta_vector_length = btSqrt(beta_vector_length2);
        if (beta_vector_length > btScalar(beta))
            beta_vector *= btScalar(beta / beta_vector_length);
    }

    visual_state.m_valid = true;
    visual_state.m_item_active = true;
    visual_state.m_doppler_active = doppler_active;
    visual_state.m_doppler_strength = doppler_strength;
    visual_state.m_scanner_center_active = false;
    visual_state.m_c_light = c_light;
    visual_state.m_beta = beta;
    visual_state.m_gamma = gamma;
    visual_state.m_inverse_gamma = 1.0f / gamma;
    visual_state.m_beta_vector = beta_vector;
    visual_state.m_observer_position = observer_position;
    return cacheResult(visual_state);
}   // buildObserverVisualState

// ----------------------------------------------------------------------------
void clearVisualMotionFilterForKart(unsigned int kart_id)
{
    // Only the thread of the player draws
    if (STKProcess::getType() != PT_MAIN)
        return;
    if (kart_id < g_visual_motion_filters.size())
        g_visual_motion_filters[kart_id] = VisualMotionFilterState();
    if (kart_id < g_observer_visual_state_cache.size())
        g_observer_visual_state_cache[kart_id] =
            ObserverVisualStateCacheEntry();
}   // clearVisualMotionFilterForKart

// ----------------------------------------------------------------------------
/** The kart was moved to a place that looks the same, and goes on as before.
 *  \param before Where it was. */
void shiftVisualMotionFilterForKart(unsigned int kart_id, const btVector3& before,
                                    const btVector3& shift)
{
    if (STKProcess::getType() != PT_MAIN)
        return;
    if (kart_id < g_visual_motion_filters.size())
    {
        btVector3& last = g_visual_motion_filters[kart_id].m_last_observer_position;
        if (last.distance(before) < 30.0f)
            last += shift;
    }
    if (kart_id < g_observer_visual_state_cache.size())
        g_observer_visual_state_cache[kart_id] =
            ObserverVisualStateCacheEntry();
}   // shiftVisualMotionFilterForKart

// ----------------------------------------------------------------------------
void clearAllVisualMotionFilters()
{
    if (STKProcess::getType() != PT_MAIN)
        return;
    g_visual_motion_filters.clear();
    g_observer_visual_state_cache.clear();
}   // clearAllVisualMotionFilters

// ----------------------------------------------------------------------------
void observerSnapshotUnitTesting()
{
#define MK_CHECK(cond) \
    do { if (!(cond)) Log::fatal("Relativity::observerSnapshotUnitTesting", \
                                 "Test failed: %s (line %d)", #cond, __LINE__); \
    } while(0)

    ObserverSnapshot empty = buildObserverSnapshot(nullptr, btVector3(0, 0, 1));
    (void)empty;
    MK_CHECK(!empty.m_valid);

    ObserverVisualState visual_empty =
        buildObserverVisualState(nullptr, btVector3(1.0f, 2.0f, 3.0f));
    (void)visual_empty;
    MK_CHECK(!visual_empty.m_valid);

    ObserverSnapshot snapshot;
    snapshot.m_valid = true;
    snapshot.m_beta = 0.95f;
    snapshot.m_gamma = 3.2f;
    snapshot.m_view_alignment = 1.0f;
    snapshot.m_forward_intensity = clamp01(
        1.0f * (0.65f * snapshot.m_beta +
                0.20f * std::min(snapshot.m_gamma - 1.0f, 2.5f)));
    snapshot.m_fov_scale = 1.0f + 0.35f * snapshot.m_forward_intensity;
    snapshot.m_camera_distance_scale =
        1.0f - 0.20f * snapshot.m_forward_intensity;
    snapshot.m_trigger_motion_blur = snapshot.m_forward_intensity > 0.35f;

    MK_CHECK(snapshot.m_forward_intensity > 0.9f);
    MK_CHECK(snapshot.m_fov_scale > 1.3f);
    MK_CHECK(snapshot.m_camera_distance_scale < 0.85f);
    MK_CHECK(snapshot.m_trigger_motion_blur);

    ObserverVisualState visual_state;
    visual_state.m_valid = true;
    visual_state.m_beta = 0.8f;
    visual_state.m_gamma = 1.6666666f;
    visual_state.m_inverse_gamma = 0.6f;
    visual_state.m_beta_vector = btVector3(0.8f, 0.0f, 0.0f);
    visual_state.m_observer_position = btVector3(4.0f, 5.0f, 6.0f);
    MK_CHECK(visual_state.m_beta_vector.length() > btScalar(0.79f));
    MK_CHECK(std::fabs((double)visual_state.m_inverse_gamma - 0.6) < 0.0001);
    MK_CHECK(std::fabs((double)visual_state.m_beta_vector.length()
                       - visual_state.m_beta) < 0.001);

    ObserverSnapshot default_snapshot;
    MK_CHECK(!default_snapshot.m_valid);
    MK_CHECK(std::fabs((double)default_snapshot.m_beta) < 0.000001);
    MK_CHECK(std::fabs((double)default_snapshot.m_gamma - 1.0) < 0.000001);
    MK_CHECK(std::fabs((double)default_snapshot.m_view_alignment) < 0.000001);
    MK_CHECK(std::fabs((double)default_snapshot.m_forward_intensity) < 0.000001);
    MK_CHECK(std::fabs((double)default_snapshot.m_fov_scale - 1.0) < 0.000001);
    MK_CHECK(std::fabs((double)default_snapshot.m_camera_distance_scale - 1.0)
             < 0.000001);
    MK_CHECK(!default_snapshot.m_trigger_motion_blur);

    ObserverVisualState default_visual;
    MK_CHECK(!default_visual.m_valid);
    MK_CHECK(!default_visual.m_item_active);
    MK_CHECK(!default_visual.m_doppler_active);
    MK_CHECK(std::fabs((double)default_visual.m_beta) < 0.000001);
    MK_CHECK(std::fabs((double)default_visual.m_gamma - 1.0) < 0.000001);
    MK_CHECK(std::fabs((double)default_visual.m_inverse_gamma - 1.0) < 0.000001);
    MK_CHECK((double)default_visual.m_beta_vector.length2() < 0.000001);

    MK_CHECK(snapshot.m_fov_scale > 1.0f);
    MK_CHECK(snapshot.m_camera_distance_scale < 1.0f);
    MK_CHECK(snapshot.m_trigger_motion_blur);
    MK_CHECK(snapshot.m_fov_scale - 1.0f > 0.0f);
    MK_CHECK(1.0f - snapshot.m_camera_distance_scale > 0.0f);

#undef MK_CHECK
}   // observerSnapshotUnitTesting

}   // namespace Relativity
