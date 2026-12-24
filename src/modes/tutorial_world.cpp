//  MinkowskiKart - a fun racing game with go-kart
//
//  Copyright (C) 2012-2015 Marianne Gagnon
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

#include "modes/tutorial_world.hpp"

#include "audio/sfx_manager.hpp"
#include "config/stk_config.hpp"
#include "graphics/camera/camera.hpp"
#include "graphics/sp/sp_base.hpp"
#include "guiengine/message_queue.hpp"
#include "items/attachment.hpp"
#include "items/item_manager.hpp"
#include "items/powerup.hpp"
#include "karts/controller/controller.hpp"
#include "karts/controller/kart_control.hpp"
#include "karts/kart.hpp"
#include "karts/max_speed.hpp"
#include "physics/physical_object.hpp"
#include "physics/physics.hpp"
#include "race/race_manager.hpp"
#include "relativity/relativity_math.hpp"
#include "relativity/relativistic_state.hpp"
#include "scriptengine/script_engine.hpp"
#include "tracks/drive_graph.hpp"
#include "tracks/graph.hpp"
#include "tracks/terrain_info.hpp"
#include "tracks/quad.hpp"
#include "tracks/track.hpp"
#include "tracks/track_object.hpp"
#include "tracks/track_object_manager.hpp"
#include "utils/log.hpp"
#include "utils/string_utils.hpp"
#include "utils/time.hpp"
#include "utils/translation.hpp"

#include <ISceneNode.h>
#include <angelscript.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>

const char* const TutorialWorld::DRIVING_TRACK = "mobius_track";
const char* const TutorialWorld::LESSON_TRACK = "nurburgring_gp";

