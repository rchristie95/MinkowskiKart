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

#include "modes/standard_race.hpp"
#include "LinearMath/btTransform.h"

/** The tutorial consists of two parts on different tracks: driving is taught by
 *  the script of the tutorial track. It is followed by the relativity lesson:
 *  the player drives along the same straight with three different speeds of
 *  light, and compares the time on the track with the time on the kart. */
class TutorialWorld : public StandardRace
{
private:
    enum LessonState
    {
        LESSON_NONE,        //!< Not in the lesson, i.e. on the tutorial track
        LESSON_APPROACH,    //!< Kart is in front of the start gate
        LESSON_RUN,         //!< Kart is between the gates
        LESSON_RESULT       //!< The result of the run is displayed
    };
    LessonState m_lesson_state;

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

    void findLessonGates();
    void startLessonRun(unsigned int run, bool move_kart);
    void updateLesson();

protected:
    virtual void newLap(unsigned int kart_index) OVERRIDE;

public:
    /** The track of the relativity lesson. */
    static const char* const LESSON_TRACK;

    static bool isRelativityLesson();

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
    void startRelativityLesson();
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
