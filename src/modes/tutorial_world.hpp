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

#ifndef HEADER_TUTORIAL_MODE_HPP
#define HEADER_TUTORIAL_MODE_HPP

#include "items/powerup_manager.hpp"
#include "modes/standard_race.hpp"
#include "LinearMath/btTransform.h"

/** The tutorial consists of two parts on different tracks: driving is taught
 *  on Mobius Trip, where messages of the script of the track are displayed at
 *  certain places. It is followed by the relativity lesson on a straight road:
 *  the player drives along the same straight with two different speeds of
 *  light, and compares the time on the track with the time on the kart.
 *  The same road is used by the demonstrations of power-ups that can be started
 *  from the help screen. */
class TutorialWorld : public StandardRace
{
private:
    enum LessonState
    {
        LESSON_NONE,        //!< Not in the lesson, i.e. learning to drive
        LESSON_APPROACH,    //!< Kart is in front of the start gate
        LESSON_RUN,         //!< Kart is between the gates
        LESSON_RESULT,      //!< The result of the run is displayed
        LESSON_FLYBY,       //!< Demo: another kart becomes faster than light
        LESSON_DEMO,        //!< Demo: a power-up is used
        LESSON_TRY,         //!< Demo: the player tries the power-up
        LESSON_END          //!< The last message is displayed
    };
    LessonState m_lesson_state;

    /** Index of the next message when learning to drive. */
    unsigned int m_next_message;

    /** How far the kart has driven since the start of the track, which can be
     *  more than one lap, and its position on the lap in the last update (or
     *  -1). */
    float       m_driven_distance;
    float       m_last_position;

    /** If the lap is complete, i.e. the relativity lesson will be started. */
    bool        m_driving_finished;

    /** Where the kart starts to learn driving. */
    btTransform m_driving_start;

    /** Index of the current run, each has a different speed of light. */
    unsigned int m_lesson_run;

    /** Position and forward direction of the start gate, and the distance
     *  between both gates. */
    Vec3        m_lesson_gate;
    Vec3        m_lesson_direction;
    float       m_lesson_length;

    /** Where the kart starts each run. */
    btTransform m_lesson_start;
    bool        m_lesson_start_valid;

    /** Distance of the kart to the start gate in the last update. */
    float       m_lesson_distance;

    /** World time and proper time of the kart at the start gate. */
    float       m_lesson_start_time;
    double      m_lesson_start_proper_time;
    /** Driven distances of the kart at the start gate, see
     *  RelativisticState. */
    double      m_lesson_start_road_distance;
    double      m_lesson_start_kart_distance;

    /** Duration of the current run (or last run if the result is displayed),
     *  measured on the track and on the kart. */
    float       m_lesson_road_time;
    double      m_lesson_kart_time;

    /** Length of the current or last run on the track, and for the driver. */
    double      m_lesson_road_distance;
    double      m_lesson_kart_distance;

    /** Real time at which the result should be removed. */
    float       m_lesson_result_end;

    /** Text with the results of all finished runs. */
    irr::core::stringw m_lesson_results;

    /** The power-up that is demonstrated, or POWERUP_NOTHING. */
    static PowerupManager::PowerupType m_demo;

    /** False as soon as the player has control in a demo. */
    static bool m_shows_demo;

    /** How far the keys that turn the view are pressed, between 0 and 1: left,
     *  right, up and down. */
    static float m_look_keys[4];

    /** Real time at which the keys last turned the view. */
    static double m_look_time;

    /** If the power-up was used, and the real time at which it was used or at
     *  which this part of the demo started. */
    bool        m_demo_used;
    double      m_demo_time;
    /** Where the other kart was in a black hole, and until when (world time). */
    Vec3        m_demo_fall;
    double      m_demo_fall_end;

    /** Real time at which the player last had a power-up to try. */
    double      m_try_empty;

    /** Real time at which the menu was opened, or 0. */
    double      m_pause_time;

    /** Where the kart of the player waits. */
    btTransform m_demo_player;

    /** When the other kart was last moved, if it was seen twice, and if it has
     *  used time dilation. */
    int         m_flyby_ticks;
    bool        m_flyby_heard;
    bool        m_flyby_wave;

    /** Real time at which the pass started, or the wave arrived. */
    double      m_flyby_time;

    /** If nothing happens at the moment, so that time can run faster. */
    bool        m_flyby_boring;

    /** Where the other kart is on its way, where it is seen, and its speed. */
    float       m_flyby_distance;
    float       m_flyby_seen;
    float       m_flyby_speed;