namespace
{
/** Speed of light in each run: effects too small to notice, clearly visible
 *  effects, and the last one is like a race with extreme relativity. */
const float LESSON_C_LIGHT[] = { 1000.0f, 35.0f, 20.0f };
const float LESSON_MAX_BETA[] = { 0.98f, 0.98f, 0.99f };
const unsigned int LESSON_RUNS =
    sizeof(LESSON_C_LIGHT) / sizeof(LESSON_C_LIGHT[0]);

/** Distance of the start position to the start gate. */
const float LESSON_RUN_UP = 24.0f;
/** The run is restarted if the kart is further away from the straight. */
const float LESSON_MAX_OFFSET = 25.0f;
/** How long the result of a run, and of all runs is displayed. */
const float LESSON_RESULT_DURATION = 3.0f;
const float LESSON_SUMMARY_DURATION = 14.0f;

/** After the runs the player watches a kart that becomes faster than light.
 *  Driving through a warp bubble it overtakes the light it has already sent
 *  out, so the light from two places arrives together: two karts appear at one
 *  point and move apart. The one that moves back meets the image of the kart
 *  from before the bubble, and both disappear.
 *  All distances are relative to where it passes the player. */
const float FLYBY_C_LIGHT  = 15.0f;
const float FLYBY_START    = -60.0f;
const float FLYBY_BUBBLE   = -30.0f;
const float FLYBY_END      = 26.0f;
/** A pass is over when its last image is this far out of view. */
const float FLYBY_OUT_OF_VIEW = 1.5f;
const float FLYBY_SPEED        = 0.8f * FLYBY_C_LIGHT;
const float FLYBY_BUBBLE_SPEED = 1.8f * FLYBY_C_LIGHT;
/** It is played this much slower. The displayed speed of light is 2. */
const double FLYBY_TIME_SCALE = 7.5;
/** Position on the straight, and of both karts beside the middle of the road. */
const float FLYBY_POSITION     = 205.0f;
const float FLYBY_PLAYER_SIDE  = 6.0f;
const float FLYBY_OTHER_SIDE   = 0.0f;
/** The player looks a bit towards the approaching kart (in radians). */
const float FLYBY_VIEW_ANGLE   = 0.3f;
/** The last time the other kart doesn't use a bubble. Instead its gravitational
 *  wave slows down the light of the player, which has the same result: it is
 *  faster than that light. It starts the wave a bit after it passed the player,
 *  but by then the player only sees it arrive. */
const unsigned int FLYBY_PASSES = 3;
const unsigned int FLYBY_WAVE_PASS = 2;
const float FLYBY_WAVE_SPEED    = 0.9f * FLYBY_C_LIGHT;
const float FLYBY_WAVE_START    = 3.0f;
/** How long (in seconds) the last message is displayed. */
const float LESSON_END_DURATION = 6.0f;
/** Distance of the waiting kart to the start gate. */
const float FLYBY_PARKED       = -84.0f;

/** Speed of light and part of it that karts can reach when learning to drive:
 *  the same as with the preset for extreme relativity. */
const float DRIVING_C_LIGHT  = 20.0f;
const float DRIVING_MAX_BETA = 0.99f;

/** The driving lesson starts at this node of the drive graph. */
const int DRIVING_START_NODE = 48;
/** The relativity lesson starts this long (in seconds) after the last message. */
const float DRIVING_END_DURATION = 5.0f;

/** A function of the script of the track that displays a message, and the node
 *  at which it is called. Nodes in the second lap continue counting. */
struct DrivingMessage
{
    int         m_node;
    const char *m_function;
};   // struct DrivingMessage
const DrivingMessage DRIVING_MESSAGES[] =
{
    {  DRIVING_START_NODE, "tutorial_drive"         },
    {  150,                "tutorial_bananas"       },
    {  275,                "tutorial_giftboxes"     },
    {  545,                "tutorial_backgiftboxes" },
    {  765,                "tutorial_nitro_collect" },
    { 1010,                "tutorial_nitro_use"     },
    { 1200,                "tutorial_skidding"      },
    { 1390,                "tutorial_skidding2"     },
    { 1580,                "tutorial_rescue"        },
    { 1880,                "tutorial_endmessage"    }
};
const unsigned int NUM_DRIVING_MESSAGES =
    sizeof(DRIVING_MESSAGES) / sizeof(DRIVING_MESSAGES[0]);

/** Debug: MK_TEST_FLYBY=<pass> skips the runs, and logs what is seen. */
bool skipFlybyRuns()
{
    static const bool skip_runs = getenv("MK_TEST_FLYBY") != NULL;
    return skip_runs;
}   // skipFlybyRuns

// ----------------------------------------------------------------------------
/** For the kart that passes by, which is moved by the world. */
class ParkedController : public Controller
{
public:
    ParkedController(AbstractKart* kart) : Controller(kart)
                                       { setControllerName("ParkedController"); }
    virtual void reset() OVERRIDE                                            {}
    virtual void update(int ticks) OVERRIDE       { m_controls->setBrake(true); }
    virtual void handleZipper(bool play_sound) OVERRIDE                      {}
    virtual void collectedItem(const ItemState &item,
                               float previous_energy=0) OVERRIDE             {}
    virtual void crashed(const AbstractKart *k) OVERRIDE                     {}
    virtual void crashed(const Material *m) OVERRIDE                         {}
    virtual void setPosition(int p) OVERRIDE                                 {}
    virtual bool isLocalPlayerController() const OVERRIDE      { return false; }
    virtual bool isPlayerController() const OVERRIDE           { return false; }
    virtual bool disableSlipstreamBonus() const OVERRIDE        { return true; }
    virtual bool saveState(BareNetworkString *buffer) const OVERRIDE
                                                               { return false; }
    virtual void rewindTo(BareNetworkString *buffer) OVERRIDE                {}
    virtual bool action(PlayerAction action, int value,
                        bool dry_run=false) OVERRIDE           { return false; }
    virtual void newLap(int lap) OVERRIDE                                    {}
    virtual void skidBonusTriggered() OVERRIDE                               {}
    virtual void finishedRace(float time) OVERRIDE                           {}
};   // class ParkedController

// ----------------------------------------------------------------------------
/** The direction to the left of the road, if y points up. */
Vec3 getSideOf(const Vec3& direction)
{
    Vec3 side = Vec3(0.0f, 1.0f, 0.0f).cross(direction);
    side.normalize();
    return side;
}   // getSideOf

// ----------------------------------------------------------------------------
/** The node of the road next to a point, which can be below the road. */
int findNearestNode(const Vec3& position)
{
    int nearest = Graph::UNKNOWN_SECTOR;
    float min_distance = std::numeric_limits<float>::max();
    for (unsigned int i = 0; i < Graph::get()->getNumNodes(); i++)
    {
        const float distance =
            (Graph::get()->getQuad(i)->getCenter() - position).length2();
        if (distance < min_distance)
        {
            min_distance = distance;
            nearest = i;
        }
    }
    return nearest;
}   // findNearestNode

// ----------------------------------------------------------------------------
/** The rotation of a kart that stands on a surface. */
btMatrix3x3 getKartRotation(const Vec3& direction, const Vec3& normal)
{
    Vec3 z = direction - normal * direction.dot(normal);
    z.normalize();
    const Vec3 x = Vec3(normal.cross(z));
    return btMatrix3x3(x.getX(), normal.getX(), z.getX(),
                       x.getY(), normal.getY(), z.getY(),
                       x.getZ(), normal.getZ(), z.getZ());
}   // getKartRotation

// ----------------------------------------------------------------------------
/** Karts are not driven here, so they have to be moved in every time step. */
void setKartMotion(AbstractKart* abstract_kart, const btTransform& transform,
                   const Vec3& velocity)
{
    Kart* kart = dynamic_cast<Kart*>(abstract_kart);
    if (!kart)
        return;
    kart->getBody()->proceedToTransform(transform);
    kart->getBody()->setInterpolationWorldTransform(transform);
    kart->getBody()->setLinearVelocity(velocity);
    kart->getBody()->setInterpolationLinearVelocity(velocity);
    kart->getBody()->setAngularVelocity(btVector3(0, 0, 0));
    kart->getBody()->setInterpolationAngularVelocity(btVector3(0, 0, 0));
    kart->setTrans(transform);
    kart->syncPostPhysicsState(0);
}   // setKartMotion

// ----------------------------------------------------------------------------
core::stringw toSeconds(double time)
{
    char seconds[32];
    snprintf(seconds, sizeof(seconds), "%.1f", time);
    return core::stringw(seconds);
}   // toSeconds
}   // namespace

