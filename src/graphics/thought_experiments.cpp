//  Minkowski Kart - Einstein's thought experiments next to the road
//
//  This program is free software; you can redistribute it and/or
//  modify it under the terms of the GNU General Public License
//  as published by the Free Software Foundation; either version 3
//  of the License, or (at your option) any later version.

#ifndef SERVER_ONLY

#include "graphics/thought_experiments.hpp"

#include "config/stk_config.hpp"
#include "config/user_config.hpp"
#include "graphics/camera/camera.hpp"
#include "graphics/flash_scale.hpp"
#include "graphics/glow_mesh.hpp"
#include "graphics/irr_driver.hpp"
#include "graphics/sp/sp_base.hpp"
#include "io/xml_node.hpp"
#include "karts/kart.hpp"
#include "modes/world.hpp"
#include "relativity/relativity_math.hpp"
#include "utils/log.hpp"

#include <ICameraSceneNode.h>
#include <ISceneNode.h>
#include <matrix4.h>

#include <algorithm>
#include <cmath>

using namespace irr;

namespace
{
    /** Nothing further away than this is drawn, except lightning. */
    const float MAX_DISTANCE = 260.0f;
    /** Ladder and train are never faster than this (m/s), so that they can still be
     *  seen when light is fast. Then they are hardly contracted. */
    const double MAX_SPEED = 36.0;
    /** A light clock can't be followed with fast light. It shows the whole beam. */
    const double MAX_PULSE_SPEED = 80.0;
    /** How much of the way of the light is drawn, in seconds. */
    const double TRAIL_TIME = 1.1;
    /** The ends of the scale of the traffic light (nm). */
    const double SCALE_MIN = 50.0, SCALE_MAX = 5000.0;
    /** How long a lightning is seen, in seconds. */
    const double STRIKE_TIME = 0.45;

    // ------------------------------------------------------------------------
    /** Axes have to be orthogonal and of length 1. scale is along them. */
    void place(scene::ISceneNode* node, const Vec3& xyz, const Vec3& x,
               const Vec3& y, const Vec3& z, const Vec3& scale)
    {
        core::matrix4 m;
        for (int i = 0; i < 3; i++)
        {
            m[i]     = x[i];
            m[4 + i] = y[i];
            m[8 + i] = z[i];
        }
        node->setPosition(xyz.toIrrVector());
        node->setRotation(m.getRotationDegrees());
        node->setScale(scale.toIrrVector());
        node->updateAbsolutePosition();
    }   // place

    // ------------------------------------------------------------------------
    /** The colour of light with this wavelength (nm). What can't be seen is a weak
     *  violet or a weak dark red. */
    video::SColorf getColor(double nm)
    {
        struct Step { double m_nm; float m_r, m_g, m_b; };
        static const Step STEPS[] =
        {
            { 250.0, 0.10f, 0.00f, 0.22f }, { 380.0, 0.25f, 0.00f, 0.50f },
            { 420.0, 0.45f, 0.00f, 1.00f }, { 460.0, 0.05f, 0.15f, 1.00f },
            { 490.0, 0.00f, 0.85f, 1.00f }, { 530.0, 0.05f, 1.00f, 0.10f },
            { 580.0, 1.00f, 0.90f, 0.00f }, { 610.0, 1.00f, 0.42f, 0.00f },
            { 640.0, 1.00f, 0.04f, 0.02f }, { 700.0, 0.85f, 0.00f, 0.00f },
            { 780.0, 0.35f, 0.00f, 0.00f }, { 1200.0, 0.14f, 0.00f, 0.00f }
        };
        const int count = sizeof(STEPS) / sizeof(STEPS[0]);
        int i = 0;
        while (i < count - 2 && STEPS[i + 1].m_nm < nm)
            i++;
        const Step& a = STEPS[i];
        const Step& b = STEPS[i + 1];
        return GlowMesh::mix(video::SColorf(a.m_r, a.m_g, a.m_b),
            video::SColorf(b.m_r, b.m_g, b.m_b),
            (float)((nm - a.m_nm) / (b.m_nm - a.m_nm)));
    }   // getColor

