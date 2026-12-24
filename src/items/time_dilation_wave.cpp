//
//  Minkowski Kart - deterministic expanding time-dilation wave.
//  Copyright (C) 2006-2015 Joerg Henrichs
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
//  along with this program.  If not, see <http://www.gnu.org/licenses/>.

#include "items/time_dilation_wave.hpp"

#include <algorithm>
#include <cmath>

#include "config/stk_config.hpp"
#include "items/attachment.hpp"
#include "items/projectile_manager.hpp"
#include "karts/abstract_kart.hpp"
#include "karts/kart_properties.hpp"
#include "modes/world.hpp"
#include "network/network_string.hpp"
#include "race/race_manager.hpp"
#include "relativity/relativity_math.hpp"
#include "utils/log.hpp"
#include "utils/string_utils.hpp"

// ----------------------------------------------------------------------------
float TimeDilationWave::getSpeed()
{
    return Relativity::getConfiguredNormalCLight();
}   // getSpeed

namespace
{
const float WAVE_EPSILON = 0.0001f;
const float QUADRATIC_EPSILON = 0.000001f;

float clamp01(float value)
{
    return std::max(0.0f, std::min(1.0f, value));
}
}

// ----------------------------------------------------------------------------
std::string TimeDilationWaveProjectile::makeIdentity(AbstractKart* owner,
                                                      int created_ticks)
{
    BareNetworkString identity;
    identity.addUInt8(RN_TIME_DILATION_WAVE)
             .addUInt8((uint8_t)(owner ? owner->getWorldKartId() : 0))
             .addUInt32((uint32_t)created_ticks);
    return std::string((char*)identity.getBuffer().data(),
                       identity.getBuffer().size());
}   // makeIdentity

// ----------------------------------------------------------------------------
TimeDilationWaveProjectile::TimeDilationWaveProjectile(
    AbstractKart* owner, const Vec3& origin, const Vec3& velocity)
    : Rewinder(), m_owner(owner), m_origin(origin), m_velocity(velocity),
      m_age_ticks(0), m_finished(false), m_active(true),
      m_has_confirmed_state(true)
{
    const int now = World::getWorld() ? World::getWorld()->getTicksSinceStart()
                                      : 0;
    setUniqueIdentity(makeIdentity(owner, now));
    ensureKartCapacity();
}   // TimeDilationWaveProjectile

// ----------------------------------------------------------------------------
void TimeDilationWaveProjectile::refire(const Vec3& origin,
                                        const Vec3& velocity)
{
    m_origin = origin;
    m_velocity = velocity;
    m_age_ticks = 0;
    m_finished = false;
    m_active = true;
    m_has_confirmed_state = true;
    m_affected.assign(m_affected.size(), 0);
    m_previous_positions.clear();
    ensureKartCapacity();
}   // refire

void TimeDilationWaveProjectile::resetKartPosition(unsigned int kart_id,
                                                   const Vec3& position)
{
    if (kart_id < m_previous_positions.size())
        m_previous_positions[kart_id] = position;
}

// ----------------------------------------------------------------------------
void TimeDilationWaveProjectile::ensureKartCapacity()
{
    World* world = World::getWorld();
    if (!world)
        return;
    const size_t count = world->getNumKarts();
    m_affected.resize(count, 0);
    const size_t old_count = m_previous_positions.size();
    m_previous_positions.resize(count);
    for (size_t i = old_count; i < count; i++)
    {
        AbstractKart* kart = world->getKart((unsigned int)i);
        if (kart)
            m_previous_positions[i] = kart->getXYZ();
    }
}

// ----------------------------------------------------------------------------
void TimeDilationWaveProjectile::affectKart(AbstractKart* kart, float distance)
{
    if (!kart || !m_owner || kart == m_owner || kart->isGhostKart() ||
        kart->isEliminated() || kart->isInvulnerable())
        return;

    // Don't slow down teammates in team world
    World* world = World::getWorld();
    if (world->hasTeam() &&
        world->getKartTeam(kart->getWorldKartId()) ==
        world->getKartTeam(m_owner->getWorldKartId()))
        return;

    const unsigned int kart_id = kart->getWorldKartId();
    if (kart_id >= m_affected.size() || m_affected[kart_id])
        return;

    // A shield absorbs the wave exactly when the moving front reaches the
    // kart.  Mark it consumed so a persistent shield/body contact cannot
    // consume more than one wave hit.
    if (kart->isShielded())
    {
        kart->decreaseShieldTime();
        m_affected[kart_id] = 1;
        return;
    }

    const float distance_fraction = clamp01(
        distance / TimeDilationWave::RADIUS);
    const float c_factor = 0.5f + 0.5f * distance_fraction;

    // Positions only describe who is ahead in a race, not in an arena.
    const bool is_arena = RaceManager::get()->isBattleMode() ||
                          RaceManager::get()->isSoccerMode();
    float rank_mult = 1.0f;
    if (!is_arena && m_owner->getPosition() > kart->getPosition())
    {
        float position_factor = 1.0f;
        if (kart->getPosition() != 1 && m_owner->getPosition() > 2)
        {
            const float rank_factor =
                (float)(kart->getPosition() - 1) /
                (float)(m_owner->getPosition() - 2);
            position_factor = 1.0f - rank_factor;
        }
        position_factor = clamp01(position_factor);
        rank_mult = 1.0f + position_factor *
            (m_owner->getKartProperties()->getTimeDilationDurationRankMult()
             - 1.0f);
    }

    kart->getAttachment()->set(
        Attachment::ATTACH_TIME_DILATION,
        stk_config->time2Ticks(
            m_owner->getKartProperties()->getTimeDilationDurationOther() *
            rank_mult),
        m_owner, false, c_factor, 0);
    m_affected[kart_id] = 1;
}   // affectKart