//-----------------------------------------------------------------------------
/** Returns true if the current race is the second part of the tutorial. */
bool TutorialWorld::isRelativityLesson()
{
    return RaceManager::get()->isTutorialMode() &&
           RaceManager::get()->getTrackName() == LESSON_TRACK;
}   // isRelativityLesson

//-----------------------------------------------------------------------------
/** Returns true if the current race is the first part of the tutorial. */
bool TutorialWorld::isDrivingLesson()
{
    return RaceManager::get()->isTutorialMode() &&
           RaceManager::get()->getTrackName() == DRIVING_TRACK;
}   // isDrivingLesson

//-----------------------------------------------------------------------------
TutorialWorld::TutorialWorld()
{
    m_stop_music_when_dialog_open = false;
    m_next_message             = 0;
    m_driven_distance          = 0.0f;
    m_last_position            = -1.0f;
    m_driving_end              = 0.0f;
    m_driving_start.setIdentity();
    m_lesson_state             = LESSON_NONE;
    m_lesson_run               = 0;
    m_lesson_length            = 0.0f;
    m_lesson_start.setIdentity();
    m_lesson_start_valid       = false;
    m_lesson_distance          = 0.0f;
    m_lesson_start_time        = 0.0f;
    m_lesson_start_proper_time = 0.0;
    m_lesson_start_road_distance = 0.0;
    m_lesson_start_kart_distance = 0.0;
    m_lesson_road_distance     = 0.0;
    m_lesson_kart_distance     = 0.0;
    m_lesson_road_time         = 0.0f;
    m_lesson_kart_time         = 0.0;
    m_lesson_result_end        = 0.0f;
    m_flyby_pass               = 0;
    m_flyby_start_ticks        = 0;
    m_flyby_heard              = false;
    m_flyby_wave               = false;
    m_flyby_height             = 0.0f;
    m_flyby_player.setIdentity();
    m_flyby_parked.setIdentity();
}   // TutorialWorld

//-----------------------------------------------------------------------------
/** Returns false while the lesson compares the same kart with different speeds
 *  of light. The last run is like a normal race. */
bool TutorialWorld::hasRaceRules()
{
    if (!isRelativityLesson())
        return true;
    const TutorialWorld* world = dynamic_cast<TutorialWorld*>(getWorld());
    return world && (world->m_lesson_state == LESSON_END ||
        (world->m_lesson_state != LESSON_FLYBY &&
         world->m_lesson_run + 1 == LESSON_RUNS));
}   // hasRaceRules

//-----------------------------------------------------------------------------
/** The first runs are not slowed down, since they compare the same kart. */
double TutorialWorld::getLessonTimeScale()
{
    const TutorialWorld* world = dynamic_cast<TutorialWorld*>(getWorld());
    if (world && world->m_lesson_state == LESSON_FLYBY)
        return FLYBY_TIME_SCALE;
    if (isRelativityLesson() && hasRaceRules())
    {
        return Relativity::getTimeScale(RaceManager::get()->getDifficulty(),
                                        DRIVING_C_LIGHT, DRIVING_MAX_BETA);
    }
    return 1.0;
}   // getLessonTimeScale

//-----------------------------------------------------------------------------
/** Returns true while the first light of the other kart is on its way, which
 *  doesn't have to be played slowly. */
bool TutorialWorld::isNothingToSee()
{
    const TutorialWorld* world = dynamic_cast<TutorialWorld*>(getWorld());
    return world && world->m_lesson_state == LESSON_FLYBY &&
        stk_config->ticks2Time(world->getTicksSinceStart() -
            world->m_flyby_start_ticks) <
        world->getFlybySeenTime(FLYBY_START, FLYBY_C_LIGHT) - 0.05;
}   // isNothingToSee

//-----------------------------------------------------------------------------
Controller* TutorialWorld::loadAIController(AbstractKart *kart)
{
    return new ParkedController(kart);
}   // loadAIController

//-----------------------------------------------------------------------------
/** The kart that passes by, or NULL. */
AbstractKart* TutorialWorld::getOtherKart() const
{
    for (unsigned int i = 0; i < getNumKarts(); i++)
    {
        if (!getKart(i)->getController()->isLocalPlayerController() &&
            getKart(i) != getLocalPlayerKart(0))
            return getKart(i);
    }
    return NULL;
}   // getOtherKart

//-----------------------------------------------------------------------------
void TutorialWorld::reset(bool restart)
{
    StandardRace::reset(restart);
    if (isRelativityLesson())
    {
        m_lesson_results = "";
        startLessonRun(0, /*move_kart*/false);
    }
    else if (isDrivingLesson())
    {
        m_next_message  = 0;
        m_last_position = -1.0f;
        m_driving_end   = 0.0f;
        // Karts drive like in any other race
        Relativity::setRaceRules(DRIVING_C_LIGHT, DRIVING_MAX_BETA);
    }
}   // reset

