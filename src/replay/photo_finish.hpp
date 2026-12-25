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


#ifndef HEADER_PHOTO_FINISH_HPP
#define HEADER_PHOTO_FINISH_HPP

#include "LinearMath/btVector3.h"

class AbstractKart;

namespace irr
{
    namespace scene { class ISceneNode; }
    struct SEvent;
}

/** Shows the player crossing the line again in slow motion before the results:
 *  first as a camera at rest next to the line sees it, then in the frame of the
 *  player, as places of the karts at the same time of that frame.
 *
 *  The world stands still meanwhile, and only scene nodes are moved, so this
 *  can't change the race or its results. */
namespace PhotoFinish
{
    /** Forgets everything, for a new race or when the world is deleted. */
    void reset();
    /** Remembers where all karts are drawn. Called once per frame. */
    void record();
    /** Called when a kart finished the race.
     *  \param finish_time The exact time on the clock of the race. */
    void onFinish(const AbstractKart* kart, float finish_time);
    /** Called when the results should be shown. Starts the replay.
     *  \return True as long as the results have to wait for it. */
    bool update();
    bool isPlaying();
    /** Any key ends the replay.
     *  \return True if the event was used for that. */
    bool handleInput(const irr::SEvent& event);
    /** The same for a button of a gamepad that was just pressed. */
    bool handleButton();
    /** Moves karts and camera, instead of World::updateGraphics. */
    void updateGraphics();
    void renderCaption();

    // For the renderer, only while isPlaying()
    /** The time of the track that is shown by the camera at the line. */
    double getDrawnTime();
    /** The speed of light on the track. Items that change it for the kart of the
     *  player don't matter for a camera next to the line. */
    float getLightSpeed();
    /** If light needs time. Otherwise the picture is what is measured, not what
     *  is seen, so the renderer must not add any effects of relativity. */
    bool showsLight();
    void getKartMotion(const AbstractKart* kart, btVector3* velocity,
                       float* gamma, bool* shielded);
    /** The shape of a kart in the frame of the player: it is this many times
     *  longer along the direction of its movement, before the view matrix
     *  contracts everything.
     *  \return False if node is not the root of a kart, or without this frame. */
    bool getKartShape(const irr::scene::ISceneNode* node, btVector3* centre,
                      btVector3* direction, float* stretch);
}   // namespace PhotoFinish

#endif
