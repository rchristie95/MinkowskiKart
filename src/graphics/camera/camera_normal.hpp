//
//  MinkowskiKart - a fun racing game with go-kart
//  Copyright (C) 2004-2015 Steve Baker <sjbaker1@airmail.net>
//  Copyright (C) 2006-2015 MinkowskiKart-Team, Steve Baker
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

#ifndef HEADER_CAMERA_NORMAL_HPP
#define HEADER_CAMERA_NORMAL_HPP

#include "graphics/camera/camera.hpp"

#include "utils/cpp2011.hpp"

/**
  * \brief Handles the normal racing camera
  * \ingroup graphics
  */
class CameraNormal : public Camera
{

private:

    /** Current ambient light for this camera. */
    video::SColor   m_ambient_light;

    /** Distance between the camera and the kart. */
    float           m_distance;

    /** The speed at which the camera changes position. */
    float           m_position_speed;

    /** The speed at which the camera target changes position. */
    float           m_target_speed;

    /** Factor of the effects of steering in camera aim. */
    float           m_rotation_range;

    Vec3            m_camera_offset;

    Mode            m_last_smooth_mode;

    // Relativity close-chase camera state (world-space, bypasses the
    // kart-local offset pipeline to avoid pitch-induced clipping).
    btVector3       m_rc_pos;           // world-space camera position
    btVector3       m_rc_kart_pos;      // where the kart was in the last frame
    btVector3       m_rc_motion;        // smoothed direction of travel, or 0
    btVector3       m_gravity_tilt;     // smoothed, see TerrainInfo::getGravityTilt
    btVector3       m_rc_target;        // world-space look-at target
    float           m_rc_heading;       // smoothed heading to prevent turn-snap
    btVector3       m_rc_forward;       // forward direction of the kart
    btVector3       m_rc_up;            // upward direction of the kart/road normal
    bool            m_rc_initialized;   // false until first update seeds the state
    bool            m_in_black_hole;    // if the last update was in a black hole
    float           m_rescue_camera_blend;

    /** How far the player has turned the view, to the right and up (radians). */
    float           m_look_yaw;
    float           m_look_pitch;

    /** The last target of the relativity camera before the view was turned. */
    btVector3       m_unturned_target;
    bool            m_has_unturned_target;

    /** Where the camera waits for the end of an explosion. */
    btVector3       m_waiting_position;
    bool            m_is_waiting;

    /** How much the camera shakes, from 0 to 1, and the time for that. */
    float           m_shake;
    float           m_shake_time;

    void updateRelativityCamera(float dt);
    void updateShake();
    void updateGravityTilt();
    btMatrix3x3 getTiltedBasis(const btMatrix3x3& basis) const;
    btVector3 getShake() const;
    void addRescueView();
    bool updateInBlackHole();
    void addLook();
    void moveCamera(float dt, bool smooth, float above_kart,
                    float cam_angle, float distance);

    void getCameraSettings(Mode mode,
                           float *above_kart, float *cam_angle,
                           float *side_way, float *distance,
                           bool *smoothing, float *cam_roll_angle);
    
    void positionCamera(float dt, float above_kart, float cam_angle,
                        float side_way, float distance, float smoothing,
                        float cam_roll_angle);

    btVector3 m_kart_position;
    btQuaternion m_kart_rotation;

    // TV spectator cameras defined by track designer (soccer). Always follow ball.
    static std::vector<Vec3> m_tv_cameras;

    // TV camera selection smoothing
    int   m_tv_current_index = -1;
    float m_tv_switch_cooldown = 0.0f; // seconds remaining before next switch
    static float m_tv_min_delta2;       // required improvement (squared distance) to switch
    static float m_tv_cooldown_default; // default cooldown after a switch (seconds)

    // Give a few classes access to the constructor (mostly for inheritance)
    friend class Camera;
    friend class CameraDebug;
    friend class CameraEnd;
             CameraNormal(Camera::CameraType type, int camera_index,
                          AbstractKart* kart);
    virtual ~CameraNormal() {}
public:

    void restart();
    static void shakeAll(const Vec3& position, float max_distance);
    // ------------------------------------------------------------------------
    bool canLookAround();
    void turnLook(float yaw, float pitch);
    void resetLook();
    // ------------------------------------------------------------------------
    bool isDebug() { return false; }
    // ------------------------------------------------------------------------
    bool isFPS() { return false; }
    // ------------------------------------------------------------------------
    virtual void update(float dt) OVERRIDE;
    // ------------------------------------------------------------------------
    virtual void shift(const Vec3& before, const Vec3& shift) OVERRIDE;
    // ------------------------------------------------------------------------
    /** Sets the ambient light for this camera. */
    void setAmbientLight(const video::SColor &color) { m_ambient_light=color; }
    // ------------------------------------------------------------------------
    void setDistanceToKart(float distance) { m_distance = distance; }
    // ------------------------------------------------------------------------
    float getDistanceToKart() const { return m_distance; }
    // ------------------------------------------------------------------------
    /** Returns the current ambient light. */
    const video::SColor &getAmbientLight() const {return m_ambient_light; }
    // ------------------------------------------------------------------------
    // Load TV cameras from XML section <tv-cameras> in scene.xml
    static void readTVCameras(const XMLNode &root);
    // ------------------------------------------------------------------------
    // clean all TV camera
    static void clearTVCameras();
    // ------------------------------------------------------------------------
    // Returns true if at least one TV camera was loaded
    static bool hasTVCameras() { return !m_tv_cameras.empty(); }

};   // class CameraNormal

#endif

/* EOF */
