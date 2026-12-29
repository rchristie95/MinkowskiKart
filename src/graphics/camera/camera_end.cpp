//
//  MinkowskiKart - a fun racing game with go-kart
//  Copyright (C) 2006-2016 Joerg Henrichs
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

#include "graphics/camera/camera_end.hpp"

#include "config/user_config.hpp"
#include "graphics/sp/sp_base.hpp"
#include "karts/abstract_kart.hpp"
#include "physics/triangle_mesh.hpp"
#include "race/race_manager.hpp"
#include "tracks/drive_graph.hpp"
#include "tracks/track.hpp"
#include "utils/test_env.hpp"

#include "ICameraSceneNode.h"

#include <algorithm>
#include <cstdlib>

AlignedArray<CameraEnd::EndCameraInformation> CameraEnd::m_end_cameras;
// ============================================================================
CameraEnd::CameraEnd(int camera_index, AbstractKart* kart)
         : CameraNormal(Camera::CM_TYPE_END, camera_index, kart)
{
    reset();
    if(m_end_cameras.size()>0)
        m_camera->setPosition(m_end_cameras[0].m_position.toIrrVector());
    m_current_end_camera = 0;
    if (m_end_cameras.size() > 1)
    {
        bool found = false;
        for (unsigned i = 0; i < m_end_cameras.size(); i++)
        {
            if (m_end_cameras[i].isReached(kart->getSmoothedXYZ()))
            {
                m_camera->setPosition(m_end_cameras[i].m_position.toIrrVector());
                m_current_end_camera = i;
                m_next_end_camera = i + 1;
                if (m_next_end_camera >= (unsigned)m_end_cameras.size())
                    m_next_end_camera = 0;
                found = true;
                break;
            }
        }
        if (!found)
            m_next_end_camera = 1;
    }
    else
        m_next_end_camera = 0;
    setFoV();
    update(0);
}   // Camera

//-----------------------------------------------------------------------------
/** This function clears all end camera data structure. This is necessary
 *  since all end cameras are shared between all camera instances (i.e. are
 *  static), otherwise (if no end camera is defined for a track) the old
 *  end camera structure would be used.
 */
void CameraEnd::clearEndCameras()
{
    m_end_cameras.clear();
}   // clearEndCameras

//-----------------------------------------------------------------------------
/** Reads the information about the end camera. This information is shared
 *  between all cameras, so this is a static function.
 *  \param node The XML node containing all end camera informations
 */
void CameraEnd::readEndCamera(const XMLNode &root)
{
    m_end_cameras.clear();
    if (RaceManager::get()->getMinorMode() == RaceManager::MINOR_MODE_EASTER_EGG)
        return;
    for(unsigned int i=0; i<root.getNumNodes(); i++)
    {
        unsigned int index = i;
        // In reverse mode, reverse the order in which the
        // end cameras are read.
        if(DriveGraph::get() != NULL && DriveGraph::get()->isReverse())
            index = root.getNumNodes() - 1 - i;
        const XMLNode *node = root.getNode(index);
        EndCameraInformation eci;
        if(!eci.readXML(*node)) continue;
        m_end_cameras.push_back(eci);
    }   // for i<getNumNodes()
}   // readEndCamera


//-----------------------------------------------------------------------------
/** The camera ahead of the kart tilts with it, so it would be below the road if
 *  the kart leans forward. Moves the camera up in this case.
 */
void CameraEnd::keepAboveRoad()
{
    const float MIN_HEIGHT = 0.8f;
    const Vec3 position(m_camera->getPosition());
    // Up is not always the y axis, e.g. on a Moebius strip
    btVector3 up = m_kart->getNormal();
    // At its seam the road can point to its other side for a moment
    if (up.dot(m_kart->getSmoothedTrans().getBasis().getColumn(1)) < 0.0f)
        up = -up;
    const float above_kart =
        (float)(position - m_kart->getSmoothedXYZ()).dot(up);
    // Start close to the height of the kart, there may be a road above it
    const btVector3 from = position + up * std::max(1.5f - above_kart, 0.0f);
    const btVector3 to = position - up * MIN_HEIGHT;
    btVector3 hit;
    const Material* material;
    if (Track::getCurrentTrack()->getTriangleMesh().castRay(from, to, &hit,
        &material))
    {
        m_camera->setPosition(Vec3(hit + up * MIN_HEIGHT).toIrrVector());
    }
    else if (above_kart < MIN_HEIGHT)
    {
        // Next to the road, or too far above it: not below the kart
        m_camera->setPosition(Vec3(position + up * (MIN_HEIGHT - above_kart))
                              .toIrrVector());
    }
}   // keepAboveRoad

