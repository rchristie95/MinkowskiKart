//
//  MinkowskiKart - a fun racing game with go-kart
//
//  This program is free software; you can redistribute it and/or
//  modify it under the terms of the GNU General Public License
//  as published by the Free Software Foundation; either version 3
//  of the License, or (at your option) any later version.

#include "relativity/spacetime_field.hpp"

#include "config/stk_config.hpp"
#include "items/black_hole.hpp"
#include "items/projectile_manager.hpp"
#include "items/wormhole.hpp"
#include "karts/abstract_kart.hpp"
#include "modes/world.hpp"
#include "relativity/relativity_math.hpp"
#include "utils/log.hpp"

#include <algorithm>
#include <cmath>

namespace Spacetime
{
namespace
{
    // ------------------------------------------------------------------------
    /** The regions behind the waves of time dilation. */
    float getWaveLapse(const btVector3& position, float time)
    {
        const ProjectileManager* manager = ProjectileManager::get();
        return manager ? manager->getTimeDilationLapse(position, time) : 1.0f;
    }   // getWaveLapse

    // ------------------------------------------------------------------------
    /** The surroundings of black holes. */
    float getBlackHoleLapse(const btVector3& position, float time)
    {
        return BlackHole::getLapse(position, time);
    }   // getBlackHoleLapse
}   // namespace

// ----------------------------------------------------------------------------
float getLapse(const btVector3& position, float time)
{
    if (!Relativity::isEnabled())
        return 1.0f;
    return std::max(MIN_LAPSE, getWaveLapse(position, time) *
                               getBlackHoleLapse(position, time));
}   // getLapse

// ----------------------------------------------------------------------------
float getLocalCLight(const btVector3& position, float time)
{
    return getLapse(position, time) * Relativity::getConfiguredNormalCLight();
}   // getLocalCLight

// ----------------------------------------------------------------------------
void getShortcuts(float time, std::vector<Shortcut>* shortcuts)
{
    shortcuts->clear();
    std::vector<Wormhole*> wormholes;
    ProjectileManager::get()->getWormholes(&wormholes);
    for (const Wormhole* wormhole : wormholes)
        wormhole->getShortcuts(time, shortcuts);
}   // getShortcuts

// ----------------------------------------------------------------------------
bool entersShortcut(const btVector3& from, const btVector3& to,
                    btTransform* change, float radius)
{
    std::vector<Wormhole*> wormholes;
    ProjectileManager::get()->getWormholes(&wormholes);
    for (Wormhole* wormhole : wormholes)
    {
        if (wormhole->isEntered(from, to, radius, change))
            return true;
    }
    return false;
}   // entersShortcut

// ----------------------------------------------------------------------------
float getLapseForBlackHole(const btVector3& position, float time,
                           const BlackHole* hole)
{
    if (!Relativity::isEnabled())
        return 1.0f;
    return std::max(MIN_LAPSE, getWaveLapse(position, time) *
                               BlackHole::getLapse(position, time, hole));
}   // getLapseForBlackHole

// ----------------------------------------------------------------------------
btVector3 getCarrierVelocity(const btVector3& position, float time)
{
    btVector3 result(0.0f, 0.0f, 0.0f);
    World* world = World::getWorld();
    if (!world || !Relativity::isEnabled())
        return result;
    // The same thickness of the wall for all speeds
    const float WALL = 1.0f;
    const float radius = Relativity::getWarpBubbleRadius();
    const float dt = std::min(0.0f, time -
        stk_config->ticks2Time(world->getTicksSinceStart()));
    float strongest = 0.0f;
    for (unsigned int i = 0; i < world->getNumKarts(); i++)
    {
        const AbstractKart* kart = world->getKart(i);
        if (kart->isGhostKart() || kart->isEliminated() || !kart->isShielded())
            continue;
        const btVector3 velocity = kart->getVelocity();
        const float distance =
            (kart->getXYZ() + velocity * dt - position).length();
        if (distance >= radius)
            continue;
        const float x = std::min(1.0f, (radius - distance) / WALL);
        const float strength = x * x * (3.0f - 2.0f * x);
        // Where bubbles overlap, the nearer wall decides
        if (strength > strongest)
        {
            strongest = strength;
            result = velocity * strength;
        }
    }
    return result;
}   // getCarrierVelocity

// ----------------------------------------------------------------------------
float addVelocities(float v, float u, float c_light)
{
    return (v + u) / (1.0f + v * u / (c_light * c_light));
}   // addVelocities

// ----------------------------------------------------------------------------
float getFrequency(btVector3 beta, const btVector3& direction)
{
    if (beta.length2() > 0.99f * 0.99f)
        beta *= 0.99f / beta.length();
    return (1.0f - beta.dot(direction)) / sqrtf(1.0f - beta.length2());
}   // getFrequency

// ----------------------------------------------------------------------------
/** All observers have to agree about what the power-ups do. */
void unitTesting()
{
    int failures = 0;
    for (float c : { 15.0f, 20.0f, 35.0f, 200.0f })
    {
        // Shots and hits with light, for observers along the road
        for (float gap = -40.0f; gap <= 40.0f; gap += 10.0f)
        {
            for (float target = -0.95f; target <= 0.96f; target += 0.19f)
            {
                const double sign = gap < 0.0f ? -1.0 : 1.0;
                const double time = fabs(gap) / (c * (1.0 - sign * target));
                const double way = sign * c * time;
                for (double boost = -0.99; boost < 0.995; boost += 0.11)
                {
                    const double gamma = 1.0 / sqrt(1.0 - boost * boost);
                    const double t = gamma * (time - boost * way / c);
                    const double x = gamma * (way - boost * c * time);
                    // The shot is before the hit, with the same speed of light
                    if (t < 0.0 || fabs(fabs(x) - c * t) > 0.001 * c * t + 1e-9)
                        failures++;
                }
            }
        }
        for (float v = -0.98f; v <= 0.985f; v += 0.07f)
        {
            for (float u = -0.98f; u <= 0.985f; u += 0.07f)
            {
                const float sum = addVelocities(v * c, u * c, c) / c;
                if (!(fabsf(sum) < 1.0f))
                    failures++;
                // How the light changes only depends on the relative velocity
                const btVector3 along(0.0f, 0.0f, 1.0f);
                const float expected = getFrequency(along * u, along);
                const float doppler = getFrequency(along * sum, along) /
                                      getFrequency(along * v, along);
                if (fabsf(sum) < 0.98f &&
                    fabsf(doppler - expected) > 0.01f * expected)
                    failures++;
            }
        }
    }
    if (failures > 0)
        Log::fatal("Spacetime", "%d relations are wrong.", failures);
}   // unitTesting
}   // namespace Spacetime
