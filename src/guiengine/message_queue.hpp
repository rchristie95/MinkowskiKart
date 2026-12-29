//
//  MinkowskiKart - a fun racing game with go-kart
//  Copyright (C) 2014-2015 Joerg Henrichs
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

#ifndef HEADER_MESSAGE_QUEUE_HPP
#define HEADER_MESSAGE_QUEUE_HPP

#include "irrString.h"

#include <queue>
#include <vector>

using namespace irr;

namespace MessageQueue
{
    /** The various message type which can be shown (which might use a
     *  different look. This type is used to sort the messages, so it is
     *  important that messages that need to be shown as early as possible
     *  will be listed last (i.e. have highest priority). */
    enum MessageType
    {
        MT_FRIEND,
        MT_ACHIEVEMENT,
        MT_GENERIC,
        MT_ERROR,
        MT_PROGRESS
    };

    void add(MessageType mt, const core::stringw &message);
    void addStatic(MessageType mt, const core::stringw &message);
    void addLatest(MessageType mt, const core::stringw &message);
    void showProgressBar(int progress, const core::stringw& msg);
    void updatePosition();
    /** Sets how much of the bottom corners of the screen is in use, e.g. by
     *  the minimap and the dashboard of a race. Messages avoid these areas.
     *  All values are in pixels, 0 if nothing is displayed. */
    void setUsedCorners(int left, int right, int height);
    void update(float dt);
    void discardStatic();
    void resetGlobalVariables();
};   // namespace GUIEngine
#endif
