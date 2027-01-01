//  MinkowskiKart - a fun racing game with go-kart
//  Copyright (C) 2018 MinkowskiKart-Team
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

#ifndef SERVER_ONLY

#include "graphics/sp/sp_base.hpp"
#include "config/stk_config.hpp"
#include "config/user_config.hpp"
#include "graphics/central_settings.hpp"
#include "graphics/camera/camera.hpp"
#include "graphics/frame_buffer.hpp"
#include "graphics/irr_driver.hpp"
#include "graphics/material.hpp"
#include "graphics/material_manager.hpp"
#include "graphics/shader_based_renderer.hpp"
#include "graphics/shared_gpu_objects.hpp"
#include "graphics/shader_based_renderer.hpp"
#include "graphics/post_processing.hpp"
#include "graphics/particle_emitter.hpp"
#include "graphics/particle_kind_manager.hpp"
#include "graphics/relativistic_vfx.hpp"
#include "graphics/rtts.hpp"
#include "graphics/shaders.hpp"
#include "graphics/skybox.hpp"
#include "graphics/stk_particle.hpp"
#include "network/smooth_network_body.hpp"
#include "graphics/sp/sp_dynamic_draw_call.hpp"
#include "graphics/sp/sp_instanced_data.hpp"
#include "graphics/sp/sp_per_object_uniform.hpp"
#include "graphics/sp/sp_mesh.hpp"
#include "graphics/sp/sp_mesh_buffer.hpp"
#include "graphics/sp/sp_mesh_node.hpp"
#include "graphics/sp/sp_shader.hpp"
#include "graphics/sp/sp_shader_manager.hpp"
#include "graphics/sp/sp_texture.hpp"
#include "graphics/sp/sp_texture_manager.hpp"
#include "graphics/sp/sp_uniform_assigner.hpp"
#include "guiengine/engine.hpp"
#include "io/file_manager.hpp"
#include "items/attachment.hpp"
#include "items/black_hole.hpp"
#include "items/time_dilation_wave.hpp"
#include "karts/abstract_kart.hpp"
#include "karts/kart.hpp"
#include "karts/kart_model.hpp"
#include "karts/swallowed_animation.hpp"
#include "modes/world.hpp"
#include "relativity/observer_snapshot.hpp"
#include "relativity/relativistic_state.hpp"
#include "relativity/relativity_math.hpp"
#include "relativity/spacetime_field.hpp"
#include "replay/photo_finish.hpp"
#include "tracks/track.hpp"
#include "utils/log.hpp"
#include "utils/profiler.hpp"
#include "utils/string_utils.hpp"
#include "utils/test_env.hpp"
#include "utils/time.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstring>
#include <deque>
#include <functional>
#include <string>
#include <map>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <ge_main.hpp>
#include <ge_render_info.hpp>
#include <IFileSystem.h>
#include <ISceneManager.h>
#include <ge_vulkan_camera_scene_node.hpp>

#include <IrrlichtDevice.h>

using namespace GE;

namespace SP
{

extern unsigned sp_cur_player;

namespace
{
const size_t SP_MATRIX_UBO_BASE_FLOATS = 16 * 9 + 2;
// Previous projection view matrix, kart position and time, parameters,
// 6 warp bubbles, 4 lasers, delay of the gravitational wave, 4 spins, view from the
// inside of a black hole, mouths of the wormholes of the track
const size_t SP_EFFECT_UBO_FLOAT_COUNT = 16 + 4 + 4 + 24 + 16 + 640 +
                                        16 + 8 + 12;
const size_t SP_MATRIX_UBO_FLOATS = 220 + SP_EFFECT_UBO_FLOAT_COUNT;
const size_t SP_RELATIVITY_UBO_FLOAT_OFFSET = 146;
const size_t SP_RELATIVITY_UBO_FLOAT_COUNT = 74; // +16 black_holes[4], +4 wormhole, +36 grav_wave

struct RelativityMotionState
{
    bool             m_has_sample = false;
    unsigned int     m_last_time_ms = 0;
    core::vector3df  m_last_position = core::vector3df(0.0f, 0.0f, 0.0f);
    core::vector3df  m_velocity = core::vector3df(0.0f, 0.0f, 0.0f);
};   // struct RelativityMotionState

std::unordered_map<const scene::ISceneNode*, RelativityMotionState>
    g_relativity_motion_states;

// Scene nodes belonging to animated track objects (ThreeDAnimation-driven).
// Their per-frame Bezier position deltas are not real translational velocities,
// so we always return zero velocity for them to avoid relativistic stutter.
std::unordered_set<const scene::ISceneNode*> g_animated_track_nodes;

// Camera-anchored presentation nodes (e.g. the start referee, which is
// repositioned per camera every frame by RaceGUIBase::preRenderCallback).
// Their graphics deltas are presentation-only, so they render with zero
// velocity like static scenery instead of feeding the relativistic warp.
std::unordered_set<const scene::ISceneNode*> g_presentation_nodes;

// Per-camera cache: kart root scene node -> visual velocity. Every kart uses
// its true coordinate velocity so the whole kart (body/wheels/headlights)
// shares one consistent retarded-position transform instead of noisy per-node
// graphics-delta estimates.
std::unordered_map<const scene::ISceneNode*, core::vector3df>
    g_kart_root_velocities;

// Speed of light of the current camera to contract karts, or 0 if the shaders
// don't apply relativistic effects.
float g_kart_contraction_c_light = 0.0f;

// If the realistic Doppler effect is active for the current camera, then moving
// objects need to know the frequency of their light, see doppler_mark.frag.
bool g_shows_object_doppler = false;
Relativity::ObserverVisualState g_doppler_observer;

// Animated track objects are drawn as if they didn't move, see above. But their
// velocity matters for the color of their light. This is measured with the time
// in the race, so it stays the same when the game is paused.
struct DopplerMotionState
{
    double    m_time = -1.0;
    btVector3 m_position;
    btVector3 m_velocity;
};   // struct DopplerMotionState
std::unordered_map<const scene::ISceneNode*, DopplerMotionState>
    g_doppler_motion_states;

// The mouths of the wormholes of the track, where they really are
std::array<float, 12> g_track_mouths = {{ 0.0f }};

// Where and how a kart was drawn in the world frame at some time
struct KartSample
{
    double       m_time;
    btVector3    m_position;
    btVector3    m_velocity;
    btQuaternion m_rotation;
    float        m_gamma;
    // If it was in a warp bubble
    bool         m_shielded;
    // If it came through a wormhole just before
    bool         m_jumped = false;
    // If it got out of a black hole just before
    bool         m_freed = false;
    // Only for the result of findSeenSamples: the speed of light there at that
    // time, and if the light arrives now
    float        m_c_light = 0.0f;
    bool         m_is_seen = false;
    // If its light came through a wormhole: where it is seen inside of the
    // mouth, and how much smaller
    btVector3    m_mouth_position;
    float        m_mouth_scale = 0.0f;
};   // struct KartSample

// The speed of light of the race can be changed. This only changes how light
// continues: what is already on its way doesn't jump. So this adds up how far
// light got since the start. Light is seen if it was emitted when this distance
// was smaller by the distance to the eye. Regions with slower light are not part
// of it, they make distances longer instead, see getLightDistance.
class LightPath
{
private:
    struct LightSample
    {
        double m_time;
        double m_distance;
        float  m_speed;
    };   // struct LightSample
    std::deque<LightSample> m_samples;

