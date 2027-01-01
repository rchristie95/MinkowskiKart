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

#include "relativity/relativity_math.hpp"

#include "config/stk_config.hpp"
#include "config/user_config.hpp"
#include "guiengine/engine.hpp"
#include "karts/abstract_kart.hpp"
#include "karts/kart.hpp"
#include "karts/abstract_characteristic.hpp"
#include "karts/kart_properties_manager.hpp"
#include "modes/tutorial_world.hpp"
#include "modes/world.hpp"
#include "network/network_config.hpp"
#include "physics/triangle_mesh.hpp"
#include "race/race_manager.hpp"
#include "relativity/observer_snapshot.hpp"
#include "relativity/relativistic_state.hpp"
#include "tracks/track.hpp"
#include "tracks/track_object_manager.hpp"
#include "utils/log.hpp"
#include "utils/stk_process.hpp"
#include "utils/vec3.hpp"
#include "utils/time.hpp"

#include <cmath>
#include <limits>
#include <unordered_map>

namespace
{
const double MIN_C_LIGHT = 0.001;
const double MAX_BETA_EPSILON = 1.0e-9;
const float DEFAULT_NORMAL_C_LIGHT = 35.0f;
const float MIN_ADJUSTABLE_C_LIGHT = 15.0f;
const float MAX_ADJUSTABLE_C_LIGHT = 1000.0f;
// Must match C_LIGHT_STEP in options_screen_relativity.cpp so that
// setCurrentCLight stores values that align with what the slider can express.
const int C_LIGHT_SNAP_STEP = 5;
const float DEFAULT_WARP_BUBBLE_RADIUS = 3.5f;
const float APPARENT_NORMAL_SAMPLE_DISTANCE = 0.20f;
// The speed of light of a kart can change suddenly, e.g. because of a warp
// bubble. The rate of its clock follows within about this time in seconds.
const double DRIVER_CLOCK_SMOOTHING = 0.05;
// Faster playback needs too many physics steps. The default speed limit of
// 99% of the speed of light doesn't reach this.
const double MAX_DRIVER_CLOCK_RATE = 5.5;
// With skidding, slipstreams etc. karts are typically faster than the maximum
// speed of their engine by about this factor.
const double TYPICAL_SPEED_FACTOR = 1.2;
// Karts are not slowed down more than this.
const double MIN_DRIVER_CLOCK_SLOWDOWN = 0.25;
// How much of the slower pace of the driver's clock the engine makes up for.
const double DRIVER_CLOCK_ENGINE_FORCE = 0.75;
// The part of the maximum beta that the engine reaches without any boost:
// 84% of the speed of light with the default maximum of 99%.
const double ENGINE_BETA_FRACTION = 0.84 / 0.99;

unsigned int g_velocity_clamp_count = 0;

// C-light ramp state. Each observer gets an independent ramp because a
// split-screen local kart can be inside a different powerup effect.
struct CLightRampState
{
    bool   initialized = false;
    float  ramp_start = 0.0f;
    float  last_target = 0.0f;
    double ramp_start_time = 0.0;
    int    cache_tick = -1;
    float  cache_value = DEFAULT_NORMAL_C_LIGHT;
};

std::unordered_map<unsigned int, CLightRampState> g_clight_ramps;
CLightRampState g_global_clight_ramp;

bool  g_network_rules_active = false;
float g_network_normal_c_light = DEFAULT_NORMAL_C_LIGHT;
float g_network_max_beta = 0.98f;
float g_network_powerup_multiplier = 10.0f;

bool  g_race_rules_active = false;
float g_race_normal_c_light = DEFAULT_NORMAL_C_LIGHT;
float g_race_max_beta = 0.98f;
bool  g_rules_changed_in_race = false;

double g_driver_clock_rate = 1.0;
bool   g_driver_clock_active = false;
unsigned int g_frame_number = 0;
float  g_frame_time = 0.0f;
double g_next_frame_time = 0.0;
// Displayed seconds per simulated second in the current race, or 0 if unknown
double g_driver_clock_scale = 0.0;
// Real duration of the current race, to compare it with the clocks
double g_driver_clock_real_time = 0.0;
// The same including skipped time of slow frames and pauses
double g_driver_clock_start = 0.0;

bool isFiniteVector(const btVector3& v)
{
    return std::isfinite((double)v.x()) &&
           std::isfinite((double)v.y()) &&
           std::isfinite((double)v.z());
}   // isFiniteVector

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

float smoothstep01(float value)
{
    const float t = clamp01(value);
    return t * t * (3.0f - 2.0f * t);
}   // smoothstep01

btVector3 normalizedOrDefault(const btVector3& v, const btVector3& fallback)
{
    if (!isFiniteVector(v))
        return fallback;

    const btScalar length2 = v.length2();
    if (length2 <= btScalar(1.0e-8f))
        return fallback;

    return v / btSqrt(length2);
}   // normalizedOrDefault

btVector3 worldDirectionToObserverDirection(const btVector3& world_direction,
                                            const btVector3& beta_vector,
                                            float gamma)
{
    if (!isFiniteVector(world_direction) || !isFiniteVector(beta_vector))
        return world_direction;

    const btScalar beta2 = beta_vector.length2();
    if (beta2 <= btScalar(1.0e-6f) || gamma <= 1.0f)
        return normalizedOrDefault(world_direction, btVector3(0.0f, 0.0f, 1.0f));

    const btVector3 direction =
        normalizedOrDefault(world_direction, btVector3(0.0f, 0.0f, 1.0f));
    const btScalar beta_dot = beta_vector.dot(direction);
    const btScalar denominator = btScalar(1.0f) + beta_dot;
    if (fabsf((float)denominator) < 1.0e-5f)
        return direction;

    btVector3 observer_direction =
        direction / gamma +
        ((((gamma / (gamma + 1.0f)) * beta_dot) + btScalar(1.0f))
         * beta_vector);
    observer_direction /= denominator;
    return normalizedOrDefault(observer_direction, direction);
}   // worldDirectionToObserverDirection

btVector3 getRelativisticEmissionRelativePosition(
    const btVector3& relative, const btVector3& object_velocity,
    float c_light)
{
    if (!isFiniteVector(relative) || !isFiniteVector(object_velocity) ||
        !std::isfinite((double)c_light) || c_light <= 1.0e-6f)
    {
        return relative;
    }

    const btScalar speed2 = object_velocity.length2();
    if (speed2 <= btScalar(1.0e-8f))
        return relative;

    const btScalar c2 = c_light * c_light;
    const btScalar a = speed2 - c2;
    if (fabsf((float)a) < 1.0e-6f)
        return relative;

    const btScalar b = relative.dot(object_velocity);
    const btScalar c = relative.dot(relative);
    const btScalar discriminant = b * b - a * c;
    if (discriminant < btScalar(0.0f))
        return relative;

    // The equation a*t^2 + 2*b*t + c = 0 has two roots; one retarded (past
    // emission) and one advanced (future). The physical retarded time is the
    // largest negative root — the most recent past emission event. Picking
    // whichever root appears first in the array is wrong when both roots are
    // negative: the wrong (older) emission is selected.
    const btScalar sqrt_disc = btSqrt(discriminant);
    const btScalar root0 = (-b + sqrt_disc) / a;
    const btScalar root1 = (-b - sqrt_disc) / a;

    // Candidate: most-recent past root (largest value that is still <= 0).
    btScalar emission_dt = btScalar(0.0f);
    bool found = false;
    for (int i = 0; i < 2; i++)
    {
        const btScalar r = (i == 0) ? root0 : root1;
        if (r > btScalar(0.0f) || r < btScalar(-1000.0f))
            continue;
        if (!found || r > emission_dt)
        {
            emission_dt = r;
            found = true;
        }
    }
    if (!found)
        return relative;

    return relative + object_velocity * emission_dt;
}   // getRelativisticEmissionRelativePosition

double clampAbsBeta(double beta)
{
    if (!std::isfinite(beta) || beta < 0.0)
        return 0.0;
    if (beta >= 1.0)
        return 1.0 - MAX_BETA_EPSILON;
    return beta;
}   // clampAbsBeta

float clampFiniteCLight(float c_light, float fallback)
{
    if (!std::isfinite((double)c_light) || c_light <= 0.0f)
        c_light = fallback;
    return std::max(MIN_ADJUSTABLE_C_LIGHT,
                    std::min(MAX_ADJUSTABLE_C_LIGHT, c_light));
}   // clampFiniteCLight

float getConfiguredNormalCLightValue()
{
    if (g_network_rules_active)
        return g_network_normal_c_light;
    if (g_race_rules_active)
        return g_race_normal_c_light;
    return clampFiniteCLight(
        (float)UserConfigParams::m_relativity_normal_c_light,
        DEFAULT_NORMAL_C_LIGHT);
}   // getConfiguredNormalCLightValue

float getConfiguredPowerupCLightValue()
{
    // Warp-bubble c_light is always 10× the normal c_light; not user-adjustable.
    return g_network_powerup_multiplier * getConfiguredNormalCLightValue();
}   // getConfiguredPowerupCLightValue

void getAdjustableCLightBounds(float* min_c_light,
                               float* max_c_light)
{
    if (min_c_light)
        *min_c_light = MIN_ADJUSTABLE_C_LIGHT;
    if (max_c_light)
        *max_c_light = MAX_ADJUSTABLE_C_LIGHT;
}   // getAdjustableCLightBounds

struct ActiveCLightTarget
{
    bool                          m_active;
    float                         m_target_c_light;
    AbstractKart::CLightTargetKind m_kind;

