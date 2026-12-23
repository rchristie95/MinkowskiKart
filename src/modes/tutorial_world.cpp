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

#include "guiengine/message_queue.hpp"
#include "items/item_manager.hpp"
#include "karts/kart.hpp"
#include "physics/physics.hpp"
#include "race/race_manager.hpp"
#include "relativity/relativity_math.hpp"
#include "relativity/relativistic_state.hpp"
#include "tracks/graph.hpp"
#include "tracks/track.hpp"
#include "tracks/track_object.hpp"
#include "tracks/track_object_manager.hpp"
#include "utils/log.hpp"
#include "utils/string_utils.hpp"
#include "utils/time.hpp"
#include "utils/translation.hpp"

#include <cmath>
#include <cstdio>
#include <limits>

const char* const TutorialWorld::LESSON_TRACK = "nurburgring_gp";

namespace
{
/** Speed of light in each run: effects too small to notice, the value of a
 *  normal race, and slower than the kart could otherwise drive. */
const float LESSON_C_LIGHT[] = { 1000.0f, 35.0f, 20.0f };
const unsigned int LESSON_RUNS =
    sizeof(LESSON_C_LIGHT) / sizeof(LESSON_C_LIGHT[0]);

/** Distance of the start position to the start gate. */
const float LESSON_RUN_UP = 24.0f;
/** The run is restarted if the kart is further away from the straight. */
const float LESSON_MAX_OFFSET = 25.0f;
/** How long the result of a run, and of all runs is displayed. */
const float LESSON_RESULT_DURATION = 3.0f;
const float LESSON_SUMMARY_DURATION = 14.0f;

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
TutorialWorld::TutorialWorld()
{
    m_stop_music_when_dialog_open = false;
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
}   // TutorialWorld

//-----------------------------------------------------------------------------
void TutorialWorld::reset(bool restart)
{
    StandardRace::reset(restart);
    if (isRelativityLesson())
    {
        m_lesson_results = "";
        startLessonRun(0, /*move_kart*/false);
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
}   // findLessonGates

//-----------------------------------------------------------------------------
const btTransform &TutorialWorld::getStartTransform(int index)
{
    if (!isRelativityLesson())
        return StandardRace::getStartTransform(index);
    if (!m_lesson_start_valid)
        findLessonGates();
    return m_lesson_start;
}   // getStartTransform

//-----------------------------------------------------------------------------
/** The straight of the lesson contains the finish line. */
void TutorialWorld::newLap(unsigned int kart_index)
{
    if (!isRelativityLesson())
        StandardRace::newLap(kart_index);
}   // newLap

//-----------------------------------------------------------------------------
void TutorialWorld::update(int ticks)
{
    StandardRace::update(ticks);
    updateLesson();
}   // update

//-----------------------------------------------------------------------------
/** Called by the script of the tutorial track at its end. */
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
    Relativity::setRaceRules(LESSON_C_LIGHT[run], 0.98f);

    if (move_kart)
    {
        AbstractKart *kart = getKart(0);
        // Each run has the same conditions: an empty tank and all nitro cans
        kart->setEnergy(0.0f);
        Track::getCurrentTrack()->getItemManager()->reset();
        kart->getBody()->setLinearVelocity(btVector3(0, 0, 0));
        kart->getBody()->setAngularVelocity(btVector3(0, 0, 0));
        moveKartTo(kart, getStartTransform(0));
    }

    core::stringw text;
    if (run == 0)
        text = _("Run 1 of 3: light is very fast, like in real life.\n"
                 "Grab the nitro and race to the finish gate!");
    else if (run == 1)
        text = _("Run 2 of 3: now light is slow, like in every race.\n"
                 "Watch how the road bends around you!");
    else
        text = _("Run 3 of 3: light is slower than your kart could be.\n"
                 "Get as close to the speed of light as you can!");
    MessageQueue::discardStatic();
    MessageQueue::addStatic(MessageQueue::MT_GENERIC, text);
}   // startLessonRun

//-----------------------------------------------------------------------------
void TutorialWorld::updateLesson()
{
    if (m_lesson_state == LESSON_NONE || !isRacePhase())
        return;
    Kart *kart = dynamic_cast<Kart*>(getKart(0));
    if (!kart)
        return;

    if (m_lesson_length <= 0.0f)
    {
        // No gates, see findLessonGates
        m_lesson_state = LESSON_NONE;
        scheduleExitRace();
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
        {
            m_lesson_result_end = std::numeric_limits<float>::max();
            scheduleExitRace();
        }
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
            _("The slower light is, the shorter the road and your time become!\n"
              "You are now ready to race. Good luck!"));
    }
}   // updateLesson

//-----------------------------------------------------------------------------
/** The tutorial track rescues to start positions, i.e. it uses the functions
 *  of WorldWithRank instead of LinearWorld. */
unsigned int TutorialWorld::getNumberOfRescuePositions() const
{
    return isRelativityLesson() ? StandardRace::getNumberOfRescuePositions()
                                : WorldWithRank::getNumberOfRescuePositions();
}   // getNumberOfRescuePositions

//-----------------------------------------------------------------------------
btTransform TutorialWorld::getRescueTransform(unsigned int index) const
{
    return isRelativityLesson() ? StandardRace::getRescueTransform(index)
                                : WorldWithRank::getRescueTransform(index);
}   // getRescueTransform

//-----------------------------------------------------------------------------
unsigned int TutorialWorld::getRescuePositionIndex(AbstractKart *kart)
{
    if (isRelativityLesson())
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