    // Index of the last sample before a time, but never the very last one
    size_t findSample(double time) const
    {
        size_t before = 0, after = m_samples.size() - 1;
        while (after - before > 1)
        {
            const size_t middle = (before + after) / 2;
            (m_samples[middle].m_time <= time ? before : after) = middle;
        }
        return before;
    }   // findSample

public:
    bool isEmpty() const                          { return m_samples.empty(); }
    // ------------------------------------------------------------------------
    void add(double time, float speed)
    {
        const double MAX_LIGHT_HISTORY = 60.0;
        // A new race
        if (!m_samples.empty() && time < m_samples.back().m_time)
            m_samples.clear();
        if (m_samples.empty())
        {
            m_samples.push_back({ time, 0.0, speed });
            return;
        }
        LightSample& last = m_samples.back();
        const double dt = time - last.m_time;
        // Once per frame, or while the game is paused
        if (dt < 1.0e-5)
            return;
        const LightSample next = { time,
            last.m_distance + 0.5 * (last.m_speed + speed) * dt, speed };
        // The speed is constant most of the time
        const size_t n = m_samples.size();
        if (n > 1 && speed == last.m_speed &&
            speed == m_samples[n - 2].m_speed)
            last = next;
        else
            m_samples.push_back(next);
        while (m_samples.size() > 2 &&
               time - m_samples[1].m_time > MAX_LIGHT_HISTORY)
            m_samples.pop_front();
    }   // add
    // ------------------------------------------------------------------------
    double getDistance(double time) const
    {
        const LightSample& first = m_samples.front();
        const LightSample& last = m_samples.back();
        if (time >= last.m_time)
            return last.m_distance + last.m_speed * (time - last.m_time);
        if (time <= first.m_time)
            return first.m_distance + first.m_speed * (time - first.m_time);
        const size_t i = findSample(time);
        const LightSample& a = m_samples[i];
        const LightSample& b = m_samples[i + 1];
        return a.m_distance + (b.m_distance - a.m_distance) *
            (time - a.m_time) / (b.m_time - a.m_time);
    }   // getDistance
    // ------------------------------------------------------------------------
    float getSpeed(double time) const
    {
        if (time >= m_samples.back().m_time)
            return m_samples.back().m_speed;
        if (time <= m_samples.front().m_time)
            return m_samples.front().m_speed;
        const size_t i = findSample(time);
        const LightSample& a = m_samples[i];
        const LightSample& b = m_samples[i + 1];
        return a.m_speed + (b.m_speed - a.m_speed) *
            (float)((time - a.m_time) / (b.m_time - a.m_time));
    }   // getSpeed
    // ------------------------------------------------------------------------
    // getSpeed is never slower than this, except for rounding
    float getMinSpeed() const
    {
        float speed = m_samples.front().m_speed;
        for (const LightSample& s : m_samples)
            speed = std::min(speed, s.m_speed);
        return speed;
    }   // getMinSpeed
    // ------------------------------------------------------------------------
    // How long light that arrives at a time needed for a distance.
    double getDelay(double time, double distance) const
    {
        const double emitted = getDistance(time) - distance;
        const LightSample& last = m_samples.back();
        if (emitted >= last.m_distance)
            return time - last.m_time -
                (emitted - last.m_distance) / last.m_speed;
        for (size_t i = m_samples.size() - 1; i > 0; i--)
        {
            const LightSample& a = m_samples[i - 1];
            const LightSample& b = m_samples[i];
            if (emitted < a.m_distance)
                continue;
            return time - a.m_time - (b.m_time - a.m_time) *
                (emitted - a.m_distance) / (b.m_distance - a.m_distance);
        }
        const LightSample& first = m_samples.front();
        return time - first.m_time +
            (first.m_distance - emitted) / first.m_speed;
    }   // getDelay
};   // class LightPath

// The same for all observers. Whoever sees the light doesn't change how it got
// there, e.g. a kart in a warp bubble only moves the space close to it.
LightPath g_light_path;

float getLightSpeed()
{
    return PhotoFinish::isPlaying() ? PhotoFinish::getLightSpeed() :
                                      Relativity::getConfiguredNormalCLight();
}   // getLightSpeed

const LightPath& getLightPath()
{
    if (g_light_path.isEmpty())
        g_light_path.add(getDrawnWorldTime(), getLightSpeed());
    return g_light_path;
}   // getLightPath

// The gravitational waves of time dilation. The shader finds out where each
// point of the road is reached by the wave when its light is emitted.
struct GravWave
{
    const AbstractKart* m_owner;
    btVector3           m_origin;
    double              m_time;
    TimeDilationWaveProjectile::CalmZone m_calm;
    TimeDilationWaveProjectile::Exit m_exit;
    TimeDilationWaveProjectile::Delay m_delay;
};   // struct GravWave
std::vector<GravWave> g_grav_waves;
// The one that getGravWave has chosen for the last camera, or -1
int g_drawn_grav_wave = -1;

// The lapse on the way of light. The region behind a wave is remembered after the
// wave has ended, because light that came through it can still be on its way.
bool isLightDisturbed()
{
    return !PhotoFinish::isPlaying() &&
        (!g_grav_waves.empty() || BlackHole::exists());
}   // isLightDisturbed

float getWaveLapse(const GravWave& wave, const btVector3& position, double time)
{
    return TimeDilationWaveProjectile::computeLapse(
        position - wave.m_origin, (float)(time - wave.m_time),
        TimeDilationWave::getSpeed(),
        TimeDilationWaveProjectile::getDuration(), wave.m_calm, wave.m_exit,
        &wave.m_delay);
}   // getWaveLapse

float getLightLapse(const btVector3& position, double time)
{
    float lapse = BlackHole::getLapse(position, (float)time);
    for (const GravWave& wave : g_grav_waves)
        lapse *= getWaveLapse(wave, position, time);
    return std::max(Spacetime::MIN_LAPSE, lapse);
}   // getLightLapse

// Once per frame
void removeOldGravWaves(double now)
{
    // Light from anywhere in the region has arrived after that
    const double max_age = 25.0 + TimeDilationWaveProjectile::getDuration() +
        2.0 * TimeDilationWave::RADIUS / TimeDilationWave::getSpeed();
    g_grav_waves.erase(std::remove_if(g_grav_waves.begin(), g_grav_waves.end(),
        [&](const GravWave& w)
        {
            return now - w.m_time > max_age;
        }), g_grav_waves.end());
}   // removeOldGravWaves

// A way through a wormhole. It is remembered after the wormhole has closed,
// because light that came through before can still be on its way.
struct Throat
{
    Spacetime::Shortcut m_way;
    // The last time when it was open
    double              m_closed;
    // The delay from the exit to an eye. It is the same for all karts.
    btVector3           m_eye;
    double              m_eye_time;
    double              m_eye_delay;
};   // struct Throat
std::vector<Throat> g_throats;

// Once per frame
void updateThroats(double now)
{
    static std::vector<Spacetime::Shortcut> open;
    open.clear();
    if (!PhotoFinish::isPlaying())
        Spacetime::getShortcuts((float)now, &open);
    if (open.empty() && g_throats.empty())
        return;
    for (const Spacetime::Shortcut& way : open)
    {
        auto it = std::find_if(g_throats.begin(), g_throats.end(),
            [&](const Throat& t)
            {
                return t.m_way.m_entry.distance2(way.m_entry) < 0.01f &&
                    t.m_way.m_exit.distance2(way.m_exit) < 0.01f &&
                    std::fabs(t.m_way.m_opened - way.m_opened) < 0.1f;
            });
        if (it == g_throats.end())
            g_throats.push_back({ way, now, btVector3(0.0f, 0.0f, 0.0f),
                                  -1.0, 0.0 });
        else
            it->m_closed = now;
    }
    const double MAX_THROAT_AGE = 15.0;
    g_throats.erase(std::remove_if(g_throats.begin(), g_throats.end(),
        [&](const Throat& t)
        {
            return now < t.m_closed || now - t.m_closed > MAX_THROAT_AGE;
        }), g_throats.end());
}   // updateThroats

// If light on a straight line can get into the region behind a wave.
//   earliest, latest: when it is somewhere on this line
bool canMeetWave(const GravWave& wave, const btVector3& from,
                 const btVector3& to, double earliest, double latest)
{
    const float radius = TimeDilationWave::RADIUS;
    if (latest < wave.m_time || earliest > wave.m_time +
        radius / TimeDilationWave::getSpeed() + wave.m_delay.getMax() +
        TimeDilationWaveProjectile::getDuration())
        return false;
    const btVector3 line = to - from;
    auto is_close = [&](const btVector3& centre, float range)
    {
        const float part = std::max(0.0f, std::min(1.0f,
            (float)(centre - from).dot(line) /
            std::max((float)line.length2(), 1.0e-6f)));
        return (from + line * part).distance2(centre) < range * range;
    };
    return is_close(wave.m_origin, radius) ||
        (wave.m_exit.m_distance > 0.0f &&
         is_close(wave.m_origin + wave.m_exit.m_offset,
                  radius - wave.m_exit.m_distance));
}   // canMeetWave

// The length of the way of light that arrives at a time, divided by the lapse on
// it. Together with LightPath this is the only place that decides when light
// arrives: the delay is getLightPath().getDelay(time, getLightDistance(...)). The
// speed of light belongs to the places on the way, not to who sees it.
double getLightDistance(const btVector3& from, const btVector3& to, double time)
{
    const double distance = from.distance(to);
    if (!isLightDisturbed() || distance < 0.01)
        return distance;

    const LightPath& light = getLightPath();
    // Only few of the waves matter for this light
    static std::vector<const GravWave*> waves;
    waves.clear();
    const double earliest = time -
        light.getDelay(time, distance / Spacetime::MIN_LAPSE);
    for (const GravWave& wave : g_grav_waves)
    {
        if (canMeetWave(wave, from, to, earliest, time))
            waves.push_back(&wave);
    }
    const bool has_black_hole = BlackHole::exists() &&
        BlackHole::isNearLine(from, to, (float)earliest);
    if (waves.empty() && !has_black_hole)
        return distance;

    // Follows the light back, starting at its end
    double sum = 0.0;
    double last_index = 1.0;
    auto get_index = [&](double part, double done)
    {
        const double emitted = time -
            light.getDelay(time, sum + (part - done) * distance * last_index);
        const btVector3 position = to.lerp(from, (btScalar)part);
        float lapse = has_black_hole ?
            BlackHole::getLapse(position, (float)emitted) : 1.0f;
        for (const GravWave* wave : waves)
            lapse *= getWaveLapse(*wave, position, emitted);
        return 1.0 / std::max(Spacetime::MIN_LAPSE, lapse);
    };
    // The steps are smaller at the edges of a region, which are a few units wide,
    // and never so long that they miss one
    const double MIN_STEP = 0.5 / distance;
    const double max_step = 1.0 / std::max(8.0, std::ceil(distance / 6.0));
    double start = 0.0, start_index = get_index(0.0, 0.0);
    last_index = start_index;
    double step = max_step;
    while (start < 1.0)
    {
        double end = start + step;
        if (end > 1.0 - 1.0e-6)
            end = 1.0;
        const double end_index = get_index(end, start);
        if (std::fabs(end_index - start_index) > 0.05 &&
            end - start > 1.01 * MIN_STEP)
        {
            step = std::max(0.5 * (end - start), MIN_STEP);
            continue;
        }
        sum += 0.5 * (start_index + end_index) * (end - start) * distance;
        start = end;
        start_index = last_index = end_index;
        step = std::min(2.0 * step, max_step);
    }
    return sum;
}   // getLightDistance

// For how long light was on its way that arrives at a time
double getLightDelay(const btVector3& from, const btVector3& to, double time)
{
    return getLightPath().getDelay(time, getLightDistance(from, to, time));
}   // getLightDelay

// Longest time (in seconds) for which the movement of karts is remembered. The
// light of karts further away than this is followed back on a straight line.
const double MAX_KART_HISTORY = 10.0;
std::unordered_map<const scene::ISceneNode*, std::deque<KartSample> >
    g_kart_histories;

// What the shaders need to draw a kart as seen by the current camera
struct KartImage
{
    core::matrix4 m_change;
    btVector3     m_centre;
    btVector3     m_velocity;
    // Frequency of the light that is seen divided by the emitted one, or 0 if
    // the kart is not tinted
    float         m_doppler;
    // For how long this light was on its way
    double        m_delay;
    // The node of the warp bubble, if this image is older than the bubble, or
    // the node of the whole object if it isn't seen
    const scene::ISceneNode* m_hidden_bubble;
};   // struct KartImage
std::unordered_map<const scene::ISceneNode*, KartImage> g_kart_images;

// Radius of the wheels of all karts, negative if the kart drives backwards
std::unordered_map<const scene::ISceneNode*, float> g_kart_wheels;

// Additional images of karts that are faster than light, see findSeenSamples
std::unordered_map<const scene::ISceneNode*, std::vector<KartImage> >
    g_extra_kart_images;

// All images of karts that are faster than light, for the first camera
std::vector<FastKart> g_fast_karts;

// Where the current camera is, to find where the light it sees was emitted
btVector3 g_kart_image_eye(0.0f, 0.0f, 0.0f);

// Position and radius of all images of warp bubbles that the current camera sees
std::vector<std::pair<btVector3, float> > g_warp_bubble_lenses;

/** The radius with which a sphere is seen whose centre is moved with
 *  Relativity::applyVisualPosition. A fast camera sees everything ahead smaller and
 *  everything behind larger. Needed for all effects that are not made of vertices,
 *  which are moved one by one. */
float getSeenRadius(const btVector3& centre, float radius,
                    const Relativity::ObserverVisualState& state)
{
    const btVector3 way = centre - btVector3(state.m_observer_position);
    if (way.length2() < 0.01f)
        return radius;
    const btVector3 zero(0.0f, 0.0f, 0.0f);
    btVector3 side, other_side;
    btPlaneSpace1(way.normalized(), side, other_side);
    return (Relativity::applyVisualPosition(centre + side * radius, state, zero) -
        Relativity::applyVisualPosition(centre, state, zero)).length();
}   // getSeenRadius

// What was last seen of a kart. In split screen the camera that sees the most
// recent light counts.
struct SeenKart
{
    core::vector3df m_position;
    double          m_delay;
};   // struct SeenKart
std::unordered_map<const scene::ISceneNode*, SeenKart> g_seen_karts;

// Explicit per-node velocity overrides for objects that have a true physical
// velocity available (flyables -> rigid-body velocity; rocks of asteroids ->
// analytic velocity). Fed each frame so they share the karts' smooth, accurate
// retarded-position transform instead of the noisy graphics-delta estimator
// (which jitters/ghosts under non-constant velocity).
std::unordered_map<const scene::ISceneNode*, core::vector3df>
    g_node_velocity_overrides;

// A projectile. Like karts it is seen where its light was emitted, so it doesn't
// appear before its launch is seen. It is also still seen for a while after it
// hit something, so its node is kept until then.
struct Projectile
{
    const AbstractKart* m_owner;
    core::vector3df     m_velocity;
    double              m_launch_time;
    // < 0 while it exists
    double              m_end_time;
    // If the node has to be removed when it isn't seen any more
    bool                m_owns_node;
    // If no camera sees it any more after its end
    bool                m_gone;
    // If the current launch was seen by a camera
    bool                m_was_seen;
    // Particle files of its trail, and the emitters once it is seen
    std::vector<std::string>                       m_trail_files;
    std::vector<std::unique_ptr<ParticleEmitter> > m_trail;
};   // struct Projectile
std::unordered_map<scene::ISceneNode*, Projectile> g_projectiles;

// Live black holes that lens the screen, keyed by the node of their projectile
// so several can be active at once.
struct BlackHoleLens
{
    // World time
    double          m_time;
    // Relative to the projectile
    core::vector3df m_offset;
    float           m_radius;
    float           m_spin;
    float           m_disk_phase;
    // Upwards, if there are karts at its horizon. Otherwise 0.
    btVector3       m_catch_up;
};   // struct BlackHoleLens
// Its past, because its size is also seen later
std::map<const scene::ISceneNode*, std::deque<BlackHoleLens> > g_black_hole_lenses;
// When the light of projectiles that the current camera sees was emitted
std::map<const scene::ISceneNode*, double> g_projectile_seen_times;

// How a black hole was at some time
BlackHoleLens getLensAt(const std::deque<BlackHoleLens>& lenses, double time)
{
    if (time >= lenses.back().m_time)
        return lenses.back();
    auto after = std::lower_bound(lenses.begin(), lenses.end(), time,
        [](const BlackHoleLens& lens, double t) { return lens.m_time < t; });
    if (after == lenses.begin())
        return lenses.front();
    const BlackHoleLens& before = *(after - 1);
    const float part = (float)((time - before.m_time) /
        std::max(1.0e-6, after->m_time - before.m_time));
    BlackHoleLens lens = before;
    lens.m_radius     += (after->m_radius - before.m_radius) * part;
    lens.m_disk_phase += (after->m_disk_phase - before.m_disk_phase) * part;
    return lens;
}   // getLensAt

// How a black hole was when the light was emitted that the current camera sees
BlackHoleLens getSeenLens(const scene::ISceneNode* node,
                          const std::deque<BlackHoleLens>& lenses)
{
    auto it = g_projectile_seen_times.find(node);
    return it == g_projectile_seen_times.end() ? lenses.back() :
                                                 getLensAt(lenses, it->second);
}   // getSeenLens
// The black holes that the shader knows, in the order of the last camera
std::array<const scene::ISceneNode*, 4> g_black_hole_slots = {{ }};

// What the current camera sees in a black hole, see getBlackHoleFall
std::array<float, 8> g_black_hole_fall = {{ }};
// Until when the kart of each camera was in a black hole that evaporated
std::array<double, MAX_PLAYER_COUNT> g_black_hole_fall_end = {{ }};
/** Karts that fell into a black hole, by their scene node. This is kept until its
 *  light has arrived, also if the kart is free again. */
std::map<const scene::ISceneNode*,
         std::vector<SwallowedAnimation::FrozenKart> > g_frozen_karts;

// The beam from a kart to its black hole
struct BlackHoleLaser
{
    const scene::ISceneNode* m_hole;
    float                    m_brightness;
};   // struct BlackHoleLaser
// The key is the node where the beam starts
std::map<scene::ISceneNode*, BlackHoleLaser> g_black_hole_lasers;

bool isFiniteVector(const core::vector3df& v)
{
    return std::isfinite((double)v.X) &&
           std::isfinite((double)v.Y) &&
           std::isfinite((double)v.Z);
}   // isFiniteVector

bool isItemPickupNode(const scene::ISceneNode* node)
{
    const scene::ISceneNode* current = node;
    while (current)
    {
        // "item", "item_..." or "item:..."
        const char* name = current->getName();
        if (strncmp(name, "item", 4) == 0 &&
            (name[4] == '\0' || name[4] == '_' || name[4] == ':'))
        {
            return true;
        }
        current = current->getParent();
    }
    return false;
}   // isItemPickupNode

core::vector3df estimateNodeVelocity(const scene::ISceneNode* node,
                                     const core::vector3df& position)
{
    if (!Relativity::isEnabled() || !node || !isFiniteVector(position))
        return core::vector3df(0.0f, 0.0f, 0.0f);

    // Animated track objects (balloons, etc.) are stationary in the world
    // frame; their Bezier-driven position deltas are visual-only and must not
    // be fed into the relativistic shader as real velocities. Walk the
    // ancestors too: an animated library or LOD object registers its root
    // node, but the mesh nodes actually rendered are its children, and they
    // inherit the same non-physical motion (visible as warp popping on
    // slow-moving environmental props).
    // Presentation objects (start referee etc.) are repositioned per camera
    // per frame; their motion is not a physical velocity either.
    for (const scene::ISceneNode* cur = node; cur; cur = cur->getParent())
    {
        if (g_animated_track_nodes.count(cur) ||
            g_presentation_nodes.count(cur))
            return core::vector3df(0.0f, 0.0f, 0.0f);
    }

    // Item pickups rotate, respawn-scale, and swap LODs as gameplay markers,
    // not as physical moving bodies. Keep their shader velocity anchored to
    // the track so those presentation transforms do not produce lateral drift.
    if (isItemPickupNode(node))
        return core::vector3df(0.0f, 0.0f, 0.0f);

    RelativityMotionState& state = g_relativity_motion_states[node];
    const unsigned int now_ms = (unsigned int)irr_driver->getRealTime();
    if (!state.m_has_sample)
    {
        state.m_has_sample = true;
        state.m_last_time_ms = now_ms;
        state.m_last_position = position;
        state.m_velocity = core::vector3df(0.0f, 0.0f, 0.0f);
        return state.m_velocity;
    }
    // A node is sampled once per mesh buffer per camera each frame; repeat
    // calls within the same millisecond must not disturb the estimator
    // state, or the smoothed velocity gets zeroed every frame for
    // multi-material nodes (visible as metre-scale warp popping).
    if (now_ms <= state.m_last_time_ms)
        return state.m_velocity;

    const float dt = (float)(now_ms - state.m_last_time_ms) * 0.001f;
    state.m_last_time_ms = now_ms;
    if (dt <= 1.0e-4f || dt > 0.5f)
    {
        state.m_last_position = position;
        state.m_velocity = core::vector3df(0.0f, 0.0f, 0.0f);
        return state.m_velocity;
    }

    const core::vector3df delta = position - state.m_last_position;
    state.m_last_position = position;

    const float max_expected_speed = std::max(
        60.0f, Relativity::getCurrentCLight() * 2.0f);
    const float max_expected_delta = max_expected_speed * dt * 1.5f;
    if (!isFiniteVector(delta) || delta.getLengthSQ() >
        max_expected_delta * max_expected_delta)
    {
        state.m_velocity = core::vector3df(0.0f, 0.0f, 0.0f);
        return state.m_velocity;
    }

    core::vector3df raw_velocity = delta / dt;
    if (!isFiniteVector(raw_velocity))
        raw_velocity = core::vector3df(0.0f, 0.0f, 0.0f);

    const float blend = std::min(1.0f, std::max(0.25f, dt * 10.0f));
    state.m_velocity = state.m_velocity * (1.0f - blend) +
                       raw_velocity * blend;
    return state.m_velocity;
}   // estimateNodeVelocity

// If 'node' is a descendant of any kart's scene root, return the cached kart
// visual velocity. This prevents per-node graphics-delta estimates from making
// body/wheels/headlights drift apart. Non-observer karts use the same v=0
// retarded-position path as static track geometry.
bool findKartVelocityForNode(const scene::ISceneNode* node,
                             core::vector3df& out_velocity,
                             const scene::ISceneNode** out_root = NULL)
{
    if (g_kart_root_velocities.empty() || !node)
        return false;
    const scene::ISceneNode* current = node;
    while (current)
    {
        auto it = g_kart_root_velocities.find(current);
        if (it != g_kart_root_velocities.end())
        {
            out_velocity = it->second;
            if (out_root)
                *out_root = current;
            return true;
        }
        current = current->getParent();
    }
    return false;
}   // findKartVelocityForNode

// Moves a part of a kart from where it is now to its place on the image of the
// kart (see updateKartImage), and contracts its origin around the centre of the
// kart. The shader contracts the mesh around this origin, which together is the
// same as contracting the whole kart. Returns false if there is nothing to do.
bool moveKartPartToImage(const scene::ISceneNode* root,
                         core::matrix4* transform, int image_index = 0)
{
    // The shader lengthens each part around its origin
    btVector3 centre, direction;
    float stretch;
    if (PhotoFinish::getKartShape(root, &centre, &direction, &stretch))
    {
        if (transform)
        {
            core::matrix4& m = *transform;
            const btVector3 offset = direction * ((stretch - 1.0f) *
                direction.dot(btVector3(m[12], m[13], m[14]) - centre));
            m[12] += offset.x();
            m[13] += offset.y();
            m[14] += offset.z();
        }
        return true;
    }
    if (!root || g_kart_contraction_c_light <= 0.0f)
        return false;
    auto it = g_kart_images.find(root);
    if (it == g_kart_images.end())
        return false;
    if (transform)
    {
        const KartImage& image = image_index == 0 ? it->second :
            g_extra_kart_images.at(root).at(image_index - 1);
        *transform = image.m_change * (*transform);
        core::matrix4& m = *transform;
        const btVector3 origin(m[12], m[13], m[14]);
        const btVector3 contracted = image.m_centre +
            Relativity::contractMovingOffset(origin - image.m_centre,
                image.m_velocity, g_kart_contraction_c_light);
        m[12] = contracted.x();
        m[13] = contracted.y();
        m[14] = contracted.z();
    }
    return true;
}   // moveKartPartToImage

// If something went through a wormhole between two places close to its mouths
bool isWayThroughThroat(const btVector3& from, const btVector3& to,
                        float tolerance)
{
    for (const Throat& throat : g_throats)
    {
        const Spacetime::Shortcut& way = throat.m_way;
        // Karts come out in front of the mouth
        if (from.distance(way.m_entry) < way.m_radius + 1.0f + tolerance &&
            to.distance(way.m_exit) < way.m_radius + 5.0f + tolerance)
            return true;
    }
    return false;
}   // isWayThroughThroat

// Remembers where a kart is drawn in the world frame. The light from before a jump
// is forgotten, unless keep_all is set.
void addKartSample(std::deque<KartSample>& history, const KartSample& new_sample,
                   bool keep_all = false)
{
    KartSample sample = new_sample;
    sample.m_freed = keep_all;
    if (!history.empty())
    {
        const KartSample& last = history.back();
        const double dt = sample.m_time - last.m_time;
        // Once per camera, or while the game is paused
        const float speed =
            std::max(getLightSpeed(), (float)sample.m_velocity.length());
        if (dt >= 0.0 && dt < 1.0e-5)
        {
            sample.m_jumped = last.m_jumped;
            sample.m_freed  = last.m_freed || sample.m_freed;
            history.pop_back();
        }
        // A new race, or the kart was moved (e.g. a rescue)
        else if (dt < 0.0 || sample.m_position.distance(last.m_position) >
            2.0f * speed * (float)dt + 1.0f)
        {
            // Light from before a wormhole is still on its way
            sample.m_jumped = dt > 0.0 && isWayThroughThroat(last.m_position,
                sample.m_position, speed * (float)dt);
            if (!sample.m_jumped && !(keep_all && dt > 0.0))
                history.clear();
        }
    }
    history.push_back(sample);
    while (history.size() > 2 &&
           sample.m_time - history[1].m_time > MAX_KART_HISTORY)
        history.pop_front();
}   // addKartSample

// Warp bubbles let karts be faster than light. The shader follows a kart back
// along a straight line, which only has one solution below the speed of light.
// Any velocity leads back to the place of the emission, so a slower one is used.
// Nothing moves inside of a bubble, so a kart gets back its length at rest.
btVector3 getImageVelocity(const btVector3& velocity, float c_light)
{
    const float START = 0.99f, END = 1.2f;
    const float beta = velocity.length() / c_light;
    if (beta <= START)
        return velocity;
    const float f = std::max(0.0f, (END - beta) / (END - START));
    return velocity * (START / beta * f * f * (3.0f - 2.0f * f));
}   // getImageVelocity

// Finds where the kart was when the light that is seen at eye now was emitted.
// Light of a kart that is slower than light always arrives in order, so there is
// only one such place. But a kart in a warp bubble overtakes its own light: once
// it has passed the eye, it is seen driving away in both directions, and the
// light from before it was that fast can arrive as well. All of them are
// returned, the most recent one first. now is the time at the eye.
void setSeen(KartSample* sample)
{
    sample->m_is_seen = true;
    sample->m_c_light = getLightPath().getSpeed(sample->m_time);
    if (isLightDisturbed())
        sample->m_c_light *= getLightLapse(sample->m_position, sample->m_time);
}   // setSeen

// A wormhole divides the path of a kart into parts: until the light from its exit
// arrives, the kart is still seen at the entry, or both are seen together.
// If throat is not NULL, only the light that came through it is used.
std::vector<KartSample> findSeenSamples(const std::deque<KartSample>& history,
                                        const btVector3& eye, double now,
                                        Throat* throat = NULL,
                                        bool* has_passed = NULL)
{
    const LightPath& light = getLightPath();
    std::vector<KartSample> result;
    // Where the light comes from: directly to the eye, or first to the mouth
    btVector3 target = eye;
    double arrival = now;
    if (throat)
    {
        if (throat->m_eye_time != now || throat->m_eye != eye)
        {
            throat->m_eye_delay =
                getLightDelay(throat->m_way.m_exit, eye, now);
            throat->m_eye_time = now;
            throat->m_eye = eye;
        }
        arrival -= throat->m_eye_delay;
        if (arrival < throat->m_way.m_opened || arrival > throat->m_closed)
            return result;
        target = throat->m_way.m_entry;
    }
    const double light_distance = light.getDistance(arrival);
    // > 0 if light emitted at that sample already passed the eye
    auto lead = [&](const KartSample& s)
    {
        return light_distance - light.getDistance(s.m_time) -
            getLightDistance(s.m_position, target, arrival);
    };
    // Has the sign of lead, and is not further away from 0. Most of the time the
    // way of the light doesn't have to be followed for that.
    auto min_lead = [&](const KartSample& s)
    {
        const double left = light_distance - light.getDistance(s.m_time);
        const double distance = s.m_position.distance(target);
        if (left <= distance)
            return left - distance;
        if (left > distance / Spacetime::MIN_LAPSE)
            return left - distance / Spacetime::MIN_LAPSE;
        return left - getLightDistance(s.m_position, target, arrival);
    };
    auto interpolate = [&](const KartSample& a, const KartSample& b)
    {
        const double la = lead(a), lb = lead(b);
        const float f = la != lb ?
            (float)std::max(0.0, std::min(1.0, la / (la - lb))) : 1.0f;
        KartSample seen;
        seen.m_time = a.m_time + (b.m_time - a.m_time) * f;
        seen.m_position = a.m_position.lerp(b.m_position, f);
        seen.m_velocity = a.m_velocity.lerp(b.m_velocity, f);
        seen.m_gamma = a.m_gamma + (b.m_gamma - a.m_gamma) * f;
        seen.m_rotation = slerpRotation(a.m_rotation, b.m_rotation, f);
        seen.m_shielded = a.m_shielded;
        setSeen(&seen);
        return seen;
    };

    // Most samples are slower than this, so they can't be faster than light
    const float slow = 0.999f * light.getMinSpeed();
    bool all_passed = true;
    // From the latest part to the oldest one
    size_t last = history.size() - 1;
    while (true)
    {
        bool overtakes_light = false;
        size_t first = last;
        while (true)
        {
            const KartSample& s = history[first];
            const float speed2 = s.m_velocity.length2();
            if (!overtakes_light && speed2 > slow * slow)
            {
                const float c_light = light.getSpeed(s.m_time);
                overtakes_light = speed2 > c_light * c_light;
            }
            if (first == 0 || s.m_jumped)
                break;
            first--;
        }
        const double first_lead = min_lead(history[first]);
        const double last_lead = min_lead(history[last]);
        const bool first_passed = first_lead > 0.0;
        const bool last_passed = last_lead > 0.0;
        all_passed &= first_passed && last_passed;
        if (overtakes_light)
        {
            const size_t old_size = result.size();
            double lead_b = min_lead(history[last]);
            for (size_t i = last; i > first; i--)
            {
                // Where lead can't get to 0, the samples in between don't matter
                const double MAX_SKIPPED_TIME = 0.1;
                const double skipped_from = history[i].m_time;
                double change = 0.0;
                while (i - 1 > first)
                {
                    const KartSample& s = history[i];
                    const KartSample& before = history[i - 1];
                    change += light.getDistance(s.m_time) -
                        light.getDistance(before.m_time) +
                        s.m_position.distance(before.m_position) /
                        Spacetime::MIN_LAPSE;
                    if (change > 0.5 * std::fabs(lead_b) ||
                        skipped_from - before.m_time > MAX_SKIPPED_TIME)
                        break;
                    i--;
                }
                const KartSample& a = history[i - 1];
                const KartSample& b = history[i];
                const double lead_a = min_lead(a);
                const bool has_changed = (lead_a > 0.0) != (lead_b > 0.0);
                lead_b = lead_a;
                if (!has_changed)
                    continue;
                result.push_back(interpolate(a, b));
                // Two images that just appear (or meet) are at the same place.
                // This also ignores tiny irregularities of the movement.
                const size_t n = result.size();
                if (n > old_size + 1 &&
                    result[n - 2].m_time - result[n - 1].m_time < 0.02)
                    result.resize(n - 2);
            }
        }
        else if (first_passed && !last_passed)
        {
            // Karts are slower than light, so lead decreases with time
            size_t before = first, after = last;
            double before_lead = first_lead, after_lead = last_lead;
            int tries = 0;
            while (after - before > 1)
            {
                // It changes nearly linearly
                size_t middle = (before + after) / 2;
                if (tries++ % 3 != 2)
                {
                    middle = before + (size_t)((after - before) *
                        before_lead / (before_lead - after_lead));
                    middle = std::max(before + 1, std::min(after - 1, middle));
                }
                const double middle_lead = min_lead(history[middle]);
                (middle_lead > 0.0 ? before : after) = middle;
                (middle_lead > 0.0 ? before_lead : after_lead) = middle_lead;
            }
            result.push_back(interpolate(history[before], history[after]));
        }
        if (first == 0)
            break;
        last = first - 1;
    }
    const size_t MAX_IMAGES = 4;
    if (result.size() > MAX_IMAGES)
        result.resize(MAX_IMAGES);
    if (has_passed)
        *has_passed = all_passed;
    return result;
}   // findSeenSamples

// Finds what is seen of a kart inside of the mouths of wormholes. Light from the
// kart enters the other mouth and continues here in the same direction. So
// together with the turned space behind the mouth it comes from a straight line,
// and the kart looks smaller as if it was that far away. It is only seen if this
// line goes through the mouth.
// If the kart isn't seen anywhere else, i.e. it has entered this mouth but its
// light from the exit has not arrived yet, it stays inside of the mouth. Then
// after is the time when it came out, otherwise it is negative.
void addThroatImages(const std::deque<KartSample>& history,
                     const btVector3& eye, double now, double after,
                     std::vector<KartSample>* images)
{
    const float MAX_DISTANCE = 60.0f;
    const bool is_missing = after >= 0.0;
    // What was seen coming out isn't on its way through the mouth any more
    double came_out = -1.0;
    if (!images->empty() && (*images)[0].m_is_seen)
    {
        for (const KartSample& s : history)
        {
            if (s.m_jumped && s.m_time <= (*images)[0].m_time)
                came_out = s.m_time;
        }
    }
    for (Throat& throat : g_throats)
    {
        const Spacetime::Shortcut& way = throat.m_way;
        const float to_mouth = way.m_exit.distance(eye);
        if (to_mouth < 0.5f || to_mouth > 300.0f)
            continue;
        if (!is_missing)
        {
            // Most karts were never close enough. They don't get far in between.
            const float range = MAX_DISTANCE + 10.0f;
            const size_t STRIDE = 8;
            bool is_close = false;
            for (size_t i = 0; i < history.size() && !is_close; i += STRIDE)
            {
                is_close = history[i].m_position.distance2(way.m_entry) <
                    range * range;
            }
            if (!is_close && history.back().m_position.distance2(way.m_entry) >=
                range * range)
                continue;
        }
        for (KartSample& s : findSeenSamples(history, eye, now, &throat))
        {
            const btVector3 offset = s.m_position - way.m_entry;
            const float distance = offset.length();
            if (is_missing ? s.m_time < after :
                s.m_time < came_out || distance > MAX_DISTANCE)
                continue;
            s.m_position = way.m_exit + quatRotate(way.m_rotation, offset);
            s.m_velocity = quatRotate(way.m_rotation, s.m_velocity);
            s.m_rotation = way.m_rotation * s.m_rotation;
            const btVector3 line = s.m_position - eye;
            const float part = (way.m_exit - eye).dot(line) / line.length2();
            btVector3 side = eye + line * part - way.m_exit;
            const float edge = side.length() / way.m_radius;
            const float EDGE = 0.7f;
            s.m_mouth_scale = to_mouth / (to_mouth + distance);
            if (part <= 0.0f || part > 1.0f || edge > EDGE)
            {
                if (!is_missing)
                    continue;
                side *= part > 0.0f ? std::min(1.0f, EDGE / edge) : 0.0f;
            }
            else if (!is_missing)
            {
                // It doesn't appear with its full size
                s.m_mouth_scale *= std::min(1.0f, (EDGE - edge) / 0.2f);
            }
            s.m_mouth_position = way.m_exit + side;
            images->push_back(s);
        }
    }
    // The latest light first
    if (is_missing && images->size() > 1)
    {
        std::sort(images->begin(), images->end(),
            [](const KartSample& a, const KartSample& b)
            { return a.m_time > b.m_time; });
        images->resize(1);
    }
}   // addThroatImages

// Finds all images of a kart that isn't followed by the camera. Returns false if
// it isn't seen because its light has not arrived. The result is never empty.
//   all_passed: all of its light has already passed the eye
//   is_older: the light that arrives directly is older than the history. Then the
//     first image is only the oldest known place.
bool findImages(const std::deque<KartSample>& history, const btVector3& eye,
                double now, std::vector<KartSample>* images,
                bool* all_passed, bool* is_older)
{
    *images = findSeenSamples(history, eye, now, NULL, all_passed);
    *is_older = false;
    if (g_throats.empty())
    {
        if (!images->empty())
            return true;
        *is_older = !*all_passed;
        images->push_back(history.front());
        return false;
    }

    const LightPath& light = getLightPath();
    // How far the light would be behind the eye
    auto get_lead = [&](const KartSample& s, double time)
    {
        return light.getDistance(now) - light.getDistance(time) -
            getLightDistance(s.m_position, eye, now);
    };
    if (!images->empty())
    {
        addThroatImages(history, eye, now, -1.0, images);
        return true;
    }
    if (!*all_passed && get_lead(history.front(), history.front().m_time) <= 0.0)
    {
        *is_older = true;
        images->push_back(history.front());
        addThroatImages(history, eye, now, -1.0, images);
        return images->size() > 1;
    }

    // It has entered a wormhole, and its light from the exit has not arrived yet
    for (size_t i = history.size() - 1; i > 0; i--)
    {
        const KartSample& last = history[i - 1];
        if (!history[i].m_jumped || get_lead(last, last.m_time) <= 0.0)
            continue;
        addThroatImages(history, eye, now, history[i].m_time, images);
        if (!images->empty())
            return true;
        // Karts don't touch the centre of the mouth, but jump from its back to
        // its front. For this moment they stay where they were.
        const double MAX_JUMP = 12.0;
        images->push_back(last);
        setSeen(&images->back());
        return !*all_passed && get_lead(last, history[i].m_time) < MAX_JUMP;
    }
    images->push_back(history.front());
    return false;
}   // findImages

// Where the driver sees the own kart, for a camera that moves with it. There is
// only one image: a bubble that just ended would otherwise leave copies of the
// own kart behind. Returns false, and doesn't change seen, if it is not known.
bool getOwnSeenSample(const std::deque<KartSample>& history,
                      const btVector3& eye, double now, KartSample* seen)
{
    // The space in a bubble moves together with the kart, the camera and the
    // light between them. A wormhole moves all of them, too, and so does the way
    // out of a black hole. So only what happened since then matters.
    size_t first = history.size() - 1;
    if (history.size() < 2 || history[first].m_shielded)
        return false;
    while (first > 0 && !history[first].m_jumped && !history[first].m_freed &&
           !history[first - 1].m_shielded)
        first--;
    const LightPath& light = getLightPath();
    const double light_distance = light.getDistance(now);
    auto has_passed = [&](const KartSample& s)
    {
        return light_distance - light.getDistance(s.m_time) >
            getLightDistance(s.m_position, eye, now);
    };
    size_t before = first, after = history.size() - 1;
    // Not known yet, e.g. directly after a rescue
    if (!has_passed(history[first]))
    {
        if (first == 0)
            return false;
        after = first;
    }
    while (after - before > 1)
    {
        const size_t middle = (before + after) / 2;
        (has_passed(history[middle]) ? before : after) = middle;
    }
    *seen = history[before];
    if (after > before)
    {
        const std::deque<KartSample> pair = { history[before], history[after] };
        const std::vector<KartSample> samples =
            findSeenSamples(pair, eye, now);
        if (!samples.empty())
            *seen = samples[0];
    }
    if (!seen->m_is_seen)
        setSeen(seen);
    return true;
}   // getOwnSeenSample

// Returns how many times longer a kart looks than the shader draws it. approach
// is its velocity towards the eye, drawn_approach the one that the shader uses,
// both as parts of the speed of light.
float getImageLength(float approach, float drawn_approach)
{
    // A kart is smeared out over its path where its image splits in two
    const float MAX_LENGTH = 4.0f;
    const float slower = 1.0f - approach;
    const float drawn = std::max(0.0f, 1.0f - drawn_approach);
    if (drawn >= MAX_LENGTH * std::fabs(slower))
        return slower < 0.0f ? -MAX_LENGTH : MAX_LENGTH;
    return drawn / slower;
}   // getImageLength

// The shader only knows one position and velocity, and follows them back along a
// straight line. For a kart far away on a winding road that line ends beside or
// below the road. So it gets the position the kart would have now if it had
// continued with the velocity from the time of the emission: following that back
// leads to where the kart really was.
//
// It doesn't know about velocities above the speed of light either. Light from
// the front and back of a kart that arrives together was not emitted together,
// so the kart looks longer or shorter by 1 / (1 - v / c), where v is how fast it
// approached the eye at that time. The shader does this for the velocity it
// gets, so only the rest is done here. If the kart approached faster than its
// light, this is negative: everything arrives in the reverse order, and the kart
// is seen mirrored, moving away with its front first. Karts are symmetric, so
// turning them around does the same without turning their meshes inside out.
//
// If the speed of light has changed since then, a kart keeps the look it had
// with the old one. The shader only knows the new one, so it gets a velocity
// that is the same part of it, and a position for the time it assumes.
KartImage updateKartImage(const KartSample& now, const KartSample& seen,
                          const btVector3& eye, float c_light,
                          float size = 1.0f)
{
    KartImage image;
    image.m_doppler = 0.0f;
    image.m_hidden_bubble = NULL;
    image.m_delay = std::max(0.0, now.m_time - seen.m_time);
    const float seen_c_light = seen.m_is_seen ? seen.m_c_light : c_light;
    image.m_velocity = getImageVelocity(seen.m_velocity, seen_c_light) *
        (c_light / seen_c_light);
    const btVector3 to_eye = eye - seen.m_position;
    const float distance = to_eye.length();
    image.m_centre = seen.m_position + image.m_velocity *
        (seen.m_is_seen ? distance / c_light :
                          (float)(now.m_time - seen.m_time));
    float length = 1.0f;
    if (distance > 0.01f)
    {
        length = getImageLength(
            seen.m_velocity.dot(to_eye) / (distance * seen_c_light),
            image.m_velocity.dot(to_eye) / (distance * c_light));
    }
    float scale = 1.0f;
    if (seen.m_mouth_scale > 0.0f)
    {
        // Already where it is seen, so the shader must not move it. Then it
        // doesn't make it shorter either.
        scale = seen.m_mouth_scale;
        image.m_centre = seen.m_mouth_position;
        image.m_velocity = btVector3(0.0f, 0.0f, 0.0f);
        length = distance > 0.01f ? getImageLength(
            seen.m_velocity.dot(to_eye) / (distance * seen_c_light), 0.0f) :
            1.0f;
        if (!seen.m_shielded)
            length /= std::max(1.0f, seen.m_gamma);
    }
    scale *= size;
    const btMatrix3x3 shape(length < 0.0f ? -scale : scale, 0.0f, 0.0f,
                            0.0f, scale, 0.0f,
                            0.0f, 0.0f, length * scale);
    const btTransform change =
        btTransform(btMatrix3x3(seen.m_rotation) * shape, image.m_centre) *
        btTransform(now.m_rotation, now.m_position).inverse();
    btScalar m[16];
    change.getOpenGLMatrix(m);
    for (int i = 0; i < 16; i++)
        image.m_change[i] = m[i];
    return image;
}   // updateKartImage

// The light of an approaching kart has a higher frequency, that of a receding
// one a lower frequency. The clock of the kart matters, too: it is slower at
// high speed, but not in a warp bubble, so its measured Lorentz factor is used.
// The observer moves as well, so this is the observed frequency divided by the
// emitted one, and 1 for a kart that moves like the observer.
float getKartDoppler(const KartSample& seen,
                     const Relativity::ObserverVisualState& observer,
                     const btVector3& eye, float c_light)
{
    if (!g_shows_object_doppler)
        return 0.0f;
    btVector3 to_eye = eye - seen.m_position;
    const float distance = to_eye.length();
    if (distance < 0.01f)
        return 0.0f;
    to_eye /= distance;
    if (seen.m_is_seen)
        c_light = seen.m_c_light;
    // Negative if the kart is faster than its light. Then it is seen backwards
    // in time, but the light still has a positive frequency.
    const float source = std::max(seen.m_gamma, 1.0f) *
        std::max(0.05f, std::fabs(1.0f - seen.m_velocity.dot(to_eye) / c_light));
    const float receiver =
        observer.m_gamma * (1.0f - observer.m_beta_vector.dot(to_eye));
    const float doppler = receiver / source;
    return std::isfinite(doppler) ?
        std::max(0.05f, std::min(doppler, 20.0f)) : 0.0f;
}   // getKartDoppler

// The velocity of an animated track object, only for its color
btVector3 getAnimatedVelocity(const scene::ISceneNode* node,
                              const btVector3& position)
{
    DopplerMotionState& state = g_doppler_motion_states[node];
    const double now = getDrawnWorldTime();
    const double dt = now - state.m_time;
    // Nothing has changed since the last camera or mesh buffer, or in a pause
    if (state.m_time >= 0.0 && dt >= 0.0 && dt < 0.0001)
        return state.m_velocity;
    btVector3 velocity(0.0f, 0.0f, 0.0f);
    if (state.m_time >= 0.0 && dt > 0.0 && dt < 0.5)
        velocity = (position - state.m_position) / (float)dt;
    // Some objects are faster than the slow light, although this is impossible.
    // A jump to another place isn't a movement.
    const float limit = 0.95f * g_kart_contraction_c_light;
    const float speed = velocity.length();
    if (!(speed < 10.0f * limit))
        velocity = state.m_velocity;
    else if (speed > limit)
        velocity *= limit / speed;
    const float blend = std::min(1.0f, std::max(0.0f, (float)dt * 10.0f));
    if (state.m_time < 0.0 || dt < 0.0 || dt >= 0.5)
        state.m_velocity = velocity;
    else
        state.m_velocity = state.m_velocity.lerp(velocity, blend);
    state.m_time = now;
    state.m_position = position;
    return state.m_velocity;
}   // getAnimatedVelocity

// The relativity flag for everything that isn't a kart or a projectile, see
// getObjectDoppler in relativity_visual.vert. velocity is the one that the
// shader uses for the position.
float getDopplerFlag(const scene::ISceneNode* node,
                     const core::matrix4& transform,
                     const core::vector3df& velocity)
{
    const float c_light = g_kart_contraction_c_light;
    if (!g_shows_object_doppler || c_light <= 0.0f)
        return 0.0f;
    const btVector3& eye = g_doppler_observer.m_observer_position;
    KartSample sample;
    sample.m_position = btVector3(transform[12], transform[13], transform[14]);
    sample.m_velocity = btVector3(velocity.X, velocity.Y, velocity.Z);
    if (!isFiniteVector(transform.getTranslation()) ||
        !isFiniteVector(velocity))
        return 0.0f;
    if (sample.m_velocity.length2() > 0.0f)
    {
        sample.m_position = eye + Relativity::getEmissionPosition(
            sample.m_position - eye, sample.m_velocity, c_light);
    }
    else if (isAnimatedTrackNode(node))
        sample.m_velocity = getAnimatedVelocity(node, sample.m_position);
    // Slow objects look like the track. This is more exact for large ones,
    // because only one frequency is calculated for each object.
    const float speed = sample.m_velocity.length();
    if (speed < 0.03f * c_light)
        return 0.0f;
    sample.m_gamma = (float)Relativity::gammaForSpeed(
        std::min(speed, 0.99f * c_light), c_light);
    const float doppler =
        getKartDoppler(sample, g_doppler_observer, eye, c_light);
    if (doppler <= 0.0f)
        return 0.0f;
    return 0.25f + 0.04f *
        std::max(-2.5f, std::min(std::log2(doppler), 2.5f));
}   // getDopplerFlag

// The camera that follows a kart shows it without the delay of its light. So
// what this kart fires needs to be seen earlier by the same time, otherwise it
// would start behind the kart. Returns this time for a camera.
double getOwnDelay(Camera* camera, const AbstractKart* owner,
                   const btVector3& eye)
{
    if (!camera || !owner || camera->getKart() != owner ||
        camera->getType() == Camera::CM_TYPE_END ||
        camera->getMode() == Camera::CM_REVERSE)
        return 0.0;
    return getLightDelay(owner->getSmoothedXYZ(), eye, getDrawnWorldTime());
}   // getOwnDelay

// What a camera sees. It moves with its kart, unless it stands next to the road.
Relativity::ObserverVisualState getCameraVisualState(Camera* camera,
                                                     const btVector3& eye)
{
    Relativity::ObserverVisualState state =
        Relativity::buildObserverVisualState(camera->getKart(), eye);
    if (PhotoFinish::isPlaying() && !PhotoFinish::showsLight())
        return Relativity::ObserverVisualState();
    if (camera->isStanding() || PhotoFinish::isPlaying())
        state.setAtRest();
    if (PhotoFinish::isPlaying())
    {
        state.m_c_light = PhotoFinish::getLightSpeed();
        // Off for the karts that finished, but this camera stands at the line
        if (UserConfigParams::m_relativity_true_doppler)
        {
            state.m_doppler_active = true;
            state.m_doppler_strength = 2.0f;
        }
    }
    return state;
}   // getCameraVisualState

// If a camera follows a kart, whatever happens to this kart is shown at once.
bool isAtOwnKart(Camera* camera, const btVector3& position)
{
    return camera && camera->getKart() &&
        camera->getType() != Camera::CM_TYPE_END &&
        camera->getMode() != Camera::CM_REVERSE &&
        Vec3(camera->getKart()->getSmoothedXYZ()).distance(Vec3(position)) <
        3.0f;
}   // isAtOwnKart

// If the driver of a camera got out of the black hole at this position.
bool wasInHole(Camera* camera, const btVector3& position, double now)
{
    if (!camera || !camera->getKart() ||
        camera->getType() == Camera::CM_TYPE_END)
        return false;
    auto it = g_frozen_karts.find(camera->getKart()->getNode());
    if (it == g_frozen_karts.end())
        return false;
    for (const SwallowedAnimation::FrozenKart& fall : it->second)
    {
        if (now >= fall.m_end_time && fall.m_centre.distance2(position) < 1.0f)
            return true;
    }
    return false;
}   // wasInHole

// Finds out where the current camera sees a projectile, see the same for karts
// in updateRelativityKartVelocities.
void updateProjectileImage(scene::ISceneNode* node, Projectile* projectile,
                           Camera* camera,
                           const Relativity::ObserverVisualState& state,
                           const btVector3& eye, double now)
{
    const float c_light = g_kart_contraction_c_light;
    const core::matrix4 m = node->getRelativeTransformation();
    const core::vector3df s = m.getScale();
    if (s.X <= 0.0f || s.Y <= 0.0f || s.Z <= 0.0f ||
        !isFiniteVector(m.getTranslation()) ||
        !isFiniteVector(projectile->m_velocity))
        return;
    KartSample sample;
    sample.m_time = now;
    sample.m_position = btVector3(m[12], m[13], m[14]);
    sample.m_velocity = btVector3(projectile->m_velocity.X,
        projectile->m_velocity.Y, projectile->m_velocity.Z);
    const float local_c_light = getLightSpeed() *
        (isLightDisturbed() ? getLightLapse(sample.m_position, now) : 1.0f);
    sample.m_gamma = (float)Relativity::gammaForSpeed(std::min(
        (float)sample.m_velocity.length(), 0.99f * local_c_light),
        local_c_light);
    sample.m_shielded = false;
    btMatrix3x3(m[0] / s.X, m[4] / s.Y, m[8] / s.Z,
                m[1] / s.X, m[5] / s.Y, m[9] / s.Z,
                m[2] / s.X, m[6] / s.Y, m[10] / s.Z)
        .getRotation(sample.m_rotation);
    std::deque<KartSample>& history = g_kart_histories[node];
    const bool has_ended = projectile->m_end_time >= 0.0;
    if (!has_ended)
        addKartSample(history, sample);
    if (history.empty())
        return;

    const double seen_now = now +
        getOwnDelay(camera, projectile->m_owner, eye);
    std::vector<KartSample> seen_samples;
    bool all_passed, is_older;
    bool is_seen = findImages(history, eye, seen_now, &seen_samples,
                              &all_passed, &is_older);
    // The light of the end has arrived
    if (!has_ended || !all_passed || is_seen)
        projectile->m_gone = false;
    bool is_old = false;
    if (has_ended && (isAtOwnKart(camera, history.back().m_position) ||
        wasInHole(camera, history.back().m_position, now)))
        is_seen = false;
    // A long life is not remembered completely
    if (!has_ended && !is_seen && now - projectile->m_launch_time >
        MAX_KART_HISTORY && is_older)
        is_seen = is_old = true;

    if (!seen_samples.empty())
        g_projectile_seen_times[node] = seen_samples[0].m_time;
    for (size_t i = 0; i < seen_samples.size(); i++)
    {
        KartSample at_camera = sample;
        at_camera.m_time = seen_now;
        // Without advanced lighting it is a sphere, which had another size then
        float size = 1.0f;
        auto lenses = g_black_hole_lenses.find(node);
        if (lenses != g_black_hole_lenses.end() &&
            lenses->second.back().m_radius > 0.0f)
        {
            size = getLensAt(lenses->second, seen_samples[i].m_time).m_radius /
                lenses->second.back().m_radius;
        }
        KartImage image = updateKartImage(at_camera, seen_samples[i], eye,
                                          c_light, size);
        image.m_doppler = getKartDoppler(seen_samples[i], state, eye, c_light);
        if (!is_seen || !(seen_samples[i].m_is_seen || is_old))
            image.m_hidden_bubble = node;
        if (i == 0)
            g_kart_images[node] = image;
        else
            g_extra_kart_images[node].push_back(image);
    }
    const btVector3& v = g_kart_images[node].m_velocity;
    g_kart_root_velocities[node] = core::vector3df(v.x(), v.y(), v.z());
    if (!is_seen)
        return;
    if (!projectile->m_was_seen && testEnv("MK_GIVE_POWERUP"))
    {
        core::vector3df owner;
        const double delay =
            getSeenKart(projectile->m_owner->getNode(), &owner);
        const btVector3& p = seen_samples.back().m_position;
        Log::info("SP", "Launch of %s seen after %.2f s, %.1f m from the image "
            "of the kart (delay %.2f s), %.1f m from the kart.",
            projectile->m_owner->getIdent().c_str(),
            now - projectile->m_launch_time, Vec3(owner).distance(Vec3(p)),
            delay, Vec3(projectile->m_owner->getXYZ()).distance(Vec3(p)));
    }
    projectile->m_was_seen = true;
    // It can be seen in the mouth of a wormhole before its direct light arrives
    const KartSample& first_seen = seen_samples[
        !is_old && !seen_samples[0].m_is_seen && seen_samples.size() > 1];
    SeenKart seen;
    seen.m_position = Vec3(first_seen.m_mouth_scale > 0.0f ?
        first_seen.m_mouth_position : first_seen.m_position).toIrrVector();
    seen.m_delay = std::max(0.0, now - first_seen.m_time);
    auto it = g_seen_karts.find(node);
    if (it == g_seen_karts.end() || seen.m_delay < it->second.m_delay)
        g_seen_karts[node] = seen;
}   // updateProjectileImage

// Forgets everything about a projectile.
void removeProjectile(scene::ISceneNode* node, bool remove_node)
{
    auto it = g_projectiles.find(node);
    if (it != g_projectiles.end())
    {
        for (auto& emitter : it->second.m_trail)
            clearNodeRelativityVelocity(emitter->getNode());
        g_projectiles.erase(it);
    }
    clearNodeRelativityVelocity(node);
    g_kart_histories.erase(node);
    g_kart_images.erase(node);
    g_extra_kart_images.erase(node);
    g_kart_root_velocities.erase(node);
    g_seen_karts.erase(node);
    g_black_hole_lenses.erase(node);
    g_projectile_seen_times.erase(node);
    if (remove_node)
        node->remove();
}   // removeProjectile

// Removes projectiles whose last light arrived everywhere.
void removeOldProjectiles(double now)
{
    std::vector<scene::ISceneNode*> old;
    for (auto& p : g_projectiles)
    {
        if (p.second.m_end_time >= 0.0 && p.second.m_owns_node &&
            (p.second.m_gone || now < p.second.m_end_time ||
             now - p.second.m_end_time > MAX_KART_HISTORY))
            old.push_back(p.first);
        p.second.m_gone = p.second.m_end_time >= 0.0;
    }
    for (scene::ISceneNode* node : old)
        removeProjectile(node, true/*remove_node*/);
}   // removeOldProjectiles

// Chooses the wave that a camera saw last, and writes its origin and speed for
// the shader. It is followed by how the shader finds out when the light from a
// distance was emitted: up to the first value, light needs a time proportional to
// the second one, and any further it has the inverse speed of the third one. The
// next value is the age of the wave. The rest is its calm zone.
void getGravWave(Camera* camera,
                 const Relativity::ObserverVisualState& state, float* out)
{
    const btVector3& eye = state.m_observer_position;
    const float c_light = state.m_c_light;
    g_drawn_grav_wave = -1;
    if (g_grav_waves.empty() || c_light <= 0.0f)
        return;
    const LightPath& light = getLightPath();
    const float speed = TimeDilationWave::getSpeed();
    float min_age = 4.0f * TimeDilationWave::RADIUS / speed +
                    TimeDilationWave::DURATION;
    for (const GravWave& wave : g_grav_waves)
    {
        const double own_delay =
            getOwnDelay(camera, wave.m_owner, eye);
        const double now = getDrawnWorldTime() + own_delay;
        const float age = (float)(now - wave.m_time);
        const float distance = wave.m_origin.distance(eye);
        const double light_distance =
            getLightDistance(wave.m_origin, eye, now);
        const float delay = (float)light.getDelay(now, light_distance);
        const float seen_age = own_delay > 0.0 ? age : age - delay;
        if (seen_age <= 0.0f || seen_age >= min_age)
            continue;
        min_age = seen_age;
        g_drawn_grav_wave = (int)(&wave - &g_grav_waves[0]);
        out[0] = wave.m_origin.x();
        out[1] = wave.m_origin.y();
        out[2] = wave.m_origin.z();
        out[3] = speed;
        out[4] = 0.0f;
        out[5] = 0.0f;
        // The average on the way from its origin
        out[6] = distance > 0.1f ? delay / distance : 1.0f / getLightSpeed();
        out[7] = age;
        for (int i = 0; i < 3; i++)
        {
            for (int j = 0; j < 3; j++)
                out[8 + 4 * i + j] = wave.m_calm.m_points[i][j];
        }
        out[11] = wave.m_calm.m_top_speed;
        // The other end of a wormhole, and the calm zone there
        const TimeDilationWaveProjectile::Exit& exit = wave.m_exit;
        for (int i = 0; i < 4; i++)
        {
            const btVector3& point = i == 0 ? exit.m_offset :
                                              exit.m_calm.m_points[i - 1];
            for (int j = 0; j < 3; j++)
                out[20 + 4 * i + j] = point[j];
            out[20 + 4 * i + 3] = i == 0 ? exit.m_distance :
                                           exit.m_calm.m_top_speed;
        }
    }
}   // getGravWave

// Hides a part of a kart or a projectile whose light has not arrived yet.
void hideUnseenPart(const scene::ISceneNode* node,
                    const scene::ISceneNode* kart_root,
                    core::matrix4* transform, int image)
{
    auto it = g_kart_images.find(kart_root);
    if (it == g_kart_images.end())
        return;
    const scene::ISceneNode* hidden = image > 0 ?
        g_extra_kart_images.at(kart_root).at(image - 1).m_hidden_bubble :
        it->second.m_hidden_bubble;
    // Everything that isn't seen
    if (hidden == kart_root)
        node = hidden;
    else if (node == kart_root)
        return;
    for (; hidden && node; node = node->getParent())
    {
        if (node != hidden)
            continue;
        // Without a size nothing is drawn
        for (int i = 0; i < 11; i++)
            (*transform)[i] = 0.0f;
        break;
    }
}   // hideUnseenPart

// Remembers the wheels of a kart for getWheelTwist in relativity_visual.vert
void addKartWheels(AbstractKart* kart, const core::matrix4& transform,
                   const btVector3& velocity)
{
    KartModel* model = kart->getKartModel();
    if (!model || !model->hasWheel())
        return;
    const bool backwards = velocity.dot(
        btVector3(transform[8], transform[9], transform[10])) < 0.0f;
    const float scale = transform.getScale().Y;
    for (unsigned i = 0; i < 4; i++)
    {
        const scene::ISceneNode* wheel = model->getWheelNodes()[i];
        const float radius = model->getWheelGraphicsRadius(i) * scale;
        if (wheel && radius > 0.0f)
            g_kart_wheels[wheel] = backwards ? -radius : radius;
    }
}   // addKartWheels

// Returns the radius of a wheel of a kart, or 0 for everything else
float getKartWheelRadius(const scene::ISceneNode* node)
{
    auto it = g_kart_wheels.find(node);
    return it == g_kart_wheels.end() ? 0.0f : it->second;
}   // getKartWheelRadius

// The relativity flag of a part of a kart for the shaders, see
// getObjectDoppler in relativity_visual.vert.
float getKartRelativityFlag(const scene::ISceneNode* kart_root, int image)
{
    btVector3 centre, direction;
    float stretch;
    if (PhotoFinish::getKartShape(kart_root, &centre, &direction, &stretch))
        return 2.0f + stretch;
    const KartImage& kart_image = image > 0 ?
        g_extra_kart_images.at(kart_root).at(image - 1) :
        g_kart_images.at(kart_root);
    return -1.0f - kart_image.m_doppler;
}   // getKartRelativityFlag

// Mirrors findKartVelocityForNode for the explicit override map (flyables /
// rocks of asteroids): returns true and the velocity if the node or any ancestor has
// a registered physical velocity.
bool findNodeOverrideVelocity(const scene::ISceneNode* node,
                              core::vector3df& out_velocity)
{
    if (g_node_velocity_overrides.empty() || !node)
        return false;
    const scene::ISceneNode* current = node;
    while (current)
    {
        auto it = g_node_velocity_overrides.find(current);
        if (it != g_node_velocity_overrides.end())
        {
            out_velocity = it->second;
            return true;
        }
        current = current->getParent();
    }
    return false;
}   // findNodeOverrideVelocity

// Texture -> no-relativity-warp flag of its STK material. The GE Vulkan
// draw call asks once per object per frame, and resolving the STK material
// walks every loaded material doing string compares, so cache by texture.
// Cleared on world load (texture pointers are recycled between tracks).
std::unordered_map<const video::ITexture*, bool> g_no_warp_texture_cache;

bool materialHasNoRelativityWarp(const video::SMaterial* m)
{
    video::ITexture* t = m->getTexture(0);
    if (!t)
        return false;
    auto it = g_no_warp_texture_cache.find(t);
    if (it != g_no_warp_texture_cache.end())
        return it->second;
    // Resolve the STK material the same way MaterialManager::
    // setAllMaterialFlags does at load time: getMaterialSPM lower-cases and
    // normalises the path, unlike getMaterialFor(t) whose case-sensitive
    // full-path compare never matches on Windows.
    io::path fp =
        file_manager->getFileSystem()->getAbsolutePath(t->getName());
    video::ITexture* t1 = m->getTexture(1);
    Material* stk_material = material_manager->getMaterialSPM(fp.c_str(),
        t1 ? StringUtils::getBasename(t1->getFullPath().c_str()) : "", "");
    const bool no_warp =
        stk_material && stk_material->isNoRelativityWarp();
    g_no_warp_texture_cache[t] = no_warp;
    return no_warp;
}   // materialHasNoRelativityWarp

bool shouldDisableRelativityVisualsForNode(const scene::ISceneNode* node)
{
    (void)node;
    return false;
}   // shouldDisableRelativityVisualsForNode

// If the renderer can shift the colors of the whole picture
bool hasDopplerPass()
{
    if (irr_driver->getVideoDriver()->getDriverType() == video::EDT_VULKAN)
        return GE::needsDeferredRendering();
    return CVS->isDeferredEnabled();
}   // hasDopplerPass

// The animation of the kart of a camera if this camera is with it in a black hole
const SwallowedAnimation* getInsideView(Camera* camera)
{
    if (!camera || camera->getType() == Camera::CM_TYPE_END ||
        !hasBlackHoleInside() || PhotoFinish::isPlaying())
        return NULL;
    const SwallowedAnimation* fall =
        SwallowedAnimation::get(camera->getKart());
    return fall && fall->hasView() ? fall : NULL;
}   // getInsideView

std::array<float, SP_RELATIVITY_UBO_FLOAT_COUNT> buildRelativityUBOTail(
    unsigned player_index)
{
    std::array<float, SP_RELATIVITY_UBO_FLOAT_COUNT> tail = {{ 0.0f }};

    if (player_index >= Camera::getNumCameras())
        return tail;

    Camera* camera = Camera::getCamera(player_index);
    if (!camera || !camera->getKart())
        return tail;

    const core::vector3df& pos = camera->getCameraSceneNode()->getPosition();
    const btVector3 observer_position(pos.X, pos.Y, pos.Z);
    const Relativity::ObserverVisualState visual_state =
        getCameraVisualState(camera, observer_position);
    if (!visual_state.m_valid)
        return tail;

    tail[2] = visual_state.m_item_active ? 1.0f : 0.0f;
    tail[3] = visual_state.m_doppler_active ?
        visual_state.m_doppler_strength : 0.0f;
    // Only advanced lighting has a pass that shifts the colors of the picture.
    // Without it moving objects are tinted instead.
    if (tail[3] > 1.0005f && !hasDopplerPass())
        tail[3] = 3.0f;
    tail[4] = visual_state.m_gamma;
    tail[5] = visual_state.m_inverse_gamma;
    tail[6] = visual_state.m_beta_vector.x();
    tail[7] = visual_state.m_beta_vector.y();
    tail[8] = visual_state.m_beta_vector.z();
    tail[9] = visual_state.m_c_light;
    tail[10] = visual_state.m_observer_position.x();
    tail[11] = visual_state.m_observer_position.y();
    tail[12] = visual_state.m_observer_position.z();
    // u_relativity_observer_pos.w: repurposed as the "radio-wave scanner"
    // Doppler-exemption flag so the centre of the player's view stays clear
    // while they are burning nitro.
    tail[13] = visual_state.m_scanner_center_active ? 1.0f : 0.0f;
    const Vec3& bubble_center = camera->getKart()->getSmoothedXYZ();
    tail[14] = bubble_center.getX();
    tail[15] = bubble_center.getY();
    tail[16] = bubble_center.getZ();
    tail[17] = Relativity::getWarpBubbleRadius();
    // u_black_holes[4]: world-space position (xyz) + radius (w) per hole.
    // w = 0 means the slot is inactive. Several black holes can be live at
    // the same time; each registers itself in g_black_hole_lenses.
    unsigned bh_slot = 0;
    g_black_hole_slots.fill(NULL);
    for (auto& p : g_black_hole_lenses)
    {
        if (bh_slot >= 4)
            break;
        const BlackHoleLens lens = getSeenLens(p.first, p.second);
        // It is all around a camera that is in it
        const SwallowedAnimation* fall = getInsideView(camera);
        if (fall && fall->isInHoleAt(
            Vec3(p.first->getPosition() + lens.m_offset)))
            continue;
        // The shader applies only the aberration
        core::vector3df hole = p.first->getPosition();
        auto image = g_kart_images.find(p.first);
        if (image != g_kart_images.end())
        {
            if (image->second.m_hidden_bubble)
                continue;
            const btVector3 seen = Relativity::getEmissionPosition(
                image->second.m_centre - observer_position,
                image->second.m_velocity, visual_state.m_c_light) +
                observer_position;
            hole = Vec3(seen).toIrrVector();
        }
        hole += lens.m_offset;
        tail[18 + bh_slot * 4 + 0] = hole.X;
        tail[18 + bh_slot * 4 + 1] = hole.Y;
        tail[18 + bh_slot * 4 + 2] = hole.Z;
        tail[18 + bh_slot * 4 + 3] = lens.m_radius;
        g_black_hole_slots[bh_slot] = p.first;
        bh_slot++;
    }
    // u_wormhole: world-space position (xyz) + world-space radius (w).
    // A non-zero radius implicitly marks the wormhole as active; the
    // tonemap post-process uses this radius to project the mouth
    // silhouette into screen space for proper Interstellar-style lensing.
    // The shader doesn't know about aberration, so it gets the position where
    // the road below the mouth is seen. The radius changes, too: a fast camera
    // sees everything ahead smaller, also the glowing ring around the mouth.
    const btVector3 zero(0.0f, 0.0f, 0.0f);
    const btVector3 real_mouth(sp_wormhole_world_pos.X,
        sp_wormhole_world_pos.Y, sp_wormhole_world_pos.Z);
    const btVector3 mouth =
        Relativity::applyVisualPosition(real_mouth, visual_state, zero);
    float mouth_radius = sp_wormhole_active ? sp_wormhole_radius : 0.0f;
    // Large enough for the shader, which skips a radius below 0.01
    if (mouth_radius > 0.0f)
    {
        mouth_radius = std::max(std::min(mouth_radius, 0.02f),
            getSeenRadius(real_mouth, mouth_radius, visual_state));
    }
    tail[34] = mouth.x();
    tail[35] = mouth.y();
    tail[36] = mouth.z();
    tail[37] = mouth_radius;
    // u_grav_wave: time-dilation expanding ripple, world-space origin (xyz) +
    // speed (w), how old the light is + age (w), and its calm zone. A speed of 0
    // marks it inactive.
    getGravWave(camera, visual_state, &tail[38]);
    return tail;
}   // buildRelativityUBOTail

}   // anonymous namespace

// ----------------------------------------------------------------------------
/** Public wrapper so the GE (Vulkan) renderer can build the same relativity
 *  UBO tail that uploadAll() writes for the SP/OpenGL pipeline. */
std::array<float, 74> getRelativityUBOTail(unsigned player_index)
{
    static_assert(SP_RELATIVITY_UBO_FLOAT_COUNT == 74,
                  "Relativity UBO tail size changed");
    return buildRelativityUBOTail(player_index);
}   // getRelativityUBOTail

// ----------------------------------------------------------------------------
/** Registers or refreshes the screen-space lensing data of one live black hole.
 *  \param node Node of the projectile, see setProjectile. The lens is seen
 *         together with it, and disappears with it.
 *  \param offset Position of the lens relative to the projectile.
 *  \param spin From -1 (to the left, i.e. counterclockwise from above) to 1.
 *  \param disk_phase By how much the disk was turned: the spin times the time.
 *  \param catch_up Upwards, if karts are frozen at its horizon.
 *  \return False if the renderer can't draw it. */
bool setBlackHoleLens(const scene::ISceneNode* node,
                      const irr::core::vector3df& offset, float radius,
                      float spin, float disk_phase, const btVector3* catch_up)
{
    BlackHoleLens lens;
    lens.m_offset = offset;
    lens.m_radius = radius;
    lens.m_spin = spin;
    lens.m_disk_phase = disk_phase;
    lens.m_catch_up = catch_up ? *catch_up : btVector3(0.0f, 0.0f, 0.0f);
    lens.m_time = getDrawnWorldTime();
    std::deque<BlackHoleLens>& lenses = g_black_hole_lenses[node];
    // Also after a rewind
    while (!lenses.empty() && lenses.back().m_time >= lens.m_time)
        lenses.pop_back();
    lenses.push_back(lens);
    while (lens.m_time - lenses.front().m_time > MAX_KART_HISTORY)
        lenses.pop_front();
    return hasDopplerPass();
}   // setBlackHoleLens

// ----------------------------------------------------------------------------
/** Sets the laser beam that ends in a black hole. It has to be drawn after the
 *  lens of the black hole, which would bend it around the horizon.
 *  \param source Node where the beam starts.
 *  \param hole Node of the black hole, or NULL if there is no beam.
 *  \return False if the renderer can't draw it. */
bool setBlackHoleLaser(scene::ISceneNode* source,
                       const scene::ISceneNode* hole, float brightness)
{
    if (!hole || !hasDopplerPass())
    {
        g_black_hole_lasers.erase(source);
        return false;
    }
    BlackHoleLaser laser;
    laser.m_hole = hole;
    laser.m_brightness = brightness;
    g_black_hole_lasers[source] = laser;
    return true;
}   // setBlackHoleLaser

// ----------------------------------------------------------------------------
/** Writes [x, y, z, brightness] of the starts of the beams to the 4 black holes
 *  of getRelativityUBOTail, which has to be called before. They are where the
 *  current camera sees them, without the aberration. */
void getBlackHoleLasers(float* out)
{
    std::fill(out, out + 16, 0.0f);
    for (auto& p : g_black_hole_lasers)
    {
        for (unsigned i = 0; i < g_black_hole_slots.size(); i++)
        {
            if (g_black_hole_slots[i] != p.second.m_hole)
                continue;
            // Hidden nodes aren't updated otherwise
            p.first->updateAbsolutePosition();
            core::vector3df position = p.first->getAbsolutePosition();
            getSeenNodePosition(p.first, &position);
            out[i * 4 + 0] = position.X;
            out[i * 4 + 1] = position.Y;
            out[i * 4 + 2] = position.Z;
            out[i * 4 + 3] = p.second.m_brightness;
        }
    }
}   // getBlackHoleLasers

// ----------------------------------------------------------------------------
/** Writes [spin, phase of the disk, up, up] of the 4 black holes of
 *  getRelativityUBOTail, which has to be called before. If there are karts at the
 *  horizon, the last two are the upwards direction as an octahedral vector, and the
 *  first of them is increased by 2. Otherwise they are 0. */
void getBlackHoleSpins(float* out)
{
    std::fill(out, out + 16, 0.0f);
    for (unsigned i = 0; i < g_black_hole_slots.size(); i++)
    {
        auto it = g_black_hole_lenses.find(g_black_hole_slots[i]);
        if (it == g_black_hole_lenses.end())
            continue;
        const BlackHoleLens lens = getSeenLens(it->first, it->second);
        out[i * 4 + 0] = lens.m_spin;
        out[i * 4 + 1] = lens.m_disk_phase;
        const btVector3& up = lens.m_catch_up;
        if (up.length2() < 0.5f)
            continue;
        const btVector3 n = up /
            (std::fabs(up.x()) + std::fabs(up.y()) + std::fabs(up.z()));
        float x = n.x(), y = n.z();
        if (n.y() < 0.0f)
        {
            x = (1.0f - std::fabs(n.z())) * (n.x() < 0.0f ? -1.0f : 1.0f);
            y = (1.0f - std::fabs(n.x())) * (n.z() < 0.0f ? -1.0f : 1.0f);
        }
        out[i * 4 + 2] = x + 2.0f;
        out[i * 4 + 3] = y;
    }
}   // getBlackHoleSpins

// ----------------------------------------------------------------------------
/** If the renderer can draw what is seen from the inside of a black hole, and the
 *  player wants to see it. */
bool hasBlackHoleInside()
{
    return UserConfigParams::m_black_hole_inside_view &&
        Relativity::isEnabled() && hasDopplerPass();
}   // hasBlackHoleInside

// ----------------------------------------------------------------------------
/** Writes what the current camera sees if its kart is in a black hole, see
 *  SwallowedAnimation::FallView: [direction to the centre of the shadow, its
 *  angle], [strength, swirl, flash, inner distance]. Everything is 0 otherwise. */
void getBlackHoleFall(float* out)
{
    std::copy(g_black_hole_fall.begin(), g_black_hole_fall.end(), out);
}   // getBlackHoleFall

// ----------------------------------------------------------------------------
/** The mouths of the wormholes of the track that this camera sees, see m_mouths in
 *  camera.glsl. */
void setTrackMouths(const float* mouths)
{
    std::copy(mouths, mouths + 12, g_track_mouths.begin());
}   // setTrackMouths

// ----------------------------------------------------------------------------
void getTrackMouths(float* out)
{
    std::copy(g_track_mouths.begin(), g_track_mouths.end(), out);
}   // getTrackMouths

// ----------------------------------------------------------------------------
/** Adds the gravitational wave of time dilation, which is drawn by
 *  displace_color.frag and tonemap.frag.
 *  \param calm_zone Its points and in the fourth value its top speed, see
 *         TimeDilationWaveProjectile::CalmZone. */
void addGravWave(const AbstractKart* owner, const btVector3& origin,
                 const std::array<float, 12>& calm_zone)
{
    GravWave wave;
    wave.m_owner = owner;
    wave.m_origin = origin;
    for (int i = 0; i < 3; i++)
    {
        wave.m_calm.m_points[i].setValue(calm_zone[4 * i],
            calm_zone[4 * i + 1], calm_zone[4 * i + 2]);
    }
    wave.m_calm.m_top_speed = calm_zone[3];
    wave.m_time = stk_config->ticks2Time(World::getWorld()->getTicksSinceStart());
    // Too old, or the same one again after a rewind
    g_grav_waves.erase(std::remove_if(g_grav_waves.begin(), g_grav_waves.end(),
        [&](const GravWave& w)
        {
            return wave.m_time - w.m_time > 60.0 || w.m_time > wave.m_time ||
                (w.m_owner == owner && wave.m_time - w.m_time < 0.1);
        }), g_grav_waves.end());
    g_grav_waves.push_back(wave);
}   // addGravWave

// ----------------------------------------------------------------------------
void setGravWaveExit(const AbstractKart* owner, float time,
                     const TimeDilationWaveProjectile::Exit& exit)
{
    for (GravWave& wave : g_grav_waves)
    {
        if (wave.m_owner == owner && fabs(wave.m_time - time) < 0.1)
            wave.m_exit = exit;
    }
}   // setGravWaveExit

// ----------------------------------------------------------------------------
void setGravWaveDelay(const AbstractKart* owner, float time,
                      const TimeDilationWaveProjectile::Delay& delay)
{
    for (GravWave& wave : g_grav_waves)
    {
        if (wave.m_owner == owner && fabs(wave.m_time - time) < 0.1)
            wave.m_delay = delay;
    }
}   // setGravWaveDelay

// ----------------------------------------------------------------------------
/** Writes how far the front of the wave of getRelativityUBOTail, which has to be
 *  called before, is behind an undisturbed one: SECTORS * STEPS distances. */
void getGravWaveDelay(float* out)
{
    typedef TimeDilationWaveProjectile::Delay Delay;
    const int count = Delay::SECTORS * Delay::STEPS;
    std::fill(out, out + count, 0.0f);
    if (g_drawn_grav_wave < 0 || g_drawn_grav_wave >= (int)g_grav_waves.size())
        return;
    const Delay& delay = g_grav_waves[g_drawn_grav_wave].m_delay;
    for (int i = 0; delay.m_active && i < count; i++)
    {
        out[i] = delay.m_times[i / Delay::STEPS][i % Delay::STEPS] *
                 TimeDilationWave::getSpeed();
    }
}   // getGravWaveDelay

// ----------------------------------------------------------------------------
void clearGravWaves()
{
    g_grav_waves.clear();
}   // clearGravWaves

// ----------------------------------------------------------------------------
/** Has to be called in each frame for a projectile, so that it is drawn where
 *  its light was emitted. */
void setProjectile(scene::ISceneNode* node, const AbstractKart* owner,
                   const core::vector3df& velocity)
{
    auto it = g_projectiles.find(node);
    if (it == g_projectiles.end())
    {
        Projectile projectile;
        projectile.m_launch_time = getDrawnWorldTime();
        projectile.m_owns_node = false;
        projectile.m_was_seen = false;
        it = g_projectiles.emplace(node, std::move(projectile)).first;
        g_kart_histories.erase(node);
    }
    it->second.m_owner = owner;
    it->second.m_velocity = velocity;
    it->second.m_end_time = -1.0;
    it->second.m_gone = false;
}   // setProjectile

// ----------------------------------------------------------------------------
/** A projectile hit something or was removed. Its last light can still be on
 *  its way to the cameras.
 *  \param keep_node If the node is needed by the caller. Otherwise it is
 *         removed when it is not seen any more.
 *  \return False if the projectile is not known, or there are no relativistic
 *          effects. Then the node is not removed. */
bool endProjectile(scene::ISceneNode* node, bool keep_node)
{
    auto it = g_projectiles.find(node);
    if (it == g_projectiles.end())
        return false;
    if (!keep_node && g_kart_contraction_c_light <= 0.0f)
    {
        forgetProjectile(node);
        return false;
    }
    if (it->second.m_end_time < 0.0)
        it->second.m_end_time = getDrawnWorldTime();
    it->second.m_owns_node = !keep_node;
    return true;
}   // endProjectile

// ----------------------------------------------------------------------------
/** Removes a projectile at once. The node is not removed. */
void forgetProjectile(scene::ISceneNode* node)
{
    removeProjectile(node, false/*remove_node*/);
}   // forgetProjectile

// ----------------------------------------------------------------------------
/** Lets a projectile leave particles behind where it is seen. */
void addProjectileTrail(scene::ISceneNode* node, const std::string& particles)
{
    auto it = g_projectiles.find(node);
    if (it != g_projectiles.end())
        it->second.m_trail_files.push_back(particles);
}   // addProjectileTrail

// ----------------------------------------------------------------------------
/** Has to be called once per frame. */
void updateProjectiles(float dt)
{
    removeOldProjectiles(getDrawnWorldTime());
    for (auto& p : g_projectiles)
    {
        core::vector3df position;
        if (p.second.m_trail_files.empty() ||
            !getSeenProjectile(p.first, &position))
            continue;
        if (p.second.m_trail.empty())
        {
            for (const std::string& file : p.second.m_trail_files)
            {
                ParticleKind* kind =
                    ParticleKindManager::get()->getParticles(file);
                if (kind)
                {
                    p.second.m_trail.emplace_back(
                        new ParticleEmitter(kind, Vec3(position)));
                }
            }
        }
        for (auto& emitter : p.second.m_trail)
        {
            emitter->setPosition(Vec3(position));
            setNodeRelativityVelocity(emitter->getNode(),
                                      core::vector3df(0.0f, 0.0f, 0.0f));
            emitter->update(dt);
        }
    }
}   // updateProjectiles

// ----------------------------------------------------------------------------
/** At the end of a race. */
void clearProjectiles()
{
    while (!g_projectiles.empty())
    {
        removeProjectile(g_projectiles.begin()->first,
                         g_projectiles.begin()->second.m_owns_node);
    }
    g_black_hole_lenses.clear();
    g_projectile_seen_times.clear();
    // Otherwise they appear again when a restarted race reaches their time
    clearGravWaves();
    g_black_hole_fall_end.fill(0.0);
    g_frozen_karts.clear();
}   // clearProjectiles

// ----------------------------------------------------------------------------
/** Finds where a projectile was seen in the last frame.
 *  \return False if it isn't seen yet, or any more. */
bool getSeenProjectile(const scene::ISceneNode* node, core::vector3df* position)
{
    auto it = g_projectiles.find(const_cast<scene::ISceneNode*>(node));
    if (it == g_projectiles.end())
        return false;
    if (g_kart_contraction_c_light <= 0.0f)
    {
        *position = node->getPosition();
        return it->second.m_end_time < 0.0;
    }
    auto seen = g_seen_karts.find(node);
    if (seen == g_seen_karts.end())
        return false;
    *position = seen->second.m_position;
    return true;
}   // getSeenProjectile

// ----------------------------------------------------------------------------
/** Returns if any camera sees an event, i.e. if its light arrived.
 *  \param position Where it happened.
 *  \param time World time at which it happened.
 *  \param owner The kart that caused it, or NULL. */
bool isEventSeen(const btVector3& position, double time,
                 const AbstractKart* owner)
{
    if (!Relativity::isEnabled() || Camera::getNumCameras() == 0)
        return true;
    for (unsigned int i = 0; i < Camera::getNumCameras(); i++)
    {
        Camera* camera = Camera::getCamera(i);
        const btVector3 eye = Vec3(camera->getCameraSceneNode()->getPosition());
        const Relativity::ObserverVisualState state =
            getCameraVisualState(camera, eye);
        if (!state.m_valid || !state.m_item_active || state.m_c_light <= 0.0f)
            return true;
        const LightPath& light = getLightPath();
        const double now =
            getDrawnWorldTime() + getOwnDelay(camera, owner, eye);
        if (isAtOwnKart(camera, position) ||
            light.getDistance(now) - light.getDistance(time) >=
            getLightDistance(position, eye, now))
            return true;
    }
    return false;
}   // isEventSeen

// ----------------------------------------------------------------------------
/** Finds a camera that shows a kart as its driver sees it.
 *  \param state What it sees, if there is one.
 *  \return False if there is none, or no relativistic effects. */
bool getOwnView(const AbstractKart* kart,
                Relativity::ObserverVisualState* state)
{
    if (!Relativity::isEnabled() || PhotoFinish::isPlaying())
        return false;
    for (unsigned int i = 0; i < Camera::getNumCameras(); i++)
    {
        Camera* camera = Camera::getCamera(i);
        if (camera->getKart() != kart || camera->isStanding() ||
            camera->getType() == Camera::CM_TYPE_END)
            continue;
        *state = getCameraVisualState(camera,
            Vec3(camera->getCameraSceneNode()->getPosition()));
        return state->m_valid && state->m_item_active &&
            state->m_c_light > 0.0f;
    }
    return false;
}   // getOwnView

// ----------------------------------------------------------------------------
/** The world time at which the karts are drawn. */
double getDrawnWorldTime()
{
    if (PhotoFinish::isPlaying())
        return PhotoFinish::getDrawnTime();
    return stk_config->ticks2Time(World::getWorld()->getTicksSinceStart()) +
        (double)SmoothNetworkBody::getExtrapolationTime();
}   // getDrawnWorldTime

// ----------------------------------------------------------------------------
/** Forgets where the karts were, before the time jumps. */
void clearKartHistories()
{
    g_kart_histories.clear();
    g_light_path = LightPath();
    g_throats.clear();
}   // clearKartHistories

// ----------------------------------------------------------------------------
/** A kart was moved to a place that looks the same, see WormholePassage. Its light
 *  comes from there as if it had always been there.
 *  \param before Where it was. */
void shiftKartHistory(const scene::ISceneNode* root, const btVector3& before,
                      const btVector3& shift)
{
    const float MAX_JUMP = 30.0f;
    auto it = g_kart_histories.find(root);
    // After a rewind this can already be done
    if (it != g_kart_histories.end() && !it->second.empty() &&
        it->second.back().m_position.distance(before) < MAX_JUMP)
    {
        for (KartSample& sample : it->second)
            sample.m_position += shift;
    }
    for (auto& state : g_relativity_motion_states)
    {
        const core::vector3df& p = state.second.m_last_position;
        if (btVector3(p.X, p.Y, p.Z).distance(before) < 5.0f)
            state.second.m_last_position +=
                core::vector3df(shift.x(), shift.y(), shift.z());
    }
}   // shiftKartHistory

// ----------------------------------------------------------------------------
/** Adds where a kart was in the past, so that its light can arrive now. Has to be
 *  called in the order of time. */
void addKartHistory(const scene::ISceneNode* root, double time,
                    const btVector3& position, const btQuaternion& rotation,
                    const btVector3& velocity, float gamma, bool shielded)
{
    KartSample sample;
    sample.m_time     = time;
    sample.m_position = position;
    sample.m_rotation = rotation;
    sample.m_velocity = velocity;
    sample.m_gamma    = gamma;
    sample.m_shielded = shielded;
    g_kart_histories[root].push_back(sample);
}   // addKartHistory

// ----------------------------------------------------------------------------
/** The shader draws karts where they were when the light that is seen now was
 *  emitted. Things without a mesh that belong to a kart (e.g. the particles of
 *  its nitro) don't have a velocity in the shader, so without this they would
 *  be ahead of the kart.
 *  \param node Scene node of a kart, or of something attached to it.
 *  \param transform Absolute transformation of something that belongs to the
 *         kart, changed to where the current camera sees it.
 *  \param delay If not NULL, for how long the light was on its way.
 *  \return False if node is not part of a kart, or if there are no
 *          relativistic effects. Then nothing is changed. */
bool moveToSeenKart(const scene::ISceneNode* node, core::matrix4* transform,
                    double* delay)
{
    if (g_kart_contraction_c_light <= 0.0f)
        return false;
    const scene::ISceneNode* root = node;
    while (root && g_kart_images.find(root) == g_kart_images.end())
        root = root->getParent();
    if (!moveKartPartToImage(root, transform))
        return false;
    // The same as in the shader for a vertex at this position
    core::matrix4& m = *transform;
    const btVector3 seen = Relativity::getEmissionPosition(
        btVector3(m[12], m[13], m[14]) - g_kart_image_eye,
        g_kart_images[root].m_velocity, g_kart_contraction_c_light);
    m[12] = seen.x() + g_kart_image_eye.x();
    m[13] = seen.y() + g_kart_image_eye.y();
    m[14] = seen.z() + g_kart_image_eye.z();
    if (delay)
        *delay = g_kart_images[root].m_delay;
    return true;
}   // moveToSeenKart

// ----------------------------------------------------------------------------
/** The same for a node without its own size or direction (billboards and
 *  lights). Registered as GE::setNodeSeenPositionFunction. */
bool getSeenNodePosition(const scene::ISceneNode* node,
                         core::vector3df* position)
{
    core::matrix4 transform = node->getAbsoluteTransformation();
    if (!moveToSeenKart(node, &transform, NULL))
        return false;
    *position = transform.getTranslation();
    return true;
}   // getSeenNodePosition

// ----------------------------------------------------------------------------
/** Returns where a kart was seen in the last frame, for things in the world
 *  that depend on it (e.g. skid marks). In split screen this is for the camera
 *  that sees the latest state.
 *  \param root Scene node of the kart.
 *  \param position Changed to the seen position, if not NULL.
 *  \return For how long (in seconds) the light was on its way. */
double getSeenKart(const scene::ISceneNode* root, core::vector3df* position)
{
    auto it = g_seen_karts.find(root);
    if (it == g_seen_karts.end())
        return 0.0;
    if (position)
        *position = it->second.m_position;
    return it->second.m_delay;
}   // getSeenKart

// ----------------------------------------------------------------------------
/** Returns how often the current camera sees a kart at the same time. */
unsigned int getNumKartImages(const scene::ISceneNode* root)
{
    auto it = g_extra_kart_images.find(root);
    return it == g_extra_kart_images.end() ?
        1 : 1 + (unsigned int)it->second.size();
}   // getNumKartImages

// ----------------------------------------------------------------------------
/** Returns in which direction the driver sees a point of the own kart when
 *  looking back, see updateRelativityKartVelocities.
 *  \param kart The kart of the camera.
 *  \param eye Position of the camera.
 *  \param offset The point, relative to the kart.
 *  \param position Set to a position in that direction.
 *  \return False if the kart is seen where it is. */
bool getOwnKartSeenFrom(const AbstractKart* kart, const btVector3& eye,
                        const btVector3& offset, btVector3* position)
{
    const Relativity::ObserverVisualState state =
        Relativity::buildObserverVisualState(kart, eye);
    auto it = g_kart_histories.find(kart->getNode());
    if (!state.m_valid || !state.m_item_active || !World::getWorld() ||
        it == g_kart_histories.end())
        return false;
    KartSample seen;
    if (!getOwnSeenSample(it->second, eye, getDrawnWorldTime(), &seen))
        return false;
    *position = Relativity::applyVisualPosition(
        seen.m_position + quatRotate(seen.m_rotation, offset), state,
        btVector3(0.0f, 0.0f, 0.0f));
    return true;
}   // getOwnKartSeenFrom

// ----------------------------------------------------------------------------
/** Returns all images of karts that are faster than light, as the first camera
 *  saw them in the last frame. */
const std::vector<FastKart>& getFastKarts()
{
    return g_fast_karts;
}   // getFastKarts

// ----------------------------------------------------------------------------
/** If a kart got out of a black hole between two times. */
static bool isFreedBetween(const scene::ISceneNode* root, double first,
                           double last)
{
    const double TICK = 0.01;
    auto it = g_frozen_karts.find(root);
    if (it == g_frozen_karts.end())
        return false;
    for (const SwallowedAnimation::FrozenKart& frozen : it->second)
    {
        if (frozen.m_end_time >= first - TICK && frozen.m_end_time <= last + TICK)
            return true;
    }
    return false;
}   // isFreedBetween

// ----------------------------------------------------------------------------
/** Where a kart was after it got out of a black hole.
 *  \param first When it got out.
 *  \param motion Its velocity then is copied to this. */
static core::matrix4 getFreedPose(const scene::ISceneNode* root, double first,
                                  double time, KartSample* motion)
{
    core::matrix4 m = root->getRelativeTransformation();
    const std::deque<KartSample>& history = g_kart_histories[root];
    const KartSample* after = NULL;
    const KartSample* before = NULL;
    for (auto it = history.rbegin(); it != history.rend(); it++)
    {
        if (it->m_time < first)
            break;
        before = &*it;
        if (it->m_time <= time)
            break;
        after = before;
    }
    if (!before)
        return m;
    motion->m_velocity = before->m_velocity;
    motion->m_gamma    = before->m_gamma;
    btVector3 position = before->m_position;
    btQuaternion rotation = before->m_rotation;
    if (after && after != before)
    {
        const float part = (float)((time - before->m_time) /
            std::max(1.0e-6, after->m_time - before->m_time));
        position = position.lerp(after->m_position, part);
        rotation = rotation.slerp(after->m_rotation, part);
    }
    const core::vector3df scale = m.getScale();
    const btMatrix3x3 axes(rotation);
    for (int i = 0; i < 3; i++)
    {
        m[i]      = axes[i][0] * scale.X;
        m[4 + i]  = axes[i][1] * scale.Y;
        m[8 + i]  = axes[i][2] * scale.Z;
        m[12 + i] = position[i];
    }
    return m;
}   // getFreedPose

// ----------------------------------------------------------------------------
/** Moves the images of all karts that are in a black hole. Everybody outside sees
 *  them at its horizon, and who is in it sees them falling, too. */
static void updateSwallowedKartImages(Camera* camera,
                                      const btVector3& eye, double now)
{
    if (PhotoFinish::isPlaying())
        return;
    // Light that was emitted longer ago isn't shown any more
    const double MAX_AGE = 10.0;
    // Until a freed kart is seen like all others again
    const double FREED_TIME = 0.5;
    const World* world = World::getWorld();
    const SwallowedAnimation* observer = getInsideView(camera);
    typedef SwallowedAnimation::FrozenKart FrozenKart;
    for (unsigned i = 0; i < world->getNumKarts(); i++)
    {
        const AbstractKart* kart = world->getKart(i);
        const SwallowedAnimation* swallowed = SwallowedAnimation::get(kart);
        const scene::ISceneNode* root = kart->getNode();
        if (!root)
            continue;
        std::vector<FrozenKart>& falls = g_frozen_karts[root];
        // Some can also be from a time that was undone by a rewind
        falls.erase(std::remove_if(falls.begin(), falls.end(),
            [now, MAX_AGE](const FrozenKart& fall)
            {
                return now > fall.m_end_time + MAX_AGE ||
                       now < fall.m_end_time - 0.1;
            }), falls.end());
        if (!swallowed)
            continue;
        const FrozenKart fall = swallowed->getFrozenKart();
        // Once per camera and picture
        if (!falls.empty() && falls.back().m_start_time == fall.m_start_time)
            falls.pop_back();
        falls.push_back(fall);
    }

    // The last fall of the driver
    const AbstractKart* own_kart =
        camera && camera->getType() != Camera::CM_TYPE_END ? camera->getKart() :
                                                             NULL;
    const FrozenKart* own_fall = NULL;
    if (own_kart && !g_frozen_karts[own_kart->getNode()].empty())
        own_fall = &g_frozen_karts[own_kart->getNode()].back();

    for (unsigned i = 0; i < world->getNumKarts(); i++)
    {
        const AbstractKart* kart = world->getKart(i);
        const SwallowedAnimation* swallowed = SwallowedAnimation::get(kart);
        const scene::ISceneNode* root = kart->getNode();
        auto it = g_kart_images.find(root);
        if (!root || it == g_kart_images.end())
            continue;
        core::matrix4 seen;
        float colour = 1.0f;
        double delay = 0.0;
        // It doesn't move at the horizon
        KartSample motion;
        motion.m_velocity = btVector3(0.0f, 0.0f, 0.0f);
        motion.m_gamma    = 1.0f;
        bool is_outside = false;
        if (observer && swallowed && observer->isTogetherWith(swallowed))
            swallowed->getInsideImage(observer, &seen, &colour);
        else
        {
            bool is_found = false;
            for (const FrozenKart& fall : g_frozen_karts[root])
            {
                // Whatever happens to the kart of the camera is seen at once
                delay = kart == own_kart ? 0.0 :
                    getLightDelay(fall.m_centre, eye, now);
                const double arrived = now - delay;
                double earlier = 0.0;
                // A driver who was in the same black hole has seen them there
                // until now
                if (own_fall && kart != own_kart && now >= fall.m_end_time &&
                    std::fabs(own_fall->m_end_time - fall.m_end_time) < 0.02 &&
                    own_fall->m_centre.distance2(fall.m_centre) < 1.0f)
                    earlier = delay;
                // Like the black hole, see updateProjectileImage. At the start this
                // changes smoothly from the usual image of the kart.
                else if (kart != own_kart && arrived > fall.m_start_time)
                {
                    earlier = getOwnDelay(camera, fall.m_owner, eye) *
                        std::min(1.0, (arrived - fall.m_start_time) / 0.15);
                }
                if (fall.getImage(eye, arrived + earlier, &seen, &colour))
                {
                    delay -= earlier;
                    is_found = true;
                }
                else if (kart != own_kart && !swallowed &&
                    arrived + earlier >= fall.m_end_time &&
                    arrived < fall.m_end_time + FREED_TIME)
                {
                    // And back to its usual image after the release
                    const double since = arrived + earlier - fall.m_end_time;
                    earlier *= 1.0 - std::min(1.0,
                                              since / (earlier + FREED_TIME));
                    delay -= earlier;
                    seen = getFreedPose(root, fall.m_end_time, std::max(
                        (double)fall.m_end_time, now - delay), &motion);
                    is_found = true;
                }
                if (is_found)
                    break;
            }
            if (!is_found)
                continue;
            is_outside = kart != own_kart;
        }
        core::matrix4 inverse;
        if (!root->getRelativeTransformation().getInverse(inverse))
            continue;
        KartImage image;
        image.m_change = seen * inverse;
        image.m_centre = Vec3(seen.getTranslation());
        image.m_velocity = btVector3(0.0f, 0.0f, 0.0f);
        // Also if the colors of light are turned off, see getKartDopplerTint
        image.m_doppler = colour;
        // The observer moves, too. This is 0 if they are turned off.
        motion.m_position = image.m_centre;
        const float doppler = is_outside ? getKartDoppler(motion,
            g_doppler_observer, eye, g_kart_contraction_c_light) : 0.0f;
        if (doppler > 0.0f)
            image.m_doppler *= doppler;
        image.m_delay = delay;
        image.m_hidden_bubble = NULL;
        it->second = image;
        g_extra_kart_images.erase(root);
        g_kart_root_velocities[root] = core::vector3df(0.0f, 0.0f, 0.0f);
        SeenKart& seen_kart = g_seen_karts[root];
        seen_kart.m_position = seen.getTranslation();
        seen_kart.m_delay = delay;
    }
}   // updateSwallowedKartImages

// ----------------------------------------------------------------------------
/** Finds out what getBlackHoleFall returns for a camera. */
static void updateBlackHoleFall(unsigned player_index, Camera* camera,
                                double now)
{
    // The flash of the evaporation fades after the karts are free
    const double FADE_TIME = 0.5 / SwallowedAnimation::getTimeScale();
    g_black_hole_fall.fill(0.0f);
    if (player_index >= g_black_hole_fall_end.size())
        return;
    double& end = g_black_hole_fall_end[player_index];
    const float brightness = UserConfigParams::m_reduce_flashing ? 0.4f : 1.0f;
    const SwallowedAnimation* fall = getInsideView(camera);
    if (!fall)
    {
        const double age = now - end;
        if (end > 0.0 && age >= 0.0 && age < FADE_TIME &&
            !PhotoFinish::isPlaying())
        {
            const float left = (float)(1.0 - age / FADE_TIME);
            g_black_hole_fall[6] = brightness * left * left;
        }
        return;
    }
    const SwallowedAnimation::FallView view = fall->getFallView();
    g_black_hole_fall[0] = view.m_direction.x();
    g_black_hole_fall[1] = view.m_direction.y();
    g_black_hole_fall[2] = view.m_direction.z();
    g_black_hole_fall[3] = view.m_angle;
    g_black_hole_fall[4] = view.m_strength;
    g_black_hole_fall[5] = view.m_swirl;
    g_black_hole_fall[6] = brightness * view.m_flash;
    g_black_hole_fall[7] = view.m_inner_distance;
    end = view.m_flash > 0.0f ? now : 0.0;
}   // updateBlackHoleFall

// ----------------------------------------------------------------------------
/** Refreshes the per-camera kart root -> visual velocity cache. Called from
 *  prepareDrawCalls() for the SP pipeline and from FixedPipelineRenderer for
 *  the GE Vulkan pipeline (which does not run prepareDrawCalls). */
void updateRelativityKartVelocities(unsigned player_index)
{
    g_kart_root_velocities.clear();
    g_kart_images.clear();
    g_kart_wheels.clear();
    g_extra_kart_images.clear();
    g_warp_bubble_lenses.clear();
    g_black_hole_fall.fill(0.0f);
    if (player_index == 0)
    {
        g_seen_karts.clear();
        g_fast_karts.clear();
    }
    g_kart_contraction_c_light = 0.0f;
    g_shows_object_doppler = false;
    World* world = World::getWorld();
    if (!world)
        return;
    if (!Relativity::isEnabled())
        return;
    Camera* camera = player_index < Camera::getNumCameras()
                   ? Camera::getCamera(player_index) : NULL;
    btVector3 eye(0.0f, 0.0f, 0.0f);
    Relativity::ObserverVisualState state;
    if (camera && camera->getKart())
    {
        // The same state as in the uniform buffer
        const core::vector3df& pos =
            camera->getCameraSceneNode()->getPosition();
        eye = btVector3(pos.X, pos.Y, pos.Z);
        state = getCameraVisualState(camera, eye);
        if (state.m_valid && state.m_item_active)
            g_kart_contraction_c_light = state.m_c_light;
        g_kart_image_eye = eye;
        g_doppler_observer = state;
        g_shows_object_doppler = state.m_valid && state.m_doppler_active &&
            state.m_doppler_strength > 1.0005f;
    }
    const double now = getDrawnWorldTime();
    if (g_kart_contraction_c_light > 0.0f)
    {
        g_light_path.add(now, getLightSpeed());
        updateThroats(now);
        removeOldGravWaves(now);
    }

    // Every kart renders with its true coordinate velocity. Contact is a
    // spacetime event, so a wheel touching the road in world space also
    // touches it in the retarded-position image; rendering karts with v=0
    // (as this used to do for non-observer karts) instead displaces them
    // relative to the road by ~v*d/c.
    const unsigned num_karts = world->getNumKarts();
    for (unsigned i = 0; i < num_karts; i++)
    {
        AbstractKart* abstract_kart = world->getKart(i);
        if (!abstract_kart)
            continue;
        scene::ISceneNode* root = abstract_kart->getNode();
        if (!root)
            continue;
        core::vector3df visual_velocity(0.0f, 0.0f, 0.0f);
        Kart* kart = dynamic_cast<Kart*>(abstract_kart);
        if (kart)
        {
            const btVector3& v =
                kart->getRelativisticState().m_coordinate_velocity;
            visual_velocity = core::vector3df(
                (float)v.x(), (float)v.y(), (float)v.z());
            if (!isFiniteVector(visual_velocity))
                visual_velocity = core::vector3df(0.0f, 0.0f, 0.0f);
            if (PhotoFinish::isPlaying())
            {
                btVector3 shown(0.0f, 0.0f, 0.0f);
                float gamma;
                bool shielded;
                PhotoFinish::getKartMotion(kart, &shown, &gamma, &shielded);
                visual_velocity = core::vector3df(shown.x(), shown.y(),
                                                  shown.z());
            }
        }
        if (g_kart_contraction_c_light > 0.0f)
        {
            // The absolute transformation is only updated when drawing
            const core::matrix4 m = root->getRelativeTransformation();
            const core::vector3df s = m.getScale();
            const btVector3 position(m[12], m[13], m[14]);
            if (s.X > 0.0f && s.Y > 0.0f && s.Z > 0.0f &&
                isFiniteVector(m.getTranslation()))
            {
                KartSample sample;
                sample.m_time = now;
                sample.m_position = position;
                sample.m_velocity = btVector3(visual_velocity.X,
                    visual_velocity.Y, visual_velocity.Z);
                sample.m_gamma = kart ?
                    (float)kart->getRelativisticState().m_gamma : 1.0f;
                sample.m_shielded = kart && kart->isShielded();
                if (kart && PhotoFinish::isPlaying())
                {
                    PhotoFinish::getKartMotion(kart, &sample.m_velocity,
                        &sample.m_gamma, &sample.m_shielded);
                }
                btMatrix3x3(m[0] / s.X, m[4] / s.Y, m[8] / s.Z,
                            m[1] / s.X, m[5] / s.Y, m[9] / s.Z,
                            m[2] / s.X, m[6] / s.Y, m[10] / s.Z)
                    .getRotation(sample.m_rotation);
                std::deque<KartSample>& history = g_kart_histories[root];
                // The image at the horizon of a black hole hides the jump back to
                // the road
                const bool is_freed = !history.empty() &&
                    isFreedBetween(root, history.back().m_time, now);
                addKartSample(history, sample, is_freed);
                // The chase camera moves with its kart, so it sees the kart at
                // rest. Its light is only a moment old, and using the current
                // position avoids that the kart moves relative to the camera.
                const bool chased = !PhotoFinish::isPlaying() &&
                    camera->getKart() == kart &&
                    camera->getType() != Camera::CM_TYPE_END;
                std::vector<KartSample> seen_samples(1, sample);
                bool is_hidden = false;
                if (!chased)
                {
                    // At the start of a race its light is not known yet. But
                    // while a jump through a wormhole isn't seen it is nowhere.
                    bool all_passed, is_older;
                    is_hidden = !findImages(history, eye, now, &seen_samples,
                                            &all_passed, &is_older) &&
                                !is_older;
                }
                else if (camera->getMode() == Camera::CM_REVERSE)
                {
                    // But looking back, the light has to catch up with the
                    // camera. The kart is seen where it was up to a second
                    // ago, which on a winding or hilly road is not on the
                    // straight line that the shader follows.
                    getOwnSeenSample(history, eye, now, &seen_samples[0]);
                }
                KartImage image = updateKartImage(sample,
                    seen_samples[0], eye, g_kart_contraction_c_light);
                // The camera moves with it
                image.m_doppler = g_shows_object_doppler ? 1.0f : 0.0f;
                // The bubble can't be seen before its light arrives
                const scene::ISceneNode* bubble = !chased && sample.m_shielded ?
                    kart->getAttachment()->getNode() : NULL;
                if (!chased)
                {
                    image.m_doppler = getKartDoppler(seen_samples[0], state,
                        eye, g_kart_contraction_c_light);
                    if (!seen_samples[0].m_shielded)
                        image.m_hidden_bubble = bubble;
                    if (is_hidden)
                        image.m_hidden_bubble = root;
                }
                g_kart_images[root] = image;
                for (size_t j = 0; kart && player_index == 0 &&
                     j < seen_samples.size(); j++)
                {
                    const KartSample& s = seen_samples[j];
                    const float beta = s.m_velocity.length() / (s.m_is_seen ?
                        s.m_c_light : g_kart_contraction_c_light);
                    if (beta > 1.0f)
                    {
                        g_fast_karts.push_back({ kart, s.m_position,
                            s.m_velocity, beta, chased });
                    }
                }
                addKartWheels(abstract_kart, m, sample.m_velocity);
                for (size_t j = 1; j < seen_samples.size(); j++)
                {
                    KartImage extra = updateKartImage(sample,
                        seen_samples[j], eye, g_kart_contraction_c_light);
                    extra.m_doppler = getKartDoppler(seen_samples[j], state,
                        eye, g_kart_contraction_c_light);
                    if (!seen_samples[j].m_shielded)
                        extra.m_hidden_bubble = bubble;
                    g_extra_kart_images[root].push_back(extra);
                }
                // Not the own bubble, it would distort the view all the time.
                // The size is the same as in Attachment::updateGraphics.
                for (size_t j = 0; !chased && kart && kart->isShielded() &&
                     j < seen_samples.size(); j++)
                {
                    if (!seen_samples[j].m_shielded)
                        continue;
                    g_warp_bubble_lenses.push_back(std::make_pair(
                        Relativity::applyVisualPosition(
                        seen_samples[j].m_position, state,
                        btVector3(0.0f, 0.0f, 0.0f)),
                        getSeenRadius(seen_samples[j].m_position,
                            std::max(1.0f, kart->getHighestPoint() * 1.1f),
                            state)));
                }

                core::matrix4 seen_transform = m;
                SeenKart seen;
                moveToSeenKart(root, &seen_transform, &seen.m_delay);
                seen.m_position = seen_transform.getTranslation();
                auto it = g_seen_karts.find(root);
                if (it == g_seen_karts.end() ||
                    seen.m_delay < it->second.m_delay)
                    g_seen_karts[root] = seen;
                visual_velocity = core::vector3df(image.m_velocity.x(),
                    image.m_velocity.y(), image.m_velocity.z());
            }
        }
        g_kart_root_velocities[root] = visual_velocity;
    }

    if (g_kart_contraction_c_light > 0.0f)
    {
        for (auto& p : g_projectiles)
            updateProjectileImage(p.first, &p.second, camera, state, eye, now);
        updateSwallowedKartImages(camera, eye, now);
        updateBlackHoleFall(player_index, camera, now);
    }
}   // updateRelativityKartVelocities

// ----------------------------------------------------------------------------
/** Fills out[0..2] with the world-space velocity to use for relativistic
 *  warping of the given scene node, and out[3] with the "disable relativity
 *  visuals" flag (1.0 = do not warp, used for materials flagged
 *  no-relativity-warp, e.g. huge water sheets; -1.0 = part of a kart, which
 *  has to be contracted). In that case transform, the absolute transformation
 *  of the node, is changed to where the shader needs it.
 *  image is 0, or the number of an additional image of a kart.
 *  Registered as GE::setNodeVelocityFunction so the Vulkan draw call fills
 *  the same per-object data the SP instance buffer carries under OpenGL. */
void fillNodeRelativityVelocity(const irr::scene::ISceneNode* node,
                                const irr::video::SMaterial* irr_material,
                                float* out, core::matrix4* transform,
                                int image)
{
    out[0] = out[1] = out[2] = out[3] = out[4] = 0.0f;
    if (!Relativity::isEnabled() || !node)
        return;
    core::vector3df velocity;
    // Prefer a true physical velocity (kart coordinate velocity, then explicit
    // flyable/prop override); only fall back to the graphics-delta estimator
    // for nodes that have neither.
    const scene::ISceneNode* kart_root = NULL;
    if (!findKartVelocityForNode(node, velocity, &kart_root) &&
        !findNodeOverrideVelocity(node, velocity))
    {
        const core::matrix4& model_matrix =
            node->getAbsoluteTransformation();
        const core::vector3df position(model_matrix[12], model_matrix[13],
                                       model_matrix[14]);
        velocity = estimateNodeVelocity(node, position);
    }
    const core::vector3df own_velocity = velocity;
    if (image > 0)
    {
        const btVector3& v =
            g_extra_kart_images.at(kart_root).at(image - 1).m_velocity;
        velocity = core::vector3df(v.x(), v.y(), v.z());
    }
    out[0] = velocity.X;
    out[1] = velocity.Y;
    out[2] = velocity.Z;
    out[4] = getKartWheelRadius(node);
    bool disable_relativity_visual =
        shouldDisableRelativityVisualsForNode(node);
    // Same per-mesh-buffer exemption the SP/OpenGL instance buffer applies
    // via Material::isNoRelativityWarp (see uploadAll).
    if (!disable_relativity_visual && irr_material)
        disable_relativity_visual = materialHasNoRelativityWarp(irr_material);
    if (disable_relativity_visual)
        out[3] = 1.0f;
    else
        out[3] = moveKartPartToImage(kart_root, transform, image) ?
            getKartRelativityFlag(kart_root, image) : getDopplerFlag(node,
            node->getAbsoluteTransformation(), own_velocity);

    if (transform)
        hideUnseenPart(node, kart_root, transform, image);
}   // fillNodeRelativityVelocity

// ----------------------------------------------------------------------------
/** Returns how many additional images of a node the current camera sees,
 *  because it belongs to a kart that is faster than light.
 *  Registered as GE::setNodeExtraImagesFunction. */
int getExtraNodeImages(const irr::scene::ISceneNode* node)
{
    if (g_extra_kart_images.empty())
        return 0;
    for (; node; node = node->getParent())
    {
        auto it = g_extra_kart_images.find(node);
        if (it != g_extra_kart_images.end())
            return (int)it->second.size();
    }
    return 0;
}   // getExtraNodeImages

// ----------------------------------------------------------------------------
/** Writes [x, y, z, radius] of the nearest images of warp bubbles to out, as
 *  they are seen by the current camera. Unused entries have a radius of 0. */
void getWarpBubbleLenses(float* out, unsigned max_lenses)
{
    std::fill(out, out + max_lenses * 4, 0.0f);
    std::sort(g_warp_bubble_lenses.begin(), g_warp_bubble_lenses.end(),
        [](const std::pair<btVector3, float>& a,
           const std::pair<btVector3, float>& b)
        {
            return a.first.distance2(g_kart_image_eye) <
                b.first.distance2(g_kart_image_eye);
        });
    for (unsigned i = 0; i < max_lenses && i < g_warp_bubble_lenses.size(); i++)
    {
        out[i * 4 + 0] = g_warp_bubble_lenses[i].first.x();
        out[i * 4 + 1] = g_warp_bubble_lenses[i].first.y();
        out[i * 4 + 2] = g_warp_bubble_lenses[i].first.z();
        out[i * 4 + 3] = g_warp_bubble_lenses[i].second;
    }
}   // getWarpBubbleLenses

// ----------------------------------------------------------------------------
/** How a headlight looks from the current camera. In the frame of its kart the
 *  beam always has the same shape, so its driver doesn't see it get narrower.
 *  But the road approaches the lamp, so it receives more light. Everybody else
 *  sees a narrower and brighter beam if the kart moves forward relative to them.
 *  Registered as GE::setNodeLightBeamFunction. */
void getHeadlightBeam(const irr::scene::ISceneNode* node, float* cone_scale,
                      float* brightness)
{
    *cone_scale = *brightness = 1.0f;
    if (g_kart_contraction_c_light <= 0.0f || !World::getWorld())
        return;
    const Camera* camera = Camera::getActiveCamera();
    const AbstractKart* observer = camera ? camera->getKart() : NULL;
    const AbstractKart* source = NULL;
    for (; node && !source; node = node->getParent())
    {
        if (g_kart_images.find(node) == g_kart_images.end())
            continue;
        for (unsigned i = 0; i < World::getWorld()->getNumKarts(); i++)
        {
            if (World::getWorld()->getKart(i)->getNode() == node)
                source = World::getWorld()->getKart(i);
        }
    }
    if (!source || !observer)
        return;
    // Speeds along the direction of the lamp as rapidities, which can be
    // subtracted
    const btVector3 forward =
        source->getSmoothedTrans().getBasis().getColumn(2);
    auto rapidity = [&](const AbstractKart* kart)
    {
        const Kart* k = dynamic_cast<const Kart*>(kart);
        const float beta = k ? (float)k->getRelativisticState()
            .m_coordinate_velocity.dot(forward) /
            g_kart_contraction_c_light : 0.0f;
        return std::atanh(std::max(-0.99f, std::min(beta, 0.99f)));
    };
    const float own = rapidity(source);
    const float relative = own - rapidity(observer);
    const float MAX_BRIGHTNESS = 2.5f;
    *cone_scale = std::max(0.25f, std::min(std::exp(-relative), 1.5f));
    // The intensity for the road, compressed to keep the picture balanced
    *brightness = std::max(1.0f, std::min(std::exp(own), MAX_BRIGHTNESS));
}   // getHeadlightBeam

// ----------------------------------------------------------------------------
/** Returns where the centre of the kart of a camera is seen. It is not
 *  affected by motion blur. */
core::vector3df getApparentKartPosition(const Camera* camera)
{
    const Kart* kart = dynamic_cast<const Kart*>(camera->getKart());
    if (!kart)
        return core::vector3df(0.0f, 0.0f, 0.0f);
    const btTransform& t = kart->getSmoothedTrans();
    btVector3 position = t.getOrigin() + t.getBasis().getColumn(1) * 0.5f;
    if (Relativity::isEnabled())
    {
        const core::vector3df& eye =
            const_cast<Camera*>(camera)->getCameraSceneNode()->getPosition();
        const Relativity::ObserverVisualState state =
            Relativity::buildObserverVisualState(kart,
                btVector3(eye.X, eye.Y, eye.Z));
        if (state.m_valid && state.m_item_active)
        {
            position = Relativity::applyVisualPosition(position, state,
                kart->getRelativisticState().m_coordinate_velocity);
        }
    }
    return core::vector3df(position.x(), position.y(), position.z());
}   // getApparentKartPosition

// ----------------------------------------------------------------------------
/** Returns where a camera sees something that doesn't move. */
core::vector3df getApparentPosition(Camera* camera,
                                    const core::vector3df& position)
{
    if (!camera || !camera->getKart() || !Relativity::isEnabled())
        return position;
    const core::vector3df& eye =
        camera->getCameraSceneNode()->getPosition();
    const Relativity::ObserverVisualState state =
        getCameraVisualState(camera, btVector3(eye.X, eye.Y, eye.Z));
    if (!state.m_valid || !state.m_item_active)
        return position;
    return Vec3(Relativity::applyVisualPosition(
        btVector3(position.X, position.Y, position.Z), state,
        btVector3(0.0f, 0.0f, 0.0f))).toIrrVector();
}   // getApparentPosition

// ----------------------------------------------------------------------------
/** Registers/refreshes a node's true physical velocity so the relativistic
 *  warp uses it (like a kart's) instead of the noisy graphics-delta estimator.
 *  Call each frame with the current world-space velocity. */
void setNodeRelativityVelocity(const irr::scene::ISceneNode* node,
                               const irr::core::vector3df& velocity)
{
    if (node)
        g_node_velocity_overrides[node] = velocity;
}   // setNodeRelativityVelocity

// ----------------------------------------------------------------------------
void clearNodeRelativityVelocity(const irr::scene::ISceneNode* node)
{
    if (node)
        g_node_velocity_overrides.erase(node);
}   // clearNodeRelativityVelocity

// ----------------------------------------------------------------------------
ShaderBasedRenderer* g_stk_sbr = NULL;
// ----------------------------------------------------------------------------
std::array<float, 16>* g_joint_ptr = NULL;
// ----------------------------------------------------------------------------
// Wormhole world position for gravitational lensing in tonemap.frag. Set by
// the Wormhole flyable while alive; cleared on destruction.
irr::core::vector3df sp_wormhole_world_pos(0.0f, 0.0f, 0.0f);
bool sp_wormhole_active = false;
float sp_wormhole_radius = 0.0f;
// ----------------------------------------------------------------------------
bool sp_culling = true;
// ----------------------------------------------------------------------------
bool sp_apitrace = false;
// ----------------------------------------------------------------------------
bool sp_debug_view = false;
// ----------------------------------------------------------------------------
bool g_handle_shadow = false;
// ----------------------------------------------------------------------------
SPShader* g_normal_visualizer = NULL;
// ----------------------------------------------------------------------------
SPShader* g_glow_shader = NULL;
// ----------------------------------------------------------------------------
// std::string is layer_1 and layer_2 texture name combined
typedef std::unordered_map<SPShader*, std::unordered_map<std::string,
    std::unordered_set<SPMeshBuffer*> > > DrawCall;

DrawCall g_draw_calls[DCT_FOR_VAO];
// ----------------------------------------------------------------------------
std::vector<std::pair<SPShader*, std::vector<std::pair<std::array<GLuint, 6>,
    std::vector<std::pair<SPMeshBuffer*, int/*material_id*/> > > > > >
    g_final_draw_calls[DCT_FOR_VAO];
// ----------------------------------------------------------------------------
std::unordered_map<unsigned, std::pair<core::vector3df,
    std::unordered_set<SPMeshBuffer*> > > g_glow_meshes;
// ----------------------------------------------------------------------------
std::unordered_set<SPMeshBuffer*> g_instances;
// ----------------------------------------------------------------------------
std::array<GLuint, ST_COUNT> g_samplers = {{ }};
// ----------------------------------------------------------------------------
// Check sp_shader.cpp for the name
std::array<GLuint, 1> sp_prefilled_tex;
// ----------------------------------------------------------------------------
std::atomic<uint32_t> sp_max_texture_size(2048);
// ----------------------------------------------------------------------------
std::vector<float> g_bounding_boxes;
// ----------------------------------------------------------------------------
std::vector<std::shared_ptr<SPDynamicDrawCall> > g_dy_dc;
// ----------------------------------------------------------------------------
float g_frustums[5][24] = { { } };
// ----------------------------------------------------------------------------
unsigned sp_solid_poly_count = 0;
// ----------------------------------------------------------------------------
unsigned sp_shadow_poly_count = 0;
// ----------------------------------------------------------------------------
unsigned sp_cur_player = 0;
// ----------------------------------------------------------------------------
unsigned sp_cur_buf_id[MAX_PLAYER_COUNT] = {};
// ----------------------------------------------------------------------------
unsigned g_skinning_offset = 0;
// ----------------------------------------------------------------------------
std::vector<SPMeshNode*> g_skinning_mesh;
// ----------------------------------------------------------------------------
bool g_skinning_use_tbo = false;
// ----------------------------------------------------------------------------
int sp_cur_shadow_cascade = 0;
// ----------------------------------------------------------------------------
void initSTKRenderer(ShaderBasedRenderer* sbr)
{
    g_stk_sbr = sbr;
}   // initSTKRenderer
// ----------------------------------------------------------------------------
GLuint sp_mat_ubo[MAX_PLAYER_COUNT][3] = {};
// ----------------------------------------------------------------------------
GLuint sp_fog_ubo = 0;
// ----------------------------------------------------------------------------
core::vector3df sp_wind_dir;
// ----------------------------------------------------------------------------
GLuint g_skinning_tex;
// ----------------------------------------------------------------------------
GLuint g_skinning_buf;
// ----------------------------------------------------------------------------
unsigned g_skinning_size;
// ----------------------------------------------------------------------------
ShaderBasedRenderer* getRenderer()
{
    return g_stk_sbr;
}   // getRenderer

// ----------------------------------------------------------------------------
void displaceShaderInit(SPShader* shader)
{
    shader->addShaderFile("sp_pass.vert", GL_VERTEX_SHADER, RP_1ST);
    shader->addShaderFile("sp_displace_ssr.frag", GL_FRAGMENT_SHADER, RP_1ST);
    shader->linkShaderFiles(RP_1ST);
    shader->use(RP_1ST);
    shader->addBasicUniforms(RP_1ST);
    shader->addAllUniforms(RP_1ST);
    shader->setUseFunction([]()->void
        {
            assert(g_stk_sbr->getRTTs() != NULL);
            glEnable(GL_DEPTH_TEST);
            glDepthMask(GL_FALSE);
            glDisable(GL_CULL_FACE);
            glDisable(GL_BLEND);
            glClear(GL_STENCIL_BUFFER_BIT);
            glEnable(GL_STENCIL_TEST);
            glStencilFunc(GL_ALWAYS, 1, 0xFF);
            glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
            g_stk_sbr->getRTTs()->getFBO(FBO_DISPLACE_SSR).bind(),
            glClear(GL_COLOR_BUFFER_BIT);
        }, RP_1ST);
    shader->addCustomPrefilledTextures(ST_BILINEAR,
        GL_TEXTURE_2D, "u_displace_color", []()->GLuint
        {
            return g_stk_sbr->getRTTs()->getFBO(FBO_COLORS).getRTT()[0];
        }, RP_1ST);
    shader->addCustomPrefilledTextures(ST_SHADOW,
        GL_TEXTURE_2D, "u_depth", []()->GLuint
        {
            return g_stk_sbr->getRTTs()->getDepthStencilTexture();
        }, RP_1ST);
    shader->addCustomPrefilledTextures(ST_TRILINEAR_CLAMPED,
        GL_TEXTURE_CUBE_MAP, "u_skybox_texture", []()->GLuint
        {
            return g_stk_sbr->getSkybox() ?
                g_stk_sbr->getSkybox()->getCubeMap() : 0;
        }, RP_1ST);
    shader->addShaderFile("sp_pass.vert", GL_VERTEX_SHADER, RP_RESERVED);
    shader->addShaderFile("sp_displace.frag", GL_FRAGMENT_SHADER, RP_RESERVED);
    shader->linkShaderFiles(RP_RESERVED);
    shader->use(RP_RESERVED);
    shader->addBasicUniforms(RP_RESERVED);
    shader->addAllUniforms(RP_RESERVED);
    shader->setUseFunction([]()->void
        {
            glEnable(GL_DEPTH_TEST);
            glDepthMask(GL_FALSE);
            glDisable(GL_CULL_FACE);
            glDisable(GL_BLEND);
            glEnable(GL_STENCIL_TEST);
            glStencilFunc(GL_ALWAYS, 1, 0xFF);
            glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
            g_stk_sbr->getRTTs()->getFBO(FBO_TMP1_WITH_DS).bind(),
            glClear(GL_COLOR_BUFFER_BIT);
        }, RP_RESERVED);
    SPShaderManager::addPrefilledTexturesToShader(shader,
        {std::make_tuple("displacement_tex", "displace.png", false/*srgb*/,
        ST_BILINEAR)}, RP_RESERVED);
    shader->addCustomPrefilledTextures(ST_BILINEAR,
        GL_TEXTURE_2D, "mask_tex", []()->GLuint
        {
            return g_stk_sbr->getRTTs()->getFBO(FBO_DISPLACE_SSR).getRTT()[0];
        }, RP_RESERVED);
    shader->addCustomPrefilledTextures(ST_BILINEAR,
        GL_TEXTURE_2D, "color_tex", []()->GLuint
        {
            return g_stk_sbr->getRTTs()->getFBO(FBO_COLORS).getRTT()[0];
        }, RP_RESERVED);
    shader->addCustomPrefilledTextures(ST_BILINEAR,
        GL_TEXTURE_2D, "ssr_tex", []()->GLuint
        {
            auto& r = g_stk_sbr->getRTTs()->getFBO(FBO_DISPLACE_SSR).getRTT();
            if (r.size() > 1)
                return r[1];
            return 0;
        }, RP_RESERVED);
    shader->addAllTextures(RP_RESERVED);
    shader->setUnuseFunction([]()->void
        {
            g_stk_sbr->getRTTs()->getFBO(FBO_COLORS).bind();
            glStencilFunc(GL_EQUAL, 1, 0xFF);
            g_stk_sbr->getPostProcessing()->renderPassThrough
                (g_stk_sbr->getRTTs()->getFBO(FBO_TMP1_WITH_DS).getRTT()[0]);
            glDisable(GL_STENCIL_TEST);
        }, RP_RESERVED);
    static_cast<SPPerObjectUniform*>(shader)
        ->addAssignerFunction("direction", [](SP::SPUniformAssigner* ua)->void
        {
            ua->setValue(GE::getDisplaceDirection());
        });
    static_cast<SPPerObjectUniform*>(shader)
        ->addAssignerFunction("u_ssr", [](SP::SPUniformAssigner* ua)->void
        {
            ua->setValue(GE::getGEConfig()->m_screen_space_reflection_type !=
                GE::GSSRT_DISABLED ? 1 : 0);
        });
}   // displaceShaderInit

// ----------------------------------------------------------------------------
void resizeSkinning(unsigned number)
{
    const irr::core::matrix4 m;
    g_skinning_size = number;

    if (!skinningUseTBO())
    {
        glBindTexture(GL_TEXTURE_2D, g_skinning_tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, 4, number, 0, GL_RGBA,
            GL_FLOAT, NULL);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 4, 1, GL_RGBA, GL_FLOAT,
            m.pointer());
        glBindTexture(GL_TEXTURE_2D, 0);
        static std::vector<std::array<float, 16> >
            tmp_buf(stk_config->m_max_skinning_bones);
        g_joint_ptr = tmp_buf.data();
    }
    else
    {
#ifndef USE_GLES2
        glBindBuffer(GL_TEXTURE_BUFFER, g_skinning_buf);
        if (CVS->isARBBufferStorageUsable())
        {
            glBufferStorage(GL_TEXTURE_BUFFER, number << 6, NULL,
                GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT);
            g_joint_ptr = (std::array<float, 16>*)glMapBufferRange(
                GL_TEXTURE_BUFFER, 0, 64,
                GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT);
            if (g_joint_ptr)
                memcpy(g_joint_ptr, m.pointer(), 64);
            glUnmapBuffer(GL_TEXTURE_BUFFER);
            g_joint_ptr = (std::array<float, 16>*)glMapBufferRange(
                GL_TEXTURE_BUFFER, 64, (number - 1) << 6,
                GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT);
        }
        else
        {
            glBufferData(GL_TEXTURE_BUFFER, number << 6, NULL, GL_DYNAMIC_DRAW);
            glBufferSubData(GL_TEXTURE_BUFFER, 0, 64, m.pointer());
        }
        glBindTexture(GL_TEXTURE_BUFFER, g_skinning_tex);
        glTexBuffer(GL_TEXTURE_BUFFER, GL_RGBA32F, g_skinning_buf);
        glBindTexture(GL_TEXTURE_BUFFER, 0);
#endif
    }

}   // resizeSkinning