// ----------------------------------------------------------------------------
bool TimeDilationWaveProjectile::crossedWavefront(
    const Vec3& previous_position, const Vec3& current_position,
    const Vec3& previous_center, const Vec3& current_center,
    float previous_radius, float current_radius, float* contact_distance)
{
    // In the wave centre's frame, both the kart and the centre move linearly
    // during a fixed simulation step, as does the expanding radius.  The
    // signed squared distance to the front is consequently a quadratic.  A
    // root search catches a kart that enters and leaves the shell within one
    // tick even when both endpoints are outside it.
    const Vec3 start = previous_position - previous_center;
    const Vec3 delta = (current_position - current_center) - start;
    const double radius_delta = (double)current_radius - previous_radius;
    auto dot = [](const Vec3& left, const Vec3& right)
    {
        return (double)left.getX() * right.getX() +
               (double)left.getY() * right.getY() +
               (double)left.getZ() * right.getZ();
    };
    const double f0 = dot(start, start) -
                      (double)previous_radius * previous_radius;
    auto set_contact = [&](float t)
    {
        if (contact_distance)
            *contact_distance = (start + delta * t).length();
    };

    if (f0 <= WAVE_EPSILON)
    {
        // A kart already inside the front was reached in an earlier step.
        // The zero-radius origin is the one exception: a kart exactly at the
        // origin is hit on the first update.
        if (previous_radius <= WAVE_EPSILON &&
            start.length() <= WAVE_EPSILON)
        {
            set_contact(0.0f);
            return true;
        }
        return false;
    }

    const double a = dot(delta, delta) - radius_delta * radius_delta;
    const double b = 2.0 * (dot(start, delta) -
                            previous_radius * radius_delta);
    const double c = f0;
    double entry = 2.0;
    if (std::fabs(a) <= QUADRATIC_EPSILON)
    {
        if (std::fabs(b) > QUADRATIC_EPSILON)
        {
            const double t = -c / b;
            if (t >= 0.0 && t <= 1.0)
                entry = t;
        }
    }
    else
    {
        const double discriminant = b * b - 4.0 * a * c;
        if (discriminant >= 0.0f)
        {
            const double root = std::sqrt(discriminant);
            const double t1 = (-b - root) / (2.0 * a);
            const double t2 = (-b + root) / (2.0 * a);
            // These are analytic roots. Re-evaluating the squared distance
            // in float can round outside the shell and reject a real hit.
            if (t1 >= 0.0 && t1 <= 1.0)
                entry = std::min(entry, t1);
            if (t2 >= 0.0 && t2 <= 1.0)
                entry = std::min(entry, t2);
        }
    }

    if (entry > 1.0f)
        return false;
    set_contact((float)entry);
    return true;
}   // crossedWavefront

// ----------------------------------------------------------------------------
bool TimeDilationWaveProjectile::update(int ticks)
{
    if (!m_active || m_finished || ticks <= 0)
        return m_finished;

    World* world = World::getWorld();
    if (!world)
        return false;
    ensureKartCapacity();

    const float previous_time = stk_config->ticks2Time(m_age_ticks);
    m_age_ticks += ticks;
    const float current_time = stk_config->ticks2Time(m_age_ticks);
    const float speed = TimeDilationWave::getSpeed();
    const float previous_radius = speed * previous_time;
    const float current_radius = std::min(TimeDilationWave::RADIUS,
                                          speed * current_time);
    const Vec3 previous_center = m_origin + m_velocity * previous_time;
    const Vec3 current_center = m_origin + m_velocity * current_time;

    for (unsigned int i = 0; i < world->getNumKarts(); i++)
    {
        AbstractKart* kart = world->getKart(i);
        if (!kart || i >= m_affected.size() || m_affected[i] ||
            kart == m_owner || kart->isGhostKart() || kart->isEliminated())
            continue;

        const Vec3 previous_position = m_previous_positions[i];
        const Vec3 current_position = kart->getXYZ();
        float contact_distance = 0.0f;

        // Test the swept kart path against the expanding front.  This also
        // catches a fast kart that enters and leaves the shell in one tick.
        if (crossedWavefront(previous_position, current_position,
                             previous_center, current_center,
                             previous_radius, current_radius,
                             &contact_distance))
            affectKart(kart, contact_distance);

        // Even an affected kart is no longer relevant to this wave, but
        // keeping the position current makes the state complete if a rewind
        // restores this wave before the next update.
        m_previous_positions[i] = current_position;
    }

    if (current_radius >= TimeDilationWave::RADIUS)
        m_finished = true;
    return m_finished;
}   // update

