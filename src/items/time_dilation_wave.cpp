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

#include "achievements/achievements_status.hpp"
#include "config/player_manager.hpp"
#include "config/stk_config.hpp"
#include "graphics/sp/sp_base.hpp"
#include "guiengine/engine.hpp"
#include "items/black_hole.hpp"
#include "items/projectile_manager.hpp"
#include "karts/abstract_kart.hpp"
#include "karts/controller/controller.hpp"
#include "karts/kart_properties.hpp"
#include "modes/tutorial_world.hpp"
#include "modes/world.hpp"
#include "network/network_string.hpp"
#include "relativity/relativity_math.hpp"
#include "relativity/spacetime_field.hpp"
#include "tracks/drive_graph.hpp"
#include "tracks/drive_node.hpp"
#include "utils/log.hpp"
#include "utils/string_utils.hpp"
#include "utils/test_env.hpp"

// ----------------------------------------------------------------------------
float TimeDilationWave::getSpeed()
{
    return Relativity::getConfiguredNormalCLight();
}   // getSpeed

namespace
{
const float WAVE_EPSILON = 0.0001f;
const float QUADRATIC_EPSILON = 0.000001f;

float smoothstep01(float value)
{
    value = std::max(0.0f, std::min(1.0f, value));
    return value * value * (3.0f - 2.0f * value);
}   // smoothstep01

// ----------------------------------------------------------------------------
/** 0 in a calm zone, 1 outside of it.
 *  \param offset Position relative to the start of the zone.
 *  \param driven How far the owner has to drive to that start. */
float getCalmFactor(const btVector3& offset, float age,
                    const TimeDilationWaveProjectile::CalmZone& calm,
                    float driven)
{
    // The part of its way where the owner can be
    const float end = calm.m_top_speed * age;
    if (calm.m_top_speed <= 0.0f || end < driven)
        return 1.0f;
    const float start = TimeDilationWave::CALM_SLOWEST * end;
    float closest = 1.0e10f;
    btVector3 from(0.0f, 0.0f, 0.0f);
    for (int i = 0; i < 3; i++)
    {
        const btVector3 line = calm.m_points[i] - from;
        const float length = std::max(line.length(), 0.01f);
        const float a = std::max(start - driven, 0.0f);
        const float b = i < 2 ? std::min(end - driven, length) :
                                end - driven;
        if (a <= b)
        {
            const btVector3 direction = line / length;
            const float along = std::max(a,
                std::min(b, (float)(offset - from).dot(direction)));
            closest = std::min(closest,
                (float)(offset - from - direction * along).length());
        }
        driven += length;
        from = calm.m_points[i];
    }
    // It grows, because the owner only roughly follows this way
    const float radius = TimeDilationWave::CALM_RADIUS +
                         TimeDilationWave::CALM_GROWTH * end;
    return smoothstep01((closest - radius) / TimeDilationWave::CALM_EDGE);
}   // getCalmFactor
}   // namespace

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
    AbstractKart* owner, const Vec3& origin, const Vec3& direction)
    : Rewinder(), m_owner(owner), m_origin(origin), m_direction(direction),
      m_age_ticks(0), m_start_ticks(0), m_finished(false), m_active(true),
      m_has_confirmed_state(true)
{
    const int now = World::getWorld() ? World::getWorld()->getTicksSinceStart()
                                      : 0;
    m_start_ticks = now;
    m_calm = findCalmZone(m_owner, m_origin, m_direction);
    setUniqueIdentity(makeIdentity(owner, now));
    ensureKartCapacity();
}   // TimeDilationWaveProjectile