//-----------------------------------------------------------------------------
/** The gates, and thus the straight, are defined by the track. */
void TutorialWorld::findLessonGates()
{
    m_lesson_start_valid = true;
    m_lesson_start = StandardRace::getStartTransform(0);

    TrackObjectManager* tom = Track::getCurrentTrack()->getTrackObjectManager();
    const TrackObject* start  = tom->getTrackObject("", "lesson_start_gate");
    const TrackObject* finish = tom->getTrackObject("", "lesson_finish_gate");
    if (!start || !finish)
    {
        Log::error("TutorialWorld", "The gates of the lesson are missing.");
        return;
    }

    m_lesson_gate      = Vec3(start->getInitXYZ());
    m_lesson_direction = Vec3(finish->getInitXYZ()) - m_lesson_gate;
    m_lesson_length    = m_lesson_direction.length();
    m_lesson_direction /= m_lesson_length;

    int sector = Graph::UNKNOWN_SECTOR;
    Graph::get()->findRoadSector(
        m_lesson_gate - m_lesson_direction * LESSON_RUN_UP, &sector);
    if (sector != Graph::UNKNOWN_SECTOR)
        m_lesson_start = StandardRace::getRescueTransform(sector);

    m_flyby_parked = StandardRace::getRescueTransform(findNearestNode(
        m_lesson_gate + m_lesson_direction * FLYBY_PARKED));
}   // findLessonGates

//-----------------------------------------------------------------------------
const btTransform &TutorialWorld::getStartTransform(int index)
{
    if (isDrivingLesson() && Graph::get() &&
        (int)Graph::get()->getNumNodes() > DRIVING_START_NODE)
    {
        m_driving_start = StandardRace::getRescueTransform(DRIVING_START_NODE);
        return m_driving_start;
    }
    if (!isRelativityLesson())
        return StandardRace::getStartTransform(index);
    if (!m_lesson_start_valid)
        findLessonGates();
    // Players are the last karts
    return index < (int)RaceManager::get()->getNumberOfKarts() - 1 ?
        m_flyby_parked : m_lesson_start;
}   // getStartTransform

//-----------------------------------------------------------------------------
/** Both parts pass the finish line before they are over. */
void TutorialWorld::newLap(unsigned int kart_index)
{
    if (!hasOwnItems())
        StandardRace::newLap(kart_index);
}   // newLap

//-----------------------------------------------------------------------------
void TutorialWorld::update(int ticks)
{
    StandardRace::update(ticks);
    updateLesson();
    if (isDrivingLesson())
    {
        updateBoxGravity();
        updateDriving();
    }
}   // update

//-----------------------------------------------------------------------------
/** The road is banked everywhere, so its gravity has to keep the boxes on it.
 *  This also works for boxes that are too high above the road to find it with
 *  Graph::findRoadSector. */
void TutorialWorld::updateBoxGravity()
{
    const Graph* graph = Graph::get();
    Track* track = Track::getCurrentTrack();
    if (!graph)
        return;
    for (TrackObject* object : track->getTrackObjectManager()->getObjects())
    {
        PhysicalObject* box = object->getPhysicalObject();
        if (!box || !box->isDynamic() || !box->getBody()->isActive())
            continue;
        const Vec3 position = box->getBody()->getCenterOfMassPosition();
        const Quad* nearest = NULL;
        float min_distance = std::numeric_limits<float>::max();
        for (unsigned int i = 0; i < graph->getNumNodes(); i++)
        {
            // The other side of the road is at the same place
            const Quad* quad = graph->getQuad(i);
            const Vec3 offset = position - quad->getCenter();
            const float distance = offset.length2();
            if (distance < min_distance && offset.dot(quad->getNormal()) > 0.0f)
            {
                min_distance = distance;
                nearest = quad;
            }
        }
        if (nearest)
        {
            box->getBody()->setGravity(nearest->getNormal() *
                                       -track->getGravity());
        }
    }
}   // updateBoxGravity

//-----------------------------------------------------------------------------
/** Displays messages when the kart gets to certain places, and starts the
 *  relativity lesson at the end. */
void TutorialWorld::updateDriving()
{
    const DriveGraph* graph = DriveGraph::get();
    if (!isRacePhase() || !graph)
        return;
    if (m_driving_end > 0.0f)
    {
        if (getTime() >= m_driving_end)
        {
            m_driving_end = std::numeric_limits<float>::max();
            scheduleRelativityLesson();
        }
        return;
    }

    const float lap = graph->getLapLength();
    const float position = getDistanceDownTrackForKart(0, false);
    if (m_last_position < 0.0f)
        m_driven_distance = graph->getDistanceFromStart(DRIVING_START_NODE);
    else
    {
        float step = position - m_last_position;
        if (step < -0.5f * lap)
            step += lap;
        else if (step > 0.5f * lap)
            step -= lap;
        // Not if the other side of the road is found for a moment
        if (std::fabs(step) < 0.25f * lap)
            m_driven_distance += step;
    }
    m_last_position = position;

    const int nodes = (int)graph->getNumNodes();
    const DrivingMessage& next = DRIVING_MESSAGES[m_next_message];
    if (m_driven_distance < graph->getDistanceFromStart(next.m_node % nodes) +
        (next.m_node / nodes) * lap - 0.5f)
        return;

    // Whoever missed all gift boxes or nitro can still try to use them
    AbstractKart* kart = getKart(0);
    const std::string function = next.m_function;
    if (function == "tutorial_backgiftboxes" &&
        kart->getPowerup()->getType() == PowerupManager::POWERUP_NOTHING)
        kart->setPowerup(PowerupManager::POWERUP_BLACK_HOLE, 3);
    if (function == "tutorial_nitro_use" && kart->getEnergy() < 5.0f)
        kart->setEnergy(5.0f);

    Scripting::ScriptEngine::getInstance()->runFunction(true,
        "void " + function + "(int)",
        [](asIScriptContext* ctx) { ctx->SetArgDWord(0, 0); });
    m_next_message++;
    if (m_next_message >= NUM_DRIVING_MESSAGES)
        m_driving_end = getTime() + DRIVING_END_DURATION;
}   // updateDriving