    /** Where the other kart passes the player, and where the player is. */
    Vec3        m_flyby_centre;
    btTransform m_flyby_player;

    /** Height of the centre of the other kart above the road. */
    float       m_flyby_height;

    /** Where the other kart waits until it is needed. */
    btTransform m_flyby_parked;

    void startFlyby();
    void startFlybyPass();
    void updateFlyby();
    float getFlybyEnd() const;
    AbstractKart* getOtherKart() const;
    btTransform getRoadTransform(float distance) const;
    void placeDemoItems();
    void placeDemoKarts();
    void startDemo();
    void updateDemo();
    float updatePhotonDrive();
    void startTry();
    void placeOtherKart();
    void updateTry();
    void finishDemo();

    void findLessonGates();
    void startLessonRun(unsigned int run, bool move_kart);
    void updateLesson();
    void updateDriving();
    void updateBoxGravity();

protected:
    virtual void newLap(unsigned int kart_index) OVERRIDE;
    virtual Controller* loadAIController(AbstractKart *kart) OVERRIDE;

public:
    /** The track on which driving is taught. */
    static const char* const DRIVING_TRACK;
    /** The track of the relativity lesson. */
    static const char* const LESSON_TRACK;

    static bool isRelativityLesson();
    static bool isDrivingLesson();
    static bool hasRaceRules();
    static double getLessonTimeScale();
    static bool isNothingToSee();
    static void resetLook();
    static bool lookAction(PlayerAction action, int value);
    static bool getLookKeys(float* yaw, float* pitch);
    // ------------------------------------------------------------------------
    /** Has to be set before the lesson is started. */
    static void setDemo(PowerupManager::PowerupType demo)    { m_demo = demo; }
    // ------------------------------------------------------------------------
    /** If a demo hasn't handed over the control to the player yet. */
    static bool isShowingDemo()
                                { return m_shows_demo && isRelativityLesson(); }
    // ------------------------------------------------------------------------
    static bool isDemo()
                          { return m_demo != PowerupManager::POWERUP_NOTHING; }
    // ------------------------------------------------------------------------
    /** The power-up that is demonstrated, or POWERUP_NOTHING. */
    static PowerupManager::PowerupType getDemo()             { return m_demo; }
    // ------------------------------------------------------------------------
    /** Tracks contain special items for the tutorial. */
    static bool hasOwnItems()
                       { return isRelativityLesson() || isDrivingLesson(); }

    TutorialWorld();
    virtual unsigned int getNumberOfRescuePositions() const OVERRIDE;
    // ------------------------------------------------------------------------
    /** Determines the rescue position index of the specified kart. */
    virtual unsigned int getRescuePositionIndex(AbstractKart *kart) OVERRIDE;
    // ------------------------------------------------------------------------
    /** Returns the bullet transformation for the specified rescue index. */
    virtual btTransform getRescueTransform(unsigned int index) const OVERRIDE;
    // ------------------------------------------------------------------------
    virtual const btTransform &getStartTransform(int index) OVERRIDE;
    // ------------------------------------------------------------------------
    virtual void reset(bool restart=false) OVERRIDE;
    // ------------------------------------------------------------------------
    virtual void update(int ticks) OVERRIDE;
    // ------------------------------------------------------------------------
    virtual void pause(Phase phase) OVERRIDE;
    // ------------------------------------------------------------------------
    virtual void unpause() OVERRIDE;
    // ------------------------------------------------------------------------
    void startRelativityLesson();
    // ------------------------------------------------------------------------
    /** There is no race, so the player doesn't lose positions. */
    std::pair<int, video::SColor>
        getSpeedometerDigit(const AbstractKart *kart) const OVERRIDE
              { return std::make_pair(1, video::SColor(255, 255, 255, 255)); }
    // ------------------------------------------------------------------------
    /** The timer and the proper time show the current run of the lesson. */
    bool shouldDrawTimer() const OVERRIDE
                        { return m_lesson_state != LESSON_NONE; }
    // ------------------------------------------------------------------------
    float  getLessonRoadTime() const             { return m_lesson_road_time; }
    // ------------------------------------------------------------------------
    double getLessonKartTime() const             { return m_lesson_kart_time; }
    // ------------------------------------------------------------------------
    double getLessonRoadDistance() const     { return m_lesson_road_distance; }
    // ------------------------------------------------------------------------
    double getLessonKartDistance() const     { return m_lesson_kart_distance; }

};   // class TutorialWorld

#endif