//-----------------------------------------------------------------------------
/** Called once per time frame to move the camera to the right position.
 * This function handles the end camera. It adjusts the camera position
 *  according to the current camera type, and checks if a switch to the
 *  next camera should be made.
 *  \param dt Time step size.
 */
void CameraEnd::update(float dt)
{
    Camera::update(dt);
    m_camera->setNearValue(1.0f);

    // Debug: MK_TEST_END_CAMERA=2 (or another number above 1) stands next to
    // the road ahead of the kart, shows that many kart lengths, and moves on
    // after the kart has passed.
    static const char* test = testEnv("MK_TEST_END_CAMERA");
    static const float test_lengths = test ? (float)atof(test) : 0.0f;
    if (test_lengths > 1.0f)
    {
        core::vector3df seen = m_kart->getSmoothedXYZ().toIrrVector();
#ifndef SERVER_ONLY
        SP::getSeenKart(m_kart->getNode(), &seen);
#endif
        const btTransform& trans = m_kart->getSmoothedTrans();
        const btVector3 at = trans.inverse() *
            btVector3(m_test_position.X, m_test_position.Y, m_test_position.Z);
        // The kart is seen late, so wait until it is seen going away
        if (!m_test_placed || at.length() > 40.0f ||
            (at.z() < 0.0f && (m_test_position - seen).getLength() > 6.0f &&
             (seen - m_test_position).dotProduct(
                Vec3(trans.getBasis().getColumn(2)).toIrrVector()) > 0.0f))
        {
            m_test_position = Vec3(trans * btVector3(2.6f, 0.7f, 9.0f))
                              .toIrrVector();
            m_test_placed = true;
        }
        m_camera->setNearValue(0.3f);
        m_camera->setPosition(m_test_position);
        m_camera->setTarget(seen);
        m_camera->setFOV(core::clamp(test_lengths *
            atan2f(m_kart->getKartLength(),
                   (m_test_position - seen).getLength()), 0.05f, 1.6f));
        return;
    }

    // First test if the kart is close enough to the next end camera, and
    // if so activate it.
    if( m_end_cameras.size()>0 &&
        m_end_cameras[m_next_end_camera].isReached(m_kart->getSmoothedXYZ()))
    {
        m_current_end_camera = m_next_end_camera;
        if(m_end_cameras[m_current_end_camera].m_type
            ==EndCameraInformation::EC_STATIC_FOLLOW_KART)
        {
            m_camera->setPosition(
                m_end_cameras[m_current_end_camera].m_position.toIrrVector()
                );
        }
        setFoV();
        m_next_end_camera++;
        if(m_next_end_camera>=(unsigned)m_end_cameras.size())
            m_next_end_camera = 0;
    }

    EndCameraInformation::EndCameraType info
        = m_end_cameras.size()==0 ? EndCameraInformation::EC_AHEAD_OF_KART
                                  : m_end_cameras[m_current_end_camera].m_type;

    switch(info)
    {
    case EndCameraInformation::EC_STATIC_FOLLOW_KART:
        {
            // Since the camera has no parents, we can use the relative
            // position here (otherwise we need to call updateAbsolutePosition
            // after changing the relative position in order to get the right
            // position here).
            const core::vector3df &cp = m_camera->getPosition();
            // Light needs some time to get here, so aim at the place where
            // the kart is seen. Otherwise a fast kart is not in the picture.
            core::vector3df kp = m_kart->getSmoothedXYZ().toIrrVector();
#ifndef SERVER_ONLY
            SP::getSeenKart(m_kart->getNode(), &kp);
#endif
            // Estimate the fov, assuming that the vector from the camera to
            // the kart and the kart length are orthogonal to each other
            // --> tan (fov) = kart_length / camera_kart_distance
            // In order to show a little bit of the surrounding of the kart
            // the kart length is multiplied by 6 (experimentally found)
            float fov = 6*atan2(m_kart->getKartLength(),
                                (cp-kp).getLength());
            m_camera->setFOV(fov);
            m_camera->setTarget(kp);
            break;
        }
    case EndCameraInformation::EC_AHEAD_OF_KART:
        {
            float cam_angle = UserConfigParams::m_camera_backward_up_angle
                            * DEGREE_TO_RAD;

            positionCamera(dt, /*above_kart*/0.75f,
                           cam_angle, /*side_way*/0,
                           2.0f*getDistanceToKart(), /*smoothing*/false, 0.0f);
            keepAboveRoad();
            break;
        }
    default: break;
    }   // switch

}   // update
