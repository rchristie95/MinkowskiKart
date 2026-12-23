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

#ifndef HEADER_RELATIVITY_MATH_HPP
#define HEADER_RELATIVITY_MATH_HPP

#include "LinearMath/btVector3.h"

class AbstractKart;
class Material;

namespace UserConfigParams
{
enum class RelativityTrackClippingMode : int;
}

namespace Relativity
{

struct RelativisticState;
struct ObserverVisualState;

struct ApparentSurfaceHit
{
    bool             m_hit;
    btVector3        m_world_point;
    btVector3        m_world_normal;
    btVector3        m_apparent_point;
    btVector3        m_apparent_normal;
    const Material*  m_material;

    ApparentSurfaceHit();
};   // struct ApparentSurfaceHit

bool isEnabled();
bool shouldUseFirstPersonObserverCamera();
bool isPowerupCLightActive();
UserConfigParams::RelativityTrackClippingMode getTrackClippingMode();
bool useDynamicTrackTessellation();
bool useTrackHeightCorrection();
bool useTrackTangentVelocityProjection();
bool useWarpedTrackCollisionPhysics();

float getConfiguredNormalCLight();
float getConfiguredPowerupCLight();
float getCurrentCLight();
// Returns the ramped c_light seen by a particular observer.  The observer
// overload is required for split-screen: each local kart can have a
// different active c_light effect.
float getCurrentCLight(const AbstractKart* observer_kart);
void  setNetworkRules(float normal_c_light, float max_beta,
                      float powerup_multiplier = 10.0f);
void  clearNetworkRules();
bool  hasNetworkRules();
// Temporarily replaces the user's c_light and max beta without changing the
// saved settings, e.g. to repeat a race under the rules of a record, or for
// the relativity lesson. Network rules take precedence.
void  setRaceRules(float normal_c_light, float max_beta);
void  clearRaceRules();
bool  hasRaceRules();
// Returns true if c_light and max beta can't be changed at the moment: online,
// while race rules are set, and during races with a comparable result (time
// and lap trials, grand prix, story mode challenges) or the tutorial.
bool  areRulesLocked();
// If the rules were changed after the start of the current race, its times
// can't be compared with others anymore.
void  resetRulesChangedInRace();
bool  haveRulesChangedInRace();
// Must be called after all settings were reset, with the values used before.
void  handleConfigReset(int old_c_light, float old_max_beta);
float getPhysicsCLightForKart(const AbstractKart* kart);
float getMinimumAdjustableCLight();
float getMaximumAdjustableCLight();
float getCLightSliderFraction(float c_light);
float getWarpBubbleRadius();
// Resets the c-light ramp interpolation state. Call on race teardown so that
// each new race begins from the configured baseline rather than mid-ramp.
void  resetCurrentCLight();
// Sets the active slider-backed c_light, clamped to the adjustable range.
// The current runtime powerup state decides whether this writes to the normal
// slider or the powerup slider. If applied_c_light is non-null it receives
// the post-clamp runtime c_light.
bool setCurrentCLight(float c_light,
                      float* applied_c_light = 0);
bool scaleCurrentCLight(float factor,
                        float* applied_c_light = 0);
float getConfiguredMaxBeta();
// Changes the max beta setting. Returns false if the rules are locked.
bool  setConfiguredMaxBeta(float max_beta);
float getMaxCoordinateSpeed();
float getMaxCoordinateSpeedForKart(const AbstractKart* kart);

double betaForSpeed(double speed, double c_light);
double gammaForSpeed(double speed, double c_light);
double properDt(double coordinate_dt, double gamma);

void updateState(RelativisticState *state,
                 const btVector3& coordinate_velocity,
                 double signed_speed,
                 double coordinate_dt,
                 double c_light);

btVector3 clampVelocityToC(const btVector3& velocity,
                           float max_coordinate_speed,
                           bool *was_clamped = 0);

float scaleLongitudinalForce(float force, float signed_speed,
                             float c_light);
unsigned int getVelocityClampCount();
void resetDebugCounters();

float getVisualShellOffset(const AbstractKart* observer_kart,
                           const btVector3& observer_position,
                           const btVector3& world_position,
                           const btVector3& world_normal,
                           const btVector3& object_velocity =
                               btVector3(0.0f, 0.0f, 0.0f));
btVector3 applyVisualPosition(const btVector3& world_position,
                              const ObserverVisualState& observer_state,
                              const btVector3& object_velocity =
                                  btVector3(0.0f, 0.0f, 0.0f));
btVector3 applyVisualNormal(const btVector3& world_position,
                            const btVector3& world_normal,
                            const ObserverVisualState& observer_state);
bool castApparentDriveableRay(const AbstractKart* observer_kart,
                              const btVector3& observer_position,
                              const btVector3& from,
                              const btVector3& to,
                              ApparentSurfaceHit* hit,
                              bool interpolate_normal = true);

namespace KartAdapter
{
float scalePropulsiveForce(float force, float signed_speed);
btVector3 clampVelocity(const btVector3& velocity, bool *was_clamped = 0);
}

void unitTesting();

}   // namespace Relativity

#endif
