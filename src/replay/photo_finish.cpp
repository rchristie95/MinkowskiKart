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


#include "replay/photo_finish.hpp"

#ifdef SERVER_ONLY

namespace PhotoFinish
{
    void reset() {}
    void record() {}
    void onFinish(const AbstractKart* kart, float finish_time) {}
    bool update() { return false; }
    bool isPlaying() { return false; }
    bool handleInput(const irr::SEvent& event) { return false; }
    bool handleButton() { return false; }
    void updateGraphics() {}
    void renderCaption() {}
}   // namespace PhotoFinish

#else

#include "audio/sfx_manager.hpp"
#include "config/stk_config.hpp"
#include "config/user_config.hpp"
#include "graphics/2dutils.hpp"
#include "graphics/camera/camera.hpp"
#include "graphics/irr_driver.hpp"
#include "graphics/slip_stream.hpp"
#include "graphics/sp/sp_base.hpp"
#include "graphics/stars.hpp"
#include "graphics/stk_particle.hpp"
#include "guiengine/engine.hpp"
#include "guiengine/scalable_font.hpp"
#include "items/projectile_manager.hpp"
#include "karts/controller/controller.hpp"
#include "karts/kart.hpp"
#include "karts/kart_gfx.hpp"
#include "karts/kart_model.hpp"
#include "modes/profile_world.hpp"
#include "modes/world.hpp"
#include "network/network_config.hpp"
#include "physics/triangle_mesh.hpp"
#include "race/race_manager.hpp"
#include "relativity/finish_frame.hpp"
#include "relativity/relativistic_state.hpp"
#include "relativity/relativity_math.hpp"
#include "tracks/track.hpp"
#include "utils/log.hpp"
#include "utils/string_utils.hpp"
#include "utils/time.hpp"
#include "utils/translation.hpp"
#include "utils/vec3.hpp"

#include <ICameraSceneNode.h>
#include <IEventReceiver.h>
#include <ISceneNode.h>

#include <algorithm>
#include <cmath>
#include <deque>
#include <set>
#include <vector>

using namespace irr;

namespace PhotoFinish
{
namespace
{
/** How long before the player crosses the line everything is recorded, in
 *  seconds of the track. Much longer than what is shown: light from karts far
 *  away was emitted earlier, and the player's frame also shows them earlier. */
const double RECORD_BEFORE = 6.0;
const double RECORD_AFTER  = 2.0;
/** What is shown before and after the player crosses the line. */
const double SHOW_BEFORE = 0.45;
const double SHOW_AFTER  = 0.35;
/** No replay if the player was in a warp bubble in this time before the line. */
const double WARP_BEFORE = 2.0;
/** The longest and shortest time for one of the two views, in real seconds. The
 *  results have to wait for both. */
const double MIN_DURATION = 3.0, MAX_DURATION = 4.8;
/** Speed compared with that of the race. */
const double SLOW_MOTION = 0.25;

/** A kart as it was drawn in one frame. */
struct Sample
{
    double       m_time;
    btVector3    m_position;
    btQuaternion m_rotation;
    btVector3    m_velocity;
    float        m_gamma;
    /** The speed of light for this kart. */
    float        m_c_light;
    float        m_steer;
    bool         m_shielded;
    bool         m_visible;
};   // struct Sample

struct KartRecord
{
    std::deque<Sample> m_samples;
    /** When it crossed the line at the end of the race, or < 0. */
    double             m_finish_time;
    /** What is shown now. */
    Sample             m_shown;
    /** See getKartShape. */
    float              m_stretch;
    /** Whether it was visible before the replay. */
    bool               m_was_visible;
    /** Its path relative to the finish of the player. */
    std::vector<Relativity::FrameEvent> m_path;
    KartModel::AnimationFrameType       m_animation;