    ActiveCLightTarget()
        : m_active(false),
          m_target_c_light(0.0f),
          m_kind(AbstractKart::C_LIGHT_TARGET_NONE)
    {
    }
};   // struct ActiveCLightTarget

ActiveCLightTarget getActiveLocalPlayerCLightTarget()
{
    ActiveCLightTarget result;
    if (!World::getWorld() || !RaceManager::get())
        return result;

    const unsigned int num_local_players =
        RaceManager::get()->getNumLocalPlayers();
    for (unsigned int i = 0; i < num_local_players; i++)
    {
        AbstractKart* kart = World::getWorld()->getLocalPlayerKart(i);
        if (!kart)
            continue;

        AbstractKart::CLightTargetKind kind = AbstractKart::C_LIGHT_TARGET_NONE;
        const float target = kart->getCLightTarget(&kind);
        if (target <= 0.0f)
            continue;

        if (!result.m_active || target < result.m_target_c_light)
        {
            result.m_active = true;
            result.m_target_c_light = target;
            result.m_kind = kind;
        }
    }

    return result;
}   // getActiveLocalPlayerCLightTarget

}   // anonymous namespace

namespace Relativity
{

float getConfiguredNormalCLight()
{
    return getConfiguredNormalCLightValue();
}

/** Returns the speed of light for an observer without the lapse at its place,
 *  which is returned separately: its changes are already smooth. */
static float getTargetCLightForObserver(const AbstractKart* observer_kart,
                                        float* lapse)
{
    const float baseline = getConfiguredNormalCLightValue();
    float target = 0.0f;
    AbstractKart::CLightTargetKind kind = AbstractKart::C_LIGHT_TARGET_NONE;
    if (observer_kart)
        target = observer_kart->getCLightTarget(&kind);
    else
    {
        const ActiveCLightTarget active_target =
            getActiveLocalPlayerCLightTarget();
        if (active_target.m_active)
        {
            target = active_target.m_target_c_light;
            kind = active_target.m_kind;
        }
    }
    *lapse = 1.0f;
    if (!std::isfinite((double)target) || target <= (float)MIN_C_LIGHT)
        return baseline;
    if (kind == AbstractKart::C_LIGHT_TARGET_SLOW_TIME)
    {
        *lapse = target / baseline;
        return baseline;
    }
    return target;
}   // getTargetCLightForObserver

// ----------------------------------------------------------------------------
float getConfiguredPowerupCLight()
{
    return getConfiguredPowerupCLightValue();
}

// ----------------------------------------------------------------------------
void setNetworkRules(float normal_c_light, float max_beta,
                     float powerup_multiplier)
{
    g_network_normal_c_light = clampFiniteCLight(normal_c_light,
        DEFAULT_NORMAL_C_LIGHT);
    if (!std::isfinite((double)max_beta))
        max_beta = 0.98f;
    g_network_max_beta = std::max(0.10f, std::min(0.99f, max_beta));
    if (!std::isfinite((double)powerup_multiplier) ||
        powerup_multiplier <= 0.0f)
    {
        powerup_multiplier = 10.0f;
    }
    g_network_powerup_multiplier = powerup_multiplier;
    g_network_rules_active = true;
    resetCurrentCLight();
}   // setNetworkRules

// ----------------------------------------------------------------------------
void clearNetworkRules()
{
    g_network_rules_active = false;
    g_network_normal_c_light = DEFAULT_NORMAL_C_LIGHT;
    g_network_max_beta = 0.98f;
    g_network_powerup_multiplier = 10.0f;
    resetCurrentCLight();
}   // clearNetworkRules

// ----------------------------------------------------------------------------
bool hasNetworkRules()
{
    return g_network_rules_active;
}   // hasNetworkRules

// ----------------------------------------------------------------------------
void setRaceRules(float normal_c_light, float max_beta)
{
    g_race_normal_c_light = std::max(getMinimumAdjustableCLight(),
        std::min(getMaximumAdjustableCLight(),
                 clampFiniteCLight(normal_c_light, DEFAULT_NORMAL_C_LIGHT)));
    g_race_max_beta = std::isfinite((double)max_beta) && max_beta > 0.0f
                    ? std::min(max_beta, 0.99f) : 0.98f;
    g_race_rules_active = true;
    // The lesson changes the rules between its runs
    g_driver_clock_scale = 0.0;
    resetCurrentCLight();
}   // setRaceRules

// ----------------------------------------------------------------------------
void clearRaceRules()
{
    if (!g_race_rules_active)
        return;
    g_race_rules_active = false;
    resetCurrentCLight();
}   // clearRaceRules

// ----------------------------------------------------------------------------
bool hasRaceRules()
{
    return g_race_rules_active;
}   // hasRaceRules

// ----------------------------------------------------------------------------
bool areRulesLocked()
{
    if (g_network_rules_active || g_race_rules_active)
        return true;
    if (!World::getWorld())
        return false;

    const RaceManager* rm = RaceManager::get();
    return NetworkConfig::get()->isNetworking()                       ||
           rm->isTimeTrialMode() || rm->isLapTrialMode()              ||
           rm->isTutorialMode()  || rm->raceWasStartedFromOverworld() ||
           rm->getMajorMode() == RaceManager::MAJOR_MODE_GRAND_PRIX;
}   // areRulesLocked

// ----------------------------------------------------------------------------
/** Remembers a change of the rules, unless the clock is not running yet. */
static void noteRulesChange()
{
    const World* world = World::getWorld();
    if (world && !world->isStartPhase())
        g_rules_changed_in_race = true;
}   // noteRulesChange

// ----------------------------------------------------------------------------
void resetRulesChangedInRace()
{
    g_rules_changed_in_race = false;
}   // resetRulesChangedInRace

// ----------------------------------------------------------------------------
bool haveRulesChangedInRace()
{
    return g_rules_changed_in_race;
}   // haveRulesChangedInRace

// ----------------------------------------------------------------------------
void handleConfigReset(int old_c_light, float old_max_beta)
{
    if (areRulesLocked())
    {
        UserConfigParams::m_relativity_normal_c_light = old_c_light;
        UserConfigParams::m_relativity_max_beta = old_max_beta;
    }
    else if (old_c_light != (int)UserConfigParams::m_relativity_normal_c_light ||
        old_max_beta != (float)UserConfigParams::m_relativity_max_beta)
    {
        noteRulesChange();
    }
    resetCurrentCLight();
}   // handleConfigReset

// ----------------------------------------------------------------------------
float getPhysicsCLightForKart(const AbstractKart* kart)
{
    if (kart)
    {
        const float target_c_light = kart->getCLightTarget();
        if (std::isfinite((double)target_c_light) &&
            target_c_light > (float)MIN_C_LIGHT)
        {
            return target_c_light;
        }
    }
    return getConfiguredNormalCLightValue();
}   // getPhysicsCLightForKart

ApparentSurfaceHit::ApparentSurfaceHit()
    : m_hit(false),
      m_world_point(0.0f, 0.0f, 0.0f),
      m_world_normal(0.0f, 1.0f, 0.0f),
      m_apparent_point(0.0f, 0.0f, 0.0f),
      m_apparent_normal(0.0f, 1.0f, 0.0f),
      m_material(nullptr)
{
}   // ApparentSurfaceHit

// ----------------------------------------------------------------------------
bool isEnabled()
{
    return true;
}   // isEnabled

// ----------------------------------------------------------------------------
bool shouldUseFirstPersonObserverCamera()
{
    return false;
}   // shouldUseFirstPersonObserverCamera

// ----------------------------------------------------------------------------
bool isPowerupCLightActive()
{
    if (!isEnabled())
        return false;

    return getActiveLocalPlayerCLightTarget().m_active;
}   // isPowerupCLightActive

// ----------------------------------------------------------------------------
UserConfigParams::RelativityTrackClippingMode getTrackClippingMode()
{
    const int mode = UserConfigParams::m_relativity_track_clipping_mode;
    if (mode == (int)UserConfigParams::RelativityTrackClippingMode::
            DYNAMIC_TESSELLATION)
    {
        return UserConfigParams::RelativityTrackClippingMode::
            DYNAMIC_TESSELLATION;
    }
    if (mode == (int)UserConfigParams::RelativityTrackClippingMode::
            HEIGHT_CORRECTION)
    {
        return UserConfigParams::RelativityTrackClippingMode::
            HEIGHT_CORRECTION;
    }
    if (mode == (int)UserConfigParams::RelativityTrackClippingMode::
            TANGENT_VELOCITY_PROJECTION)
    {
        return UserConfigParams::RelativityTrackClippingMode::
            TANGENT_VELOCITY_PROJECTION;
    }
    if (mode == (int)UserConfigParams::RelativityTrackClippingMode::
            WARPED_COLLISION_PHYSICS)
    {
        return UserConfigParams::RelativityTrackClippingMode::
            WARPED_COLLISION_PHYSICS;
    }
    if (mode == (int)UserConfigParams::RelativityTrackClippingMode::
            DISABLED)
    {
        return UserConfigParams::RelativityTrackClippingMode::DISABLED;
    }
    if (mode == (int)UserConfigParams::RelativityTrackClippingMode::
            TESSELLATION_AND_HEIGHT_CORRECTION)
    {
        return UserConfigParams::RelativityTrackClippingMode::
            TESSELLATION_AND_HEIGHT_CORRECTION;
    }
    // Unknown values: the default
    return UserConfigParams::RelativityTrackClippingMode::
        DYNAMIC_TESSELLATION;
}   // getTrackClippingMode

// ----------------------------------------------------------------------------
bool useDynamicTrackTessellation()
{
    const UserConfigParams::RelativityTrackClippingMode mode =
        getTrackClippingMode();
    return mode == UserConfigParams::RelativityTrackClippingMode::
            DYNAMIC_TESSELLATION ||
        mode == UserConfigParams::RelativityTrackClippingMode::
            WARPED_COLLISION_PHYSICS ||
        mode == UserConfigParams::RelativityTrackClippingMode::
            TESSELLATION_AND_HEIGHT_CORRECTION;
}   // useDynamicTrackTessellation

// ----------------------------------------------------------------------------
bool useTrackHeightCorrection()
{
    const UserConfigParams::RelativityTrackClippingMode mode =
        getTrackClippingMode();
    return mode == UserConfigParams::RelativityTrackClippingMode::
            HEIGHT_CORRECTION ||
        mode == UserConfigParams::RelativityTrackClippingMode::
            TESSELLATION_AND_HEIGHT_CORRECTION;
}   // useTrackHeightCorrection

// ----------------------------------------------------------------------------
bool useTrackTangentVelocityProjection()
{
    const UserConfigParams::RelativityTrackClippingMode mode =
        getTrackClippingMode();
    return mode == UserConfigParams::RelativityTrackClippingMode::
        TANGENT_VELOCITY_PROJECTION;
}   // useTrackTangentVelocityProjection

// ----------------------------------------------------------------------------
bool useWarpedTrackCollisionPhysics()
{
    const UserConfigParams::RelativityTrackClippingMode mode =
        getTrackClippingMode();
    return mode == UserConfigParams::RelativityTrackClippingMode::
        WARPED_COLLISION_PHYSICS;
}   // useWarpedTrackCollisionPhysics

// ----------------------------------------------------------------------------
// Advance one observer's c_light ramp. Keeping the time/target transition
// separate from kart lookup makes continuity and split-screen independence
// explicit and testable.
static float updateCLightRamp(float target_c_light, double now,
                              CLightRampState& ramp)
{
    constexpr double kCLightRampSeconds = 1.0;
    if (!ramp.initialized)
    {
        ramp.initialized = true;
        ramp.ramp_start = target_c_light;
        ramp.last_target = target_c_light;
        ramp.ramp_start_time = now - kCLightRampSeconds;
    }
    else if (target_c_light != ramp.last_target)
    {
        // Begin a new ramp from wherever we currently are toward the new
        // target. Computing the current interpolated value first means a
        // mid-transition reversal doesn't pop.
        const double prev_elapsed = now - ramp.ramp_start_time;
        const double prev_t = prev_elapsed >= kCLightRampSeconds ? 1.0
            : std::max(0.0, prev_elapsed / kCLightRampSeconds);
        const double smooth_prev_t = prev_t * prev_t *
            (3.0 - 2.0 * prev_t);
        const float current = (float)((1.0 - smooth_prev_t) * ramp.ramp_start
            + smooth_prev_t * ramp.last_target);
        ramp.ramp_start = current;
        ramp.last_target = target_c_light;
        ramp.ramp_start_time = now;
    }

    const double elapsed = now - ramp.ramp_start_time;
    const double t = elapsed >= kCLightRampSeconds ? 1.0
        : std::max(0.0, elapsed / kCLightRampSeconds);
    // Smoothstep for a gentler ease-in/ease-out.
    const double smooth_t = t * t * (3.0 - 2.0 * t);
    return (float)((1.0 - smooth_t) * ramp.ramp_start
        + smooth_t * ramp.last_target);
}   // updateCLightRamp

// ----------------------------------------------------------------------------
// Compute the ramped c_light value using the observer's cached ramp state.
static float computeCurrentCLight(const AbstractKart* observer_kart,
                                  CLightRampState& ramp)
{
    // Relativity never turns "off" here: normal driving always uses the
    // configured baseline c_light, and active on-kart powerup effects only
    // override that baseline temporarily.
    //
    // The transition between the two configured values is ramped over
    // kCLightRampSeconds of real time so that the Doppler / contraction visuals
    // don't snap abruptly when a powerup activates or ends.
    // In a region of slow time there is no ramp, otherwise the speed of the kart
    // relative to light would seem to change.
    float lapse;
    const float target_c_light =
        getTargetCLightForObserver(observer_kart, &lapse);
    return lapse *
        updateCLightRamp(target_c_light, StkTime::getRealTime(), ramp);
}   // computeCurrentCLight

// ----------------------------------------------------------------------------
float getCurrentCLight()
{
    // Cache the ramp result once per World tick so that rendering code calling
    // this for every warped object in the scene doesn't recompute the ramp or
    // poll kart targets on each call.
    const World* world = World::getWorld();
    const int tick = world ? world->getTicksSinceStart() : -1;
    if (tick != g_global_clight_ramp.cache_tick ||
        !g_global_clight_ramp.initialized)
    {
        const float c_light = computeCurrentCLight(NULL,
            g_global_clight_ramp);
        g_global_clight_ramp.cache_value = c_light;
        g_global_clight_ramp.cache_tick  = tick;
    }
    return g_global_clight_ramp.cache_value;
}   // getCurrentCLight

float getCurrentCLight(const AbstractKart* observer_kart)
{
    if (!observer_kart)
        return getCurrentCLight();

    CLightRampState& ramp = g_clight_ramps[observer_kart->getWorldKartId()];
    const World* world = World::getWorld();
    const int tick = world ? world->getTicksSinceStart() : -1;
    if (tick != ramp.cache_tick || !ramp.initialized)
    {
        ramp.cache_value = computeCurrentCLight(observer_kart, ramp);
        ramp.cache_tick = tick;
    }
    return ramp.cache_value;
}   // getCurrentCLight

// ----------------------------------------------------------------------------
void resetCurrentCLight()
{
    // Force re-initialisation on the next call to getCurrentCLight() so that
    // the new race always starts from the configured baseline rather than from
    // wherever the previous race's ramp left off. Also invalidate the per-tick
    // cache so the first call after reset never serves a stale value.
    // A server in the same process must not touch what the player's thread is
    // using for drawing.
    if (STKProcess::getType() != PT_MAIN)
        return;
    g_clight_ramps.clear();
    g_global_clight_ramp = CLightRampState();
    // The observer snapshot cache contains the c_light used to build each
    // camera UBO. Invalidate it together with the ramp so a settings or
    // network-rule change is visible in the same simulation tick.
    clearAllVisualMotionFilters();
}   // resetCurrentCLight

// ----------------------------------------------------------------------------
float getMinimumAdjustableCLight()
{
    float min_c_light = MIN_ADJUSTABLE_C_LIGHT;
    getAdjustableCLightBounds(&min_c_light, NULL);
    return min_c_light;
}   // getMinimumAdjustableCLight

// ----------------------------------------------------------------------------
float getMaximumAdjustableCLight()
{
    float max_c_light = MAX_ADJUSTABLE_C_LIGHT;
    getAdjustableCLightBounds(NULL, &max_c_light);
    return max_c_light;
}   // getMaximumAdjustableCLight

// ----------------------------------------------------------------------------
float getCLightSliderFraction(float c_light)
{
    const float min_c_light = getMinimumAdjustableCLight();
    const float max_c_light = getMaximumAdjustableCLight();
    const double clamped_speed = std::max((double)min_c_light,
        std::min((double)max_c_light, (double)c_light));
    const double min_log = std::log((double)min_c_light);
    const double max_log = std::log((double)max_c_light);
    if (!(max_log > min_log))
        return 0.0f;

    const double speed_log = std::log(clamped_speed);
    const double fraction = (speed_log - min_log) / (max_log - min_log);
    if (!std::isfinite(fraction))
        return 0.0f;

    return (float)std::max(0.0, std::min(1.0, fraction));
}   // getCLightSliderFraction

// ----------------------------------------------------------------------------
float getWarpBubbleRadius()
{
    return DEFAULT_WARP_BUBBLE_RADIUS;
}   // getWarpBubbleRadius

// ----------------------------------------------------------------------------
bool setCurrentCLight(float c_light,
                      float* applied_c_light)
{
    if (!std::isfinite((double)c_light))
        return false;

    // The server's c_light is authoritative online. Keep local controls from
    // silently changing a setting which cannot affect the active race, and
    // from changing the rules of a race which is compared with others.
    if (areRulesLocked())
        return false;
    const int old_c_light = UserConfigParams::m_relativity_normal_c_light;

    const float min_c_light = getMinimumAdjustableCLight();
    const float max_c_light = getMaximumAdjustableCLight();
    const float clamped_c_light = std::max(min_c_light,
        std::min(max_c_light, c_light));

    // Round to the slider's step granularity so that stored values are always
    // representable by the options-screen spinner.
    auto snapToStep = [&](float v) -> int {
        const int raw = (int)std::lround((double)v / C_LIGHT_SNAP_STEP)
                        * C_LIGHT_SNAP_STEP;
        return std::max((int)min_c_light,
                        std::min((int)max_c_light, raw));
    };

    // This is the user-configured baseline.  A warp-bubble or time-dilation
    // effect changes the effective c_light seen by the current observer, but
    // must not reinterpret a settings-spinner value as that temporary value.
    const float baseline_c_light = clamped_c_light;
    UserConfigParams::m_relativity_normal_c_light = snapToStep(
        std::max(min_c_light, std::min(max_c_light, baseline_c_light)));
    if (old_c_light != (int)UserConfigParams::m_relativity_normal_c_light)
        noteRulesChange();

    resetCurrentCLight();
    if (applied_c_light)
        *applied_c_light = getConfiguredNormalCLightValue();
    return true;
}   // setCurrentCLight

// ----------------------------------------------------------------------------
bool scaleCurrentCLight(float factor,
                        float* applied_c_light)
{
    if (!std::isfinite((double)factor) || factor <= 0.0f)
        return false;

    // Scale the configured baseline.  Scaling the ramped/effective value
    // would make the result depend on where a powerup transition happened to
    // be sampled and would double-apply the active powerup multiplier.
    return setCurrentCLight(getConfiguredNormalCLightValue() * factor,
                            applied_c_light);
}   // scaleCurrentCLight

// ----------------------------------------------------------------------------
bool setConfiguredMaxBeta(float max_beta)
{
    if (!std::isfinite((double)max_beta) || areRulesLocked())
        return false;
    const float old_max_beta = UserConfigParams::m_relativity_max_beta;
    UserConfigParams::m_relativity_max_beta =
        std::max(0.1f, std::min(0.99f, max_beta));
    if (old_max_beta != (float)UserConfigParams::m_relativity_max_beta)
        noteRulesChange();
    return true;
}   // setConfiguredMaxBeta

// ----------------------------------------------------------------------------
float getConfiguredMaxBeta()
{
    if (g_network_rules_active)
        return g_network_max_beta;
    if (g_race_rules_active)
        return g_race_max_beta;
    const float beta = (float)UserConfigParams::m_relativity_max_beta;
    if (!std::isfinite((double)beta) || beta <= 0.0f)
        return 0.95f;
    if (beta >= 1.0f)
        return 1.0f - 1.0e-6f;
    return beta;
}   // getConfiguredMaxBeta

// ----------------------------------------------------------------------------
float getMaxCoordinateSpeed()
{
    return getCurrentCLight() * getConfiguredMaxBeta();
}   // getMaxCoordinateSpeed

// ----------------------------------------------------------------------------
float getMaxCoordinateSpeedForKart(const AbstractKart* kart)
{
    return getPhysicsCLightForKart(kart) * getConfiguredMaxBeta();
}   // getMaxCoordinateSpeedForKart

// ----------------------------------------------------------------------------
double getBetaLimit(double max_beta, double boost, double nitro)
{
    boost = std::max(0.0, std::min(1.0, boost));
    nitro = std::max(0.0, std::min(1.0, nitro));
    // Rapidities can be added, so boost and nitro have the same effect
    const double engine = std::atanh(max_beta * ENGINE_BETA_FRACTION);
    const double maximum = std::atanh(max_beta);
    return std::tanh(engine + (maximum - engine) * 0.5 * (boost + nitro));
}   // getBetaLimit

// ----------------------------------------------------------------------------
double betaForSpeed(double speed, double c_light)
{
    if (!std::isfinite(speed) || c_light < MIN_C_LIGHT ||
        !std::isfinite(c_light))
    {
        return 0.0;
    }

    return clampAbsBeta(std::fabs(speed) / c_light);
}   // betaForSpeed

// ----------------------------------------------------------------------------
double gammaForSpeed(double speed, double c_light)
{
    const double beta = betaForSpeed(speed, c_light);
    const double beta2 = beta * beta;
    return 1.0 / std::sqrt(1.0 - beta2);
}   // gammaForSpeed

// ----------------------------------------------------------------------------
double properDt(double coordinate_dt, double gamma)
{
    if (!std::isfinite(coordinate_dt) || coordinate_dt <= 0.0)
        return 0.0;
    if (!std::isfinite(gamma) || gamma < 1.0)
        return coordinate_dt;
    return coordinate_dt / gamma;
}   // properDt

// ----------------------------------------------------------------------------
/** At the rate of the driver's clock, the track passes by faster than karts
 *  are designed for by the Lorentz factor. To keep them controllable, karts
 *  and light are both slowed down by the returned factor, which cancels that at
 *  a typical speed. Since beta doesn't change, the relativistic effects are as
 *  strong as before. If all speeds (and thus also accelerations) are scaled,
 *  each race takes the same course but just needs more time. So the simulation
 *  is not changed: it is played slower, and all displayed times and speeds are
 *  converted, see getRaceTimeScale.
 */
static double getDriverClockSlowdown(double engine_max_speed, double c_light,
                                     double max_beta)
{
    const double design_speed = engine_max_speed * TYPICAL_SPEED_FACTOR;
    const double speed = std::min(design_speed, c_light * max_beta);
    return std::min(1.0, std::max(MIN_DRIVER_CLOCK_SLOWDOWN,
        design_speed / (speed * gammaForSpeed(speed, c_light))));
}   // getDriverClockSlowdown

// ----------------------------------------------------------------------------
double getTimeScale(int difficulty, double c_light, double max_beta)
{
    // The speed of light of old records is not known
    if (c_light <= 0.0 || max_beta <= 0.0 || !kart_properties_manager)
        return 1.0;
    // The same for all karts, so that times can be compared
    float speed = 0.0f;
    bool is_set = false;
    kart_properties_manager->getBaseCharacteristic()->process(
        AbstractCharacteristic::ENGINE_MAX_SPEED, &speed, &is_set);
    const AbstractCharacteristic* characteristic =
        kart_properties_manager->getDifficultyCharacteristic(
            RaceManager::getDifficultyAsString(
                (RaceManager::Difficulty)difficulty));
    if (characteristic)
    {
        characteristic->process(AbstractCharacteristic::ENGINE_MAX_SPEED,
                                &speed, &is_set);
    }
    if (!is_set || speed <= 0.0f)
        return 1.0;
    return 1.0 / getDriverClockSlowdown(speed, c_light, max_beta);
}   // getTimeScale

// ----------------------------------------------------------------------------
double getRaceTimeScale()
{
    // The first run of the lesson has fast light, and its straight is easy to
    // drive
    if (NetworkConfig::get()->isNetworking() ||
        TutorialWorld::isRelativityLesson())
        return TutorialWorld::getLessonTimeScale();
    if (g_driver_clock_scale > 0.0)
        return g_driver_clock_scale;
    return getTimeScale(RaceManager::get()->getDifficulty(),
                        getConfiguredNormalCLight(), getConfiguredMaxBeta());
}   // getRaceTimeScale

// ----------------------------------------------------------------------------
bool isDriverClockRace()
{
    return !NetworkConfig::get()->isNetworking();
}   // isDriverClockRace

// ----------------------------------------------------------------------------
double getKartClockRate(double gamma)
{
    if (g_driver_clock_scale <= 0.0 || !isDriverClockRace())
        return 1.0;
    if (!std::isfinite(gamma) || gamma < 1.0)
        gamma = 1.0;
    return g_driver_clock_scale / gamma;
}   // getKartClockRate

// ----------------------------------------------------------------------------
double getEngineForceFactor(double gamma)
{
    return std::max(1.0, getKartClockRate(gamma) * DRIVER_CLOCK_ENGINE_FORCE);
}   // getEngineForceFactor

// ----------------------------------------------------------------------------
/** Returns the rate for a Lorentz factor. */
static double getDriverClockTarget(double gamma, double slowdown,
                                   double lapse = 1.0)
{
    if (!std::isfinite(gamma) || gamma < 1.0)
        gamma = 1.0;
    return std::min(gamma / lapse * slowdown, MAX_DRIVER_CLOCK_RATE);
}   // getDriverClockTarget

// ----------------------------------------------------------------------------
/** Moves the rate of the driver's clock smoothly towards a new value. */
static double approachDriverClockRate(double rate, double target,
                                      double real_dt)
{
    return target + (rate - target) *
           std::exp(-std::max(0.0, real_dt) / DRIVER_CLOCK_SMOOTHING);
}   // approachDriverClockRate

// ----------------------------------------------------------------------------
unsigned int getFrameNumber()
{
    return g_frame_number;
}   // getFrameNumber

// ----------------------------------------------------------------------------
float getFrameTime()
{
    return g_frame_time;
}   // getFrameTime

// ----------------------------------------------------------------------------
double updateDriverClockRate(double real_dt)
{
    g_frame_number++;
    // The physics steps of a frame are only simulated after it is drawn, so the
    // picture has moved by the duration of the previous frame.
    g_frame_time = (float)std::max(0.0, std::min(g_next_frame_time, 0.1));
    g_next_frame_time = real_dt;
    World* world = World::getWorld();
    if (!world || NetworkConfig::get()->isNetworking())
    {
        g_driver_clock_rate = 1.0;
        g_driver_clock_active = false;
        g_driver_clock_scale = 0.0;
        g_driver_clock_real_time = 0.0;
        return 1.0;
    }
    // Continue at the same rate after a pause
    if (world->getPhase() == WorldStatus::IN_GAME_MENU_PHASE)
    {
        g_driver_clock_active = false;
        return 1.0;
    }
    // The scale can't change during a race, otherwise its clocks would jump
    if (world->isStartPhase() || g_driver_clock_scale <= 0.0)
    {
        g_driver_clock_scale = 0.0;
        g_driver_clock_scale = getRaceTimeScale();
        g_driver_clock_real_time = 0.0;
    }
    g_driver_clock_active = true;
    if (world->isStartPhase())
    {
        // Nothing moves yet, so the countdown has its normal duration
        g_driver_clock_rate = 1.0;
        return 1.0;
    }

    // Players in split screen watch the same simulation, so they have to share
    // one rate: the average of their clocks.
    const double slowdown = 1.0 / g_driver_clock_scale;
    const unsigned int num_players = RaceManager::get()->getNumLocalPlayers();
    double sum = 0.0;
    int racing = 0;
    for (unsigned int i = 0; i < num_players; i++)
    {
        const Kart* kart =
            dynamic_cast<const Kart*>(world->getLocalPlayerKart(i));
        // The clock of the kart is stopped in the same cases, see
        // Kart::updateRelativisticState
        if (!kart || !world->isActiveRacePhase() || kart->isEliminated() ||
            kart->hasFinishedRace())
            continue;
        sum += getDriverClockTarget(kart->getRelativisticState().m_gamma,
                                    slowdown, kart->getLapse());
        racing++;
    }
    double target = racing > 0 ? sum / racing : slowdown;
    if (TutorialWorld::isNothingToSee())
        target = 1.0;
    // Karts are at rest at the start, so a sudden change can't be seen
    if (racing > 0 && g_driver_clock_real_time <= 0.0)
    {
        g_driver_clock_rate = target;
        g_driver_clock_start = StkTime::getRealTime() - real_dt;
    }
    g_driver_clock_rate =
        approachDriverClockRate(g_driver_clock_rate, target, real_dt);
    if (racing > 0)
        g_driver_clock_real_time += real_dt;
    else if (g_driver_clock_real_time > 0.0)
    {
        for (unsigned int i = 0; i < num_players; i++)
        {
            const Kart* kart =
                dynamic_cast<const Kart*>(world->getLocalPlayerKart(i));
            if (!kart)
                continue;
            const RelativisticState& state = kart->getRelativisticState();
            Log::info("Relativity", "Driver clock %d: real %.3f kart %.3f "
                "track %.3f scale %.4f wall %.3f", i, g_driver_clock_real_time,
                state.m_proper_time_s * g_driver_clock_scale,
                state.m_coordinate_time_s * g_driver_clock_scale,
                g_driver_clock_scale,
                StkTime::getRealTime() - g_driver_clock_start);
        }
        g_driver_clock_real_time = 0.0;
    }
    return g_driver_clock_rate;
}   // updateDriverClockRate

// ----------------------------------------------------------------------------
bool isDriverClockActive()
{
    return g_driver_clock_active;
}   // isDriverClockActive

// ----------------------------------------------------------------------------
void updateState(RelativisticState *state,
                 const btVector3& coordinate_velocity,
                 double signed_speed,
                 double coordinate_dt,
                 double c_light, double lapse)
{
    if (!state)
        return;

    const double abs_speed = std::fabs(signed_speed);
    state->m_coordinate_velocity = coordinate_velocity;
    state->m_speed = signed_speed;
    state->m_beta = betaForSpeed(abs_speed, c_light);
    state->m_gamma = gammaForSpeed(abs_speed, c_light);

    if (coordinate_dt > 0.0 && std::isfinite(coordinate_dt))
    {
        state->m_coordinate_time_s += coordinate_dt;
        const double proper_dt = properDt(coordinate_dt, state->m_gamma);
        // Where time is slow, the kart measures a speed that is higher by the
        // same factor, so the lapse has no effect on the distance
        state->m_proper_time_s += proper_dt * lapse;
        // Both frames agree on the relative speed, but not on the time
        state->m_track_distance      += abs_speed * coordinate_dt;
        state->m_contracted_distance += abs_speed * proper_dt;
    }
}   // updateState

// ----------------------------------------------------------------------------
btVector3 clampVelocityToC(const btVector3& velocity,
                           float max_coordinate_speed,
                           bool *was_clamped)
{
    if (was_clamped)
        *was_clamped = false;

    if (!isFiniteVector(velocity))
    {
        if (was_clamped)
            *was_clamped = true;
        return btVector3(0.0f, 0.0f, 0.0f);
    }

    if (!std::isfinite((double)max_coordinate_speed) ||
        max_coordinate_speed <= 0.0f)
    {
        return velocity;
    }

    const btScalar speed = velocity.length();
    if (speed <= max_coordinate_speed || speed <= 0.0f)
        return velocity;

    if (was_clamped)
        *was_clamped = true;
    ++g_velocity_clamp_count;
    return velocity * (max_coordinate_speed / speed);
}   // clampVelocityToC

// ----------------------------------------------------------------------------
float getSpeedGain(float speed, float boost, float c_light)
{
    if (c_light <= 0.0f || speed <= 0.0f || boost <= 0.0f)
        return boost;
    const double c = c_light;
    const double v = std::min((double)speed, c);
    const double w = std::min((double)boost, 0.99 * c);
    return (float)std::max(0.0, (v + w) / (1.0 + v * w / (c * c)) - v);
}   // getSpeedGain

float scaleLongitudinalForce(float force, float signed_speed,
                             float c_light)
{
    if (force == 0.0f || !std::isfinite((double)force) ||
        !std::isfinite((double)signed_speed))
    {
        return force;
    }

    const bool force_increases_forward_speed =
        signed_speed > 0.0f && force > 0.0f;
    const bool force_increases_reverse_speed =
        signed_speed < 0.0f && force < 0.0f;

    if (!force_increases_forward_speed && !force_increases_reverse_speed)
        return force;

    const double gamma = gammaForSpeed(signed_speed, c_light);
    const double scale = 1.0 / (gamma * gamma * gamma);
    return (float)(force * scale);
}   // scaleLongitudinalForce

unsigned int getVelocityClampCount()
{
    return g_velocity_clamp_count;
}   // getVelocityClampCount

// ----------------------------------------------------------------------------
void resetDebugCounters()
{
    g_velocity_clamp_count = 0;
}   // resetDebugCounters

// ----------------------------------------------------------------------------
float getVisualShellOffset(const AbstractKart* observer_kart,
                           const btVector3& observer_position,
                           const btVector3& world_position,
                           const btVector3& world_normal,
                           const btVector3& object_velocity)
{
    if (!Relativity::isEnabled() || !isFiniteVector(world_position) ||
        !isFiniteVector(world_normal))
    {
        return 0.0f;
    }

    const ObserverVisualState observer_state =
        buildObserverVisualState(observer_kart, observer_position);
    if (!observer_state.m_valid)
        return 0.0f;

    const btVector3 normal = normalizedOrDefault(
        world_normal, btVector3(0.0f, 1.0f, 0.0f));
    const btVector3 apparent_point = applyVisualPosition(
        world_position, observer_state, object_velocity);
    const float shell = (float)((apparent_point - world_position).dot(normal));
    if (!std::isfinite((double)shell) || shell <= 0.0f)
        return 0.0f;
    return shell;
}   // getVisualShellOffset

// ----------------------------------------------------------------------------
btVector3 contractMovingOffset(const btVector3& offset,
                               const btVector3& velocity, double c_light)
{
    const double speed2 = velocity.length2();
    if (!std::isfinite(speed2) || !std::isfinite(c_light) || c_light <= 0.0 ||
        speed2 < 1.0e-6)
        return offset;
    const double beta2 = std::min(speed2 / (c_light * c_light), 0.998);
    const double factor = (1.0 - std::sqrt(1.0 - beta2)) / speed2;
    return offset - velocity * (btScalar)(velocity.dot(offset) * factor);
}   // contractMovingOffset

// ----------------------------------------------------------------------------
btVector3 getEmissionPosition(const btVector3& relative,
                              const btVector3& velocity, double c_light)
{
    return getRelativisticEmissionRelativePosition(relative, velocity,
                                                   (float)c_light);
}   // getEmissionPosition

// ----------------------------------------------------------------------------
btVector3 applyVisualPosition(const btVector3& world_position,
                              const ObserverVisualState& observer_state,
                              const btVector3& object_velocity)
{
    if (!Relativity::isEnabled() || !observer_state.m_valid ||
        !isFiniteVector(world_position))
    {
        return world_position;
    }

    // No explicit Lorentz contraction here (karts are already contracted, see
    // contractMovingOffset): what an observer sees is fully
    // described by retarded (emission-time) positions plus aberration of the
    // incoming ray directions (Terrell-Penrose). Adding coordinate
    // contraction on top would double-count the effect; this also matches the
    // GPU pipeline in data/shaders/utils/relativity_visual.vert.
    btVector3 relative =
        world_position - observer_state.m_observer_position;
    if (relative.length2() <= btScalar(1.0e-6f))
        return observer_state.m_observer_position;

    relative = getRelativisticEmissionRelativePosition(
        relative, object_velocity, observer_state.m_c_light);
    if (relative.length2() <= btScalar(1.0e-6f))
        return observer_state.m_observer_position;

    const btScalar distance = relative.length();
    const btVector3 world_direction = relative / distance;
    const btVector3 observer_direction =
        worldDirectionToObserverDirection(world_direction,
                                          observer_state.m_beta_vector,
                                          observer_state.m_gamma);
    return observer_state.m_observer_position + observer_direction * distance;
}   // applyVisualPosition

// ----------------------------------------------------------------------------
btVector3 applyVisualNormal(const btVector3& /*world_position*/,
                            const btVector3& world_normal,
                            const ObserverVisualState& observer_state)
{
    // Light transport happens in the world frame, so surfaces keep their
    // world normals; the gamma-scaling that used to live here was part of the
    // removed contraction double-count (see applyVisualPosition).
    (void)observer_state;
    return normalizedOrDefault(world_normal, btVector3(0.0f, 1.0f, 0.0f));
}   // applyVisualNormal

// ----------------------------------------------------------------------------
bool castApparentDriveableRay(const AbstractKart* observer_kart,
                              const btVector3& observer_position,
                              const btVector3& from,
                              const btVector3& to,
                              ApparentSurfaceHit* hit,
                              bool interpolate_normal)
{
    if (hit)
        *hit = ApparentSurfaceHit();

    Track* track = Track::getCurrentTrack();
    if (!track)
        return false;

    btVector3 world_hit_point(0.0f, 0.0f, 0.0f);
    btVector3 world_normal(0.0f, 1.0f, 0.0f);
    const Material* material = NULL;

    const TriangleMesh& triangle_mesh = track->getTriangleMesh();
    const bool mesh_hit = triangle_mesh.castRay(from, to, &world_hit_point,
                                                &material, &world_normal,
                                                interpolate_normal);
    bool found = mesh_hit;

    // Ask the object manager separately with its own output storage and pick
    // the closer of the two. Chaining through a shared buffer relied on
    // TrackObjectManager::castRay reading the prior distance from a non-null
    // *material, which was unreliable when the triangle-mesh hit had no
    // material assigned (in that case any farther object hit would overwrite
    // the nearer mesh hit).
    TrackObjectManager* object_manager = track->getTrackObjectManager();
    if (object_manager)
    {
        btVector3 object_hit_point(0.0f, 0.0f, 0.0f);
        btVector3 object_normal(0.0f, 1.0f, 0.0f);
        const Material* object_material = NULL;
        if (object_manager->castRay(from, to, &object_hit_point,
                                    &object_material, &object_normal,
                                    interpolate_normal))
        {
            const btScalar object_distance2 =
                (object_hit_point - from).length2();
            const btScalar mesh_distance2 = mesh_hit
                ? (world_hit_point - from).length2()
                : std::numeric_limits<btScalar>::max();
            if (!mesh_hit || object_distance2 < mesh_distance2)
            {
                world_hit_point = object_hit_point;
                world_normal    = object_normal;
                material        = object_material;
                found           = true;
            }
        }
    }

    if (!found)
        return false;

    if (!hit)
        return true;

    hit->m_hit = true;
    hit->m_world_point = world_hit_point;
    hit->m_world_normal =
        normalizedOrDefault(world_normal, btVector3(0.0f, 1.0f, 0.0f));
    hit->m_material = material;

    const ObserverVisualState observer_state =
        buildObserverVisualState(observer_kart, observer_position);
    if (!observer_state.m_valid)
    {
        hit->m_apparent_point = world_hit_point;
        hit->m_apparent_normal = hit->m_world_normal;
        return true;
    }

    hit->m_apparent_point = applyVisualPosition(
        world_hit_point, observer_state, btVector3(0.0f, 0.0f, 0.0f));
    hit->m_apparent_normal = applyVisualNormal(
        world_hit_point, hit->m_world_normal, observer_state);
    return true;
}   // castApparentDriveableRay

namespace KartAdapter
{

float scalePropulsiveForce(float force, float /*signed_speed*/)
{
    // Engine force is not gamma-scaled. The hard speed cap in btKart::adjustSpeed
    // bounds kart velocity without creating a hidden cruise-speed equilibrium.
    return force;
}   // scalePropulsiveForce

btVector3 clampVelocity(const btVector3& velocity, bool *was_clamped)
{
    return Relativity::clampVelocityToC(
        velocity, Relativity::getMaxCoordinateSpeed(), was_clamped);
}   // clampVelocity

}   // namespace KartAdapter

// ----------------------------------------------------------------------------
void unitTesting()
{
// Use Log::fatal instead of assert() so tests fire in release builds too.
#define MK_CHECK(cond) \
    do { if (!(cond)) Log::fatal("Relativity::unitTesting", \
                                 "Test failed: %s (line %d)", #cond, __LINE__); \
    } while(0)

    const double c_light = 80.0;
    const double gamma_06c = gammaForSpeed(0.6 * c_light, c_light);
    (void)gamma_06c;
    MK_CHECK(std::fabs(gammaForSpeed(0.0, c_light) - 1.0) < 0.000001);
    // Half and half of the speed of light is 0.8, not 1
    MK_CHECK(std::fabs(getSpeedGain(10.0f, 10.0f, 20.0f) - 6.0f) < 0.0001f);
    MK_CHECK(std::fabs(getSpeedGain(20.0f, 3.0f, 20.0f)) < 0.0001f);
    MK_CHECK(std::fabs(getSpeedGain(1.0f, 1.0f, 1000.0f) - 1.0f) < 0.0001f);
    MK_CHECK(std::fabs(gamma_06c - 1.25) < 0.000001);
    MK_CHECK(std::fabs(properDt(1.0, 2.0) - 0.5) < 0.000001);

    // Two ways to write almost the same rotation
    const btQuaternion turn(btVector3(0.0f, 1.0f, 0.0f), 1.0f);
    const btQuaternion turn2(btVector3(0.0f, 1.0f, 0.0f), 1.0001f);
    MK_CHECK(std::fabs((double)slerpRotation(turn, -turn, 0.5f).length() -
                       1.0) < 0.001);
    MK_CHECK(std::fabs((double)slerpRotation(turn, -turn2, 0.5f).length() -
                       1.0) < 0.001);

    bool was_clamped = false;
    btVector3 v = clampVelocityToC(btVector3(100.0f, 0.0f, 0.0f),
                                   78.4f, &was_clamped);
    (void)v;
    MK_CHECK(was_clamped);
    MK_CHECK(std::fabs((double)v.length() - 78.4) < 0.001);

    const float scaled_force =
        scaleLongitudinalForce(100.0f, 0.6f * (float)c_light,
                               (float)c_light);
    (void)scaled_force;
    MK_CHECK(std::fabs((double)scaled_force - 51.2) < 0.001);
    MK_CHECK(scaleLongitudinalForce(-100.0f, 0.6f * (float)c_light,
                                    (float)c_light) == -100.0f);

    if (stk_config)
    {
        const float min_c_light = getMinimumAdjustableCLight();
        const float max_c_light = getMaximumAdjustableCLight();
        const int original_baseline =
            (int)UserConfigParams::m_relativity_normal_c_light;
        float adjusted_speed = 0.0f;
        (void)min_c_light;
        (void)max_c_light;
        (void)adjusted_speed;
        MK_CHECK(setCurrentCLight(0.5f, &adjusted_speed));
        MK_CHECK(std::fabs((double)adjusted_speed - min_c_light) < 0.0001);
        MK_CHECK(std::fabs((double)getCLightSliderFraction(min_c_light)) < 0.0001);
        MK_CHECK(std::fabs((double)getCLightSliderFraction(max_c_light) - 1.0)
                 < 0.0001);

        // Settings and +/- controls operate on the configured baseline.  The
        // active warp-bubble multiplier is applied later by the observer's
        // effective target and must not be folded into the stored setting.
        MK_CHECK(setCurrentCLight(40.0f, &adjusted_speed));
        MK_CHECK((int)UserConfigParams::m_relativity_normal_c_light == 40);
        MK_CHECK(scaleCurrentCLight(1.25f, &adjusted_speed));
        MK_CHECK((int)UserConfigParams::m_relativity_normal_c_light == 50);

        MK_CHECK(setCurrentCLight(35.0f, &adjusted_speed));
        MK_CHECK((int)UserConfigParams::m_relativity_normal_c_light == 35);

        // Prime the cached effective value at 10x baseline. Scaling must use
        // the baseline, rather than this temporary effective value.
        const World* test_world = World::getWorld();
        g_global_clight_ramp.initialized = true;
        g_global_clight_ramp.ramp_start = 350.0f;
        g_global_clight_ramp.last_target = 350.0f;
        g_global_clight_ramp.cache_tick = test_world ?
            test_world->getTicksSinceStart() : -1;
        g_global_clight_ramp.cache_value = 350.0f;
        MK_CHECK(std::fabs((double)getCurrentCLight() - 350.0) < 0.0001);
        MK_CHECK(scaleCurrentCLight(2.0f, &adjusted_speed));
        MK_CHECK((int)UserConfigParams::m_relativity_normal_c_light == 70);

        UserConfigParams::m_relativity_normal_c_light = original_baseline;
        resetCurrentCLight();
    }

    // Race rules replace the settings without changing them, and block
    // changes till they are cleared.
    {
        const int original_c_light =
            UserConfigParams::m_relativity_normal_c_light;
        const float original_max_beta =
            UserConfigParams::m_relativity_max_beta;
        setRaceRules(120.0f, 0.9f);
        MK_CHECK(hasRaceRules() && areRulesLocked());
        MK_CHECK(std::fabs((double)getConfiguredNormalCLight() - 120.0)
                 < 0.0001);
        MK_CHECK(std::fabs((double)getConfiguredMaxBeta() - 0.9) < 0.0001);
        MK_CHECK(!setCurrentCLight(40.0f));
        MK_CHECK(!setConfiguredMaxBeta(0.5f));
        MK_CHECK((int)UserConfigParams::m_relativity_normal_c_light ==
                 original_c_light);
        MK_CHECK((float)UserConfigParams::m_relativity_max_beta ==
                 original_max_beta);
        clearRaceRules();
        MK_CHECK(!hasRaceRules());
        MK_CHECK(std::fabs((double)getConfiguredMaxBeta() -
                           original_max_beta) < 0.0001);
    }

    // Two observer ramps must not share target or transition state. Reversing
    // one observer mid-ramp also keeps its value continuous at the switch.
    {
        CLightRampState warp_ramp;
        CLightRampState dilation_ramp;
        const double start_time = 100.0;
        MK_CHECK(std::fabs((double)updateCLightRamp(
            35.0f, start_time, warp_ramp) - 35.0) < 0.0001);
        MK_CHECK(std::fabs((double)updateCLightRamp(
            35.0f, start_time, dilation_ramp) - 35.0) < 0.0001);

        (void)updateCLightRamp(350.0f, start_time + 0.25, warp_ramp);
        (void)updateCLightRamp(31.5f, start_time + 0.25, dilation_ramp);
        const float warp_mid = updateCLightRamp(
            350.0f, start_time + 0.75, warp_ramp);
        const float dilation_mid = updateCLightRamp(
            31.5f, start_time + 0.75, dilation_ramp);
        MK_CHECK(warp_mid > 35.0f);
        MK_CHECK(dilation_mid < 35.0f);
        MK_CHECK(warp_mid > dilation_mid);

        const float warp_before_reversal = warp_mid;
        const float warp_after_reversal = updateCLightRamp(
            35.0f, start_time + 0.75, warp_ramp);
        MK_CHECK(std::fabs((double)warp_after_reversal -
                           warp_before_reversal) < 0.0001);
    }

    ObserverVisualState test_observer;
    test_observer.m_valid = true;
    test_observer.m_observer_position = btVector3(0.0f, 0.0f, 0.0f);
    test_observer.m_beta_vector = btVector3(0.6f, 0.0f, 0.0f);
    test_observer.m_gamma = (float)gammaForSpeed(0.6f * c_light, c_light);
    test_observer.m_inverse_gamma = 1.0f / test_observer.m_gamma;
    test_observer.m_c_light = (float)c_light;
    const btVector3 warped = applyVisualPosition(
        btVector3(5.0f, 1.0f, 0.0f), test_observer, btVector3(0.0f, 0.0f, 0.0f));
    // Aberration only changes the ray direction, so the apparent point stays
    // on the sphere of radius |world_pos| = sqrt(26) ~= 5.099 around the
    // observer. With the observer moving +x, forward beaming tilts the
    // apparent direction toward +x: x increases above its original 5.0 (toward
    // the 5.099 radius) and the y offset is compressed below its original 1.0.
    // (The earlier bound asserted x < 5.0, which is incompatible with
    // distance-preserving forward beaming; measured here as ~(5.074, 0.504).)
    MK_CHECK(warped.x() > 5.0f && warped.x() < 5.1f);
    MK_CHECK(warped.y() > 0.0f && warped.y() < 1.0f);

    MK_CHECK(std::fabs(betaForSpeed(0.0, c_light)) < 0.000001);
    MK_CHECK(std::fabs(betaForSpeed(0.6 * c_light, c_light) - 0.6) < 0.000001);
    {
        const double beta_at_c = betaForSpeed(c_light, c_light);
        MK_CHECK(beta_at_c > 0.9999 && beta_at_c < 1.0);
        const double beta_twice_c = betaForSpeed(2.0 * c_light, c_light);
        MK_CHECK(beta_twice_c > 0.9999 && beta_twice_c < 1.0);
        MK_CHECK(std::fabs(betaForSpeed(0.5 * c_light, 0.0)) < 0.000001);
    }

    MK_CHECK(std::fabs(properDt(0.0, 2.0)) < 0.000001);
    MK_CHECK(std::fabs(properDt(-1.0, 2.0)) < 0.000001);
    MK_CHECK(std::fabs(properDt(1.0, 0.5) - 1.0) < 0.000001);

    {
        RelativisticState state;
        updateState(nullptr, btVector3(0.0f, 0.0f, 0.0f), 0.0, 1.0, c_light);

        updateState(&state,
                    btVector3((float)(0.6 * c_light), 0.0f, 0.0f),
                    0.6 * c_light, 1.0, c_light);
        MK_CHECK(std::fabs(state.m_beta - 0.6) < 0.000001);
        MK_CHECK(std::fabs(state.m_gamma - 1.25) < 0.00001);
        MK_CHECK(std::fabs(state.m_coordinate_time_s - 1.0) < 0.000001);
        MK_CHECK(std::fabs(state.m_proper_time_s - 0.8) < 0.00001);
        MK_CHECK(std::fabs(state.m_track_distance - 0.6 * c_light) < 0.0001);
        MK_CHECK(std::fabs(state.m_contracted_distance -
                           0.6 * c_light / 1.25) < 0.0001);
        MK_CHECK(std::fabs((double)state.m_coordinate_velocity.getX() -
                           0.6 * c_light) < 0.01);

        // Where time is slow, everything happens as before but takes longer
        RelativisticState slow;
        updateState(&slow, btVector3((float)(0.3 * c_light), 0.0f, 0.0f),
                    0.3 * c_light, 2.0, 0.5 * c_light, 0.5);
        MK_CHECK(std::fabs(slow.m_gamma - 1.25) < 0.00001);
        MK_CHECK(std::fabs(slow.m_proper_time_s - state.m_proper_time_s) <
                 0.00001);
        MK_CHECK(std::fabs(slow.m_contracted_distance -
                           state.m_contracted_distance) < 0.0001);

        const double prev_coord_t = state.m_coordinate_time_s;
        const double prev_proper_t = state.m_proper_time_s;
        updateState(&state,
                    btVector3((float)(0.2 * c_light), 0.0f, 0.0f),
                    0.2 * c_light, 0.0, c_light);
        MK_CHECK(std::fabs(state.m_coordinate_time_s - prev_coord_t) < 0.000001);
        MK_CHECK(std::fabs(state.m_proper_time_s - prev_proper_t) < 0.000001);
        MK_CHECK(std::fabs(state.m_track_distance - 0.6 * c_light) < 0.0001);
        MK_CHECK(std::fabs(state.m_beta - 0.2) < 0.000001);
        MK_CHECK(std::fabs(state.m_gamma - 1.020620726) < 0.00001);
        MK_CHECK(std::fabs((double)state.m_coordinate_velocity.getX() -
                           0.2 * c_light) < 0.01);
    }

    {
        bool clamp_flag = false;
        const btVector3 slow = clampVelocityToC(
            btVector3(10.0f, 0.0f, 0.0f), 78.4f, &clamp_flag);
        MK_CHECK(!clamp_flag);
        MK_CHECK(std::fabs((double)slow.length() - 10.0) < 0.001);

        const btVector3 zero_vel = clampVelocityToC(
            btVector3(0.0f, 0.0f, 0.0f), 78.4f, &clamp_flag);
        MK_CHECK(!clamp_flag);
        MK_CHECK((double)zero_vel.length2() < 0.000001);

        const btVector3 neg_max = clampVelocityToC(
            btVector3(100.0f, 0.0f, 0.0f), -1.0f, &clamp_flag);
        MK_CHECK(!clamp_flag);
        MK_CHECK(std::fabs((double)neg_max.length() - 100.0) < 0.001);
    }

    MK_CHECK(scaleLongitudinalForce(0.0f, 0.6f * (float)c_light,
                                    (float)c_light) == 0.0f);
    MK_CHECK(scaleLongitudinalForce(-100.0f, 0.6f * (float)c_light,
                                    (float)c_light) == -100.0f);
    MK_CHECK(scaleLongitudinalForce(100.0f, -0.6f * (float)c_light,
                                    (float)c_light) == 100.0f);

    {
        resetDebugCounters();
        MK_CHECK(getVelocityClampCount() == 0u);

        bool dummy = false;
        clampVelocityToC(btVector3(200.0f, 0.0f, 0.0f), 78.4f, &dummy);
        MK_CHECK(getVelocityClampCount() == 1u);

        resetDebugCounters();
        MK_CHECK(getVelocityClampCount() == 0u);
    }

    {
        ObserverVisualState normal_test_observer;
        normal_test_observer.m_valid = true;
        normal_test_observer.m_observer_position = btVector3(0.0f, 0.0f, 0.0f);
        normal_test_observer.m_beta_vector = btVector3(0.6f, 0.0f, 0.0f);
        normal_test_observer.m_gamma =
            (float)gammaForSpeed(0.6 * c_light, c_light);
        normal_test_observer.m_inverse_gamma =
            1.0f / normal_test_observer.m_gamma;
        normal_test_observer.m_c_light = (float)c_light;
        const btVector3 apparent_normal = applyVisualNormal(
            btVector3(5.0f, 1.0f, 0.0f), btVector3(0.0f, 1.0f, 0.0f),
            normal_test_observer);
        MK_CHECK(std::fabs((double)apparent_normal.length() - 1.0) < 0.001);
    }

    // The driver sees the kart with its original shape at any speed
    for (double beta = 0.1; beta < 0.99; beta += 0.2)
    {
        const btVector3 velocity(0.0f, 0.0f, (float)(beta * c_light));
        ObserverVisualState driver;
        driver.m_valid = true;
        driver.m_beta_vector = btVector3(0.0f, 0.0f, (float)beta);
        driver.m_beta = (float)beta;
        driver.m_gamma = (float)gammaForSpeed(beta * c_light, c_light);
        driver.m_inverse_gamma = 1.0f / driver.m_gamma;
        driver.m_c_light = (float)c_light;
        const btVector3 wheels[2] = { btVector3( 0.6f, -1.0f, 3.4f),
                                      btVector3(-0.6f, -1.0f, 1.9f) };
        for (const btVector3& wheel : wheels)
        {
            const btVector3 seen = applyVisualPosition(
                contractMovingOffset(wheel, velocity, c_light), driver,
                velocity);
            // Only the direction can be seen
            MK_CHECK((seen.normalized() - wheel.normalized()).length() <
                     0.001f);
        }
    }

    // Playing at the rate of the driver's clock makes a real second a second of
    // proper time, also if the Lorentz factor changes suddenly and back.
    {
        const double frame = 1.0 / 60.0;
        double rate = 1.0, real_time = 0.0;
        RelativisticState state;
        for (int i = 0; i < 1200; i++)
        {
            const double speed =
                (i >= 300 && i < 900 ? 0.8 : 0.0) * c_light;
            rate = approachDriverClockRate(rate,
                getDriverClockTarget(gammaForSpeed(speed, c_light), 1.0),
                frame);
            MK_CHECK(rate >= 1.0 && rate < 1.6667);
            updateState(&state, btVector3((float)speed, 0.0f, 0.0f), speed,
                        frame * rate, c_light);
            real_time += frame;
            if (i == 899)
                MK_CHECK(std::fabs(rate - 1.0 / 0.6) < 0.0001);
        }
        MK_CHECK(std::fabs(state.m_proper_time_s - real_time) < 0.1);
        MK_CHECK(state.m_coordinate_time_s > real_time + 6.0);
        MK_CHECK(std::fabs(state.m_contracted_distance -
                           0.6 * state.m_track_distance) < 0.001);
        MK_CHECK(getDriverClockTarget(1.0e6, 1.0) <= MAX_DRIVER_CLOCK_RATE);

        // At a typical speed the track passes by as fast as without relativity
        const double slowdown = getDriverClockSlowdown(25.0, 35.0, 0.98);
        MK_CHECK(std::fabs(getDriverClockTarget(
            gammaForSpeed(30.0, 35.0), slowdown) - 1.0) < 0.0001);
        // No effect if light is fast, and a limit if it is slow
        MK_CHECK(getDriverClockSlowdown(25.0, 1000.0, 0.98) > 0.999);
        // Only a boost together with nitro reaches the maximum
        MK_CHECK(std::fabs(getBetaLimit(0.99, 0.0, 0.0) - 0.84) < 1.0e-6);
        MK_CHECK(std::fabs(getBetaLimit(0.99, 1.0, 1.0) - 0.99) < 1.0e-6);
        MK_CHECK(getBetaLimit(0.99, 1.0, 0.0) > 0.94);
        MK_CHECK(getBetaLimit(0.99, 1.0, 0.0) < 0.97);
        MK_CHECK(std::fabs(getBetaLimit(0.98, 1.0, 0.0) -
                           getBetaLimit(0.98, 0.0, 1.0)) < 1.0e-9);
        MK_CHECK(getDriverClockSlowdown(25.0, 5.0, 0.98) <= 1.0);
        MK_CHECK(getDriverClockSlowdown(25.0, 5.0, 0.98) >=
                 MIN_DRIVER_CLOCK_SLOWDOWN);
        // The clock of the kart shows real seconds after the conversion
        MK_CHECK(std::fabs(properDt(getDriverClockTarget(2.0, slowdown), 2.0)
                           / slowdown - 1.0) < 0.0001);
    }

#undef MK_CHECK
}   // unitTesting

}   // namespace Relativity