//-----------------------------------------------------------------------------
/** Called by the script of the old tutorial track at its end. */
void TutorialWorld::startRelativityLesson()
{
    scheduleRelativityLesson();
}   // startRelativityLesson

//-----------------------------------------------------------------------------
/** Sets the speed of light of a run and displays what to do.
 *  \param move_kart Also moves the kart back to the start position.
 */
void TutorialWorld::startLessonRun(unsigned int run, bool move_kart)
{
    m_lesson_run      = run;
    m_lesson_state    = LESSON_APPROACH;
    m_lesson_distance = -LESSON_RUN_UP;
    m_lesson_road_time = 0.0f;
    m_lesson_kart_time = 0.0;
    m_lesson_road_distance = 0.0;
    m_lesson_kart_distance = 0.0;
    Relativity::setRaceRules(LESSON_C_LIGHT[run], LESSON_MAX_BETA[run]);

    if (move_kart)
    {
        AbstractKart *kart = getLocalPlayerKart(0);
        // Each run has the same conditions: an empty tank and all nitro cans
        kart->setEnergy(0.0f);
        Track::getCurrentTrack()->getItemManager()->reset();
        kart->getBody()->setLinearVelocity(btVector3(0, 0, 0));
        kart->getBody()->setAngularVelocity(btVector3(0, 0, 0));
        moveKartTo(kart, m_lesson_start);
    }
    if (AbstractKart* other = getOtherKart())
        other->getNode()->setVisible(false);

    core::stringw text;
    if (run == 0)
        text = _("Run 1 of 3: light is very fast, like in real life.\n"
                 "Grab the nitro and race to the finish gate!");
    else if (run == 1)
        text = _("Run 2 of 3: now light is slow.\n"
                 "Watch how the road bends around you!");
    else
        text = _("Run 3 of 3: extreme relativity, like in a race.\n"
                 "Boosts and nitro get you closest to light speed!");
    MessageQueue::discardStatic();
    MessageQueue::addStatic(MessageQueue::MT_GENERIC, text);
}   // startLessonRun

