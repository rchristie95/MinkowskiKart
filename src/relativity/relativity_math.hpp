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
// the new setting, without the temporary effect of a powerup.
bool setCurrentCLight(float c_light,
                      float* applied_c_light = 0);
bool scaleCurrentCLight(float factor,
                        float* applied_c_light = 0);
float getConfiguredMaxBeta();
// Changes the max beta setting. Returns false if the rules are locked.
bool  setConfiguredMaxBeta(float max_beta);
float getMaxCoordinateSpeed();
float getMaxCoordinateSpeedForKart(const AbstractKart* kart);

// How fast a kart can drive as a fraction of the speed of light, for a maximum
// beta. boost (e.g. a zipper or skidding bonus) and nitro are between 0 (off)
// and 1. Only both together allow the maximum beta.
double getBetaLimit(double max_beta, double boost, double nitro);

double betaForSpeed(double speed, double c_light);
double gammaForSpeed(double speed, double c_light);
double properDt(double coordinate_dt, double gamma);

// How many seconds of track time to simulate for each real second. With the
// driver's clock, playback has a constant pace for the clock of the kart, so
// the rate is proportional to the Lorentz factor: the driver needs less time
// for the contracted track than a spectator next to it. Karts and light are
// slowed down by the same factor to keep this controllable, see
// getDriverClockSlowdown. Players in split screen share the average rate.
// Online, all computers have to follow the clock of the track.
// Call once per frame. real_dt is the real duration of the frame.
double updateDriverClockRate(double real_dt);
// Number of the current frame, and the real time (in seconds, at most 0.1) by
// which its picture is ahead of the previous one. For smoothing of what is drawn:
// the number of physics steps per frame varies, and is often 0.
unsigned int getFrameNumber();
float getFrameTime();
// Displayed seconds for each simulated second in the current race. The
// simulation keeps the original speed of karts and light, but with the driver's
// clock both are slower for the players. So all displayed times have to be
// multiplied by this, and all speeds divided. Then a second on the clock of the
// kart is a real second. 1 if the driver's clock is not used. Without a race
// this is the scale for the current settings.
double getRaceTimeScale();
// Displayed seconds on the clock of a kart for each simulated second, or 1 if
// the driver's clock is not used. For the kart of the player this is the
// inverse of the playback rate. Durations of power-ups are counted with it, so
// that they are as long as intended for the driver. Without it they would be
// several times longer whenever the Lorentz factor of the kart is small.
double getKartClockRate(double gamma);
// Factor for the force of the engine. Slower playback and slower karts would
// make a start from rest take several times as long as intended, so the engine
// is stronger (but not quite as much). 1 where playback is not slowed down.
double getEngineForceFactor(double gamma);
// If races are played on the driver's clock: all except online races.
bool   isDriverClockRace();
// The same as getRaceTimeScale for an offline race with these rules.
double getTimeScale(int difficulty, double c_light, double max_beta);
// If races are currently played at the rate of the driver's clock.
bool   isDriverClockActive();

void updateState(RelativisticState *state,
                 const btVector3& coordinate_velocity,
                 double signed_speed,
                 double coordinate_dt,
                 // At the place of the body, see spacetime_field.hpp
                 double c_light, double lapse = 1.0);

btVector3 clampVelocityToC(const btVector3& velocity,
                           float max_coordinate_speed,
                           bool *was_clamped = 0);

// By how much a body gets faster if it gets a push that would make one at rest as
// fast as boost. Less than boost, and always slower than light.
float getSpeedGain(float speed, float boost, float c_light);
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
// Lorentz contraction of an offset from the centre of a rigid object that moves
// with a velocity. The track is at rest, so its positions are measured in the
// world frame and only need retarded positions and aberration. But the mesh of a
// kart has the length measured by its driver. In the world frame it is shorter,
// and applying the same transformation to that restores the original shape for
// the driver. Same formula as contractMovingObject in relativity_visual.vert.
btVector3 contractMovingOffset(const btVector3& offset,
                               const btVector3& velocity, double c_light);

// Where an object was when it emitted the light that is seen at the origin now,
// if its position is relative now and it always had this velocity.
btVector3 getEmissionPosition(const btVector3& relative,
                              const btVector3& velocity, double c_light);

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