// ----------------------------------------------------------------------------
void initSkinning()
{
    static_assert(sizeof(std::array<float, 16>) == 64, "No padding");

    int max_size = 0;

    if (!skinningUseTBO())
    {
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &max_size);
    
        if (stk_config->m_max_skinning_bones > (unsigned)max_size)
        {
            Log::warn("SharedGPUObjects", "Too many bones for skinning, max: %d",
                      max_size);
            stk_config->m_max_skinning_bones = max_size;
        }
        Log::info("SharedGPUObjects", "Hardware Skinning enabled, method: %u"
                  " (max bones) * 16 RGBA float texture",
                  stk_config->m_max_skinning_bones);
    }
    else
    {
#ifndef USE_GLES2
        int skinning_tbo_limit;
        glGetIntegerv(GL_MAX_TEXTURE_BUFFER_SIZE, &skinning_tbo_limit);
        if (stk_config->m_max_skinning_bones << 6 > (unsigned)skinning_tbo_limit)
        {
            Log::warn("SharedGPUObjects", "Too many bones for skinning, max: %d",
                      skinning_tbo_limit >> 6);
            stk_config->m_max_skinning_bones = skinning_tbo_limit >> 6;
        }
        Log::info("SharedGPUObjects", "Hardware Skinning enabled, method: TBO, "
                  "max bones: %u", stk_config->m_max_skinning_bones);
#endif
    }


    // Reserve 1 identity matrix for non-weighted vertices
    // All buffer / skinning texture start with 2 bones for power of 2 increase
    const irr::core::matrix4 m;
    glGenTextures(1, &g_skinning_tex);