//-----------------------------------------------------------------------------
void TutorialWorld::updateLesson()
{
    if (m_lesson_state == LESSON_NONE || !isRacePhase())
        return;
    Kart *kart = dynamic_cast<Kart*>(getLocalPlayerKart(0));
    if (!kart)
        return;

    if (m_lesson_length <= 0.0f)
    {
        // No gates, see findLessonGates
        m_lesson_state = LESSON_NONE;
        scheduleExitRace();
        return;
    }

    if (skipFlybyRuns() && m_lesson_state == LESSON_APPROACH)
        startFlyby();
    if (m_lesson_state == LESSON_FLYBY)
    {
        updateFlyby();
        return;
    }
    if (m_lesson_state == LESSON_END)
    {
        if (StkTime::getRealTime() >= m_lesson_result_end)
        {
            m_lesson_result_end = std::numeric_limits<float>::max();
            scheduleExitRace();
        }
        return;
    }

    const Relativity::RelativisticState& state = kart->getRelativisticState();
    const double proper_time = state.m_proper_time_s;
    if (m_lesson_state == LESSON_RESULT)
    {
        // Wait e.g. for a rescue before the kart is moved
        if (StkTime::getRealTime() < m_lesson_result_end || kart->getKartAnimation())
            return;
        if (m_lesson_run + 1 < LESSON_RUNS)
            startLessonRun(m_lesson_run + 1, /*move_kart*/true);
        else
            startFlyby();
        return;
    }

    const Vec3 position = kart->getXYZ() - m_lesson_gate;
    const float previous = m_lesson_distance;
    m_lesson_distance = position.dot(m_lesson_direction);
    const float offset =
        (position - m_lesson_direction * m_lesson_distance).length_2d();
    if (kart->getKartAnimation())
        return;

    if (offset > LESSON_MAX_OFFSET || m_lesson_distance < -3.0f * LESSON_RUN_UP)
    {
        startLessonRun(m_lesson_run, /*move_kart*/true);
        MessageQueue::add(MessageQueue::MT_ERROR,
                          _("Stay on the straight! Try this run again."));
        return;
    }

    // Driving back through the start gate starts the run again
    if (previous < 0.0f && m_lesson_distance >= 0.0f)
    {
        m_lesson_state             = LESSON_RUN;
        m_lesson_start_time        = getTime();
        m_lesson_start_proper_time = proper_time;
        m_lesson_start_road_distance = state.m_track_distance;
        m_lesson_start_kart_distance = state.m_contracted_distance;
        return;
    }
    if (m_lesson_state != LESSON_RUN)
        return;
    m_lesson_road_time = getTime() - m_lesson_start_time;
    m_lesson_kart_time = proper_time - m_lesson_start_proper_time;
    m_lesson_road_distance =
        state.m_track_distance - m_lesson_start_road_distance;
    m_lesson_kart_distance =
        state.m_contracted_distance - m_lesson_start_kart_distance;
    if (m_lesson_distance < m_lesson_length)
        return;

    Log::info("TutorialWorld", "Lesson run %d: c %f time %f proper time %f "
              "distance %f contracted %f",
              m_lesson_run + 1, LESSON_C_LIGHT[m_lesson_run],
              m_lesson_road_time, m_lesson_kart_time,
              m_lesson_road_distance, m_lesson_kart_distance);

    //I18N: Result of a run in the tutorial: speed of light, then distance in
    //I18N: metres and time in seconds, measured on the track and on the kart.
    //I18N: Keep it short!
    // As displayed on the dashboard
    const double time_scale = Relativity::getRaceTimeScale();
    const core::stringw result =
        _("Light %s: track %s m in %s s, kart %s m in %s s",
          core::stringw((int)std::lround(
              LESSON_C_LIGHT[m_lesson_run] / time_scale)),
          core::stringw((int)std::lround(m_lesson_road_distance)),
          toSeconds(m_lesson_road_time * time_scale),
          core::stringw((int)std::lround(m_lesson_kart_distance)),
          toSeconds(m_lesson_kart_time * time_scale));
    if (m_lesson_run > 0)
        m_lesson_results += L"\n";
    m_lesson_results += result;
    m_lesson_state = LESSON_RESULT;
    MessageQueue::discardStatic();
    if (m_lesson_run + 1 < LESSON_RUNS)
    {
        m_lesson_result_end =
            (float)StkTime::getRealTime() + LESSON_RESULT_DURATION;
        MessageQueue::addStatic(MessageQueue::MT_GENERIC, result);
    }
    else
    {
        m_lesson_result_end =
            (float)StkTime::getRealTime() + LESSON_SUMMARY_DURATION;
        // A message has at most three lines
        MessageQueue::addStatic(MessageQueue::MT_ACHIEVEMENT, m_lesson_results);
        MessageQueue::add(MessageQueue::MT_GENERIC,
            _("The closer you are to the speed of light, the shorter the "
              "road becomes!"));
    }
}   // updateLesson

//-----------------------------------------------------------------------------
/** Puts the player beside the road, looking across it. */
void TutorialWorld::startFlyby()
{
    AbstractKart* player = getLocalPlayerKart(0);
    m_flyby_centre = m_lesson_gate + m_lesson_direction * FLYBY_POSITION;
    const int sector = findNearestNode(m_flyby_centre);
    if (!getOtherKart())
    {
        Log::error("TutorialWorld", "No kart to pass by.");
        m_lesson_state = LESSON_END;
        m_lesson_result_end = 0.0f;
        return;
    }
    // The gates are not exactly in the middle of the road
    const Vec3 side = getSideOf(m_lesson_direction);
    const Vec3 middle = Graph::get()->getQuad(sector)->getCenter();
    m_flyby_centre += side * (middle - m_flyby_centre).dot(side);
    m_flyby_centre.setY(middle.getY());
    // It stands on the road while it waits
    const Vec3 parked = getOtherKart()->getXYZ();
    TerrainInfo terrain;
    terrain.update(parked + Vec3(0.0f, 1.0f, 0.0f));
    m_flyby_height = terrain.getMaterial() ?
        std::max(0.0f, std::min(parked.getY() - terrain.getHoT(), 1.0f)) : 0.3f;
    Log::info("TutorialWorld", "The other kart waited %.1f m from the gate, "
        "%.2f m above the road.",
        (parked - m_lesson_gate).dot(m_lesson_direction), m_flyby_height);

    // The other kart comes from the right
    const Vec3 view = side * std::cos(FLYBY_VIEW_ANGLE) -
                      m_lesson_direction * std::sin(FLYBY_VIEW_ANGLE);
    m_flyby_player.setOrigin(m_flyby_centre - side * FLYBY_PLAYER_SIDE);
    m_flyby_player.setBasis(getKartRotation(view, Vec3(0.0f, 1.0f, 0.0f)));
    player->setEnergy(0.0f);
    setKartMotion(player, m_flyby_player, Vec3(0.0f, 0.0f, 0.0f));
    moveKartTo(player, m_flyby_player);
    m_flyby_player = player->getBody()->getCenterOfMassTransform();
    MessageQueue::discardStatic();
    startFlybyPass(skipFlybyRuns() ?
        std::min(FLYBY_PASSES, (unsigned)atoi(getenv("MK_TEST_FLYBY"))) - 1 : 0);
}   // startFlyby

