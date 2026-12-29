//  MinkowskiKart - a fun racing game with go-kart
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

#ifndef HEADER_FLASH_SCALE_HPP
#define HEADER_FLASH_SCALE_HPP

#include "config/user_config.hpp"

/** Factor for the brightness of flashes: 1, or less if the player wants
 *  reduced flashing. Only for what is drawn, never for the simulation. */
inline float getFlashScale()
{
    return UserConfigParams::m_reduce_flashing ? 0.4f : 1.0f;
}   // getFlashScale

#endif