    // ------------------------------------------------------------------------
    /** A number from -1 to 1 that always is the same for the same i and j. */
    float getNoise(int i, int j)
    {
        const float x = std::sin(i * 127.1f + j * 311.7f) * 43758.547f;
        return 2.0f * (x - std::floor(x)) - 1.0f;
    }   // getNoise
}   // namespace

// ============================================================================
ThoughtExperiments::ThoughtExperiments(const std::vector<XMLNode*>& nodes,
                                       const std::string& folder)
{
    auto get = [](const XMLNode& node, const char* name)
    {
        core::vector3df v;
        if (!node.get(name, &v))
            Log::warn("ThoughtExperiments", "'%s' is missing.", name);
        return Vec3(v);
    };
    for (const XMLNode* node : nodes)
    {
        std::string type;
        node->get("type", &type);
        if (type == "light-clock")
        {
            LightClock c = { get(*node, "xyz"), 5.0f };
            node->get("height", &c.m_height);
            m_light_clocks.push_back(c);
        }
        else if (type == "clock")
        {
            Clock c;
            c.m_xyz = get(*node, "xyz");
            c.m_forward = get(*node, "forward").normalized();
            c.m_scale = 1.0f;
            node->get("scale", &c.m_scale);
            std::string shows;
            node->get("shows", &shows);
            c.m_is_driver = shows == "driver";
            c.m_second = load(*node, "second", folder);
            c.m_minute = load(*node, "minute", folder);
            m_clocks.push_back(c);
        }
        else if (type == "traffic-light")
        {
            TrafficLight l = { get(*node, "xyz"), get(*node, "scale-from"),
                               get(*node, "scale-to"), 0.8f, 650.0f };
            node->get("radius", &l.m_radius);
            node->get("wavelength", &l.m_wavelength);
            m_traffic_lights.push_back(l);
        }
        else if (type == "order")
        {
            Order o = { { get(*node, "front"), get(*node, "same"),
                          get(*node, "back") },
                        get(*node, "direction").normalized() };
            m_orders.push_back(o);
        }
        else if (type == "runner")
        {
            Runner r;
            r.m_from = get(*node, "from");
            const Vec3 way = get(*node, "to") - r.m_from;
            r.m_way = way.length();
            r.m_direction = way.normalized();
            float length = 10.0f, beta = 0.5f, pause = 2.0f;
            r.m_strikes = 0;
            r.m_index = 0;
            r.m_count = 1;
            node->get("length",  &length);
            node->get("beta",    &beta);
            node->get("pause",   &pause);
            node->get("strikes", &r.m_strikes);
            node->get("count",   &r.m_count);
            r.m_count = std::max(1, r.m_count);
            r.m_length = length;
            r.m_beta   = beta;
            r.m_pause  = pause;
            for (unsigned int i = 0; i < node->getNumNodes(); i++)
            {
                const XMLNode* child = node->getNode(i);
                if (child->getName() == "part")
                {
                    Part p = { load(*child, "model", folder), 0.0f, 1.0f };
                    child->get("at", &p.m_at);
                    child->get("length", &p.m_length);
                    r.m_parts.push_back(p);
                }
                else if (child->getName() == "door")
                {
                    Door d = { load(*child, "model", folder),
                               get(*child, "xyz"), 3.0f };
                    child->get("drop", &d.m_drop);
                    r.m_doors.push_back(d);
                }
            }
            m_runners.push_back(r);
            // The others only differ in their time
            for (r.m_index = 1; r.m_index < r.m_count; r.m_index++)
            {
                r.m_parts.clear();
                r.m_doors.clear();
                for (unsigned int i = 0; i < node->getNumNodes(); i++)
                {
                    const XMLNode* child = node->getNode(i);
                    if (child->getName() != "part")
                        continue;
                    Part p = { load(*child, "model", folder), 0.0f, 1.0f };
                    child->get("at", &p.m_at);
                    child->get("length", &p.m_length);
                    r.m_parts.push_back(p);
                }
                m_runners.push_back(r);
            }
        }
        else
            Log::warn("ThoughtExperiments", "Unknown type '%s'.", type.c_str());
    }
}   // ThoughtExperiments