//-----------------------------------------------------------------------------
void TutorialWorld::startFlybyPass(unsigned int pass)
{
    m_flyby_pass        = pass;
    m_flyby_start_ticks = getTicksSinceStart();
    m_flyby_heard       = false;
    m_flyby_wave        = false;
    m_lesson_state      = LESSON_FLYBY;
    Relativity::setRaceRules(FLYBY_C_LIGHT, 0.98f);
    AbstractKart* other = getOtherKart();
    other->decreaseShieldTime();
    other->getAttachment()->clear();
    getLocalPlayerKart(0)->getAttachment()->clear();
    // The graphics of invisible karts are not moved, but light from this pass
    // is needed. Nothing can be seen too early: the start is out of view.
    other->getNode()->setVisible(true);

    MessageQueue::discardStatic();
    MessageQueue::addStatic(MessageQueue::MT_GENERIC, pass == FLYBY_WAVE_PASS ?
        _("Without a bubble: time dilation\n"
          "slows your light below its speed!") : pass == 0 ?
        _("Now watch the road: a kart in a\n"
          "warp bubble will outrun its light!") :
        _("Once more: one kart looks like two!\n"
          "Blue runs backwards, red drives on."));
}   // startFlybyPass

//-----------------------------------------------------------------------------
/** Returns how long after the start of a pass the player sees the other kart at
 *  a position, if the player has this speed of light. */
double TutorialWorld::getFlybySeenTime(float distance, float c_light) const
{
    double time = 0.0;
    if (m_flyby_pass == FLYBY_WAVE_PASS)
        time = (distance - FLYBY_START) / FLYBY_WAVE_SPEED;
    else
    {
        time = (std::min(distance, FLYBY_BUBBLE) - FLYBY_START) / FLYBY_SPEED;
        if (distance > FLYBY_BUBBLE)
            time += (distance - FLYBY_BUBBLE) / FLYBY_BUBBLE_SPEED;
    }
    const Vec3 position = m_flyby_centre + m_lesson_direction * distance +
        getSideOf(m_lesson_direction) * -FLYBY_OTHER_SIDE;
    const Vec3 eye = Camera::getNumCameras() > 0 ?
        Camera::getCamera(0)->getXYZ() : Vec3(m_flyby_player.getOrigin());
    return time + (position - eye).length() / c_light;
}   // getFlybySeenTime

//-----------------------------------------------------------------------------
/** Returns where on its way the other kart leaves the view of the player. */
float TutorialWorld::getFlybyEnd() const
{
    if (Camera::getNumCameras() == 0)
        return FLYBY_END;
    scene::ICameraSceneNode* camera = Camera::getCamera(0)->getCameraSceneNode();
    const Vec3 side = getSideOf(m_lesson_direction);
    const Vec3 eye = Vec3(camera->getPosition()) - m_flyby_centre;
    const Vec3 view = Vec3(camera->getTarget() - camera->getPosition());
    const float half_width =
        std::atan(std::tan(camera->getFOV() * 0.5f) * camera->getAspectRatio());
    const float angle = half_width +
        std::atan2(view.dot(m_lesson_direction), view.dot(side));
    // It never leaves a very wide view
    if (angle > 1.4f)
        return FLYBY_END;
    const float across = -FLYBY_OTHER_SIDE - eye.dot(side);
    return std::max(FLYBY_WAVE_START, std::min(FLYBY_END, FLYBY_OUT_OF_VIEW +
        eye.dot(m_lesson_direction) + across * std::tan(angle)));
}   // getFlybyEnd