// ----------------------------------------------------------------------------
void TimeDilationWaveProjectile::refire(const Vec3& origin,
                                        const Vec3& direction)
{
    m_origin = origin;
    m_direction = direction;
    m_calm = findCalmZone(m_owner, m_origin, m_direction);
    m_exit = Exit();
    m_delay = Delay();
    m_age_ticks = 0;
    m_start_ticks = World::getWorld()->getTicksSinceStart();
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
/** The front of the wave pops warp bubbles. Afterwards the kart is in the region
 *  like everybody else at this place.
 */
void TimeDilationWaveProjectile::hitShield(AbstractKart* kart)
{
    if (!m_owner || kart->isInvulnerable())
        return;

    // Not those of teammates
    World* world = World::getWorld();
    if (world->hasTeam() &&
        world->getKartTeam(kart->getWorldKartId()) ==
        world->getKartTeam(m_owner->getWorldKartId()))
        return;

    if (kart->isShielded())
        kart->decreaseShieldTime();
    m_affected[kart->getWorldKartId()] = 1;
    if (m_owner->getController()->canGetAchievements())
    {
        PlayerManager::increaseAchievement(
            AchievementsStatus::TIME_DILATION_HIT, 1);
    }
}   // hitShield

// ----------------------------------------------------------------------------
/** For how long (in seconds) the wave slows down time at a place. */
float TimeDilationWaveProjectile::getDuration()
{
    // The demonstration in the lesson ends together with the pass
    return TutorialWorld::isRelativityLesson() ? 200.0f :
        TimeDilationWave::DURATION;
}   // getDuration

// ----------------------------------------------------------------------------
/** The direction of the calm zone of a new wave, or 0 if it has none. */
Vec3 TimeDilationWaveProjectile::getCalmDirection(const AbstractKart* owner)
{
    // In the lesson the player waits next to the road ahead of the owner, and
    // has to be reached
    if (TutorialWorld::isRelativityLesson())
        return Vec3(0.0f, 0.0f, 0.0f);
    return owner->getTrans().getBasis().getColumn(2);
}   // getCalmDirection

// ----------------------------------------------------------------------------
/** Finds the way that the owner of a wave will probably take. */
TimeDilationWaveProjectile::CalmZone TimeDilationWaveProjectile::findCalmZone(
    const AbstractKart* owner, const Vec3& origin, const Vec3& direction)
{
    CalmZone calm;
    // Close to the origin the wave is strong, so the way is more exact there
    const float distances[3] = { 20.0f, 42.0f, TimeDilationWave::RADIUS };
    for (int i = 0; i < 3; i++)
        calm.m_points[i] = direction * distances[i];
    calm.m_top_speed = 0.0f;
    if (!owner || direction.length2() < 0.5f)
        return calm;
    calm.m_top_speed = std::min(owner->getKartProperties()->getEngineMaxSpeed(),
        TimeDilationWave::getSpeed() * (float)Relativity::getBetaLimit(
            Relativity::getConfiguredMaxBeta(), 0.0, 0.0));

    const DriveGraph* graph = DriveGraph::get();
    if (!graph)
        return calm;
    int sector = Graph::UNKNOWN_SECTOR;
    graph->findRoadSector(origin, &sector);
    if (sector == Graph::UNKNOWN_SECTOR)
        sector = graph->findOutOfRoadSector(origin);
    if (sector == Graph::UNKNOWN_SECTOR)
        return calm;
    const DriveNode* node = graph->getNode(sector);
    btVector3 along = node->getUpperCenter() - node->getLowerCenter();
    if (along.length2() < 0.01f)
        return calm;
    along.normalize();
    // Somebody driving in the wrong direction will not follow the road
    if (along.dot(direction) < 0.5f)
        return calm;
    const btVector3 start = origin - node->getLowerCenter();
    const btVector3 side = start - along * start.dot(along);
    float driven = -start.dot(along);
    int next = 0;
    for (int i = 0; i < 100 && next < 3; i++)
    {
        const btVector3 line = node->getUpperCenter() - node->getLowerCenter();
        const float length = line.length();
        while (next < 3 && driven + length >= distances[next])
        {
            // It returns to the middle of the road
            const float f = (distances[next] - driven) / std::max(length, 0.01f);
            calm.m_points[next] = node->getLowerCenter() + line * f - origin +
                side * (1.0f - distances[next] / TimeDilationWave::RADIUS);
            next++;
        }
        driven += length;
        node = graph->getNode(node->getSuccessor(0));
    }
    return calm;
}   // findCalmZone

// ----------------------------------------------------------------------------
/** The direction of a place: 0 to SECTORS. */
float TimeDilationWaveProjectile::Delay::getSector(const btVector3& offset)
{
    if (offset.x() == 0.0f && offset.z() == 0.0f)
        return 0.0f;
    const float sector = atan2f(offset.x(), offset.z()) *
        ((float)SECTORS / (2.0f * (float)M_PI));
    return sector < 0.0f ? sector + (float)SECTORS : sector;
}   // getSector

// ----------------------------------------------------------------------------
/** How much later the front reaches a place, in seconds. The nearest direction
 *  counts: between two of them the front would sometimes be faster than light, or
 *  go back. Only getWaveLateness in displace_color.frag makes it smooth. */
float TimeDilationWaveProjectile::Delay::get(const btVector3& offset) const
{
    if (!m_active)
        return 0.0f;
    const float* times = m_times[(int)(getSector(offset) + 0.5f) % SECTORS];
    const float step = std::min((float)offset.length() * (float)STEPS /
                                TimeDilationWave::RADIUS, (float)STEPS);
    const int next = std::min((int)step, STEPS - 1);
    const float before = next == 0 ? 0.0f : times[next - 1];
    return before + (times[next] - before) * (step - (float)next);
}   // get

// ----------------------------------------------------------------------------
/** How far the front is in a direction. */
float TimeDilationWaveProjectile::Delay::getFront(float sector, float age) const
{
    const float speed = TimeDilationWave::getSpeed();
    if (!m_active)
        return speed * age;
    const float* times = m_times[(int)(sector + 0.5f) % SECTORS];
    const float length = TimeDilationWave::RADIUS / (float)STEPS;
    float start = 0.0f;
    for (int i = 0; i < STEPS; i++)
    {
        const float end = (float)(i + 1) * length / speed + times[i];
        if (age < end)
        {
            return length * ((float)i + std::max(0.0f, age - start) /
                             std::max(end - start, 0.0001f));
        }
        start = end;
    }
    return TimeDilationWave::RADIUS + speed * (age - start);
}   // getFront

// ----------------------------------------------------------------------------
float TimeDilationWaveProjectile::Delay::getMax() const
{
    float result = 0.0f;
    for (int i = 0; m_active && i < SECTORS; i++)
        result = std::max(result, m_times[i][STEPS - 1]);
    return result;
}   // getMax

// ----------------------------------------------------------------------------
/** Moves the front on with the speed that light has where it is now.
 *  \param age Age of the wave before this step.
 *  \param dt Time step. */
void TimeDilationWaveProjectile::updateDelay(float age, float dt)
{
    const float now =
        stk_config->ticks2Time(World::getWorld()->getTicksSinceStart());
    if (!m_delay.m_active && !BlackHole::exists())
        return;

    std::vector<btVector3> holes;
    BlackHole::getPositions(&holes);
    const float speed = TimeDilationWave::getSpeed();
    const float length = TimeDilationWave::RADIUS / (float)Delay::STEPS;
    const float angle = 2.0f * (float)M_PI / (float)Delay::SECTORS;
    bool changed = false;
    for (int i = 0; i < Delay::SECTORS; i++)
    {
        const float front = m_delay.getFront((float)i, age);
        if (front >= TimeDilationWave::RADIUS)
            continue;
        const float heading = (float)i * angle;
        float lapse = 1.0f;
        for (const btVector3& hole : holes)
        {
            // Where the front of this sector is closest to the black hole, which
            // can be higher or lower than the origin
            const btVector3 offset = hole - m_origin;
            const float height =
                std::max(-front, std::min(front, (float)offset.y()));
            float side = atan2f(offset.x(), offset.z()) - heading;
            side -= 2.0f * (float)M_PI *
                    std::floor(side / (2.0f * (float)M_PI) + 0.5f);
            side = heading + std::max(-0.5f * angle, std::min(0.5f * angle, side));
            const float r = sqrtf(front * front - height * height);
            const btVector3 closest(sinf(side) * r, height, cosf(side) * r);
            lapse = std::min(lapse, BlackHole::getLapse(m_origin + closest, now));
        }
        lapse = std::max(Spacetime::MIN_LAPSE, lapse);
        if (!m_delay.m_active && lapse > 0.999f)
            continue;

        changed = true;
        float* times = m_delay.m_times[i];
        const float next_front = front + lapse * speed * dt;
        const float late = age + dt - next_front / speed;
        int next = std::min((int)(front / length), Delay::STEPS - 1);
        if (next_front >= (float)(next + 1) * length)
        {
            // This one is final
            const float part = ((float)(next + 1) * length - front) /
                               (next_front - front);
            const float before = age - front / speed;
            const float value = std::max(0.0f, before + (late - before) * part);
            for (int j = next; j < Delay::STEPS; j++)
                times[j] = value;
            next++;
        }
        if (next < Delay::STEPS)
        {
            // The line to the next one goes through the front
            const float before = next == 0 ? 0.0f : times[next - 1];
            const float max_slope = (1.0f / Spacetime::MIN_LAPSE - 1.0f) / speed;
            const float slope = std::max(0.0f, std::min(max_slope,
                (late - before) /
                std::max(next_front - (float)next * length, 0.001f)));
            for (int j = next; j < Delay::STEPS; j++)
                times[j] = before + slope * length;
        }
    }
    if (changed)
    {
        m_delay.m_active = true;
        showDelay();
    }
}   // updateDelay

// ----------------------------------------------------------------------------
void TimeDilationWaveProjectile::showDelay() const
{
#ifndef SERVER_ONLY
    if (!GUIEngine::isNoGraphics())
    {
        SP::setGravWaveDelay(m_owner, stk_config->ticks2Time(m_start_ticks),
                             m_delay);
    }
#endif
}   // showDelay

// ----------------------------------------------------------------------------
/** The lapse of a wave. displace_color.frag and tonemap.frag draw the same
 *  region, see data/shaders/utils/slow_light.frag.
 *  \param offset Position relative to the origin.
 *  \param age Seconds since the wave has started.
 */
float TimeDilationWaveProjectile::computeLapse(const btVector3& offset,
    float age, float c_light, float duration, const CalmZone& calm,
    const Exit& exit, const Delay* delay)
{
    // The shortest way counts. The front needs longer to the other mouth than
    // to the places around the exit, so these are not reached before it is known.
    float distance = offset.length();
    float late = delay ? delay->get(offset) : 0.0f;
    if (exit.m_distance > 0.0f)
    {
        const float way = exit.m_distance +
                          (float)(offset - exit.m_offset).length();
        if (way < distance + late * c_light)
        {
            distance = way;
            late = 0.0f;
        }
    }
    // Since when the front has passed
    const float inside = age - distance / c_light - late;
    if (inside <= 0.0f || inside >= duration ||
        distance >= TimeDilationWave::RADIUS)
        return 1.0f;
    const float edge =
        smoothstep01(inside / TimeDilationWave::EDGE_TIME) *
        smoothstep01((duration - inside) / TimeDilationWave::EDGE_TIME);
    float strength = TimeDilationWave::MAX_SLOWDOWN * edge *
        (1.0f - distance / TimeDilationWave::RADIUS);

    strength *= getCalmFactor(offset, age, calm, 0.0f);
    if (exit.m_distance > 0.0f)
    {
        strength *= getCalmFactor(offset - exit.m_offset, age, exit.m_calm,
                                  exit.m_distance);
    }
    return 1.0f - strength;
}   // computeLapse

// ----------------------------------------------------------------------------
float TimeDilationWaveProjectile::getLapse(const btVector3& position,
                                           float time) const
{
    // Not confirmed by the server, see saveTransform
    if (!m_active)
        return 1.0f;
    return computeLapse(position - m_origin,
        time - stk_config->ticks2Time(m_start_ticks),
        TimeDilationWave::getSpeed(), getDuration(), m_calm,
        m_exit, &m_delay);
}   // getLapse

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
/** Tests if the front gets into a wormhole in this step. */
void TimeDilationWaveProjectile::findExit(float previous_radius,
                                          float current_radius,
                                          const Delay& previous_delay)
{
    std::vector<Spacetime::Shortcut> shortcuts;
    Spacetime::getShortcuts(stk_config->ticks2Time(
        World::getWorld()->getTicksSinceStart()), &shortcuts);
    const float speed = TimeDilationWave::getSpeed();
    float closest = current_radius;
    for (const Spacetime::Shortcut& shortcut : shortcuts)
    {
        // The ways of the light for the same time
        const btVector3 entry = shortcut.m_entry - m_origin;
        const btVector3 other = shortcut.m_exit - m_origin;
        const float distance = entry.length() + speed * m_delay.get(entry);
        if (entry.length() + speed * previous_delay.get(entry) <=
            previous_radius || distance > closest ||
            entry.length() >= TimeDilationWave::RADIUS ||
            // The front already was at the other mouth
            other.length() + speed * m_delay.get(other) <= distance)
            continue;
        closest = distance;
        m_exit.m_offset = shortcut.m_exit - m_origin;
        m_exit.m_distance = distance;
        m_exit_direction = quatRotate(shortcut.m_rotation, m_direction);
    }
    if (m_exit.m_distance <= 0.0f)
        return;
    m_exit.m_calm = findCalmZone(m_owner, m_origin + m_exit.m_offset,
                                 m_exit_direction);
    if (testEnv("MK_GIVE_POWERUP"))
    {
        Log::info("TimeDilationWave", "Through a wormhole after %f to an exit "
            "at a distance of %f.", m_exit.m_distance,
            m_exit.m_offset.length());
    }
    showExit();
}   // findExit

// ----------------------------------------------------------------------------
void TimeDilationWaveProjectile::showExit() const
{
#ifndef SERVER_ONLY
    if (!GUIEngine::isNoGraphics())
        SP::setGravWaveExit(m_owner, stk_config->ticks2Time(m_start_ticks), m_exit);
#endif
}   // showExit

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
    // The region stays for some time after the front has reached the end
    const Delay previous_delay = m_delay;
    updateDelay(previous_time, current_time - previous_time);
    const float max_delay = m_delay.getMax();
    m_finished = current_time >
        TimeDilationWave::RADIUS / speed + max_delay + getDuration();
    // Without any delay
    const float previous_radius = speed * previous_time;
    const float current_radius = speed * current_time;
    if (previous_radius >= TimeDilationWave::RADIUS + speed * max_delay)
        return m_finished;
    if (m_exit.m_distance <= 0.0f)
        findExit(previous_radius, current_radius, previous_delay);
    const bool has_exit = m_exit.m_distance > 0.0f &&
                          m_exit.m_distance < current_radius;
    const Vec3 exit = m_origin + m_exit.m_offset;

    for (unsigned int i = 0; i < world->getNumKarts(); i++)
    {
        AbstractKart* kart = world->getKart(i);
        if (!kart || i >= m_affected.size() || m_affected[i] ||
            kart == m_owner || kart->isGhostKart() || kart->isEliminated())
            continue;

        const Vec3 previous_position = m_previous_positions[i];
        const Vec3 current_position = kart->getXYZ();
        // It can come into another direction, where the front already is
        const float previous_front = std::min(TimeDilationWave::RADIUS,
            previous_delay.getFront(
                Delay::getSector(previous_position - m_origin), previous_time));
        const float current_front = std::min(TimeDilationWave::RADIUS,
            m_delay.getFront(
                Delay::getSector(current_position - m_origin), current_time));

        // Test the swept kart path against the expanding front.  This also
        // catches a fast kart that enters and leaves the shell in one tick.
        if (crossedWavefront(previous_position, current_position,
                             m_origin, m_origin,
                             previous_front, current_front) ||
            (has_exit && crossedWavefront(previous_position, current_position,
                exit, exit,
                std::max(0.0f, previous_radius - m_exit.m_distance),
                current_radius - m_exit.m_distance)))
            hitShield(kart);

        // Even an affected kart is no longer relevant to this wave, but
        // keeping the position current makes the state complete if a rewind
        // restores this wave before the next update.
        m_previous_positions[i] = current_position;
    }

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
    buffer->add(m_origin).add(m_direction)
          .addUInt16((uint16_t)std::max(0, std::min(m_age_ticks, 65535)));
    const size_t count = std::min<size_t>(m_affected.size(), 255);
    buffer->addUInt8((uint8_t)count);
    for (size_t i = 0; i < count; i++)
        buffer->addUInt8(m_affected[i] ? 1 : 0);
    buffer->addUInt8((uint8_t)count);
    for (size_t i = 0; i < count; i++)
        buffer->add(m_previous_positions[i]);
    buffer->addFloat(m_exit.m_distance);
    if (m_exit.m_distance > 0.0f)
        buffer->add(Vec3(m_exit.m_offset)).add(m_exit_direction);
    // Only the directions with a delay, in units of 0.1 ms
    buffer->addUInt8(m_delay.m_active ? 1 : 0);
    if (m_delay.m_active)
    {
        for (int i = 0; i < Delay::SECTORS; i += 8)
        {
            uint8_t used = 0;
            for (int j = 0; j < 8; j++)
            {
                if (m_delay.m_times[i + j][Delay::STEPS - 1] >= 0.00005f)
                    used |= 1 << j;
            }
            buffer->addUInt8(used);
            for (int j = 0; j < 8 * Delay::STEPS; j++)
            {
                if ((used >> (j / Delay::STEPS)) & 1)
                {
                    const float time = m_delay.m_times[i + j / Delay::STEPS]
                                                      [j % Delay::STEPS];
                    buffer->addUInt16((uint16_t)std::min(65535.0f,
                                                    time * 10000.0f + 0.5f));
                }
            }
        }
    }
    return buffer;
}   // saveState