// ----------------------------------------------------------------------------
ThoughtExperiments::~ThoughtExperiments()
{
    auto remove = [](scene::ISceneNode* node)
    {
        if (!node)
            return;
        SP::unregisterAnimatedTrackNode(node);
        irr_driver->removeNode(node);
    };
    for (Clock& c : m_clocks)
    {
        remove(c.m_second);
        remove(c.m_minute);
    }
    for (Runner& r : m_runners)
    {
        for (Part& p : r.m_parts)
            remove(p.m_node);
        for (Door& d : r.m_doors)
            remove(d.m_node);
    }
}   // ~ThoughtExperiments

// ----------------------------------------------------------------------------
scene::ISceneNode* ThoughtExperiments::load(const XMLNode& node,
                                            const char* attribute,
                                            const std::string& folder)
{
    std::string model;
    node.get(attribute, &model);
    scene::IMesh* mesh = irr_driver->getMesh(folder + model);
    if (!mesh)
    {
        Log::warn("ThoughtExperiments", "Model '%s' not found.", model.c_str());
        return NULL;
    }
    if (std::find(m_meshes.begin(), m_meshes.end(), mesh) == m_meshes.end())
        m_meshes.push_back(mesh);
    scene::ISceneNode* result = irr_driver->addMesh(mesh, model);
    // The places already contain the way of the light
    SP::registerAnimatedTrackNode(result);
    result->setVisible(false);
    return result;
}   // load

// ----------------------------------------------------------------------------
/** How long the light from xyz needs to the camera. */
double ThoughtExperiments::Observer::getDelay(const Vec3& xyz) const
{
    return (xyz - m_eye).length() / m_c_light;
}   // getDelay

// ----------------------------------------------------------------------------
ThoughtExperiments::Observer
    ThoughtExperiments::getObserver(Camera* camera) const
{
    World* world = World::getWorld();
    Observer o;
    o.m_eye = Vec3(camera->getCameraSceneNode()->getPosition());
    o.m_kart = camera->getKart();
    o.m_velocity = Vec3(0.0f, 0.0f, 0.0f);
    // The karts are drawn between two steps of the physics, and so is this
    o.m_now = stk_config->ticks2Time(world->getSceneryTicks()) +
        SP::getDrawnWorldTime() -
        stk_config->ticks2Time(world->getTicksSinceStart());
    o.m_c_light = Relativity::isEnabled() ?
        std::max(1.0, (double)Relativity::getConfiguredNormalCLight()) : 1.0e6;
    const Kart* kart = dynamic_cast<const Kart*>(o.m_kart);
    if (kart && !camera->isStanding())
        o.m_velocity = kart->getRelativisticState().m_coordinate_velocity;
    const float limit = (float)(0.995 * o.m_c_light);
    if (o.m_velocity.length() > limit)
        o.m_velocity *= limit / o.m_velocity.length();
    return o;
}   // getObserver

// ----------------------------------------------------------------------------
ThoughtExperiments::Motion
    ThoughtExperiments::getMotion(const Runner& runner, double c_light)
{
    Motion m;
    m.m_speed = std::min(runner.m_beta * c_light, MAX_SPEED);
    const double beta = m.m_speed / c_light;
    m.m_gamma = 1.0 / std::sqrt(1.0 - beta * beta);
    m.m_half = 0.5 * runner.m_length / m.m_gamma;
    // From where its front appears to where its back disappears
    m.m_period = (runner.m_way + 2.0 * m.m_half) / m.m_speed + runner.m_pause;
    return m;
}   // getMotion

// ----------------------------------------------------------------------------
/** Finds where the camera sees a point of a runner.
 *  \param at Metres in front of its middle, measured on the runner itself.
 *  \param place Is set to the metres from the start of the way.
 *  \return False if nothing is there: the rest of its way is hidden. */
bool ThoughtExperiments::findEnd(const Runner& runner, const Motion& motion,
                                 const Observer& observer, double at,
                                 double* place)
{
    const double c = observer.m_c_light, v = motion.m_speed;
    const double offset = at / motion.m_gamma - motion.m_half;
    const double clock = observer.m_now -
        motion.m_period * runner.m_index / runner.m_count;
    const int last = (int)std::floor(clock / motion.m_period);
    // Light from far away may still show the runner of some time ago
    for (int k = last; k >= last - 4; k--)
    {
        const double now = offset + v * (clock - k * motion.m_period);
        const Vec3 r = runner.m_from + runner.m_direction * (float)now -
            observer.m_eye;
        const double b = v * r.dot(runner.m_direction);
        const double a = c * c - v * v;
        const double delay =
            (-b + std::sqrt(b * b + a * (double)r.length2())) / a;
        if (clock - delay < k * motion.m_period)
            continue;
        *place = now - v * delay;
        return *place >= 0.0 && *place <= runner.m_way;
    }
    return false;
}   // findEnd