//-----------------------------------------------------------------------------
void TutorialWorld::updateFlyby()
{
    AbstractKart* player = getLocalPlayerKart(0);
    AbstractKart* other  = getOtherKart();
    if (!player->getKartAnimation())
        setKartMotion(player, m_flyby_player, Vec3(0.0f, 0.0f, 0.0f));

    const float time =
        stk_config->ticks2Time(getTicksSinceStart() - m_flyby_start_ticks);
    const bool wave_pass = m_flyby_pass == FLYBY_WAVE_PASS;
    const float c_light = Relativity::getPhysicsCLightForKart(player);
    const bool is_slowed = c_light < 0.99f * FLYBY_C_LIGHT;
    if (is_slowed)
    {
        // Until the end of this pass
        player->getAttachment()->setTicksLeft(
            (int16_t)stk_config->time2Ticks(100.0f));
    }
    if ((!wave_pass || is_slowed) &&
        time > getFlybySeenTime(getFlybyEnd(), c_light))
    {
        if (m_flyby_pass + 1 < FLYBY_PASSES)
        {
            startFlybyPass(m_flyby_pass + 1);
            return;
        }
        other->getNode()->setVisible(false);
        player->getAttachment()->clear();
        m_lesson_state = LESSON_END;
        Relativity::setRaceRules(DRIVING_C_LIGHT, DRIVING_MAX_BETA);
        m_lesson_result_end =
            (float)StkTime::getRealTime() + LESSON_END_DURATION;
        MessageQueue::discardStatic();
        MessageQueue::addStatic(MessageQueue::MT_ACHIEVEMENT,
            _("Both power-ups work like this in every race.\n"
              "You are now ready to race. Good luck!"));
        return;
    }

    const float bubble_time = (FLYBY_BUBBLE - FLYBY_START) / FLYBY_SPEED;
    const bool in_bubble = !wave_pass && time >= bubble_time;
    const float distance = wave_pass ? FLYBY_START + time * FLYBY_WAVE_SPEED :
        in_bubble ?
        FLYBY_BUBBLE + (time - bubble_time) * FLYBY_BUBBLE_SPEED :
        FLYBY_START + time * FLYBY_SPEED;
    if (in_bubble && !other->isShielded())
    {
        // Until the end of this pass
        const int ticks = stk_config->time2Ticks(200.0f);
        other->getAttachment()->set(Attachment::ATTACH_WARP_BUBBLE, ticks);
        other->increaseMaxSpeed(MaxSpeed::MS_INCREASE_WARP_BUBBLE, 7.5f, 0.0f,
                                ticks, stk_config->time2Ticks(0.5f));
    }

    Vec3 position = m_flyby_centre + m_lesson_direction * distance +
        getSideOf(m_lesson_direction) * -FLYBY_OTHER_SIDE;
    position.setY(m_flyby_centre.getY() + m_lesson_direction.getY() * distance);
    TerrainInfo terrain;
    terrain.update(position + Vec3(0.0f, 4.0f, 0.0f));
    Vec3 normal(0.0f, 1.0f, 0.0f);
    if (terrain.getMaterial())
    {
        normal = terrain.getNormal();
        position.setY(terrain.getHoT());
    }
    btTransform transform;
    transform.setBasis(getKartRotation(m_lesson_direction, normal));
    transform.setOrigin(position + normal * m_flyby_height);
    setKartMotion(other, transform, m_lesson_direction *
        (wave_pass ? FLYBY_WAVE_SPEED :
         in_bubble ? FLYBY_BUBBLE_SPEED : FLYBY_SPEED));
    if (wave_pass && !m_flyby_wave && distance >= FLYBY_WAVE_START)
    {
        m_flyby_wave = true;
        other->setPowerup(PowerupManager::POWERUP_TIME_DILATION, 1);
        other->getPowerup()->use();
        other->setPowerup(PowerupManager::POWERUP_NOTHING, 0);
        SFXManager::get()->quickSound("time_dialation");
    }

#ifndef SERVER_ONLY
    if (skipFlybyRuns() && getTicksSinceStart() % 12 == 0)
    {
        core::vector3df seen;
        const double delay = SP::getSeenKart(other->getNode(), &seen);
        Log::info("Flyby", "real %.2f t %.2f x %.1f visible %d seen x %.1f "
            "delay %.2f c %.2f end %.1f", StkTime::getRealTime(), time, distance,
            (int)other->getNode()->isVisible(),
            (Vec3(seen) - m_flyby_centre).dot(m_lesson_direction), delay, c_light,
            getFlybyEnd());
    }
#endif
    // When both images appear
    if (wave_pass && !is_slowed)
        return;
    const float beta =
        (wave_pass ? FLYBY_WAVE_SPEED : FLYBY_BUBBLE_SPEED) / c_light;
    const float across = FLYBY_PLAYER_SIDE - FLYBY_OTHER_SIDE;
    const float appear = -across / std::sqrt(beta * beta - 1.0f);
    if (!m_flyby_heard && time > getFlybySeenTime(appear, c_light))
    {
        m_flyby_heard = true;
        if (!wave_pass)
            SFXManager::get()->quickSound("warpbubble_use");
        Log::info("TutorialWorld", "Pass %d: the kart splits in two.",
                  m_flyby_pass + 1);
    }
}   // updateFlyby

//-----------------------------------------------------------------------------
/** The old tutorial track rescues to start positions, i.e. it uses the functions
 *  of WorldWithRank instead of LinearWorld. */
unsigned int TutorialWorld::getNumberOfRescuePositions() const
{
    return hasOwnItems() ? StandardRace::getNumberOfRescuePositions()
                                : WorldWithRank::getNumberOfRescuePositions();
}   // getNumberOfRescuePositions

//-----------------------------------------------------------------------------
btTransform TutorialWorld::getRescueTransform(unsigned int index) const
{
    return hasOwnItems() ? StandardRace::getRescueTransform(index)
                                : WorldWithRank::getRescueTransform(index);
}   // getRescueTransform

//-----------------------------------------------------------------------------
unsigned int TutorialWorld::getRescuePositionIndex(AbstractKart *kart)
{
    if (hasOwnItems())
        return StandardRace::getRescuePositionIndex(kart);

    const int start_spots_amount =
                         Track::getCurrentTrack()->getNumberOfStartPositions();
    assert(start_spots_amount > 0);

    float closest_distance = 999999.0f;
    int   closest_id_found = 0;

    Vec3 kart_pos = kart->getFrontXYZ();

    for (int n = 0; n<start_spots_amount; n++)
    {
        const btTransform &s = getStartTransform(n);
        const Vec3 &v = s.getOrigin();
        float distance = (v - kart_pos).length2_2d();

        if (n == 0 || distance < closest_distance)
        {
            closest_id_found = n;
            closest_distance = distance;
        }
    }

    return closest_id_found;
}