#ifndef USE_GLES2
    if (skinningUseTBO())
    {
        glGenBuffers(1, &g_skinning_buf);
    }
#endif
    resizeSkinning(stk_config->m_max_skinning_bones);

    sp_prefilled_tex[0] = g_skinning_tex;
}   // initSkinning

// ----------------------------------------------------------------------------
void loadShaders()
{
    SPShaderManager::get()->loadSPShaders(file_manager->getShadersDir());

    // Displace shader is not specifiable in XML due to complex callback
    std::shared_ptr<SPShader> sps;
    if (CVS->isDeferredEnabled())
    {
        // This displace shader will be drawn the last in transparent pass
        sps = std::make_shared<SPShader>("displace", displaceShaderInit,
            true/*transparent_shader*/, 999/*drawing_priority*/,
            true/*use_alpha_channel*/);
        SPShaderManager::get()->addSPShader(sps->getName(), sps);
    }
    else
    {
        // Fallback shader
        SPShaderManager::get()->addSPShader("displace",
            SPShaderManager::get()->getSPShader("alphablend"));
    }

    // ========================================================================
    // Glow shader
    // ========================================================================
    if (CVS->isDeferredEnabled())
    {
        sps = std::make_shared<SPShader>
            ("sp_glow_shader", [](SPShader* shader)
            {
                shader->addShaderFile("sp_pass.vert", GL_VERTEX_SHADER,
                    RP_1ST);
                shader->addShaderFile("colorize.frag", GL_FRAGMENT_SHADER,
                    RP_1ST);
                shader->linkShaderFiles(RP_1ST);
                shader->use(RP_1ST);
                shader->addBasicUniforms(RP_1ST);
                shader->addAllUniforms(RP_1ST);
            });
        SPShaderManager::get()->addSPShader(sps->getName(), sps);
        g_glow_shader = sps.get();

        // ====================================================================
        // Normal visualizer
        // ====================================================================
#ifndef USE_GLES2
        if (CVS->isARBGeometryShadersUsable())
        {
            sps = std::make_shared<SPShader>
                ("sp_normal_visualizer", [](SPShader* shader)
                {
                    shader->addShaderFile("sp_normal_visualizer.vert",
                        GL_VERTEX_SHADER, RP_1ST);
                    shader->addShaderFile("sp_normal_visualizer.geom",
                        GL_GEOMETRY_SHADER, RP_1ST);
                    shader->addShaderFile("sp_normal_visualizer.frag",
                        GL_FRAGMENT_SHADER, RP_1ST);
                    shader->linkShaderFiles(RP_1ST);
                    shader->use(RP_1ST);
                    shader->addBasicUniforms(RP_1ST);
                    shader->addAllUniforms(RP_1ST);
                    shader->addAllTextures(RP_1ST);
                });
            SPShaderManager::get()->addSPShader(sps->getName(), sps);
            g_normal_visualizer = sps.get();
        }
#endif
    }

    SPShaderManager::get()->setOfficialShaders();

}   // loadShaders