// ----------------------------------------------------------------------------
/** The pulse goes up and down between two mirrors. Who drives past sees that it
 *  also moves backwards: for the driver its way is a longer zigzag line, although
 *  light is as fast as always. So each tick of the clock takes longer. The line is
 *  this way, at rest for the driver. */
void ThoughtExperiments::drawLightClock(GlowMesh* glow, const LightClock& clock,
                                        const Observer& observer) const
{
    const video::SColorf color(1.0f, 0.86f, 0.35f);
    const double c = observer.m_c_light;
    auto get_place = [&clock](double y)
        { return Vec3(clock.m_xyz + Vec3(0.0f, (float)y, 0.0f)); };
    std::vector<GlowMesh::Point> ribbon;
    if (c > MAX_PULSE_SPEED)
    {
        for (int i = 0; i <= 4; i++)
            ribbon.push_back({ get_place(clock.m_height * i / 4.0).toIrrVector(),
                               0.10f, color });
        glow->addRibbon(ribbon, 0.7f);
        return;
    }
    const double leg = clock.m_height / c;      // time from mirror to mirror
    auto get_height = [&](double time)
    {
        const double f = time / (2.0 * leg);
        const double x = 2.0 * (f - std::floor(f));
        return clock.m_height * (x < 1.0 ? x : 2.0 - x);
    };
    double seen = observer.m_now;
    for (int i = 0; i < 16; i++)
        seen = observer.m_now - observer.getDelay(get_place(get_height(seen)));

    // All corners, and some points between them
    const double step = leg / 4.0;
    double time = seen;
    while (time > seen - TRAIL_TIME && ribbon.size() < 80)
    {
        const double age = seen - time;
        const float fade = (float)(1.0 - age / TRAIL_TIME);
        const Vec3 p = get_place(get_height(time)) +
            observer.m_velocity * (float)age;
        ribbon.push_back({ p.toIrrVector(), 0.05f + 0.06f * fade,
            video::SColorf(color.r * fade, color.g * fade, color.b * fade) });
        // To the next multiple of step
        time = step * (std::ceil(time / step - 1.0e-6) - 1.0);
    }
    glow->addRibbon(ribbon, 0.95f);
    glow->addFlare(get_place(get_height(seen)).toIrrVector(), 0.9f, color, 1.0f,
        0.4f);
}   // drawLightClock

// ----------------------------------------------------------------------------
/** The lamp is red. Who drives towards it receives more waves per second. */
void ThoughtExperiments::drawTrafficLight(GlowMesh* glow,
                                          const TrafficLight& light,
                                          const Observer& observer) const
{
    const Vec3 ray = (observer.m_eye - light.m_xyz).normalized();
    const Vec3 beta = observer.m_velocity / (float)observer.m_c_light;
    const double gamma = 1.0 / std::sqrt(1.0 - (double)beta.length2());
    const double nm = light.m_wavelength / (gamma * (1.0 - beta.dot(ray)));
    // If the colours of everything are shifted, this one is, too
    const video::SColorf color = getColor(
        UserConfigParams::m_relativity_true_doppler ? light.m_wavelength : nm);
    for (int i = 0; i < 3; i++)
        glow->addFlare(light.m_xyz.toIrrVector(), light.m_radius * 1.5f, color,
            1.0f, 0.39f * i);

    const double f = std::max(0.0, std::min(1.0,
        std::log(nm / SCALE_MIN) / std::log(SCALE_MAX / SCALE_MIN)));
    const Vec3 mark = light.m_scale_from +
        (light.m_scale_to - light.m_scale_from) * (float)f;
    const float size = 0.045f * (light.m_scale_to - light.m_scale_from).length();
    std::vector<GlowMesh::Point> ribbon;
    for (int i = -2; i <= 2; i++)
        ribbon.push_back({ Vec3(mark + Vec3(0.0f, size * i, 0.0f)).toIrrVector(),
                           size * 0.35f, video::SColorf(1.0f, 1.0f, 1.0f) });
    glow->addRibbon(ribbon, 1.0f);
}   // drawTrafficLight

