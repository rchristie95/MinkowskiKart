//  Minkowski Kart - Einstein's thought experiments next to the road
//
//  This program is free software; you can redistribute it and/or
//  modify it under the terms of the GNU General Public License
//  as published by the Free Software Foundation; either version 3
//  of the License, or (at your option) any later version.

#ifndef HEADER_THOUGHT_EXPERIMENTS_HPP
#define HEADER_THOUGHT_EXPERIMENTS_HPP

#include "utils/no_copy.hpp"
#include "utils/vec3.hpp"

#include <memory>
#include <string>
#include <vector>

class AbstractKart;
class Camera;
class GlowMesh;
class XMLNode;
namespace irr
{
    namespace scene { class IMesh; class ISceneNode; }
}

/** Scenery that shows special relativity with the speed of light of the race: light
 *  clocks, a ladder that is too long for its barn, a train that is struck by two
 *  lightnings, a traffic light and clocks. Everything is where it was when it sent
 *  out the light that arrives at the camera now, so it differs for each camera. It
 *  is only seen, and never changes the race.
 *
 *  All elements are called thought-experiment, and have the attribute type:
 *
 *  light-clock  xyz (lower mirror) height
 *  clock        xyz forward (away from the reader) second minute (models of the
 *               hands, which point upwards) scale shows="road" or "driver"
 *  traffic-light xyz radius wavelength (nm) scale-from scale-to (ends of a
 *               scale from 50 to 5000 nm)
 *  order        front same back (three lamps: which end of the last train was
 *               struck first, for the driver) direction
 *  runner       from to (the visible part of its way) beta length (at rest) pause (s)
 *               strikes (number of double lightnings on the way) count (how many
 *               follow each other on the way), with children
 *               <part model at length/> (at: metres in front of the middle) and
 *               <door model xyz drop/> which close together while all of it is
 *               between them.
 * \ingroup graphics
 */
class ThoughtExperiments : public NoCopy
{
private:
    struct LightClock { Vec3 m_xyz; float m_height; };
    struct Clock
    {
        Vec3  m_xyz, m_forward;
        float m_scale;
        bool  m_is_driver;
        irr::scene::ISceneNode *m_second, *m_minute;
    };
    struct TrafficLight
    {
        Vec3  m_xyz, m_scale_from, m_scale_to;
        float m_radius, m_wavelength;
    };
    struct Order { Vec3 m_lamps[3], m_direction; };
    struct Part { irr::scene::ISceneNode* m_node; float m_at, m_length; };
    struct Door { irr::scene::ISceneNode* m_node; Vec3 m_xyz; float m_drop; };
    struct Runner
    {
        Vec3   m_from, m_direction;
        double m_way, m_length, m_beta, m_pause;
        int    m_strikes;
        /** Which one it is of several that follow each other on the same way. */
        int    m_index, m_count;
        std::vector<Part> m_parts;
        std::vector<Door> m_doors;
    };
    /** How a runner moves with the current speed of light. */
    struct Motion { double m_speed, m_gamma, m_half, m_period; };
    /** What a camera sees depends on this. */
    struct Observer
    {
        Vec3   m_eye, m_velocity;
        double m_now, m_c_light;
        const AbstractKart* m_kart;
        double getDelay(const Vec3& xyz) const;
    };

    std::vector<LightClock>   m_light_clocks;
    std::vector<Clock>        m_clocks;
    std::vector<TrafficLight> m_traffic_lights;
    std::vector<Order>        m_orders;
    std::vector<Runner>       m_runners;
    /** The light of all of them, for each camera. */
    std::vector<std::unique_ptr<GlowMesh> > m_glow;
    std::vector<irr::scene::IMesh*> m_meshes;

    irr::scene::ISceneNode* load(const XMLNode& node, const char* attribute,
                                 const std::string& folder);
    Observer getObserver(Camera* camera) const;
    static Motion getMotion(const Runner& runner, double c_light);
    static bool   findEnd(const Runner& runner, const Motion& motion,
                          const Observer& observer, double at, double* place);
    void drawLightClock(GlowMesh* glow, const LightClock& clock,
                        const Observer& observer) const;
    void drawTrafficLight(GlowMesh* glow, const TrafficLight& light,
                          const Observer& observer) const;
    void drawOrder(GlowMesh* glow, const Order& order,
                   const Observer& observer) const;
    void drawStrikes(GlowMesh* glow, const Runner& runner,
                     const Observer& observer) const;

public:
         ThoughtExperiments(const std::vector<XMLNode*>& nodes,
                            const std::string& folder);
        ~ThoughtExperiments();
    void updateGraphics();
    void selectCamera(unsigned int camera_id);
    /** All meshes that were loaded, which the track has to remove at the end. */
    const std::vector<irr::scene::IMesh*>& getMeshes() const { return m_meshes; }
};   // ThoughtExperiments

#endif