// ----------------------------------------------------------------------------
void TimeDilationWaveProjectile::saveTransform()
{
    // A wave which is not present in the confirmed snapshot must not keep
    // affecting karts while rollback replays the world.  A fire event or a
    // restored state reactivates it below.
    m_active = false;
    m_has_confirmed_state = false;
}   // saveTransform

// ----------------------------------------------------------------------------
void TimeDilationWaveProjectile::computeError()
{
    if (!m_active && !m_has_confirmed_state)
        ProjectileManager::get()->removeTimeDilationWave(getUniqueIdentity());
}   // computeError

// ----------------------------------------------------------------------------
BareNetworkString* TimeDilationWaveProjectile::saveState(
    std::vector<std::string>* ru)
{
    if (m_finished)
        return nullptr;
    if (ru)
        ru->push_back(getUniqueIdentity());

    BareNetworkString* buffer = new BareNetworkString();
    buffer->add(m_origin).add(m_velocity)
          .addUInt16((uint16_t)std::max(0, std::min(m_age_ticks, 65535)));
    const size_t count = std::min<size_t>(m_affected.size(), 255);
    buffer->addUInt8((uint8_t)count);
    for (size_t i = 0; i < count; i++)
        buffer->addUInt8(m_affected[i] ? 1 : 0);
    buffer->addUInt8((uint8_t)count);
    for (size_t i = 0; i < count; i++)
        buffer->add(m_previous_positions[i]);
    return buffer;
}   // saveState

// ----------------------------------------------------------------------------
void TimeDilationWaveProjectile::restoreState(BareNetworkString* buffer,
                                              int count)
{
    (void)count;
    m_origin = buffer->getVec3();
    m_velocity = buffer->getVec3();
    m_age_ticks = buffer->getUInt16();
    const unsigned int affected_count = buffer->getUInt8();
    m_affected.assign(affected_count, 0);
    for (unsigned int i = 0; i < affected_count; i++)
        m_affected[i] = buffer->getUInt8() != 0;
    const unsigned int position_count = buffer->getUInt8();
    m_previous_positions.assign(position_count, Vec3());
    for (unsigned int i = 0; i < position_count; i++)
        m_previous_positions[i] = buffer->getVec3();
    m_active = true;
    m_has_confirmed_state = true;
    m_finished = false;
}   // restoreState

// ----------------------------------------------------------------------------
void TimeDilationWaveProjectile::unitTesting()
{
    auto require = [](bool condition, const char* message)
    {
        if (!condition)
            Log::fatal("TimeDilationWave", "%s", message);
    };
    const Vec3 origin(0.0f, 0.0f, 0.0f);
    float contact_distance = 0.0f;
    // A kart that moves through a fixed-radius shell during one tick must
    // still be hit even though both endpoints are outside it.
    require(crossedWavefront(Vec3(-40.0f, 0.0f, 0.0f),
                             Vec3(40.0f, 0.0f, 0.0f), origin, origin,
                             25.0f, 25.0f, &contact_distance),
            "missed a swept pass-through");
    require(contact_distance <= 25.001f,
            "reported swept contact outside shell");
    // A kart moving away from the wavefront must not be selected merely
    // because its initial position is in range.
    require(!crossedWavefront(Vec3(50.0f, 0.0f, 0.0f),
                              Vec3(80.0f, 0.0f, 0.0f), origin, origin,
                              25.0f, 50.0f),
            "hit kart outrunning front");
    // An outside kart entering an expanding front is selected.
    require(crossedWavefront(Vec3(80.0f, 0.0f, 0.0f),
                             Vec3(30.0f, 0.0f, 0.0f), origin, origin,
                             25.0f, 50.0f),
            "missed moving kart entering front");
    // A kart already inside at the start is not a new crossing.
    require(!crossedWavefront(Vec3(10.0f, 0.0f, 0.0f),
                              Vec3(5.0f, 0.0f, 0.0f), origin, origin,
                              25.0f, 50.0f),
            "re-hit kart already inside front");

    // The complete wave state, including per-victim/previous-position
    // vectors when present, must survive the rewinder serialization path.
    TimeDilationWaveProjectile original(nullptr, origin,
                                        Vec3(1.0f, 0.0f, 0.0f));
    original.m_age_ticks = 17;
    original.m_affected = {1, 0};
    original.m_previous_positions = {Vec3(2, 3, 4), Vec3(-5, 6, 7)};
    std::unique_ptr<BareNetworkString> state(original.saveState(nullptr));
    require(state != nullptr, "wave state was not serialized");
    TimeDilationWaveProjectile restored(nullptr, origin, origin);
    restored.restoreState(state.get(), (int)state->getTotalSize());
    std::unique_ptr<BareNetworkString> roundtrip(
        restored.saveState(nullptr));
    require(roundtrip != nullptr &&
                roundtrip->getBuffer() == state->getBuffer(),
            "wave state failed roundtrip");
}   // unitTesting
