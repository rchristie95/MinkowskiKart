//  MinkowskiKart - a fun racing game with go-kart
//
//  Copyright (C) 2013-2015 Lionel Fuentes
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

#ifndef HEADER_CRASH_REPORTING_HPP
#define HEADER_CRASH_REPORTING_HPP

#include <string>

namespace CrashReporting
{
    void installHandlers();
    /** Tells the handlers where to find the log file and where to store a
     *  memory dump. This has to be known before a crash. Does nothing on
     *  systems without a crash window.
     *  \param dir The folder of the user files, with a '/' at the end.
     *  \param log_file Full path of the log file. */
    void setReportFiles(const std::string& dir, const std::string& log_file);
    void getCallStack(std::string& callstack);
}


#endif // HEADER_CRASH_REPORTING_HPP