    KartRecord() : m_finish_time(-1.0), m_stretch(1.0f), m_was_visible(true),
                   m_animation(KartModel::AF_DEFAULT) {}
};   // struct KartRecord

enum State { RECORDING, AT_THE_LINE, PLAYERS_FRAME, DONE };

State  g_state = RECORDING;
bool   g_skip = false;
/** One for each kart of the world. */
std::vector<KartRecord> g_records;
/** When the player crossed the line, or < 0. */
double g_finish = -1.0;
/** The kart of the player. */
int          g_player = -1;
Sample       g_player_at_line;
/** For the player at the line, and for the camera next to it. */
float        g_c_light = 0.0f, g_track_c_light = 0.0f;
/** From the time since the start to the clock of the race. */
double       g_clock_offset = 0.0;
/** Directions at the line. */
btVector3    g_forward, g_up, g_right;
/** What is shown: seconds since the player crossed the line. The time on the
 *  track at the camera, or the time in the frame of the player. */
double       g_time = 0.0, g_end = 0.0;
/** Shown seconds for each real second. */
double       g_rate = 1.0;
double       g_last_real_time = 0.0;
btVector3    g_eye;
/** On which side of the player the camera is, 1 or -1. */
float        g_side = 1.0f;
core::stringw g_title, g_text;
/** Explains the clock that is shown. */
core::stringw g_clock_text;

struct SavedCamera
{
    core::vector3df m_position, m_target, m_up;
    float           m_fov, m_near;
} g_saved_camera;

/** Things of the moment when the world stopped, which are hidden. */
std::vector<scene::ISceneNode*> g_hidden_nodes;

// ----------------------------------------------------------------------------
/** The time at which the karts are drawn in the race. */
double getRaceTime()
{
    return SP::getDrawnWorldTime();
}   // getRaceTime

// ----------------------------------------------------------------------------
bool isSuitableRace()
{
    World* world = World::getWorld();
    if (!world || GUIEngine::isNoGraphics() ||
        !UserConfigParams::m_photo_finish || !world->raceHasLaps() ||
        !RaceManager::get()->isLinearRaceMode() ||
        RaceManager::get()->isTutorialMode() ||
        RaceManager::get()->isBenchmarking() ||
        world->getClockMode() != WorldStatus::CLOCK_CHRONO ||
        NetworkConfig::get()->isNetworking() || ProfileWorld::isProfileMode() ||
        RaceManager::get()->getNumLocalPlayers() != 1 ||
        Camera::getNumCameras() != 1)
        return false;
    return true;
}   // isSuitableRace

// ----------------------------------------------------------------------------
/** Returns if a kart didn't drive from a to b, but was moved by a wormhole or a
 *  rescue. */
bool isJump(const Sample& a, const Sample& b)
{
    const float dt = (float)(b.m_time - a.m_time);
    const float speed = std::max(a.m_velocity.length(), b.m_velocity.length());
    return a.m_position.distance(b.m_position) > 2.0f * speed * dt + 1.0f;
}   // isJump

// ----------------------------------------------------------------------------
Sample interpolate(const Sample& a, const Sample& b, float f)
{
    if (isJump(a, b))
        return f < 0.5f ? a : b;
    Sample s = f < 0.5f ? a : b;
    s.m_time     = a.m_time + (b.m_time - a.m_time) * f;
    s.m_position = a.m_position.lerp(b.m_position, f);
    s.m_rotation = slerpRotation(a.m_rotation, b.m_rotation, f);
    s.m_velocity = a.m_velocity.lerp(b.m_velocity, f);
    s.m_gamma    = a.m_gamma + (b.m_gamma - a.m_gamma) * f;
    s.m_steer    = a.m_steer + (b.m_steer - a.m_steer) * f;
    return s;
}   // interpolate

// ----------------------------------------------------------------------------
Sample getSample(const KartRecord& record, double time)
{
    const std::deque<Sample>& samples = record.m_samples;
    if (time <= samples.front().m_time)
        return samples.front();
    if (time >= samples.back().m_time)
        return samples.back();
    const auto next = std::upper_bound(samples.begin(), samples.end(), time,
        [](double t, const Sample& s) { return t < s.m_time; });
    const Sample& b = *next;
    const Sample& a = *(next - 1);
    return interpolate(a, b, (float)((time - a.m_time) /
        (b.m_time - a.m_time)));
}   // getSample

// ----------------------------------------------------------------------------
/** Moves a kart. This only changes its scene node, which Kart::updateGraphics
 *  places again in the next frame of the race. */
void showKart(unsigned int id, const Sample& sample, bool visible)
{
    AbstractKart* kart = World::getWorld()->getKart(id);
    scene::ISceneNode* node = kart->getNode();
    KartRecord& record = g_records[id];
    // Negative when the replay starts again
    const float dt = std::max(0.0f, std::min(0.1f,
        (float)(sample.m_time - record.m_shown.m_time)));
    record.m_shown = sample;
    node->setVisible(visible && sample.m_visible);
    node->setPosition(Vec3(sample.m_position).toIrrVector());
    Vec3 hpr;
    hpr.setHPR(sample.m_rotation);
    node->setRotation(hpr.toIrrHPR());
    const float speed = sample.m_velocity.dot(
        btMatrix3x3(sample.m_rotation).getColumn(2));
    kart->getKartModel()->update(dt, speed * dt, sample.m_steer, speed, 0.0f);
}   // showKart

// ----------------------------------------------------------------------------
/** Returns how far the camera can be from a point in a direction. */
btVector3 findEye(const btVector3& from, const btVector3& to)
{
    btVector3 hit;
    const Material* material;
    if (!Track::getCurrentTrack()->getTriangleMesh().castRay(from, to, &hit,
                                                              &material))
        return to;
    return from.lerp(hit, 0.85f);
}   // findEye

// ----------------------------------------------------------------------------
/** Returns a time in seconds of the simulation like the other times of the race
 *  are displayed. */
core::stringw getClock(double time)
{
    return StringUtils::toWString(StringUtils::timeToString(
        (float)(time * Relativity::getRaceTimeScale()), 2));
}   // getClock

// ----------------------------------------------------------------------------
/** Returns the time of the track or the clock of the player at a shown time. */
double getClockTime(double time)
{
    if (g_state == AT_THE_LINE)
        return g_finish - g_clock_offset + time;
    // The player is at rest in its frame, so this is the time of its own clock
    const Kart* kart =
        dynamic_cast<const Kart*>(World::getWorld()->getKart(g_player));
    return time + (kart ? kart->getFinishProperTime() : 0.0);
}   // getClockTime

// ----------------------------------------------------------------------------
/** Returns how fast this is shown compared with the race. */
core::stringw getSlowMotion()
{
    return StringUtils::toWString(StringUtils::toString((int)std::round(
        g_rate * 100.0)) + "%");
}   // getSlowMotion

// ----------------------------------------------------------------------------
void setLength(double begin, double end)
{
    // The race is not shown at the speed at which it is simulated
    const double length = end - begin;
    g_rate = SLOW_MOTION / Relativity::getRaceTimeScale();
    g_rate = std::max(length / MAX_DURATION,
                      std::min(length / MIN_DURATION, g_rate));
    g_time = begin;
    g_end  = end;
    // The first frame can take longer and doesn't count
    g_last_real_time = 0.0;
    Log::info("PhotoFinish", "Show %.2f s to %.2f s in %.1f s, time scale %.2f.",
              begin, end, length / g_rate, Relativity::getRaceTimeScale());
}   // setLength

// ----------------------------------------------------------------------------
double getRecordEnd()
{
    return g_records[g_player].m_samples.back().m_time;
}   // getRecordEnd

// ----------------------------------------------------------------------------
core::stringw getName(int id)
{
    return World::getWorld()->getKart(id)->getController()->getName();
}   // getName

// ----------------------------------------------------------------------------
/** Adds the visible particles below a node. */
void findParticles(scene::ISceneNode* node,
                   std::vector<scene::ISceneNode*>* found)
{
    const core::array<scene::ISceneNode*>& children = node->getChildren();
    for (unsigned int i = 0; i < children.size(); i++)
    {
        if (dynamic_cast<STKParticle*>(children[i]))
            found->push_back(children[i]);
        findParticles(children[i], found);
    }
}   // findParticles

// ----------------------------------------------------------------------------
/** Shows everything again that was hidden by hideLeftOvers. */
void showLeftOvers()
{
    for (scene::ISceneNode* node : g_hidden_nodes)
    {
        node->setVisible(true);
        node->drop();
    }
    g_hidden_nodes.clear();
}   // showLeftOvers

// ----------------------------------------------------------------------------
/** Hides sparks of collisions, slipstreams, projectiles and explosions. They
 *  belong to the moment when the world stopped, not to the finish. */
void hideLeftOvers()
{
    std::vector<scene::ISceneNode*> nodes;
    for (unsigned int i = 0; i < World::getWorld()->getNumKarts(); i++)
    {
        AbstractKart* kart = World::getWorld()->getKart(i);
        findParticles(kart->getNode(), &nodes);
        if (kart->getSlipstream())
            kart->getSlipstream()->getNodes(&nodes);
    }
    ProjectileManager::get()->getNodes(&nodes);
    for (scene::ISceneNode* node : nodes)
    {
        if (!node->isVisible())
            continue;
        node->setVisible(false);
        node->grab();
        g_hidden_nodes.push_back(node);
    }
}   // hideLeftOvers

// ----------------------------------------------------------------------------
/** Hides effects that belong to the moment when the world stopped. */
void setEffectsPaused(AbstractKart* abstract_kart, bool paused)
{
    if (abstract_kart->getKartGFX())
        abstract_kart->getKartGFX()->setPaused(paused);
    Kart* kart = dynamic_cast<Kart*>(abstract_kart);
    if (kart && kart->getStarsEffect())
        kart->getStarsEffect()->setVisible(!paused);
}   // setEffectsPaused

// ----------------------------------------------------------------------------
void startAtTheLine()
{
    g_state = AT_THE_LINE;
    const btVector3& line = g_player_at_line.m_position;
    const btVector3 from = line + g_up;
    // A bit behind the line, looking towards the karts
    const btVector3 ahead = line + g_forward * 3.5f + g_up * 1.6f;
    const btVector3 right = findEye(from, ahead + g_right * 6.0f);
    const btVector3 left  = findEye(from, ahead - g_right * 6.0f);
    g_side = right.distance2(from) >= left.distance2(from) ? 1.0f : -1.0f;
    g_eye = g_side > 0.0f ? right : left;

    // The camera sees the finish when its light arrives
    const double delay = g_eye.distance(line) / g_track_c_light;
    const double record_end = getRecordEnd() - g_finish;
    setLength(delay - SHOW_BEFORE, std::min(record_end, delay + SHOW_AFTER));

    // The light that arrives first was emitted before that
    SP::clearKartHistories();
    World* world = World::getWorld();
    for (unsigned int i = 0; i < g_records.size(); i++)
    {
        const std::deque<Sample>& samples = g_records[i].m_samples;
        size_t begin = 0, end = 0;
        while (end < samples.size() &&
               samples[end].m_time < g_finish + g_time)
        {
            // As in the race, the light from before a jump is ignored.
            // Otherwise the kart could be seen only there, far from the line.
            if (end > 0 && isJump(samples[end - 1], samples[end]))
                begin = end;
            end++;
        }
        for (size_t j = begin; j < end; j++)
        {
            const Sample& s = samples[j];
            SP::addKartHistory(world->getKart(i)->getNode(), s.m_time,
                               s.m_position, s.m_rotation, s.m_velocity,
                               s.m_gamma, s.m_shielded);
        }
    }
    g_title = _("Photo finish");
    //I18N: In the replay of the finish. The values are two times, and the speed
    //I18N: compared with the race, like 15%
    g_clock_text = _("You crossed the line at %s, seen here at %s. Slow motion: "
        "%s", getClock(getClockTime(0.0)), getClock(getClockTime(delay)),
        getSlowMotion());
    g_text = _("Light needs time to get here, so distant karts are seen later.");
}   // startAtTheLine

// ----------------------------------------------------------------------------
/** \return False if there is no such frame. */
bool startPlayersFrame()
{
    const btVector3& v = g_player_at_line.m_velocity;
    const float beta = v.length() / g_c_light;
    // In a warp bubble it isn't an inertial frame, and at low speed the same
    // would be shown twice
    if (beta > 0.995f || beta < 0.1f || g_player_at_line.m_shielded)
        return false;
    g_state = PLAYERS_FRAME;
    SP::clearKartHistories();

    for (unsigned int i = 0; i < g_records.size(); i++)
    {
        KartRecord& r = g_records[i];
        r.m_path.clear();
        for (const Sample& s : r.m_samples)
        {
            r.m_path.push_back({ s.m_time - g_finish,
                                 s.m_position - g_player_at_line.m_position });
        }
    }

    // In a warp bubble the player can be faster than light, which would be
    // backwards in time in this frame. Only show the part around the line
    // before that. The recorded times are not perfectly smooth, so leave out
    // samples that would be a bit backwards, or the player would flicker.
    KartRecord& player = g_records[g_player];
    const double TOLERANCE = 0.01;
    size_t line = 0;
    while (line + 2 < player.m_path.size() &&
           player.m_path[line + 1].m_time < 0.0)
        line++;
    std::deque<size_t> shown(1, line);
    double first_shown =
        Relativity::getFrameTime(player.m_path[line], v, g_c_light);
    double last_shown = first_shown;
    for (size_t i = line + 1; i < player.m_path.size(); i++)
    {
        const double t =
            Relativity::getFrameTime(player.m_path[i], v, g_c_light);
        if (t < last_shown - TOLERANCE)
            break;
        if (t <= last_shown + 1.0e-5)
            continue;
        shown.push_back(i);
        last_shown = t;
    }
    for (size_t i = line; i > 0; i--)
    {
        const double t =
            Relativity::getFrameTime(player.m_path[i - 1], v, g_c_light);
        if (t > first_shown + TOLERANCE)
            break;
        if (t >= first_shown - 1.0e-5)
            continue;
        shown.push_front(i - 1);
        first_shown = t;
    }
    // Too short to see anything
    if (first_shown > -0.05 || last_shown < 0.05)
        return false;
    std::vector<Relativity::FrameEvent> path;
    std::deque<Sample> samples;
    for (size_t i : shown)
    {
        path.push_back(player.m_path[i]);
        samples.push_back(player.m_samples[i]);
    }
    player.m_path.swap(path);
    player.m_samples.swap(samples);

    // The same part of the race. The clock of the player shows less time for it
    // than that of the track.
    const double clock = std::sqrt(1.0 - beta * beta);
    setLength(std::max(-SHOW_BEFORE * clock, first_shown),
              std::min(SHOW_AFTER * clock, last_shown));

    //I18N: In the replay of the finish. The values are a time, and the speed
    //I18N: compared with the race, like 8%
    g_clock_text = _("At the line it shows %s. Slow motion: %s",
                     getClock(getClockTime(0.0)), getSlowMotion());
    g_title = _("The same moment in your frame");
    const float gamma = std::round(10.0f / std::sqrt(1.0f - beta * beta)) /
        10.0f;
    if (gamma > 1.05f)
    {
        //I18N: In the replay of the finish. %s is a number like 1.8
        g_text = _("You are at rest, and the road is %s times shorter.",
                   StringUtils::toString(gamma).c_str());
    }
    else
        g_text = _("You are at rest, and the line comes to you.");
    const Relativity::FrameEvent own = { 0.0, btVector3(0.0f, 0.0f, 0.0f) };
    for (unsigned int i = 0; i < g_records.size(); i++)
    {
        const KartRecord& r = g_records[i];
        // Where it crossed the line is only known while everything is recorded
        if ((int)i == g_player || r.m_finish_time < r.m_samples.front().m_time)
            continue;
        const Relativity::FrameEvent other = { r.m_finish_time - g_finish,
            getSample(r, r.m_finish_time).m_position -
            g_player_at_line.m_position };
        if (!Relativity::isOrderReversed(own, other, v, g_c_light))
            continue;
        //I18N: In the replay of the finish. %s is the name of a kart.
        g_text = _("You and %s were so close that your order is reversed here, "
                   "but not in the result.", getName(i));
    }
    return true;
}   // startPlayersFrame

// ----------------------------------------------------------------------------
/** Writes the state of the race to the log, which has to be the same before and
 *  after the replay. */
void logRace(const char* when)
{
    World* world = World::getWorld();
    double sum = 0.0;
    for (unsigned int i = 0; i < world->getNumKarts(); i++)
    {
        const AbstractKart* kart = world->getKart(i);
        const Vec3& xyz = kart->getXYZ();
        sum += (i + 1) * ((double)xyz.getX() + 3.0 * xyz.getY() +
            7.0 * xyz.getZ() + 11.0 * kart->getSpeed() +
            13.0 * kart->getFinishTime() + 17.0 * kart->getPosition());
    }
    Log::info("PhotoFinish", "%s: tick %d, time %.4f, karts %.6f.", when,
              world->getTicksSinceStart(), world->getTime(), sum);
}   // logRace

// ----------------------------------------------------------------------------
bool start()
{
    World* world = World::getWorld();
    if (!isSuitableRace() || world->hasRaceEndedEarly() ||
        g_finish < 0.0 || g_records.size() != world->getNumKarts())
        return false;
    for (const KartRecord& r : g_records)
    {
        if (r.m_samples.size() < 2)
            return false;
    }
    g_player_at_line = getSample(g_records[g_player], g_finish);
    if (g_player_at_line.m_velocity.length() < 0.5f)
        return false;
    // In a warp bubble the player is faster than its own light. The camera would
    // show an empty road, and then the kart for only a moment.
    for (const Sample& s : g_records[g_player].m_samples)
    {
        if (s.m_shielded && s.m_time > g_finish - WARP_BEFORE &&
            s.m_time <= g_finish)
        {
            Log::info("PhotoFinish", "Not shown, the player used the warp drive.");
            return false;
        }
    }
    g_c_light = g_player_at_line.m_c_light;
    g_track_c_light = Relativity::getConfiguredNormalCLight();

    const btMatrix3x3 rotation(g_player_at_line.m_rotation);
    g_up      = rotation.getColumn(1).normalized();
    g_forward = g_player_at_line.m_velocity;
    g_forward = (g_forward - g_up * g_forward.dot(g_up)).normalized();
    g_right   = g_up.cross(g_forward);

    scene::ICameraSceneNode* camera =
        Camera::getCamera(0)->getCameraSceneNode();
    g_saved_camera = { camera->getPosition(), camera->getTarget(),
        camera->getUpVector(), camera->getFOV(), camera->getNearValue() };
    for (unsigned int i = 0; i < g_records.size(); i++)
    {
        AbstractKart* kart = world->getKart(i);
        KartRecord& r = g_records[i];
        r.m_shown = r.m_samples.front();
        r.m_was_visible = kart->getNode()->isVisible();
        // Nobody celebrates before the line
        r.m_animation = kart->getKartModel()->getAnimation();
        if (!kart->isGhostKart())
            kart->getKartModel()->setAnimation(KartModel::AF_DEFAULT);
        // Particles would stay behind where the karts really are
        setEffectsPaused(kart, true);
    }
    hideLeftOvers();
    logRace("Start");
    SFXManager::get()->pauseAll();
    g_skip = false;
    startAtTheLine();
    return true;
}   // start

// ----------------------------------------------------------------------------
void stop()
{
    g_state = DONE;
    logRace("End");
    World* world = World::getWorld();
    for (unsigned int i = 0; i < g_records.size(); i++)
    {
        AbstractKart* kart = world->getKart(i);
        kart->getNode()->setVisible(g_records[i].m_was_visible);
        if (!kart->isGhostKart())
            kart->getKartModel()->setAnimation(g_records[i].m_animation);
        setEffectsPaused(kart, false);
    }
    showLeftOvers();
    SP::clearKartHistories();
    scene::ICameraSceneNode* camera =
        Camera::getCamera(0)->getCameraSceneNode();
    camera->setViewMatrixAffector(core::matrix4());
    camera->setPosition(g_saved_camera.m_position);
    camera->setTarget(g_saved_camera.m_target);
    camera->setUpVector(g_saved_camera.m_up);
    camera->setFOV(g_saved_camera.m_fov);
    camera->setNearValue(g_saved_camera.m_near);
    SFXManager::get()->resumeAll();
    g_records.clear();
}   // stop

// ----------------------------------------------------------------------------
void showAtTheLine()
{
    for (unsigned int i = 0; i < g_records.size(); i++)
    {
        // The renderer finds out when the light was emitted
        showKart(i, getSample(g_records[i], g_finish + g_time),
                 !World::getWorld()->getKart(i)->isGhostKart());
    }
    scene::ICameraSceneNode* camera =
        Camera::getCamera(0)->getCameraSceneNode();
    camera->setViewMatrixAffector(core::matrix4());
    camera->setPosition(Vec3(g_eye).toIrrVector());
    camera->setTarget(Vec3(g_player_at_line.m_position - g_forward * 1.5f +
        g_up * 0.5f).toIrrVector());
    camera->setUpVector(Vec3(g_up).toIrrVector());
    camera->setFOV(1.1f);
    camera->setNearValue(0.3f);
}   // showAtTheLine

// ----------------------------------------------------------------------------
core::matrix4 toMatrix(const btMatrix3x3& basis, const btVector3& origin)
{
    core::matrix4 m;
    btScalar gl[16];
    btTransform(basis, origin).getOpenGLMatrix(gl);
    for (int i = 0; i < 16; i++)
        m[i] = gl[i];
    return m;
}   // toMatrix

// ----------------------------------------------------------------------------
/** At one time of the player's frame each part of the track is at a different
 *  time, but it doesn't move, so it can be drawn as usual. The karts are drawn
 *  where they are on the track at that time of the player's frame. Then the view
 *  matrix contracts everything, and moves it past the player. */
void showPlayersFrame()
{
    const btVector3& line = g_player_at_line.m_position;
    const btVector3& v    = g_player_at_line.m_velocity;
    btVector3 player(0.0f, 0.0f, 0.0f);
    const btMatrix3x3 contraction =
        Relativity::getFrameContraction(v, g_c_light);
    const btVector3 moved = v * (float)g_time;

    for (unsigned int i = 0; i < g_records.size(); i++)
    {
        KartRecord& r = g_records[i];
        size_t segment = 0;
        float fraction = 0.0f;
        const bool found = Relativity::findFrameTime(r.m_path, v, g_c_light,
            g_time, &segment, &fraction);
        const Sample s = found ? interpolate(r.m_samples[segment],
            r.m_samples[segment + 1], fraction) : r.m_shown;
        showKart(i, s, found && !World::getWorld()->getKart(i)->isGhostKart());
        // Nothing moves inside of a warp bubble
        const bool moves = !s.m_shielded &&
            s.m_velocity.length() < 0.999f * g_c_light;
        // One length along its velocity is only exact if it drives parallel to
        // the player. Otherwise it is contracted along the velocity relative to
        // the player, which is about the same close to the line.
        r.m_stretch = moves && s.m_velocity.length() > 0.1f ?
            (Relativity::getSimultaneousShape(s.m_velocity, v, g_c_light) *
            s.m_velocity.normalized()).length() : 1.0f;
        // The shader gets 2 + this as a 16-bit float, and 2 is no length
        r.m_stretch = std::max(0.01f, std::min(8.0f, r.m_stretch));
        if ((int)i == g_player && found)
            player = contraction * (s.m_position - line) - moved;
    }

    // Relative to the player in its own frame
    const btVector3 target = player + g_up * 0.4f + g_forward * 1.0f;
    const btVector3 eye = player + g_right * (g_side * 3.4f) + g_up * 2.9f -
        g_forward * 4.4f;
    // The same as places on the track
    const btMatrix3x3 expansion =
        Relativity::getFrameContraction(v, g_c_light, true);
    const core::vector3df track_eye =
        Vec3(line + expansion * (eye + moved)).toIrrVector();
    const core::vector3df track_target =
        Vec3(line + expansion * (target + moved)).toIrrVector();
    const core::vector3df up = Vec3(g_up).toIrrVector();

    scene::ICameraSceneNode* camera =
        Camera::getCamera(0)->getCameraSceneNode();
    camera->setPosition(track_eye);
    camera->setTarget(track_target);
    camera->setUpVector(up);
    camera->setFOV(1.2f);
    camera->setNearValue(0.3f);

    core::matrix4 frame_view, track_view, inverse;
    frame_view.buildCameraLookAtMatrixLH(Vec3(eye).toIrrVector(),
                                         Vec3(target).toIrrVector(), up);
    track_view.buildCameraLookAtMatrixLH(track_eye, track_target, up);
    track_view.getInverse(inverse);
    camera->setViewMatrixAffector(inverse * frame_view *
        toMatrix(contraction, -(contraction * line) - moved));
}   // showPlayersFrame

}   // anonymous namespace

// ----------------------------------------------------------------------------
void reset()
{
    if (isPlaying())
        SFXManager::get()->resumeAll();
    showLeftOvers();
    g_records.clear();
    g_state = RECORDING;
    g_finish = -1.0;
    g_player = -1;
    g_skip = false;
}   // reset

// ----------------------------------------------------------------------------
void record()
{
    World* world = World::getWorld();
    if (g_state != RECORDING || !isSuitableRace())
        return;
    if (world->getPhase() != WorldStatus::RACE_PHASE &&
        world->getPhase() != WorldStatus::DELAY_FINISH_PHASE)
        return;
    const double now = getRaceTime();
    if (g_finish >= 0.0 && now > g_finish + RECORD_AFTER)
        return;
    g_records.resize(world->getNumKarts());
    g_player = world->getLocalPlayerKart(0)->getWorldKartId();
    for (unsigned int i = 0; i < g_records.size(); i++)
    {
        const AbstractKart* kart = world->getKart(i);
        std::deque<Sample>& samples = g_records[i].m_samples;
        const scene::ISceneNode* node = kart->getNode();
        if (!node || (!samples.empty() && now < samples.back().m_time + 1.0e-4))
            continue;
        Sample s;
        s.m_time = now;
        const core::matrix4 m = node->getRelativeTransformation();
        s.m_position = btVector3(m[12], m[13], m[14]);
        const core::vector3df size = m.getScale();
        if (size.X <= 0.0f || size.Y <= 0.0f || size.Z <= 0.0f)
            continue;
        btMatrix3x3(m[0] / size.X, m[4] / size.Y, m[8] / size.Z,
                    m[1] / size.X, m[5] / size.Y, m[9] / size.Z,
                    m[2] / size.X, m[6] / size.Y, m[10] / size.Z)
            .getRotation(s.m_rotation);
        s.m_velocity = btVector3(0.0f, 0.0f, 0.0f);
        s.m_gamma    = 1.0f;
        s.m_c_light  = Relativity::getPhysicsCLightForKart(kart);
        if (const Kart* k = dynamic_cast<const Kart*>(kart))
        {
            s.m_velocity = k->getRelativisticState().m_coordinate_velocity;
            s.m_gamma    = (float)k->getRelativisticState().m_gamma;
        }
        s.m_steer    = kart->getSteerPercent();
        s.m_shielded = kart->isShielded();
        s.m_visible  = node->isVisible();
        samples.push_back(s);
        while (g_finish < 0.0 && samples.size() > 2 &&
               now - samples[1].m_time > RECORD_BEFORE)
            samples.pop_front();
    }
}   // record

// ----------------------------------------------------------------------------
void onFinish(const AbstractKart* kart, float finish_time)
{
    const unsigned int id = kart->getWorldKartId();
    if (g_state != RECORDING || id >= g_records.size() || kart->isGhostKart())
        return;
    World* world = World::getWorld();
    // From the clock of the race, which is the time of the track for all karts,
    // to the time since the start
    g_clock_offset = stk_config->ticks2Time(world->getTicksSinceStart()) -
        (double)world->getTime();
    const double time = finish_time + g_clock_offset;
    g_records[id].m_finish_time = time;
    if ((int)id == g_player)
        g_finish = time;
}   // onFinish

// ----------------------------------------------------------------------------
bool update()
{
    if (g_state == RECORDING && !start())
        g_state = DONE;
    if (g_state == DONE)
        return false;
    if (!g_skip && g_time < g_end)
        return true;
    if (!g_skip && g_state == AT_THE_LINE && startPlayersFrame())
        return true;
    stop();
    return false;
}   // update

// ----------------------------------------------------------------------------
bool isPlaying()
{
    return g_state == AT_THE_LINE || g_state == PLAYERS_FRAME;
}   // isPlaying

// ----------------------------------------------------------------------------
bool handleInput(const SEvent& event)
{
    // A key that is held down when the race ends is repeated, but it was not
    // pressed to skip this
    static std::set<int> keys;
    bool pressed = false;
    if (event.EventType == EET_KEY_INPUT_EVENT)
    {
        if (event.KeyInput.PressedDown)
            pressed = keys.insert((int)event.KeyInput.Key).second;
        else
            keys.erase((int)event.KeyInput.Key);
    }
    else if (event.EventType == EET_MOUSE_INPUT_EVENT)
        pressed = event.MouseInput.Event == EMIE_LMOUSE_PRESSED_DOWN;
    else if (event.EventType == EET_TOUCH_INPUT_EVENT)
        pressed = event.TouchInput.Event == ETIE_PRESSED_DOWN;
    return pressed && handleButton();
}   // handleInput

// ----------------------------------------------------------------------------
bool handleButton()
{
    if (!isPlaying())
        return false;
    g_skip = true;
    return true;
}   // handleButton

// ----------------------------------------------------------------------------
void updateGraphics()
{
    // The clock has to run at a constant rate, also with a low frame rate
    const double now = StkTime::getRealTime();
    if (g_last_real_time > 0.0)
    {
        g_time = std::min(g_end, g_time + g_rate *
            std::max(0.0, std::min(1.0, now - g_last_real_time)));
    }
    g_last_real_time = now;
    if (g_state == AT_THE_LINE)
        showAtTheLine();
    else
        showPlayersFrame();
}   // updateGraphics

// ----------------------------------------------------------------------------
void renderCaption()
{
    const core::dimension2du& screen = irr_driver->getActualScreenSize();
    const int width = screen.Width, height = screen.Height;
    gui::ScalableFont* font  = GUIEngine::getFont();
    gui::ScalableFont* title = GUIEngine::getTitleFont();
    const int line = GUIEngine::getFontHeight();
    const int title_height = GUIEngine::getTitleFontHeight() + line / 2;
    const int top = title_height + line * 9 / 4;
    const int bottom = line * 3 / 2;
    const video::SColor black(170, 0, 0, 0), white(255, 255, 255, 255),
        grey(255, 190, 190, 190), yellow(255, 255, 220, 100);
    GL32_draw2DRectangle(black, core::recti(0, 0, width, top));
    GL32_draw2DRectangle(black, core::recti(0, height - bottom, width, height));

    const auto draw = [](gui::ScalableFont* f, const core::stringw& text, int x,
                         int w, int y, int h, const video::SColor& color)
    {
        // Long translations have to fit, too
        const float size = (float)f->getDimension(text.c_str()).Width;
        const float scale = f->getScale();
        if (size > w * 0.96f)
            f->setScale(scale * w * 0.96f / size);
        f->draw(text, core::recti(x, y, x + w, y + h), color, true, true);
        f->setScale(scale);
    };
    draw(title, g_title, 0, width, 0, title_height, yellow);
    core::stringw clock = getClock(getClockTime(g_time));
    if (g_state == AT_THE_LINE)
    {
        //I18N: In the replay of the finish. %s is the time of a clock at rest.
        clock = _("Track time %s", clock);
    }
    else
    {
        //I18N: In the replay of the finish. %s is the time of the clock on the
        //I18N: kart of the player.
        clock = _("Kart time %s", clock);
    }
    // Running digits must not move the rest of the text
    core::stringw widest = clock;
    for (u32 i = 0; i < widest.size(); i++)
    {
        if (widest[i] >= L'0' && widest[i] <= L'9')
            widest[i] = L'0';
    }
    const int clock_width = (int)font->getDimension(widest.c_str()).Width;
    font->draw(clock, core::recti((width - clock_width) / 2, title_height,
        width, title_height + line), white, false, true);
    draw(font, g_clock_text, 0, width, title_height + line, line, grey);
    const int side = width / 5;
    draw(font, g_text, side, width - 2 * side, height - bottom, bottom, white);
    draw(font, _("Press any button to skip"), width - side, side, height - bottom,
         bottom, grey);
}   // renderCaption

// ----------------------------------------------------------------------------
double getDrawnTime()
{
    return g_finish + g_time;
}   // getDrawnTime

// ----------------------------------------------------------------------------
float getLightSpeed()
{
    return g_track_c_light;
}   // getLightSpeed

// ----------------------------------------------------------------------------
bool showsLight()
{
    return g_state == AT_THE_LINE;
}   // showsLight

// ----------------------------------------------------------------------------
void getKartMotion(const AbstractKart* kart, btVector3* velocity, float* gamma,
                   bool* shielded)
{
    if (kart->getWorldKartId() >= g_records.size())
        return;
    const Sample& s = g_records[kart->getWorldKartId()].m_shown;
    *velocity = s.m_velocity;
    *gamma    = s.m_gamma;
    *shielded = s.m_shielded;
}   // getKartMotion

// ----------------------------------------------------------------------------
bool getKartShape(const scene::ISceneNode* node, btVector3* centre,
                  btVector3* direction, float* stretch)
{
    World* world = World::getWorld();
    if (g_state != PLAYERS_FRAME || !node || !world)
        return false;
    for (unsigned int i = 0; i < g_records.size(); i++)
    {
        if (world->getKart(i)->getNode() != node)
            continue;
        const KartRecord& r = g_records[i];
        const float speed = r.m_shown.m_velocity.length();
        *centre    = r.m_shown.m_position;
        *direction = speed > 0.1f ? r.m_shown.m_velocity / speed :
                                    btVector3(0.0f, 0.0f, 1.0f);
        *stretch   = r.m_stretch;
        return true;
    }
    return false;
}   // getKartShape

}   // namespace PhotoFinish

#endif