// ----------------------------------------------------------------------------
void resetEmptyFogColor()
{
    if (GUIEngine::isNoGraphics())
    {
        return;
    }
    glBindBuffer(GL_UNIFORM_BUFFER, sp_fog_ubo);
    std::vector<float> fog_empty;
    fog_empty.resize(8, 0.0f);
    glBufferData(GL_UNIFORM_BUFFER, 8 * sizeof(float), fog_empty.data(),
        GL_DYNAMIC_DRAW);
}   // resetEmptyFogColor

// ----------------------------------------------------------------------------
void init()
{
    if (GUIEngine::isNoGraphics())
    {
        return;
    }

    if (CVS->isARBTextureBufferObjectUsable())
    {
        int skinning_tbo_limit;
        glGetIntegerv(GL_MAX_TEXTURE_BUFFER_SIZE_ARB, &skinning_tbo_limit);
        g_skinning_use_tbo = (unsigned)skinning_tbo_limit >= stk_config->m_max_skinning_bones << 6;
    }
    else
    {
        g_skinning_use_tbo = false;
    }

    initSkinning();
    for (unsigned i = 0; i < MAX_PLAYER_COUNT; i++)
    {
        for (int j = 0; j < 3; j++)
        {
            glGenBuffers(1, &sp_mat_ubo[i][j]);
            glBindBuffer(GL_UNIFORM_BUFFER, sp_mat_ubo[i][j]);
            glBufferData(GL_UNIFORM_BUFFER,
                SP_MATRIX_UBO_FLOATS * sizeof(float), NULL, GL_DYNAMIC_DRAW);
        }
    }

    glGenBuffers(1, &sp_fog_ubo);
    resetEmptyFogColor();
    glBindBufferBase(GL_UNIFORM_BUFFER, 2, sp_fog_ubo);

    glBindBuffer(GL_UNIFORM_BUFFER, 0);
    initSamplers();
}   // init