// ----------------------------------------------------------------------------
void TimeDilationWaveProjectile::restoreState(BareNetworkString* buffer,
                                              int count)
{
    (void)count;
    m_origin = buffer->getVec3();
    m_direction = buffer->getVec3();
    m_calm = findCalmZone(m_owner, m_origin, m_direction);
    m_age_ticks = buffer->getUInt16();
    m_start_ticks = (World::getWorld() ?
        World::getWorld()->getTicksSinceStart() : 0) - m_age_ticks;
    const unsigned int affected_count = buffer->getUInt8();
    m_affected.assign(affected_count, 0);
    for (unsigned int i = 0; i < affected_count; i++)
        m_affected[i] = buffer->getUInt8() != 0;
    const unsigned int position_count = buffer->getUInt8();
    m_previous_positions.assign(position_count, Vec3());
    for (unsigned int i = 0; i < position_count; i++)
        m_previous_positions[i] = buffer->getVec3();
    m_exit = Exit();
    m_exit.m_distance = buffer->getFloat();
    if (m_exit.m_distance > 0.0f)
    {
        m_exit.m_offset = buffer->getVec3();
        m_exit_direction = buffer->getVec3();
        m_exit.m_calm = findCalmZone(m_owner, m_origin + m_exit.m_offset,
                                     m_exit_direction);
        showExit();
    }
    m_delay = Delay();
    m_delay.m_active = buffer->getUInt8() != 0;
    if (m_delay.m_active)
    {
        for (int i = 0; i < Delay::SECTORS; i += 8)
        {
            const uint8_t used = buffer->getUInt8();
            for (int j = 0; j < 8 * Delay::STEPS; j++)
            {
                if ((used >> (j / Delay::STEPS)) & 1)
                {
                    m_delay.m_times[i + j / Delay::STEPS][j % Delay::STEPS] =
                        (float)buffer->getUInt16() / 10000.0f;
                }
            }
        }
        showDelay();
    }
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

    // Behind a wormhole the way to its first mouth counts
    CalmZone no_calm;
    no_calm.m_top_speed = 0.0f;
    Exit exit;
    exit.m_offset.setValue(60.0f, 0.0f, 0.0f);
    exit.m_distance = 10.0f;
    require(fabsf(computeLapse(btVector3(55.0f, 0.0f, 0.0f), 2.0f, 20.0f,
                               3.0f, no_calm, exit) - 0.6f) < 0.001f,
            "wrong lapse behind a wormhole");
    require(computeLapse(btVector3(55.0f, 0.0f, 0.0f), 2.0f, 20.0f, 3.0f,
                         no_calm, Exit()) == 1.0f,
            "too early without a wormhole");
    require(computeLapse(btVector3(55.0f, 0.0f, 0.0f), 0.7f, 20.0f, 3.0f,
                         no_calm, exit) == 1.0f,
            "too early behind a wormhole");

    // A front that was slowed down in one direction
    Delay delay;
    delay.m_active = true;
    for (int i = 3; i < Delay::STEPS; i++)
        delay.m_times[0][i] = 0.25f;
    const btVector3 behind(0.0f, 0.0f, 45.0f);
    require(fabsf(delay.get(behind) - 0.25f) < 0.001f &&
            delay.get(-behind) == 0.0f &&
            fabsf(delay.getFront(0.0f, 45.0f / TimeDilationWave::getSpeed() + 0.25f) -
                  45.0f) < 0.01f &&
            fabsf(delay.getFront(32.0f, 45.0f / TimeDilationWave::getSpeed()) -
                  45.0f) < 0.01f,
            "wrong delay of the front");
    require(computeLapse(behind, 45.0f / 20.0f + 0.2f, 20.0f, 3.0f, no_calm,
                         Exit(), &delay) == 1.0f &&
            computeLapse(-behind, 45.0f / 20.0f + 0.2f, 20.0f, 3.0f, no_calm,
                         Exit(), &delay) < 0.9f,
            "wrong lapse with a delay");

    // The complete wave state, including per-victim/previous-position
    // vectors when present, must survive the rewinder serialization path.
    TimeDilationWaveProjectile original(nullptr, origin,
                                        Vec3(1.0f, 0.0f, 0.0f));
    original.m_age_ticks = 17;
    original.m_affected = {1, 0};
    original.m_previous_positions = {Vec3(2, 3, 4), Vec3(-5, 6, 7)};
    original.m_exit.m_offset = btVector3(60.0f, 0.0f, 0.0f);
    original.m_exit.m_distance = 10.0f;
    original.m_delay = delay;
    std::unique_ptr<BareNetworkString> state(original.saveState(nullptr));
    require(state != nullptr, "wave state was not serialized");
    TimeDilationWaveProjectile restored(nullptr, origin, origin);
    restored.restoreState(state.get(), (int)state->getTotalSize());
    std::unique_ptr<BareNetworkString> roundtrip(
        restored.saveState(nullptr));
    require(roundtrip != nullptr &&
                roundtrip->getBuffer() == state->getBuffer(),
            "wave state failed roundtrip");

    // The region starts and ends at the speed of light, and fades out towards
    // its border
    CalmZone calm;
    calm.m_points[0] = btVector3( 0.0f, 0.0f, 20.0f);
    calm.m_points[1] = btVector3(20.0f, 0.0f, 20.0f);
    calm.m_points[2] = btVector3(20.0f, 0.0f, 60.0f);
    calm.m_top_speed = 0.0f;
    auto lapse = [&](float x, float z, float age)
    {
        return computeLapse(btVector3(x, 0.0f, z), age, 20.0f, 3.0f, calm, Exit());
    };
    require(lapse(0.0f, 30.0f, 1.49f) == 1.0f &&
            std::fabs(lapse(0.0f,  30.0f, 2.0f) - 0.7f) < 0.001f &&
            std::fabs(lapse(0.0f, -30.0f, 4.3f) - 0.7f) < 0.001f &&
            lapse(0.0f, 30.0f, 4.51f) == 1.0f,
            "wrong region behind the wave");
    require(lapse(0.0f, 76.0f, 5.0f) == 1.0f, "region is too large");
    // The owner stays in the calm zone if it follows the road
    calm.m_top_speed = 17.0f;
    require(lapse(0.0f, 17.0f, 1.0f) == 1.0f &&
            lapse(14.0f, 20.0f, 2.0f) == 1.0f &&
            lapse(20.0f, 28.0f, 4.0f) == 1.0f,
            "owner is caught by its wave");
    require(lapse(0.0f, 0.0f, 2.5f) < 0.51f &&
            lapse(-14.0f, 20.0f, 2.0f) < 0.7f,
            "calm zone is too large");
}   // unitTesting
