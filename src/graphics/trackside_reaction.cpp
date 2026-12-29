//
//  SuperTuxKart - a fun racing game with go-kart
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

#ifndef SERVER_ONLY

#include "graphics/trackside_reaction.hpp"

#include "graphics/camera/camera.hpp"
#include "graphics/sp/sp_base.hpp"
#include "karts/abstract_kart.hpp"
#include "modes/world.hpp"
#include "tracks/track.hpp"
#include "utils/test_env.hpp"

#include <ge_material_manager.hpp>
#include <ICameraSceneNode.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>
#include <vector>

namespace
{
    const unsigned MAX_KARTS = GE::GEMaterialManager::MAX_GRASS_KARTS;

    /** Heading and speed in one number, which is exact in a float.
     *  grass.vert unpacks it. */
    float packMotion(const btVector3& velocity)
    {
        const float speed = std::sqrt(velocity.x() * velocity.x() +
                                      velocity.z() * velocity.z());
        float heading = std::atan2(velocity.x(), velocity.z());
        if (heading < 0.0f)
            heading += 2.0f * SIMD_PI;
        const int h = (int)std::lround(heading * 256.0f / (2.0f * SIMD_PI))
                    % 256;
        const int s = std::min((int)std::lround(speed * 16.0f), 1023);
        return (float)(h + 256 * s);
    }   // packMotion
}

// ----------------------------------------------------------------------------
/** Passes the karts which are closest to a camera to the grass shader. */
void TracksideReaction::update(World* world)
{
    // Debug: switches these effects off, to compare the look and frame rate
    static const bool disabled = testEnv("MK_TEST_NO_REACTION") != NULL;
    if (disabled)
        return;

    std::vector<std::pair<float, const AbstractKart*> > karts;
    for (unsigned i = 0; i < world->getNumKarts(); i++)
    {
        const AbstractKart* kart = world->getKart(i);
        if (kart->isEliminated() || !kart->isVisible())
            continue;
        float distance = 1e10f;
        for (unsigned c = 0; c < Camera::getNumCameras(); c++)
        {
            const core::vector3df eye =
                Camera::getCamera(c)->getCameraSceneNode()->getPosition();
            distance = std::min(distance,
                (kart->getSmoothedXYZ() - Vec3(eye)).length2());
        }
        karts.emplace_back(distance, kart);
    }
    std::sort(karts.begin(), karts.end());

    float data[MAX_KARTS * 4] = {};
    for (unsigned i = 0; i < MAX_KARTS; i++)
    {
        float* entry = data + i * 4;
        if (i >= karts.size())
        {
            entry[3] = -1.0f;
            continue;
        }
        // Plants have to move when the kart is seen next to them
        core::vector3df seen = karts[i].second->getSmoothedXYZ().toIrrVector();
        SP::getSeenKart(karts[i].second->getNode(), &seen);
        const Vec3 xyz(seen);
        entry[0] = xyz.getX();
        entry[1] = xyz.getY();
        entry[2] = xyz.getZ();
        entry[3] = packMotion(karts[i].second->getVelocity());
    }
    GE::GEMaterialManager::setGrassKarts(data);
    GE::GEMaterialManager::setWetness(
        Track::getCurrentTrack()->isRaining() ? 1.0f : 0.0f);
}   // update

// ----------------------------------------------------------------------------
void TracksideReaction::reset()
{
    float data[MAX_KARTS * 4] = {};
    for (unsigned i = 0; i < MAX_KARTS; i++)
        data[i * 4 + 3] = -1.0f;
    GE::GEMaterialManager::setGrassKarts(data);
    GE::GEMaterialManager::setWetness(0.0f);
}   // reset

#endif