// ----------------------------------------------------------------------------
/** Both ends of the train are struck at the same time for somebody at the side of
 *  the road. For who moves forwards the front one was first, whatever is seen. */
void ThoughtExperiments::drawOrder(GlowMesh* glow, const Order& order,
                                   const Observer& observer) const
{
    const double beta =
        observer.m_velocity.dot(order.m_direction) / observer.m_c_light;
    const int lamp = beta > 0.05 ? 0 : beta < -0.05 ? 2 : 1;
    const video::SColorf color = lamp == 1 ? video::SColorf(0.2f, 1.0f, 0.3f) :
        video::SColorf(1.0f, 0.6f, 0.1f);
    for (int i = 0; i < 2; i++)
        glow->addFlare(order.m_lamps[lamp].toIrrVector(), 1.0f, color, 1.0f,
            0.39f * i);
}   // drawOrder

// ----------------------------------------------------------------------------
void ThoughtExperiments::drawStrikes(GlowMesh* glow, const Runner& runner,
                                     const Observer& observer) const
{
    const Motion m = getMotion(runner, observer.m_c_light);
    const video::SColorf color(0.72f, 0.80f, 1.0f);
    const double clock = observer.m_now - m.m_period * runner.m_index /
        runner.m_count;
    const int last = (int)std::floor(clock / m.m_period);
    std::vector<GlowMesh::Point> ribbon;
    for (int k = last; k >= last - 4; k--)
    {
        for (int i = 0; i < runner.m_strikes; i++)
        {
            // Where the middle of the train is, and when
            const double middle = runner.m_way * (i + 1) / (runner.m_strikes + 1);
            const double time =
                k * m.m_period + (middle + m.m_half) / m.m_speed;
            for (int end = -1; end <= 1; end += 2)
            {
                const Vec3 foot = runner.m_from +
                    runner.m_direction * (float)(middle + end * m.m_half) +
                    Vec3(0.0f, 3.2f, 0.0f);
                const double age =
                    clock - observer.getDelay(foot) - time;
                if (age < 0.0 || age > STRIKE_TIME)
                    continue;
                const float left = (float)(1.0 - age / STRIKE_TIME);
                const float brightness = getFlashScale() * left;
                const int seed =
                    (k * 4 + runner.m_index) * 16 + i * 2 + (end + 1) / 2;
                ribbon.clear();
                for (int j = 0; j <= 18; j++)
                {
                    const float wild = j == 0 ? 0.0f : 1.9f;
                    ribbon.push_back({ Vec3(foot + Vec3(wild * getNoise(seed, j),
                        2.6f * j, wild * getNoise(seed, j + 50))).toIrrVector(),
                        0.35f, color });
                }
                glow->addRibbon(ribbon, brightness);
                glow->addFlare(foot.toIrrVector(), 3.0f, color, brightness,
                    0.2f);
            }
        }
    }
}   // drawStrikes

// ----------------------------------------------------------------------------
/** Computes the light for each camera. */
void ThoughtExperiments::updateGraphics()
{
    const unsigned int count = Camera::getNumCameras();
    while (m_glow.size() < count)
        m_glow.emplace_back(new GlowMesh(6000));
    for (unsigned int i = 0; i < count; i++)
    {
        GlowMesh* glow = m_glow[i].get();
        const Observer o = getObserver(Camera::getCamera(i));
        auto is_near = [&o](const Vec3& xyz)
            { return (xyz - o.m_eye).length() < MAX_DISTANCE; };
        glow->begin(o.m_eye.toIrrVector());
        for (const Runner& runner : m_runners)
            drawStrikes(glow, runner, o);
        for (const LightClock& clock : m_light_clocks)
        {
            if (is_near(clock.m_xyz))
                drawLightClock(glow, clock, o);
        }
        for (const TrafficLight& light : m_traffic_lights)
        {
            if (is_near(light.m_xyz))
                drawTrafficLight(glow, light, o);
        }
        for (const Order& order : m_orders)
        {
            if (is_near(order.m_lamps[1]))
                drawOrder(glow, order, o);
        }
        glow->end();
    }
}   // updateGraphics