// ----------------------------------------------------------------------------
void initSamplers()
{
    if (std::all_of(g_samplers.begin(), g_samplers.end() - 1,
        [](int value) { return value != 0; }))
    {
        glDeleteSamplers((unsigned)g_samplers.size() - 1, g_samplers.data());
        g_samplers.fill(0);
    }

    for (unsigned st = ST_NEAREST; st < ST_COUNT; st++)
    {
        if ((SamplerType)st == ST_TEXTURE_BUFFER)
        {
            g_samplers[ST_TEXTURE_BUFFER] = 0;
            continue;
        }
        switch ((SamplerType)st)
        {
            case ST_NEAREST:
            {
                unsigned id;
                glGenSamplers(1, &id);
                glSamplerParameteri(id, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                glSamplerParameteri(id, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                glSamplerParameteri(id, GL_TEXTURE_WRAP_S, GL_REPEAT);
                glSamplerParameteri(id, GL_TEXTURE_WRAP_T, GL_REPEAT);
                if (CVS->isEXTTextureFilterAnisotropicUsable())
                    glSamplerParameterf(id, GL_TEXTURE_MAX_ANISOTROPY_EXT, 1.);
                g_samplers[ST_NEAREST] = id;
                break;
            }
            case ST_NEAREST_CLAMPED:
            {
                unsigned id;
                glGenSamplers(1, &id);
                glSamplerParameteri(id, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                glSamplerParameteri(id, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                glSamplerParameteri(id, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glSamplerParameteri(id, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                if (CVS->isEXTTextureFilterAnisotropicUsable())
                    glSamplerParameterf(id, GL_TEXTURE_MAX_ANISOTROPY_EXT, 1.);
                g_samplers[ST_NEAREST_CLAMPED] = id;
                break;
            }
            case ST_TRILINEAR:
            {
                unsigned id;
                glGenSamplers(1, &id);
                glSamplerParameteri(id, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glSamplerParameteri(id,
                    GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
                glSamplerParameteri(id, GL_TEXTURE_WRAP_S, GL_REPEAT);
                glSamplerParameteri(id, GL_TEXTURE_WRAP_T, GL_REPEAT);
                if (CVS->isEXTTextureFilterAnisotropicUsable())
                {
                    int aniso = UserConfigParams::m_anisotropic;
                    if (aniso == 0) aniso = 1;
                    glSamplerParameterf(id, GL_TEXTURE_MAX_ANISOTROPY_EXT,
                        (float)aniso);
                }
                g_samplers[ST_TRILINEAR] = id;
                break;
            }
            case ST_TRILINEAR_CLAMPED:
            {
                unsigned id;
                glGenSamplers(1, &id);
                glSamplerParameteri(id, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glSamplerParameteri(id,
                    GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
                glSamplerParameteri(id, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glSamplerParameteri(id, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glSamplerParameteri(id, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
                if (CVS->isEXTTextureFilterAnisotropicUsable())
                {
                    int aniso = UserConfigParams::m_anisotropic;
                    if (aniso == 0) aniso = 1;
                    glSamplerParameterf(id, GL_TEXTURE_MAX_ANISOTROPY_EXT,
                        (float)aniso);
                }
                g_samplers[ST_TRILINEAR_CLAMPED] = id;
                break;
            }
            case ST_BILINEAR:
            {
                unsigned id;
                glGenSamplers(1, &id);
                glSamplerParameteri(id, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glSamplerParameteri(id, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glSamplerParameteri(id, GL_TEXTURE_WRAP_S, GL_REPEAT);
                glSamplerParameteri(id, GL_TEXTURE_WRAP_T, GL_REPEAT);
                if (CVS->isEXTTextureFilterAnisotropicUsable())
                    glSamplerParameterf(id, GL_TEXTURE_MAX_ANISOTROPY_EXT, 1.);
                g_samplers[ST_BILINEAR] = id;
                break;
            }
            case ST_BILINEAR_CLAMPED:
            {
                unsigned id;
                glGenSamplers(1, &id);
                glSamplerParameteri(id, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glSamplerParameteri(id, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glSamplerParameteri(id, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glSamplerParameteri(id, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                if (CVS->isEXTTextureFilterAnisotropicUsable())
                    glSamplerParameterf(id, GL_TEXTURE_MAX_ANISOTROPY_EXT, 1.);
                g_samplers[ST_BILINEAR_CLAMPED] = id;
                break;
            }
            case ST_SEMI_TRILINEAR:
            {
                unsigned id;
                glGenSamplers(1, &id);
                glSamplerParameteri(id, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glSamplerParameteri(id, GL_TEXTURE_MIN_FILTER,
                    GL_LINEAR_MIPMAP_NEAREST);
                glSamplerParameteri(id, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glSamplerParameteri(id, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                if (CVS->isEXTTextureFilterAnisotropicUsable())
                    glSamplerParameterf(id, GL_TEXTURE_MAX_ANISOTROPY_EXT, 1.);
                g_samplers[ST_SEMI_TRILINEAR] = id;
                break;
            }
            case ST_SHADOW:
            {
                unsigned id;
                glGenSamplers(1, &id);
                glSamplerParameteri(id, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glSamplerParameteri(id, GL_TEXTURE_MIN_FILTER,
                    GL_LINEAR_MIPMAP_LINEAR);
                glSamplerParameteri(id, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glSamplerParameteri(id, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glSamplerParameterf(id, GL_TEXTURE_COMPARE_MODE,
                    GL_COMPARE_REF_TO_TEXTURE);
                glSamplerParameterf(id, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
                g_samplers[ST_SHADOW] = id;
                break;
            }
            default:
                break;
        }
    }
}   // initSamplers

// ----------------------------------------------------------------------------
void destroy()
{
    g_dy_dc.clear();
    SPTextureManager::get()->stopThreads();
    SPShaderManager::destroy();
    g_glow_shader = NULL;
    g_normal_visualizer = NULL;
    SPTextureManager::destroy();

#ifndef USE_GLES2
    if (skinningUseTBO() &&
        CVS->isARBBufferStorageUsable())
    {
        glBindBuffer(GL_TEXTURE_BUFFER, g_skinning_buf);
        glUnmapBuffer(GL_TEXTURE_BUFFER);
        glBindBuffer(GL_TEXTURE_BUFFER, 0);
    }
    glDeleteBuffers(1, &g_skinning_buf);
#endif
    glDeleteTextures(1, &g_skinning_tex);

    for (unsigned i = 0; i < MAX_PLAYER_COUNT; i++)
    {
        for (int j = 0; j < 3; j++)
        {
            glDeleteBuffers(1, &sp_mat_ubo[i][j]);
        }
    }
    glDeleteBuffers(1, &sp_fog_ubo);
    glDeleteSamplers((unsigned)g_samplers.size() - 1, g_samplers.data());
    g_samplers.fill(0);
}   // destroy

// ----------------------------------------------------------------------------
GLuint getSampler(SamplerType st)
{
    assert(st < ST_COUNT);
    return g_samplers[st];
}   // getSampler

// ----------------------------------------------------------------------------
SPShader* getGlowShader()
{
    return g_glow_shader;
}   // getGlowShader

// ----------------------------------------------------------------------------
SPShader* getNormalVisualizer()
{
    return g_normal_visualizer;
}   // getNormalVisualizer

// ----------------------------------------------------------------------------
bool skinningUseTBO()
{
    return g_skinning_use_tbo;
}


// ----------------------------------------------------------------------------
inline core::vector3df getCorner(const core::aabbox3df& bbox, unsigned n)
{
    switch (n)
    {
    case 0:
        return irr::core::vector3df(bbox.MinEdge.X, bbox.MinEdge.Y,
        bbox.MinEdge.Z);
    case 1:
        return irr::core::vector3df(bbox.MaxEdge.X, bbox.MinEdge.Y,
        bbox.MinEdge.Z);
    case 2:
        return irr::core::vector3df(bbox.MinEdge.X, bbox.MaxEdge.Y,
        bbox.MinEdge.Z);
    case 3:
        return irr::core::vector3df(bbox.MaxEdge.X, bbox.MaxEdge.Y,
        bbox.MinEdge.Z);
    case 4:
        return irr::core::vector3df(bbox.MinEdge.X, bbox.MinEdge.Y,
        bbox.MaxEdge.Z);
    case 5:
        return irr::core::vector3df(bbox.MaxEdge.X, bbox.MinEdge.Y,
        bbox.MaxEdge.Z);
    case 6:
        return irr::core::vector3df(bbox.MinEdge.X, bbox.MaxEdge.Y,
        bbox.MaxEdge.Z);
    case 7:
        return irr::core::vector3df(bbox.MaxEdge.X, bbox.MaxEdge.Y,
        bbox.MaxEdge.Z);
    default:
        assert(false);
        return irr::core::vector3df(0);
    }
}   // getCorner

// ----------------------------------------------------------------------------
void addEdgeForViz(const core::vector3df& p0, const core::vector3df& p1)
{
    g_bounding_boxes.push_back(p0.X);
    g_bounding_boxes.push_back(p0.Y);
    g_bounding_boxes.push_back(p0.Z);
    g_bounding_boxes.push_back(p1.X);
    g_bounding_boxes.push_back(p1.Y);
    g_bounding_boxes.push_back(p1.Z);
}   // addEdgeForViz

// ----------------------------------------------------------------------------
void prepareDrawCalls()
{
    g_bounding_boxes.clear();
    sp_wind_dir = core::vector3df(1.0f, 0.0f, 0.0f) *
        (irr_driver->getDevice()->getTimer()->getTime() / 1000.0f) * 1.5f;
    sp_solid_poly_count = sp_shadow_poly_count = 0;
    // 1st one is identity
    g_skinning_offset = 1;
    g_skinning_mesh.clear();
    mathPlaneFrustumf(g_frustums[0], irr_driver->getProjViewMatrix());
    g_handle_shadow = Track::getCurrentTrack() &&
        Track::getCurrentTrack()->hasShadows() && CVS->isDeferredEnabled() &&
        CVS->isShadowEnabled();

    if (g_handle_shadow)
    {
        mathPlaneFrustumf(g_frustums[1],
            g_stk_sbr->getShadowMatrices()->getSunOrthoMatrices()[0]);
        mathPlaneFrustumf(g_frustums[2],
            g_stk_sbr->getShadowMatrices()->getSunOrthoMatrices()[1]);
        mathPlaneFrustumf(g_frustums[3],
            g_stk_sbr->getShadowMatrices()->getSunOrthoMatrices()[2]);
        mathPlaneFrustumf(g_frustums[4],
            g_stk_sbr->getShadowMatrices()->getSunOrthoMatrices()[3]);
    }

    for (auto& p : g_draw_calls)
    {
        p.clear();
    }
    for (auto& p : g_final_draw_calls)
    {
        p.clear();
    }
    g_glow_meshes.clear();
    g_instances.clear();

    updateRelativityKartVelocities(sp_cur_player);
}

// ----------------------------------------------------------------------------
void addObject(SPMeshNode* node)
{
    if (node->getSPM() == NULL)
    {
        return;
    }

    const core::matrix4& model_matrix = node->getAbsoluteTransformation();
    const bool disable_relativistic_culling =
        Relativity::isEnabled() || !sp_culling;
    const core::vector3df node_position(model_matrix[12], model_matrix[13],
                                        model_matrix[14]);
    core::vector3df node_velocity;
    // Same lookup order as fillNodeRelativityVelocity (GE/Vulkan): true
    // physical velocities (kart, then flyable/prop override) before falling
    // back to the graphics-delta estimator.
    const scene::ISceneNode* kart_root = NULL;
    if (!findKartVelocityForNode(node, node_velocity, &kart_root) &&
        !findNodeOverrideVelocity(node, node_velocity))
    {
        node_velocity = estimateNodeVelocity(node, node_position);
    }
    const bool disable_relativity_visual_base =
        shouldDisableRelativityVisualsForNode(node);
    bool added_for_skinning = false;
    for (unsigned m = 0; m < node->getSPM()->getMeshBufferCount(); m++)
    {
        SPMeshBuffer* mb = node->getSPM()->getSPMeshBuffer(m);
        if (!mb)
        {
            continue;
        }
        const Material* mat = mb->getSTKMaterial();
        const bool disable_relativity_visual =
            disable_relativity_visual_base ||
            (mat && mat->isNoRelativityWarp());
        SPShader* shader = node->getShader(m);
        if (shader == NULL)
        {
            continue;
        }
        core::aabbox3df bb = mb->getBoundingBox();
        model_matrix.transformBoxEx(bb);
        std::vector<bool> discard;
        const bool handle_shadow = node->isInShadowPass() &&
            g_handle_shadow && shader->hasShader(RP_SHADOW);
        discard.resize((handle_shadow ? 5 : 1), false);

        for (int dc_type = 0; dc_type < (handle_shadow ? 5 : 1) &&
             !disable_relativistic_culling; dc_type++)
        {
            for (int i = 0; i < 24; i += 4)
            {
                bool outside = true;
                for (int j = 0; j < 8; j++)
                {
                    const float dist =
                        getCorner(bb, j).X * g_frustums[dc_type][i] +
                        getCorner(bb, j).Y * g_frustums[dc_type][i + 1] +
                        getCorner(bb, j).Z * g_frustums[dc_type][i + 2] +
                        g_frustums[dc_type][i + 3];
                    outside = outside && dist < 0.0f;
                    if (!outside)
                    {
                        break;
                    }
                }
                if (outside)
                {
                    discard[dc_type] = true;
                    break;
                }
            }
        }
        if (handle_shadow ?
            (discard[0] && discard[1] && discard[2] && discard[3] &&
            discard[4]) : discard[0])
        {
            continue;
        }

        if (irr_driver->getBoundingBoxesViz())
        {
            addEdgeForViz(getCorner(bb, 0), getCorner(bb, 1));
            addEdgeForViz(getCorner(bb, 1), getCorner(bb, 5));
            addEdgeForViz(getCorner(bb, 5), getCorner(bb, 4));
            addEdgeForViz(getCorner(bb, 4), getCorner(bb, 0));
            addEdgeForViz(getCorner(bb, 2), getCorner(bb, 3));
            addEdgeForViz(getCorner(bb, 3), getCorner(bb, 7));
            addEdgeForViz(getCorner(bb, 7), getCorner(bb, 6));
            addEdgeForViz(getCorner(bb, 6), getCorner(bb, 2));
            addEdgeForViz(getCorner(bb, 0), getCorner(bb, 2));
            addEdgeForViz(getCorner(bb, 1), getCorner(bb, 3));
            addEdgeForViz(getCorner(bb, 5), getCorner(bb, 7));
            addEdgeForViz(getCorner(bb, 4), getCorner(bb, 6));
        }

        mb->uploadGLMesh();
        // For first frame only need the vbo to be initialized
        if (!added_for_skinning && node->getAnimationState())
        {
            added_for_skinning = true;
            int skinning_offset = g_skinning_offset + node->getTotalJoints();
            if (skinning_offset > int(stk_config->m_max_skinning_bones))
            {
                Log::error("SPBase", "No enough space to render skinned"
                    " mesh %s! Max joints can hold: %d",
                    node->getName(), stk_config->m_max_skinning_bones);
                return;
            }
            node->setSkinningOffset(g_skinning_offset);
            g_skinning_mesh.push_back(node);
            g_skinning_offset = skinning_offset;
        }

        float hue = node->getRenderInfo(m) ?
            node->getRenderInfo(m)->getHue() : 0.0f;
        core::matrix4 instance_matrix = model_matrix;
        float relativity_flag = disable_relativity_visual ? 1.0f : 0.0f;
        if (!disable_relativity_visual &&
            moveKartPartToImage(kart_root, &instance_matrix))
            relativity_flag = getKartRelativityFlag(kart_root, 0);
        else if (!disable_relativity_visual)
            relativity_flag = getDopplerFlag(node, model_matrix, node_velocity);
        hideUnseenPart(node, kart_root, &instance_matrix, 0);
        // Wheels are not skinned, so the shader gets their radius here
        const float wheel_radius = getKartWheelRadius(node);
        const short skinning_offset = (short)(wheel_radius != 0.0f ?
            GE::getWheelShaderData(wheel_radius) : node->getSkinningOffset());
        SPInstancedData id = SPInstancedData
            (instance_matrix, node_velocity,
            node->getTextureMatrix(m)[0], node->getTextureMatrix(m)[1], hue,
            skinning_offset, relativity_flag);
        // Additional images of karts that are faster than light
        std::vector<SPInstancedData> extra_images;
        for (int i = 1; !disable_relativity_visual &&
             i <= getExtraNodeImages(node); i++)
        {
            core::matrix4 image_matrix = model_matrix;
            moveKartPartToImage(kart_root, &image_matrix, i);
            hideUnseenPart(node, kart_root, &image_matrix, i);
            const btVector3& v =
                g_extra_kart_images.at(kart_root).at(i - 1).m_velocity;
            extra_images.push_back(SPInstancedData(image_matrix,
                core::vector3df(v.x(), v.y(), v.z()),
                node->getTextureMatrix(m)[0], node->getTextureMatrix(m)[1],
                hue, skinning_offset,
                getKartRelativityFlag(kart_root, i)));
        }

        for (int dc_type = 0; dc_type < (handle_shadow ? 5 : 1); dc_type++)
        {
            if (discard[dc_type])
            {
                continue;
            }
            if (dc_type == 0)
            {
                sp_solid_poly_count += mb->getIndexCount() / 3;
            }
            else
            {
                sp_shadow_poly_count += mb->getIndexCount() / 3;
            }
            if (shader->isTransparent())
            {
                // Transparent shader should always uses mesh samplers
                // All transparent draw calls go DCT_TRANSPARENT
                if (dc_type == 0)
                {
                    auto& ret = g_draw_calls[DCT_TRANSPARENT][shader];
                    for (auto& p : mb->getTextureCompare())
                    {
                        ret[p.first].insert(mb);
                    }
                    mb->addInstanceData(id, DCT_TRANSPARENT);
                    for (const SPInstancedData& extra : extra_images)
                        mb->addInstanceData(extra, DCT_TRANSPARENT);
                }
                else
                {
                    continue;
                }
            }
            else
            {
                // Check if shader for render pass uses mesh samplers
                const RenderPass check_pass =
                    dc_type == DCT_NORMAL ? RP_1ST : RP_SHADOW;
                const bool sampler_less = shader->samplerLess(check_pass);
                auto& ret = g_draw_calls[dc_type][shader];
                if (sampler_less)
                {
                    ret[""].insert(mb);
                }
                else
                {
                    for (auto& p : mb->getTextureCompare())
                    {
                        ret[p.first].insert(mb);
                    }
                }
                mb->addInstanceData(id, (DrawCallType)dc_type);
                for (const SPInstancedData& extra : extra_images)
                    mb->addInstanceData(extra, (DrawCallType)dc_type);
                if (UserConfigParams::m_glow && node->hasGlowColor() &&
                    CVS->isDeferredEnabled() && dc_type == DCT_NORMAL)
                {
                    video::SColorf gc = node->getGlowColor();
                    unsigned key = gc.toSColor().color;
                    auto ret = g_glow_meshes.find(key);
                    if (ret == g_glow_meshes.end())
                    {
                        g_glow_meshes[key] = std::make_pair(
                            core::vector3df(gc.r, gc.g, gc.b),
                            std::unordered_set<SPMeshBuffer*>());
                    }
                    g_glow_meshes.at(key).second.insert(mb);
                }
            }
            g_instances.insert(mb);
        }
    }
}

// ----------------------------------------------------------------------------
void handleDynamicDrawCall()
{
    for (unsigned dc_num = 0; dc_num < g_dy_dc.size(); dc_num++)
    {
        SPDynamicDrawCall* dydc = g_dy_dc[dc_num].get();
        if (!dydc->isRemoving())
        {
            // They need to be updated independent of culling result
            // otherwise some data will be missed if offset update is used
            g_instances.insert(dydc);
        }
        if (!dydc->isVisible() || dydc->notReadyFromDrawing() ||
            dydc->isRemoving())
        {
            continue;
        }

        SPShader* shader = dydc->getShader();
        core::aabbox3df bb = dydc->getBoundingBox();
        dydc->getAbsoluteTransformation().transformBoxEx(bb);
        std::vector<bool> discard;
        const bool handle_shadow =
            g_handle_shadow && shader->hasShader(RP_SHADOW);
        discard.resize((handle_shadow ? 5 : 1), false);
        const bool disable_relativistic_culling =
            Relativity::isEnabled() || !sp_culling;
        for (int dc_type = 0; dc_type < (handle_shadow ? 5 : 1) &&
             !disable_relativistic_culling; dc_type++)
        {
            for (int i = 0; i < 24; i += 4)
            {
                bool outside = true;
                for (int j = 0; j < 8; j++)
                {
                    const float dist =
                        getCorner(bb, j).X * g_frustums[dc_type][i] +
                        getCorner(bb, j).Y * g_frustums[dc_type][i + 1] +
                        getCorner(bb, j).Z * g_frustums[dc_type][i + 2] +
                        g_frustums[dc_type][i + 3];
                    outside = outside && dist < 0.0f;
                    if (!outside)
                    {
                        break;
                    }
                }
                if (outside)
                {
                    discard[dc_type] = true;
                    break;
                }
            }
        }
        if (handle_shadow ?
            (discard[0] && discard[1] && discard[2] && discard[3] &&
            discard[4]) : discard[0])
        {
            continue;
        }

        if (irr_driver->getBoundingBoxesViz())
        {
            addEdgeForViz(getCorner(bb, 0), getCorner(bb, 1));
            addEdgeForViz(getCorner(bb, 1), getCorner(bb, 5));
            addEdgeForViz(getCorner(bb, 5), getCorner(bb, 4));
            addEdgeForViz(getCorner(bb, 4), getCorner(bb, 0));
            addEdgeForViz(getCorner(bb, 2), getCorner(bb, 3));
            addEdgeForViz(getCorner(bb, 3), getCorner(bb, 7));
            addEdgeForViz(getCorner(bb, 7), getCorner(bb, 6));
            addEdgeForViz(getCorner(bb, 6), getCorner(bb, 2));
            addEdgeForViz(getCorner(bb, 0), getCorner(bb, 2));
            addEdgeForViz(getCorner(bb, 1), getCorner(bb, 3));
            addEdgeForViz(getCorner(bb, 5), getCorner(bb, 7));
            addEdgeForViz(getCorner(bb, 4), getCorner(bb, 6));
        }

        for (int dc_type = 0; dc_type < (handle_shadow ? 5 : 1); dc_type++)
        {
            if (discard[dc_type])
            {
                continue;
            }
            if (dc_type == 0)
            {
                sp_solid_poly_count += dydc->getVertexCount();
            }
            else
            {
                sp_shadow_poly_count += dydc->getVertexCount();
            }
            if (shader->isTransparent())
            {
                // Transparent shader should always uses mesh samplers
                // All transparent draw calls go DCT_TRANSPARENT
                if (dc_type == 0)
                {
                    auto& ret = g_draw_calls[DCT_TRANSPARENT][shader];
                    for (auto& p : dydc->getTextureCompare())
                    {
                        ret[p.first].insert(dydc);
                    }
                }
                else
                {
                    continue;
                }
            }
            else
            {
                // Check if shader for render pass uses mesh samplers
                const RenderPass check_pass =
                    dc_type == DCT_NORMAL ? RP_1ST : RP_SHADOW;
                const bool sampler_less = shader->samplerLess(check_pass);
                auto& ret = g_draw_calls[dc_type][shader];
                if (sampler_less)
                {
                    ret[""].insert(dydc);
                }
                else
                {
                    for (auto& p : dydc->getTextureCompare())
                    {
                        ret[p.first].insert(dydc);
                    }
                }
            }
        }
    }
}

// ----------------------------------------------------------------------------
void updateModelMatrix()
{
    // Make sure all textures (with handles) are loaded
    SPTextureManager::get()->checkForGLCommand(true/*before_scene*/);
    if (!sp_culling)
    {
        return;
    }
    irr_driver->setSkinningJoint(g_skinning_offset - 1);

    for (unsigned i = 0; i < DCT_FOR_VAO; i++)
    {
        DrawCall* dc = &g_draw_calls[(DrawCallType)i];
        // Sort dc based on the drawing priority of shaders
        // The larger the drawing priority int, the last it will be drawn
        using DrawCallPair = std::pair<SPShader*,
            std::unordered_map<std::string,
            std::unordered_set<SPMeshBuffer*> > >;
        std::vector<DrawCallPair> sorted_dc;
        for (auto& p : *dc)
        {
            sorted_dc.push_back(p);
        }
        std::sort(sorted_dc.begin(), sorted_dc.end(),
            [](const DrawCallPair& a, const DrawCallPair& b)->bool
            {
                return a.first->getDrawingPriority() <
                    b.first->getDrawingPriority();
            });
        for (unsigned dc = 0; dc < sorted_dc.size(); dc++)
        {
            auto& p = sorted_dc[dc];
            g_final_draw_calls[i].emplace_back(p.first,
            std::vector<std::pair<std::array<GLuint, 6>,
                std::vector<std::pair<SPMeshBuffer*, int> > > >());

            unsigned texture = 0;
            for (auto& q : p.second)
            {
                if (q.second.empty())
                {
                    continue;
                }
                std::array<GLuint, 6> texture_names =
                    {{ 0, 0, 0, 0, 0, 0 }};
                int material_id =
                    (*(q.second.begin()))->getMaterialID(q.first);

                if (material_id != -1)
                {
                    const std::array<std::shared_ptr<SPTexture>, 6>& textures =
                        (*(q.second.begin()))->getSPTexturesByMaterialID
                        (material_id);
                    texture_names =
                        {{
                            textures[0]->getTextureHandler(),
                            textures[1]->getTextureHandler(),
                            textures[2]->getTextureHandler(),
                            textures[3]->getTextureHandler(),
                            textures[4]->getTextureHandler(),
                            textures[5]->getTextureHandler()
                        }};
                }
                g_final_draw_calls[i][dc].second.emplace_back
                    (texture_names,
                    std::vector<std::pair<SPMeshBuffer*, int> >());
                for (SPMeshBuffer* spmb : q.second)
                {
                    g_final_draw_calls[i][dc].second[texture].second.push_back
                        (std::make_pair(spmb, material_id == -1 ?
                        -1 : spmb->getMaterialID(q.first)));
                }
                texture++;
            }
        }
    }
}

// ----------------------------------------------------------------------------
void uploadSkinningMatrices()
{
    if (g_skinning_mesh.empty())
    {
        return;
    }

    unsigned buffer_offset = 0;
#ifndef USE_GLES2
    if (skinningUseTBO() &&
        !CVS->isARBBufferStorageUsable())
    {
        glBindBuffer(GL_TEXTURE_BUFFER, g_skinning_buf);
        g_joint_ptr = (std::array<float, 16>*)
            glMapBufferRange(GL_TEXTURE_BUFFER, 64, (g_skinning_offset - 1) * 64,
            GL_MAP_WRITE_BIT | GL_MAP_UNSYNCHRONIZED_BIT |
            GL_MAP_INVALIDATE_RANGE_BIT);
    }
#endif

    if (g_joint_ptr)
    {
        for (unsigned i = 0; i < g_skinning_mesh.size(); i++)
        {
            memcpy(g_joint_ptr + buffer_offset,
                g_skinning_mesh[i]->getSkinningMatrices(),
                g_skinning_mesh[i]->getTotalJoints() * 64);
            buffer_offset += g_skinning_mesh[i]->getTotalJoints();
        }
    
        if (!skinningUseTBO())
        {
            glBindTexture(GL_TEXTURE_2D, g_skinning_tex);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 1, 4, buffer_offset, GL_RGBA,
                GL_FLOAT, g_joint_ptr);
            glBindTexture(GL_TEXTURE_2D, 0);
        }
    }
    
#ifndef USE_GLES2
    if (skinningUseTBO() &&
        !CVS->isARBBufferStorageUsable())
    {
        glUnmapBuffer(GL_TEXTURE_BUFFER);
        glBindBuffer(GL_TEXTURE_BUFFER, 0);
    }
#endif
}

// ----------------------------------------------------------------------------
/** The data of tonemap.frag for its effects, after the one of
 *  buildRelativityUBOTail in header.txt. FixedPipelineRenderer gives the same to
 *  displace_color.frag. */
static std::array<float, SP_EFFECT_UBO_FLOAT_COUNT> buildEffectUBOTail(
    unsigned player_index)
{
    std::array<float, SP_EFFECT_UBO_FLOAT_COUNT> tail = {{ 0.0f }};
    // Also needed for the minimap and the karts in the menus
    tail[21] = (float)UserConfigParams::m_vk_exposure * 0.1f;
    tail[22] = (float)UserConfigParams::m_vk_saturation * 0.01f;
    tail[23] = (float)UserConfigParams::m_vk_vignette * 0.01f;
    if (player_index >= Camera::getNumCameras())
        return tail;
    const Camera* camera = Camera::getCamera(player_index);
    const core::matrix4 previous = camera->getPreviousPVMatrix();
    memcpy(&tail[0], previous.pointer(), 16 * sizeof(float));
    const core::vector3df kart = getApparentKartPosition(camera);
    tail[16] = kart.X;
    tail[17] = kart.Y;
    tail[18] = kart.Z;
    tail[19] = (float)(GE::getMonoTimeMs() % 3600000) * 0.001f;
    tail[20] = (float)UserConfigParams::m_vk_flare * 0.01f;

    const unsigned max_bubbles = 6;
    static_assert(GE::MAX_WARP_BUBBLES == max_bubbles,
                  "Wrong number of warp bubbles");
    std::array<float, max_bubbles * 4> bubbles;
    getWarpBubbleLenses(bubbles.data(), max_bubbles);
    // The matrices are followed by the size of the screen
    const float* matrices = g_stk_sbr->getShadowMatrices()->getMatricesData();
    core::matrix4 view, projection;
    memcpy(view.pointer(), matrices, 16 * sizeof(float));
    memcpy(projection.pointer(), matrices + 16, 16 * sizeof(float));
    GE::GEVulkanCameraSceneNode::projectWarpBubbles(view, projection,
        core::rectf(0.0f, 0.0f, matrices[144], matrices[145]),
        bubbles.data(), &tail[24]);
    getBlackHoleLasers(&tail[48]);
    static_assert(TimeDilationWaveProjectile::Delay::SECTORS *
                  TimeDilationWaveProjectile::Delay::STEPS == 640,
                  "Wrong number of delays");
    getGravWaveDelay(&tail[64]);
    getBlackHoleSpins(&tail[704]);
    getBlackHoleFall(&tail[720]);
    getTrackMouths(&tail[728]);
    return tail;
}   // buildEffectUBOTail

// ----------------------------------------------------------------------------
void uploadAll()
{
    uploadSkinningMatrices();
    glBindBuffer(GL_UNIFORM_BUFFER,
        sp_mat_ubo[sp_cur_player][sp_cur_buf_id[sp_cur_player]]);
    /*void* ptr = glMapBufferRange(GL_UNIFORM_BUFFER, 0,
        (16 * 9 + 2) * sizeof(float), GL_MAP_WRITE_BIT |
        GL_MAP_UNSYNCHRONIZED_BIT | GL_MAP_INVALIDATE_BUFFER_BIT);
    memcpy(ptr, g_stk_sbr->getShadowMatrices()->getMatricesData(),
        (16 * 9 + 2) * sizeof(float));
    glUnmapBuffer(GL_UNIFORM_BUFFER);*/
    glBufferSubData(GL_UNIFORM_BUFFER, 0,
        SP_MATRIX_UBO_BASE_FLOATS * sizeof(float),
        g_stk_sbr->getShadowMatrices()->getMatricesData());
    const std::array<float, SP_RELATIVITY_UBO_FLOAT_COUNT> relativity_tail =
        buildRelativityUBOTail(sp_cur_player);
    glBufferSubData(GL_UNIFORM_BUFFER,
        SP_RELATIVITY_UBO_FLOAT_OFFSET * sizeof(float),
        SP_RELATIVITY_UBO_FLOAT_COUNT * sizeof(float),
        relativity_tail.data());
    const std::array<float, SP_EFFECT_UBO_FLOAT_COUNT> effect_tail =
        buildEffectUBOTail(sp_cur_player);
    glBufferSubData(GL_UNIFORM_BUFFER,
        (SP_MATRIX_UBO_FLOATS - SP_EFFECT_UBO_FLOAT_COUNT) * sizeof(float),
        SP_EFFECT_UBO_FLOAT_COUNT * sizeof(float), effect_tail.data());
    glBindBuffer(GL_UNIFORM_BUFFER, 0);

    // Also feed relativity data into the GE Vulkan camera UBO so that
    // Vulkan shaders get the same relativistic parameters as SP/OpenGL.
    if (GE::getDriver()->getDriverType() == irr::video::EDT_VULKAN)
    {
        auto* cam_node = dynamic_cast<GE::GEVulkanCameraSceneNode*>(
            irr_driver->getSceneManager()->getActiveCamera());
        if (cam_node)
            cam_node->setRelativityData(relativity_tail.data());
    }

    for (SPMeshBuffer* spmb : g_instances)
    {
        spmb->uploadInstanceData();
    }

    g_dy_dc.erase(std::remove_if(g_dy_dc.begin(), g_dy_dc.end(),
        [] (std::shared_ptr<SPDynamicDrawCall> dc)
        {
            return dc->isRemoving();
        }), g_dy_dc.end());
}

// ----------------------------------------------------------------------------
void drawSPDebugView()
{
    if (g_normal_visualizer == NULL)
    {
        return;
    }
    g_normal_visualizer->use();
    g_normal_visualizer->bindPrefilledTextures();
    for (unsigned i = 0; i < g_final_draw_calls[0].size(); i++)
    {
        auto& p = g_final_draw_calls[0][i];
        for (unsigned j = 0; j < p.second.size(); j++)
        {
            for (unsigned k = 0; k < p.second[j].second.size(); k++)
            {
                // Make sure tangents and joints are not drawn undefined
                glVertexAttrib4f(5, 0.0f, 0.0f, 0.0f, 0.0f);
                glVertexAttribI4i(6, 0, 0, 0, 0);
                glVertexAttrib4f(7, 0.0f, 0.0f, 0.0f, 0.0f);
                p.second[j].second[k].first->draw(DCT_NORMAL,
                    -1/*material_id*/);
            }
        }
    }
    for (unsigned i = 0; i < g_final_draw_calls[5].size(); i++)
    {
        auto& p = g_final_draw_calls[5][i];
        for (unsigned j = 0; j < p.second.size(); j++)
        {
            for (unsigned k = 0; k < p.second[j].second.size(); k++)
            {
                // Make sure tangents and joints are not drawn undefined
                glVertexAttrib4f(5, 0.0f, 0.0f, 0.0f, 0.0f);
                glVertexAttribI4i(6, 0, 0, 0, 0);
                glVertexAttrib4f(7, 0.0f, 0.0f, 0.0f, 0.0f);
                p.second[j].second[k].first->draw(DCT_TRANSPARENT,
                    -1/*material_id*/);
            }
        }
    }
    g_normal_visualizer->unuse();
}

// ----------------------------------------------------------------------------
void drawGlow()
{
    if (g_glow_meshes.empty())
    {
        return;
    }
    g_glow_shader->use();
    SPUniformAssigner* glow_color_assigner =
        g_glow_shader->getUniformAssigner("col");
    assert(glow_color_assigner != NULL);
    for (auto& p : g_glow_meshes)
    {
        glow_color_assigner->setValue(p.second.first);
        for (SPMeshBuffer* spmb : p.second.second)
        {
            spmb->draw(DCT_NORMAL, -1/*material_id*/);
        }
    }
    g_glow_shader->unuse();
}

// ----------------------------------------------------------------------------
void draw(RenderPass rp, DrawCallType dct)
{
    std::stringstream profiler_name;
    profiler_name << "SP::Draw " << dct << " with " << rp;
    PROFILER_PUSH_CPU_MARKER(profiler_name.str().c_str(),
        (uint8_t)(float(dct + rp + 2) / float(DCT_FOR_VAO + RP_COUNT) * 255.0f),
        (uint8_t)(float(dct + 1) / (float)DCT_FOR_VAO * 255.0f) ,
        (uint8_t)(float(rp + 1) / (float)RP_COUNT * 255.0f));

    assert(dct < DCT_FOR_VAO);
    for (unsigned i = 0; i < g_final_draw_calls[dct].size(); i++)
    {
        auto& p = g_final_draw_calls[dct][i];
        if (!p.first->hasShader(rp))
        {
            continue;
        }
        p.first->use(rp);
        static std::vector<SPUniformAssigner*> shader_uniforms;
        p.first->setUniformsPerObject(static_cast<SPPerObjectUniform*>
            (p.first), &shader_uniforms, rp);
        p.first->bindPrefilledTextures(rp);
        for (unsigned j = 0; j < p.second.size(); j++)
        {
            p.first->bindTextures(p.second[j].first, rp);
            for (unsigned k = 0; k < p.second[j].second.size(); k++)
            {
                static std::vector<SPUniformAssigner*> draw_call_uniforms;
                p.first->setUniformsPerObject(static_cast<SPPerObjectUniform*>
                    (p.second[j].second[k].first), &draw_call_uniforms, rp);
                p.second[j].second[k].first->draw(dct,
                    p.second[j].second[k].second/*material_id*/);
                if (p.first->getName().rfind("ghost", 0) == 0)
                {
                    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
                    glEnable(GL_BLEND);
                    glBlendEquation(GL_FUNC_ADD);
                    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
                    glDepthMask(GL_FALSE);
                    p.second[j].second[k].first->draw(dct,
                        p.second[j].second[k].second/*material_id*/);
                    p.first->use(rp);
                }
                for (SPUniformAssigner* ua : draw_call_uniforms)
                {
                    ua->reset();
                }
                draw_call_uniforms.clear();
            }
        }
        for (SPUniformAssigner* ua : shader_uniforms)
        {
            ua->reset();
        }
        shader_uniforms.clear();
        p.first->unuse(rp);
    }
    PROFILER_POP_CPU_MARKER();
}   // draw

// ----------------------------------------------------------------------------
void drawBoundingBoxes()
{
    Shaders::ColoredLine *line = Shaders::ColoredLine::getInstance();
    line->use();
    line->bindVertexArray();
    line->bindBuffer();
    line->setUniforms(irr::video::SColor(255, 255, 0, 0));
    const float *tmp = g_bounding_boxes.data();
    for (unsigned int i = 0; i < g_bounding_boxes.size(); i += 1024 * 6)
    {
        unsigned count = std::min((unsigned)g_bounding_boxes.size() - i,
            (unsigned)1024 * 6);
        glBufferSubData(GL_ARRAY_BUFFER, 0, count * sizeof(float), &tmp[i]);
        glDrawArrays(GL_LINES, 0, count / 3);
    }
}   // drawBoundingBoxes

// ----------------------------------------------------------------------------
void addDynamicDrawCall(std::shared_ptr<SPDynamicDrawCall> dy_dc)
{
    g_dy_dc.push_back(dy_dc);
}   // addDynamicDrawCall

// ----------------------------------------------------------------------------
SPMesh* convertEVTStandard(irr::scene::IMesh* mesh,
                           const irr::video::SColor* color)
{
    SPMesh* spm = new SPMesh();
    Material* material = material_manager->getDefaultSPMaterial("solid");
    for (unsigned i = 0; i < mesh->getMeshBufferCount(); i++)
    {
        std::vector<video::S3DVertexSkinnedMesh> vertices;
        scene::IMeshBuffer* mb = mesh->getMeshBuffer(i);
        if (!mb)
        {
            continue;
        }
        assert(mb->getVertexType() == video::EVT_STANDARD);
        video::S3DVertex* v_ptr = (video::S3DVertex*)mb->getVertices();
        for (unsigned j = 0; j < mb->getVertexCount(); j++)
        {
            video::S3DVertexSkinnedMesh sp;
            sp.m_position = v_ptr[j].Pos;
            sp.m_normal = MiniGLM::compressVector3(v_ptr[j].Normal);
            sp.m_color = color ? *color : v_ptr[j].Color;
            sp.m_all_uvs[0] = MiniGLM::toFloat16(v_ptr[j].TCoords.X);
            sp.m_all_uvs[1] = MiniGLM::toFloat16(v_ptr[j].TCoords.Y);
            vertices.push_back(sp);
        }
        uint16_t* idx_ptr = mb->getIndices();
        std::vector<uint16_t> indices(idx_ptr, idx_ptr + mb->getIndexCount());
        SPMeshBuffer* buffer = new SPMeshBuffer();
        buffer->setSPMVertices(vertices);
        buffer->setIndices(indices);
        buffer->setSTKMaterial(material);
        spm->addSPMeshBuffer(buffer);
    }
    mesh->drop();
    spm->updateBoundingBox();
    return spm;
}   // convertEVTStandard

// ----------------------------------------------------------------------------
void uploadSPM(irr::scene::IMesh* mesh)
{
    if (!CVS->isGLSL())
    {
        return;
    }
    SP::SPMesh* spm = dynamic_cast<SP::SPMesh*>(mesh);
    if (spm)
    {
        for (u32 i = 0; i < spm->getMeshBufferCount(); i++)
        {
            SP::SPMeshBuffer* mb = spm->getSPMeshBuffer(i);
            if (!mb)
            {
                continue;
            }
            mb->uploadGLMesh();
        }
    }
}   // uploadSPM

// ----------------------------------------------------------------------------
void setMaxTextureSize()
{
    const unsigned max =
        (UserConfigParams::m_high_definition_textures & 0x01) == 0 ?
        UserConfigParams::m_max_texture_size : 2048;
    sp_max_texture_size.store(max);
}   // setMaxTextureSize

// ----------------------------------------------------------------------------
void registerAnimatedTrackNode(const scene::ISceneNode* node)
{
    if (node)
        g_animated_track_nodes.insert(node);
}   // registerAnimatedTrackNode

// ----------------------------------------------------------------------------
void unregisterAnimatedTrackNode(const scene::ISceneNode* node)
{
    if (node)
        g_animated_track_nodes.erase(node);
}   // unregisterAnimatedTrackNode

// ----------------------------------------------------------------------------
bool isAnimatedTrackNode(const scene::ISceneNode* node)
{
    if (g_animated_track_nodes.empty())
        return false;
    for (const scene::ISceneNode* cur = node; cur; cur = cur->getParent())
    {
        if (g_animated_track_nodes.count(cur))
            return true;
    }
    return false;
}   // isAnimatedTrackNode

// ----------------------------------------------------------------------------
void resetRelativityNodeCaches()
{
    g_no_warp_texture_cache.clear();
    g_relativity_motion_states.clear();
    g_doppler_motion_states.clear();
    g_node_velocity_overrides.clear();
    g_kart_histories.clear();
    g_kart_images.clear();
    g_extra_kart_images.clear();
    g_seen_karts.clear();
    g_fast_karts.clear();
    clearGravWaves();
}   // resetRelativityNodeCaches

// ----------------------------------------------------------------------------
// Per-node glow colours for the GE Vulkan renderer (see sp_base.hpp).
std::unordered_map<const scene::ISceneNode*, video::SColorf>
    g_vulkan_glow_nodes;
// ----------------------------------------------------------------------------
void setVulkanNodeGlowColor(const scene::ISceneNode* node,
                            const video::SColorf& color)
{
    if (!node)
        return;
    if (color.r == 0.0f && color.g == 0.0f && color.b == 0.0f)
        g_vulkan_glow_nodes.erase(node);
    else
        g_vulkan_glow_nodes[node] = color;
}   // setVulkanNodeGlowColor

// ----------------------------------------------------------------------------
void clearVulkanGlowNodes()
{
    g_vulkan_glow_nodes.clear();
}   // clearVulkanGlowNodes

// ----------------------------------------------------------------------------
/** Fills out[0..2] with the node's glow colour and out[3] with 1.0 when the
 *  node glows. Registered as GE::setNodeGlowColorFunction so the Vulkan draw
 *  call fills the same per-object data SPMeshNode carries under OpenGL. */
void fillNodeGlowColor(const scene::ISceneNode* node, float* out)
{
    out[0] = out[1] = out[2] = out[3] = 0.0f;
    if (!node || !UserConfigParams::m_glow || g_vulkan_glow_nodes.empty())
        return;
    auto it = g_vulkan_glow_nodes.find(node);
    if (it == g_vulkan_glow_nodes.end())
        return;
    out[0] = it->second.r;
    out[1] = it->second.g;
    out[2] = it->second.b;
    out[3] = 1.0f;
}   // fillNodeGlowColor

// ----------------------------------------------------------------------------
void registerPresentationNode(const scene::ISceneNode* node)
{
    if (node)
        g_presentation_nodes.insert(node);
}   // registerPresentationNode

// ----------------------------------------------------------------------------
void unregisterPresentationNode(const scene::ISceneNode* node)
{
    if (node)
        g_presentation_nodes.erase(node);
}   // unregisterPresentationNode

}

#endif