// ----------------------------------------------------------------------------
/** Called before the picture of each camera is drawn. */
void ThoughtExperiments::selectCamera(unsigned int camera_id)
{
    if (camera_id >= Camera::getNumCameras())
        return;
    for (unsigned int i = 0; i < m_glow.size(); i++)
        m_glow[i]->show(i == camera_id);
    const Observer o = getObserver(Camera::getCamera(camera_id));
    const Vec3 UP(0.0f, 1.0f, 0.0f), ONE(1.0f, 1.0f, 1.0f);

    // The clocks show seconds as they are displayed, like the timer
    const double scale = Relativity::getRaceTimeScale();
    const Kart* kart = dynamic_cast<const Kart*>(o.m_kart);
    for (Clock& c : m_clocks)
    {
        if (!c.m_second || !c.m_minute)
            continue;
        const bool is_near = (c.m_xyz - o.m_eye).length() < MAX_DISTANCE;
        c.m_second->setVisible(is_near);
        c.m_minute->setVisible(is_near);
        if (!is_near)
            continue;
        // The clock of the driver is on board, its light needs no time
        const double seconds = std::max(0.0, scale *
            (!c.m_is_driver ? o.m_now - o.getDelay(c.m_xyz) :
            kart ? kart->getRelativisticState().m_proper_time_s : 0.0));
        const Vec3 right = UP.cross(c.m_forward).normalized();
        const Vec3 up = c.m_forward.cross(right);
        for (int i = 0; i < 2; i++)
        {
            const float a = 2.0f * core::PI *
                (float)std::fmod(seconds / (i == 0 ? 60.0 : 720.0), 1.0);
            place(i == 0 ? c.m_second : c.m_minute, c.m_xyz,
                right * std::cos(a) - up * std::sin(a),
                right * std::sin(a) + up * std::cos(a),
                c.m_forward, ONE * c.m_scale);
        }
    }

    for (Runner& r : m_runners)
    {
        const Motion m = getMotion(r, o.m_c_light);
        const Vec3 right = UP.cross(r.m_direction).normalized();
        const Vec3 up = r.m_direction.cross(right);
        for (Part& p : r.m_parts)
        {
            if (!p.m_node)
                continue;
            // Both ends are seen where they were at different times
            double back = 0.0, front = 0.0;
            const bool is_there =
                findEnd(r, m, o, p.m_at - 0.5 * p.m_length, &back) &&
                findEnd(r, m, o, p.m_at + 0.5 * p.m_length, &front) &&
                front > back && front - back < 8.0 * p.m_length;
            p.m_node->setVisible(is_there);
            if (is_there)
                place(p.m_node,
                    r.m_from + r.m_direction * (float)(0.5 * (back + front)),
                    right, up, r.m_direction,
                    Vec3(1.0f, 1.0f, (float)((front - back) / p.m_length)));
        }
        if (r.m_doors.size() != 2)
            continue;
        // For the barn both doors close at the same time, while the ladder is in it
        const double a = (r.m_doors[0].m_xyz - r.m_from).dot(r.m_direction);
        const double b = (r.m_doors[1].m_xyz - r.m_from).dot(r.m_direction);
        const double free = (0.5 * std::fabs(b - a) - m.m_half) / m.m_speed;
        for (Door& d : r.m_doors)
        {
            if (!d.m_node)
                continue;
            const double seen = o.m_now - o.getDelay(d.m_xyz);
            // How long ago or in which time the nearest ladder is in the middle
            const double interval = m.m_period / r.m_count;
            const double pass =
                (seen - (0.5 * (a + b) + m.m_half) / m.m_speed) / interval;
            const double off =
                std::fabs(pass - std::floor(pass + 0.5)) * interval;
            const float closed = free <= 0.0 ? 0.0f :
                (float)std::max(0.0, std::min(1.0, (free - off) / (0.3 * free)));
            // An open one would be seen through the other opening
            d.m_node->setVisible(closed > 0.0f);
            place(d.m_node, d.m_xyz + UP * (d.m_drop * (1.0f - closed)), right,
                up, r.m_direction, ONE);
        }
    }
}   // selectCamera

#endif
