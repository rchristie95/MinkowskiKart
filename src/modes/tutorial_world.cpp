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

#include "audio/sfx_manager.hpp"
#include "config/stk_config.hpp"
#include "config/user_config.hpp"
#include "graphics/camera/camera_normal.hpp"
#include "graphics/irr_driver.hpp"
#include "graphics/sp/sp_base.hpp"
#include "guiengine/message_queue.hpp"
#include "input/device_manager.hpp"
#include "input/input.hpp"
#include "input/input_device.hpp"
#include "input/input_manager.hpp"
#include "items/attachment.hpp"
#include "items/item_manager.hpp"
#include "items/projectile_manager.hpp"
#include "items/powerup.hpp"
#include "items/black_hole.hpp"
#include "karts/controller/controller.hpp"
#include "karts/controller/kart_control.hpp"
#include "karts/kart.hpp"
#include "karts/max_speed.hpp"
#include "physics/physical_object.hpp"
#include "physics/physics.hpp"
#include "race/race_manager.hpp"
#include "relativity/relativity_math.hpp"
#include "relativity/relativistic_state.hpp"
#include "scriptengine/script_engine.hpp"
#include "tracks/drive_graph.hpp"
#include "tracks/graph.hpp"
#include "tracks/terrain_info.hpp"
#include "tracks/quad.hpp"
#include "tracks/track.hpp"
#include "tracks/track_object.hpp"
#include "tracks/track_object_manager.hpp"
#include "utils/log.hpp"
#include "utils/string_utils.hpp"
#include "utils/time.hpp"
#include "utils/translation.hpp"

#include <ISceneNode.h>
#include <angelscript.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>

const char* const TutorialWorld::DRIVING_TRACK = "mobius_track";
const char* const TutorialWorld::LESSON_TRACK = "gedankenring";

namespace
{
/** Speed of light in each run: effects too small to notice, and the last one
 *  is like a race with extreme relativity. */
const float LESSON_C_LIGHT[] = { 1000.0f, 20.0f };
const float LESSON_MAX_BETA[] = { 0.98f, 0.99f };
const unsigned int LESSON_RUNS =
    sizeof(LESSON_C_LIGHT) / sizeof(LESSON_C_LIGHT[0]);

/** Distance of the start position to the start gate. */
const float LESSON_RUN_UP = 24.0f;
/** The run is restarted if the kart is further away from the straight. */
const float LESSON_MAX_OFFSET = 25.0f;
/** How long the result of a run, and of all runs is displayed. */
const float LESSON_RESULT_DURATION = 3.0f;
const float LESSON_SUMMARY_DURATION = 14.0f;

/** The demo of the warp bubble: the player watches a kart that becomes faster
 *  than light. It overtakes the light it has already sent out, so the light from
 *  two places arrives together: two karts appear at one point and move apart. The
 *  one that moves back meets the image of the kart from before the bubble, and
 *  both disappear.
 *  The kart is really driven, and uses the same bubble as in a race, with the
 *  speed of light and the slow motion of a race. So only the places are set here.
 *  All distances are relative to where it passes the player. */
const float FLYBY_START    = -107.0f;
/** The player starts to see it here, still slower than light. */
const float FLYBY_VISIBLE  = -84.0f;
/** The bubble lasts for about 62 m. The further away it starts, the longer the
 *  kart is seen twice, but it has to last until the kart passes. */
const float FLYBY_BUBBLE   = -62.0f;
const float FLYBY_END      = 26.0f;
/** A pass is over when its last image is this far out of view. */
const float FLYBY_OUT_OF_VIEW = 1.5f;
/** How fast it drives before the bubble, as a part of the speed of light. */
const float FLYBY_BETA     = 0.6f;
/** Position on the straight, and of the player beside the middle of the road. */
const float FLYBY_POSITION     = 205.0f;
const float FLYBY_PLAYER_SIDE  = 6.0f;
/** The player looks a bit towards the approaching kart (in radians). */
const float FLYBY_VIEW_ANGLE   = 0.45f;

/** The other demos: the player stands on the road and uses the power-up. With
 *  time dilation and the photon both karts drive, see isChaseDemo. */
struct PowerupDemo
{
    PowerupManager::PowerupType m_type;
    /** How far the other kart is ahead, or 0 if it isn't needed. */
    float        m_distance;
    /** Real time (in seconds) from the start to the use, from the use until the
     *  player starts to drive (or < 0), and from the use to the end. */
    float        m_intro;
    float        m_drive_delay;
    float        m_duration;
};   // struct PowerupDemo
/** Real time after which the demo of the black hole ends in any case. */
const float MAX_DEMO_FALL_TIME = 50.0f;

const PowerupDemo POWERUP_DEMOS[] =
{
    // The wave slows down those behind its owner. Closer to it they would soon be
    // in the calm zone that is left out around the way of the owner.
    { PowerupManager::POWERUP_TIME_DILATION,      18.0f, 8.0f, -1.0f, 16.0f },
    { PowerupManager::POWERUP_ASTEROID,           18.0f, 6.0f, -1.0f, 30.0f },
    { PowerupManager::POWERUP_BLACK_HOLE,         32.0f, 7.0f, -1.0f, 14.0f },
    { PowerupManager::POWERUP_ZIPPER,              0.0f, 6.0f,  0.0f, 14.0f },
    { PowerupManager::POWERUP_PHOTON,             7.0f, 8.0f, -1.0f, 12.0f },
    { PowerupManager::POWERUP_SUPER_POSITION,      0.0f, 6.0f,  4.0f, 18.0f },
    { PowerupManager::POWERUP_ANTI_KARTICLE,      -9.0f, 6.0f,  0.0f,  9.0f },
    { PowerupManager::POWERUP_WORMHOLE,            0.0f, 6.0f,  5.0f, 13.0f },
    { PowerupManager::POWERUP_MAXWELL_BOLTZMANN,  14.0f, 6.0f, -1.0f, 14.0f }
};
/** With the photon both karts drive as fast as they can without help. The one
 *  behind can only overtake because of the photon. They are this far beside the
 *  middle of the road. */
const float DEMO_PHOTON_SIDE  = 1.6f;
/** With time dilation both drive with this part of the speed of light. If they
 *  were faster, the one ahead would look much smaller. */
const float DEMO_WAVE_BETA    = 0.5f;
/** The demo of the photon is over when the player is this far ahead. */
const float DEMO_PHOTON_AHEAD = 7.0f;

/** When the player tries a power-up, how long (in real seconds) it takes until
 *  there is a new one, and until the explanation is removed. */
const float TRY_REFILL_DELAY = 3.0f;
const float TRY_TEXT_DURATION = 14.0f;
/** Where the other kart is then, and how far it can get before it is moved. */
const float TRY_DISTANCE     = 18.0f;
const float TRY_MAX_DISTANCE = 60.0f;

/** Where the player waits, after the start gate. */
const float DEMO_POSITION  = 95.0f;
/** The boxes for super position are this far ahead of the player. */
const float DEMO_BOXES     = 16.0f;

/** While watching a demo: how fast the keys turn the view (in radians per second
 *  of real time). */
const float LOOK_YAW_SPEED   = 1.5f;
const float LOOK_PITCH_SPEED = 1.1f;

/** How long (in seconds) the last message is displayed. */
const float LESSON_END_DURATION = 9.0f;
/** Distance of the waiting kart to the start gate. */
const float FLYBY_PARKED       = -84.0f;

/** Speed of light and part of it that karts can reach when learning to drive:
 *  the same as with the preset for extreme relativity. */
const float DRIVING_C_LIGHT  = 20.0f;
const float DRIVING_MAX_BETA = 0.99f;

/** The driving lesson starts at this node of the drive graph. */
const int DRIVING_START_NODE = 48;

/** A function of the script of the track that displays a message, and the node
 *  at which it is called. All of them fit into one lap, which ends where it was
 *  started. Then the relativity lesson starts. */
struct DrivingMessage
{
    int         m_node;
    const char *m_function;
};   // struct DrivingMessage
const DrivingMessage DRIVING_MESSAGES[] =
{
    {  DRIVING_START_NODE, "tutorial_drive"         },
    {  127,                "tutorial_bananas"       },
    {  224,                "tutorial_giftboxes"     },
    {  455,                "tutorial_backgiftboxes" },
    {  605,                "tutorial_nitro_collect" },
    {  795,                "tutorial_nitro_use"     },
    {  942,                "tutorial_skidding"      },
    { 1090,                "tutorial_skidding2"     },
    { 1237,                "tutorial_rescue"        },
    { 1440,                "tutorial_endmessage"    }
};
const unsigned int NUM_DRIVING_MESSAGES =
    sizeof(DRIVING_MESSAGES) / sizeof(DRIVING_MESSAGES[0]);

/** The current demo, or NULL if it is one of those with a kart passing by. */
const PowerupDemo* getPowerupDemo(PowerupManager::PowerupType type)
{
    for (const PowerupDemo& demo : POWERUP_DEMOS)
    {
        if (demo.m_type == type)
            return &demo;
    }
    return NULL;
}   // getPowerupDemo

// ----------------------------------------------------------------------------
/** Both karts drive equally fast, one behind the other. */
bool isChaseDemo(PowerupManager::PowerupType type)
{
    return type == PowerupManager::POWERUP_PHOTON ||
           type == PowerupManager::POWERUP_TIME_DILATION;
}   // isChaseDemo

// ----------------------------------------------------------------------------
/** If the other kart has to be behind when the player tries the power-up. */
bool isForKartBehind(PowerupManager::PowerupType type)
{
    return type == PowerupManager::POWERUP_ANTI_KARTICLE ||
           type == PowerupManager::POWERUP_TIME_DILATION;
}   // isForKartBehind

// ----------------------------------------------------------------------------
/** The demos have the speed of light that is chosen for races. If it is so fast
 *  that even a warp bubble doesn't outrun it, it is the usual one instead. */
float getDemoCLight()
{
    return std::min((float)UserConfigParams::m_relativity_normal_c_light,
                    DRIVING_C_LIGHT);
}   // getDemoCLight

// ----------------------------------------------------------------------------
/** How to turn the true redshift on and off. */
core::stringw getRedshiftText()
{
    InputDevice* device =
        input_manager->getDeviceManager()->getLatestUsedDevice();
    const DeviceConfig* config = device ? device->getConfiguration() : NULL;
    if (!config || config->getMappingIdString(PA_TRUE_DOPPLER) == L"none")
    {
        return _("Light also changes its color: blue ahead, red behind.\n"
                 "Turn it on in the options for relativity,\n"
                 "where you can also turn it off again.");
    }
    //I18N: %s is the key for the true redshift. Keep it short!
    return _("Press <%s> to see how light changes its color:\n"
             "blue ahead of you, red behind you.\n"
             "Press it again to turn this off.",
             config->getBindingAsString(PA_TRUE_DOPPLER));
}   // getRedshiftText

// ----------------------------------------------------------------------------
/** The last line of the first message of a demo. */
core::stringw getLookHint()
{
    // The buttons on a touch screen don't turn the view
    if (UserConfigParams::m_multitouch_draw_gui &&
        input_manager->getDeviceManager()->getMultitouchDevice())
        return L"";
    //I18N: While watching a demonstration of a power-up. Keep it short!
    return core::stringw(L"\n") + _("Use the mouse, the right stick or the steering to look around.");
}   // getLookHint

// ----------------------------------------------------------------------------
/** What is explained before and after the power-up is used. A message has at
 *  most three lines. */
core::stringw getDemoText(PowerupManager::PowerupType type, bool is_used)
{
    switch (type)
    {
    case PowerupManager::POWERUP_TIME_DILATION:
        return is_used ?
            _("Its wave slows your time, your light and you.\n"
              "The kart that sent it stays fast and escapes.") :
            _("Time dilation: you both drive at half the speed\n"
              "of light. The kart ahead will send a wave.");
    case PowerupManager::POWERUP_ASTEROID:
        return is_used ?
            _("You see the impact late:\nits light has to come back to you.") :
            _("Asteroid: a big rock that falls out of a wormhole\nin front of the kart ahead of you.");
    case PowerupManager::POWERUP_BLACK_HOLE:
        return is_used ?
            _("The bar chooses the spin: fire again to throw it.\n"
              "It curves to the left or right, or flies straight\n"
              "from the middle, without any spin.") :
            _("Black hole: two lasers in a ring squeeze light\n"
              "until it becomes a tiny black hole.");
    case PowerupManager::POWERUP_ZIPPER:
        return is_used ?
            _("The closer you are to the speed of light,\n"
              "the more the view bends forward.") :
            _("Rocket booster: takes you closer\nto the speed of light.");
    case PowerupManager::POWERUP_PHOTON:
        return is_used ?
            _("Photon! It pulls you forward and dazzles\n"
              "the other driver, so you can overtake.") :
            _("Both karts drive as fast as they can,\n"
              "so you can't catch the one ahead.");
    case PowerupManager::POWERUP_SUPER_POSITION:
        return is_used ?
            _("Each one is a gift and an angry cat,\n"
              "until you drive into it and find out.") :
            _("Superposition: for a few seconds,\n"
              "nobody knows what is in the boxes.");
    case PowerupManager::POWERUP_ANTI_KARTICLE:
        return is_used ?
            _("Look back: as you accelerate, it drives\n"
              "the other way, into the kart behind you.") :
            _("Anti-karticle: creates your antiparticle,\n"
              "which mirrors how you drive.");
    case PowerupManager::POWERUP_WORMHOLE:
        return is_used ?
            _("Drive in here, and come out there.\n"
              "Other karts can use it too!") :
            _("Wormhole: a shortcut through spacetime,\n"
              "to a place further along the road.");
    case PowerupManager::POWERUP_MAXWELL_BOLTZMANN:
        return is_used ?
            _("It is pushed around at random,\n"
              "like a speck of dust in warm air.") :
            _("Maxwell-Boltzmann: heats up the kart\nin first place, or the next one if you lead.");
    default:
        return "";
    }
}   // getDemoText

// ----------------------------------------------------------------------------
/** For the other kart: it stands still, or drives along the straight. */
class ParkedController : public Controller
{
private:
    bool  m_drives;
    float m_steer;
    /** It doesn't accelerate if it is faster than this. */
    float m_wanted_speed;

public:
    ParkedController(AbstractKart* kart) : Controller(kart)
                                       { setControllerName("ParkedController");
                                         m_drives = false; m_steer = 0.0f;
                                         m_wanted_speed = 0.0f; }
    virtual void reset() OVERRIDE                                            {}
    /** Accelerates while it drives, and brakes otherwise. */
    virtual void update(int ticks) OVERRIDE
    {
        // At rest the brake is the reverse gear
        m_controls->setBrake(!m_drives && m_kart->getSpeed() > 0.2f);
        // Drivers can't see much after a photon, and are as careful as in
        // SkiddingAI::handleAccelerationAndBraking
        const bool is_careful = m_kart->getBlockedByPhotonTicks() > 0 &&
            m_kart->getSpeed() > m_kart->getCurrentMaxSpeed() * 0.5f;
        m_controls->setAccel(m_drives && !is_careful &&
            m_kart->getSpeed() < m_wanted_speed ? 1.0f : 0.0f);
        m_controls->setSteer(m_drives ? m_steer : 0.0f);
    }
    void drive(bool drives, float steer, float wanted_speed = 1000.0f)
                                     { m_drives = drives; m_steer = steer;
                                       m_wanted_speed = wanted_speed; }
    virtual void handleZipper(bool play_sound) OVERRIDE                      {}
    virtual void collectedItem(const ItemState &item,
                               float previous_energy=0) OVERRIDE             {}
    virtual void crashed(const AbstractKart *k) OVERRIDE                     {}
    virtual void crashed(const Material *m) OVERRIDE                         {}
    virtual void setPosition(int p) OVERRIDE                                 {}
    virtual bool isLocalPlayerController() const OVERRIDE      { return false; }
    virtual bool isPlayerController() const OVERRIDE           { return false; }
    virtual bool disableSlipstreamBonus() const OVERRIDE        { return true; }
    virtual bool saveState(BareNetworkString *buffer) const OVERRIDE
                                                               { return false; }
    virtual void rewindTo(BareNetworkString *buffer) OVERRIDE                {}
    virtual bool action(PlayerAction action, int value,
                        bool dry_run=false) OVERRIDE           { return false; }
    virtual void newLap(int lap) OVERRIDE                                    {}
    virtual void skidBonusTriggered() OVERRIDE                               {}
    virtual void finishedRace(float time) OVERRIDE                           {}
};   // class ParkedController

// ----------------------------------------------------------------------------
/** The direction to the right of the road, if y points up. */
Vec3 getSideOf(const Vec3& direction)
{
    Vec3 side = Vec3(0.0f, 1.0f, 0.0f).cross(direction);
    side.normalize();
    return side;
}   // getSideOf

// ----------------------------------------------------------------------------
/** The node of the road next to a point, which can be below the road. */
int findNearestNode(const Vec3& position)
{
    int nearest = Graph::UNKNOWN_SECTOR;
    float min_distance = std::numeric_limits<float>::max();
    for (unsigned int i = 0; i < Graph::get()->getNumNodes(); i++)
    {
        const float distance =
            (Graph::get()->getQuad(i)->getCenter() - position).length2();
        if (distance < min_distance)
        {
            min_distance = distance;
            nearest = i;
        }
    }
    return nearest;
}   // findNearestNode

// ----------------------------------------------------------------------------
/** The rotation of a kart that stands on a surface. */
btMatrix3x3 getKartRotation(const Vec3& direction, const Vec3& normal)
{
    Vec3 z = direction - normal * direction.dot(normal);
    z.normalize();
    const Vec3 x = Vec3(normal.cross(z));
    return btMatrix3x3(x.getX(), normal.getX(), z.getX(),
                       x.getY(), normal.getY(), z.getY(),
                       x.getZ(), normal.getZ(), z.getZ());
}   // getKartRotation

// ----------------------------------------------------------------------------
/** Karts are not driven here, so they have to be moved in every time step. */
void setKartMotion(AbstractKart* abstract_kart, const btTransform& transform,
                   const Vec3& velocity)
{
    Kart* kart = dynamic_cast<Kart*>(abstract_kart);
    if (!kart)
        return;
    kart->getBody()->proceedToTransform(transform);
    kart->getBody()->setInterpolationWorldTransform(transform);
    kart->getBody()->setLinearVelocity(velocity);
    kart->getBody()->setInterpolationLinearVelocity(velocity);
    kart->getBody()->setAngularVelocity(btVector3(0, 0, 0));
    kart->getBody()->setInterpolationAngularVelocity(btVector3(0, 0, 0));
    kart->setTrans(transform);
    kart->syncPostPhysicsState(0);
}   // setKartMotion

}   // namespace

bool TutorialWorld::m_shows_demo = false;
float TutorialWorld::m_look_keys[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
double TutorialWorld::m_look_time = 0.0;
PowerupManager::PowerupType TutorialWorld::m_demo =
    PowerupManager::POWERUP_NOTHING;

//-----------------------------------------------------------------------------
/** Returns true if the current race is the second part of the tutorial. */
bool TutorialWorld::isRelativityLesson()
{
    return RaceManager::get()->isTutorialMode() &&
           RaceManager::get()->getTrackName() == LESSON_TRACK;
}   // isRelativityLesson

//-----------------------------------------------------------------------------
/** Returns true if the current race is the first part of the tutorial. */
bool TutorialWorld::isDrivingLesson()
{
    return RaceManager::get()->isTutorialMode() &&
           RaceManager::get()->getTrackName() == DRIVING_TRACK;
}   // isDrivingLesson

//-----------------------------------------------------------------------------
TutorialWorld::TutorialWorld()
{
    m_stop_music_when_dialog_open = false;
    m_next_message             = 0;
    m_driven_distance          = 0.0f;
    m_last_position            = -1.0f;
    m_driving_finished         = false;
    m_driving_start.setIdentity();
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
    m_flyby_heard              = false;
    m_flyby_boring             = false;
    m_flyby_distance           = FLYBY_START;
    m_flyby_seen               = FLYBY_START;
    m_demo_used                = false;
    m_demo_time                = 0.0;
    m_try_empty                = 0.0;
    m_pause_time               = 0.0;
    m_demo_player.setIdentity();
    m_flyby_player.setIdentity();
    m_flyby_parked.setIdentity();
}   // TutorialWorld

//-----------------------------------------------------------------------------
/** Returns false while the lesson shows the kart with fast light. The last run is like a normal race. */
bool TutorialWorld::hasRaceRules()
{
    if (!isRelativityLesson())
        return true;
    const TutorialWorld* world = dynamic_cast<TutorialWorld*>(getWorld());
    if (isDemo())
        return world != NULL;
    return world && (world->m_lesson_state == LESSON_END ||
                     world->m_lesson_run + 1 == LESSON_RUNS);
}   // hasRaceRules

//-----------------------------------------------------------------------------
/** The first run is not slowed down, since fast light needs no slow motion. */
double TutorialWorld::getLessonTimeScale()
{
    if (isRelativityLesson() && hasRaceRules())
    {
        return Relativity::getTimeScale(RaceManager::get()->getDifficulty(),
                                        isDemo() ? getDemoCLight() :
                                        DRIVING_C_LIGHT, DRIVING_MAX_BETA);
    }
    return 1.0;
}   // getLessonTimeScale

//-----------------------------------------------------------------------------
/** Returns true e.g. while the first light of the other kart is on its way,
 *  which doesn't have to be played slowly. */
bool TutorialWorld::isNothingToSee()
{
    const TutorialWorld* world = dynamic_cast<TutorialWorld*>(getWorld());
    return world && world->m_lesson_state == LESSON_FLYBY &&
        world->m_flyby_boring;
}   // isNothingToSee

//-----------------------------------------------------------------------------
/** The player looks ahead again. */
void TutorialWorld::resetLook()
{
    for (unsigned int i = 0; i < Camera::getNumCameras(); i++)
    {
        CameraNormal* camera = dynamic_cast<CameraNormal*>(Camera::getCamera(i));
        if (camera)
            camera->resetLook();
    }
}   // resetLook

//-----------------------------------------------------------------------------
/** While a demo is shown, the keys for driving turn the view of the player.
 *  \param value How far the key is pressed, 0 if it is released.
 *  \return True if the kart must not react to this key. */
bool TutorialWorld::lookAction(PlayerAction action, int value)
{
    if (!isShowingDemo())
        return false;
    int key;
    switch (action)
    {
    case PA_STEER_LEFT:  key = 0; break;
    case PA_STEER_RIGHT: key = 1; break;
    case PA_ACCEL:       key = 2; break;
    case PA_BRAKE:       key = 3; break;
    // The demo uses the power-up itself
    case PA_FIRE:
    case PA_RESCUE:      return value != 0;
    default:             return false;
    }
    m_look_keys[key] = std::min(1.0f, (float)value / Input::MAX_VALUE);
    return true;
}   // lookAction

//-----------------------------------------------------------------------------
/** Called by the camera once per frame. Uses real time, since a demo can be
 *  played in slow motion.
 *  \param yaw, pitch How far the keys turn the view in this frame.
 *  \return False if no demo is shown. */
bool TutorialWorld::getLookKeys(float* yaw, float* pitch)
{
    if (!isShowingDemo())
        return false;
    const double now = StkTime::getRealTime();
    // The first frame, or one after a break, must not turn it far
    const float dt = (float)std::max(0.0, std::min(now - m_look_time, 0.1));
    m_look_time = now;
    *yaw   = (m_look_keys[1] - m_look_keys[0]) * LOOK_YAW_SPEED * dt;
    *pitch = (m_look_keys[2] - m_look_keys[3]) * LOOK_PITCH_SPEED * dt;
    return true;
}   // getLookKeys

//-----------------------------------------------------------------------------
Controller* TutorialWorld::loadAIController(AbstractKart *kart)
{
    return new ParkedController(kart);
}   // loadAIController

//-----------------------------------------------------------------------------
/** The kart that passes by, or NULL. */
AbstractKart* TutorialWorld::getOtherKart() const
{
    for (unsigned int i = 0; i < getNumKarts(); i++)
    {
        if (!getKart(i)->getController()->isLocalPlayerController() &&
            getKart(i) != getLocalPlayerKart(0))
            return getKart(i);
    }
    return NULL;
}   // getOtherKart

//-----------------------------------------------------------------------------
void TutorialWorld::reset(bool restart)
{
    StandardRace::reset(restart);
    if (isRelativityLesson())
    {
        m_shows_demo     = isDemo();
        resetLook();
        std::fill(m_look_keys, m_look_keys + 4, 0.0f);
        m_lesson_results = "";
        startLessonRun(0, /*move_kart*/false);
        if (isDemo())
        {
            Relativity::setRaceRules(getDemoCLight(), DRIVING_MAX_BETA);
            MessageQueue::discardStatic();
            const core::stringw text = getDemoText(m_demo, /*is_used*/false);
            if (!text.empty())
            {
                MessageQueue::addStatic(MessageQueue::MT_GENERIC,
                                        text + getLookHint());
            }
        }
    }
    else if (isDrivingLesson())
    {
        m_next_message  = 0;
        m_last_position = -1.0f;
        m_driving_finished = false;
        // Karts drive like in any other race
        Relativity::setRaceRules(DRIVING_C_LIGHT, DRIVING_MAX_BETA);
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

    m_flyby_parked = StandardRace::getRescueTransform(findNearestNode(
        m_lesson_gate + m_lesson_direction * FLYBY_PARKED));
    if (const PowerupDemo* demo = getPowerupDemo(m_demo))
    {
        m_lesson_start = getRoadTransform(DEMO_POSITION);
        if (demo->m_distance != 0.0f)
            m_flyby_parked = getRoadTransform(DEMO_POSITION + demo->m_distance);
        if (isChaseDemo(m_demo))
        {
            const Vec3 offset =
                getSideOf(m_lesson_direction) * DEMO_PHOTON_SIDE;
            m_lesson_start.setOrigin(m_lesson_start.getOrigin() - offset);
            m_flyby_parked.setOrigin(m_flyby_parked.getOrigin() + offset);
        }
        if (m_demo == PowerupManager::POWERUP_SUPER_POSITION)
            placeDemoItems();
    }
}   // findLessonGates

//-----------------------------------------------------------------------------
/** Returns the middle of the straight at a distance from the start gate. */
btTransform TutorialWorld::getRoadTransform(float distance) const
{
    Vec3 position = m_lesson_gate + m_lesson_direction * distance;
    const Vec3 middle =
        Graph::get()->getQuad(findNearestNode(position))->getCenter();
    const Vec3 side = getSideOf(m_lesson_direction);
    position += side * (middle - position).dot(side);
    position.setY(middle.getY());
    Vec3 normal(0.0f, 1.0f, 0.0f);
    TerrainInfo terrain;
    terrain.update(position + Vec3(0.0f, 4.0f, 0.0f));
    if (terrain.getMaterial())
    {
        normal = terrain.getNormal();
        position.setY(terrain.getHoT());
    }
    btTransform transform;
    transform.setOrigin(position);
    transform.setBasis(getKartRotation(m_lesson_direction, normal));
    return transform;
}   // getRoadTransform

//-----------------------------------------------------------------------------
/** Only possible while the race is set up. */
void TutorialWorld::placeDemoItems()
{
    const btTransform road = getRoadTransform(DEMO_POSITION + DEMO_BOXES);
    const Vec3 normal = Vec3(road.getBasis().getColumn(1));
    for (int i = -1; i <= 1; i++)
    {
        Track::getCurrentTrack()->getItemManager()->placeItem(
            ItemState::ITEM_BONUS_BOX,
            Vec3(road * btVector3(2.5f * i, 0.0f, 0.0f)), normal);
    }
}   // placeDemoItems

//-----------------------------------------------------------------------------
const btTransform &TutorialWorld::getStartTransform(int index)
{
    if (isDrivingLesson() && Graph::get() &&
        (int)Graph::get()->getNumNodes() > DRIVING_START_NODE)
    {
        m_driving_start = StandardRace::getRescueTransform(DRIVING_START_NODE);
        return m_driving_start;
    }
    if (!isRelativityLesson())
        return StandardRace::getStartTransform(index);
    if (!m_lesson_start_valid)
        findLessonGates();
    // Players are the last karts
    return index < (int)RaceManager::get()->getNumberOfKarts() - 1 ?
        m_flyby_parked : m_lesson_start;
}   // getStartTransform

//-----------------------------------------------------------------------------
/** Both parts pass the finish line before they are over. */
void TutorialWorld::newLap(unsigned int kart_index)
{
    if (!hasOwnItems())
        StandardRace::newLap(kart_index);
}   // newLap

//-----------------------------------------------------------------------------
/** The menu gets the keys while it is open, also when they are released. */
void TutorialWorld::pause(Phase phase)
{
    std::fill(m_look_keys, m_look_keys + 4, 0.0f);
    m_pause_time = StkTime::getRealTime();
    StandardRace::pause(phase);
}   // pause

//-----------------------------------------------------------------------------
/** The time in the menu doesn't count for the demos and messages. */
void TutorialWorld::unpause()
{
    StandardRace::unpause();
    if (m_pause_time <= 0.0)
        return;
    const double duration = StkTime::getRealTime() - m_pause_time;
    m_pause_time = 0.0;
    for (double* time : { &m_demo_time, &m_try_empty })
    {
        if (*time > 0.0)
            *time += duration;
    }
    if (m_lesson_result_end > 0.0f &&
        m_lesson_result_end < std::numeric_limits<float>::max())
        m_lesson_result_end += (float)duration;
}   // unpause

//-----------------------------------------------------------------------------
void TutorialWorld::update(int ticks)
{
    StandardRace::update(ticks);
    updateLesson();
    if (isDrivingLesson())
    {
        updateBoxGravity();
        updateDriving();
    }
}   // update

//-----------------------------------------------------------------------------
/** The road is banked everywhere, so its gravity has to keep the boxes on it.
 *  This also works for boxes that are too high above the road to find it with
 *  Graph::findRoadSector. */
void TutorialWorld::updateBoxGravity()
{
    const Graph* graph = Graph::get();
    Track* track = Track::getCurrentTrack();
    if (!graph)
        return;
    for (TrackObject* object : track->getTrackObjectManager()->getObjects())
    {
        PhysicalObject* box = object->getPhysicalObject();
        if (!box || !box->isDynamic() || !box->getBody()->isActive())
            continue;
        const Vec3 position = box->getBody()->getCenterOfMassPosition();
        const Quad* nearest = NULL;
        float min_distance = std::numeric_limits<float>::max();
        for (unsigned int i = 0; i < graph->getNumNodes(); i++)
        {
            // The other side of the road is at the same place
            const Quad* quad = graph->getQuad(i);
            const Vec3 offset = position - quad->getCenter();
            const float distance = offset.length2();
            if (distance < min_distance && offset.dot(quad->getNormal()) > 0.0f)
            {
                min_distance = distance;
                nearest = quad;
            }
        }
        if (nearest)
        {
            box->getBody()->setGravity(nearest->getNormal() *
                                       -track->getGravity());
        }
    }
}   // updateBoxGravity

//-----------------------------------------------------------------------------
/** Displays messages when the kart gets to certain places, and starts the
 *  relativity lesson at the end. */
void TutorialWorld::updateDriving()
{
    const DriveGraph* graph = DriveGraph::get();
    if (!isRacePhase() || !graph)
        return;
    if (m_driving_finished)
        return;

    const float lap = graph->getLapLength();
    const float position = getDistanceDownTrackForKart(0, false);
    if (m_last_position < 0.0f)
        m_driven_distance = graph->getDistanceFromStart(DRIVING_START_NODE);
    else
    {
        float step = position - m_last_position;
        if (step < -0.5f * lap)
            step += lap;
        else if (step > 0.5f * lap)
            step -= lap;
        // Not if the other side of the road is found for a moment
        if (std::fabs(step) < 0.25f * lap)
            m_driven_distance += step;
    }
    m_last_position = position;

    if (m_next_message >= NUM_DRIVING_MESSAGES)
    {
        if (m_driven_distance >=
            graph->getDistanceFromStart(DRIVING_START_NODE) + lap)
        {
            m_driving_finished = true;
            Log::info("TutorialWorld", "One lap was driven in %.1f s.",
                      getTime());
            scheduleRelativityLesson();
        }
        return;
    }
    const DrivingMessage& next = DRIVING_MESSAGES[m_next_message];
    if (m_driven_distance < graph->getDistanceFromStart(next.m_node) - 0.5f)
        return;

    // Whoever missed all gift boxes or nitro can still try to use them
    AbstractKart* kart = getKart(0);
    const std::string function = next.m_function;
    if (function == "tutorial_backgiftboxes" &&
        kart->getPowerup()->getType() == PowerupManager::POWERUP_NOTHING)
        kart->setPowerup(PowerupManager::POWERUP_ASTEROID, 3);
    if (function == "tutorial_nitro_use" && kart->getEnergy() < 5.0f)
        kart->setEnergy(5.0f);

    Scripting::ScriptEngine::getInstance()->runFunction(true,
        "void " + function + "(int)",
        [](asIScriptContext* ctx) { ctx->SetArgDWord(0, 0); });
    m_next_message++;
}   // updateDriving

//-----------------------------------------------------------------------------
/** Called by the script of the old tutorial track at its end. */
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
    Relativity::setRaceRules(LESSON_C_LIGHT[run], LESSON_MAX_BETA[run]);

    if (move_kart)
    {
        AbstractKart *kart = getLocalPlayerKart(0);
        // Each run has the same conditions: an empty tank and all nitro cans
        kart->setEnergy(0.0f);
        Track::getCurrentTrack()->getItemManager()->reset();
        kart->getBody()->setLinearVelocity(btVector3(0, 0, 0));
        kart->getBody()->setAngularVelocity(btVector3(0, 0, 0));
        moveKartTo(kart, m_lesson_start);
    }
    if (AbstractKart* other = getOtherKart())
        other->getNode()->setVisible(false);

    core::stringw text;
    if (run == 0)
        text = _("Run 1 of 2: light is very fast, like in real life.\n"
                 "Grab the nitro and race to the finish gate!");
    else
        text = _("Run 2 of 2: now light is slow, like in a race.\n"
                 "Watch how the road bends around you!");
    MessageQueue::discardStatic();
    MessageQueue::addStatic(MessageQueue::MT_GENERIC, text);
}   // startLessonRun

//-----------------------------------------------------------------------------
void TutorialWorld::updateLesson()
{
    if (m_lesson_state == LESSON_NONE || !isRacePhase())
        return;
    Kart *kart = dynamic_cast<Kart*>(getLocalPlayerKart(0));
    if (!kart)
        return;

    if (m_lesson_length <= 0.0f)
    {
        // No gates, see findLessonGates
        m_lesson_state = LESSON_NONE;
        scheduleExitRace();
        return;
    }

    if (isDemo() && m_lesson_state == LESSON_APPROACH)
    {
        // The view can be dragged
        irr_driver->showPointer();
        if (getPowerupDemo(m_demo))
            startDemo();
        else
            startFlyby();
    }
    if (m_lesson_state == LESSON_FLYBY)
    {
        updateFlyby();
        return;
    }
    if (m_lesson_state == LESSON_DEMO)
    {
        updateDemo();
        return;
    }
    if (m_lesson_state == LESSON_TRY)
    {
        updateTry();
        return;
    }
    if (m_lesson_state == LESSON_END)
    {
        if (StkTime::getRealTime() >= m_lesson_result_end)
        {
            m_lesson_result_end = std::numeric_limits<float>::max();
            scheduleExitRace();
        }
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
            m_lesson_state = LESSON_END;
            m_lesson_result_end =
                (float)StkTime::getRealTime() + LESSON_END_DURATION;
            MessageQueue::discardStatic();
            MessageQueue::addStatic(MessageQueue::MT_ACHIEVEMENT,
                _("You are now ready to race. Good luck!\n"
                  "To see what each power-up does, go to\n"
                  "Information > Powerups in the main menu."));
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
        // Only where light is slow enough to see it
        if (m_lesson_run + 1 == LESSON_RUNS)
        {
            MessageQueue::discardStatic();
            MessageQueue::addStatic(MessageQueue::MT_GENERIC,
                                    getRedshiftText());
        }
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

    //I18N: Result of a run in the tutorial: speed of light in metres per
    //I18N: second, then distance in metres and time in seconds, measured on the track and on the kart.
    //I18N: Keep it short!
    // As displayed on the dashboard
    const double time_scale = Relativity::getRaceTimeScale();
    const core::stringw result =
        _("c = %s m/s: track %s m, %s s; kart %s m, %s s",
          core::stringw((int)std::lround(
              LESSON_C_LIGHT[m_lesson_run] / time_scale)),
          core::stringw((int)std::lround(m_lesson_road_distance)),
          core::stringw((int)std::lround(m_lesson_road_time * time_scale)),
          core::stringw((int)std::lround(m_lesson_kart_distance)),
          core::stringw((int)std::lround(m_lesson_kart_time * time_scale)));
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
            _("The closer you are to the speed of light, the shorter the "
              "road becomes!"));
    }
}   // updateLesson

//-----------------------------------------------------------------------------
/** Puts the player beside the road, looking across it. */
void TutorialWorld::startFlyby()
{
    AbstractKart* player = getLocalPlayerKart(0);
    m_flyby_centre = m_lesson_gate + m_lesson_direction * FLYBY_POSITION;
    const int sector = findNearestNode(m_flyby_centre);
    if (!getOtherKart())
    {
        Log::error("TutorialWorld", "No kart to pass by.");
        finishDemo();
        return;
    }
    // The gates are not exactly in the middle of the road
    const Vec3 side = getSideOf(m_lesson_direction);
    const Vec3 middle = Graph::get()->getQuad(sector)->getCenter();
    m_flyby_centre += side * (middle - m_flyby_centre).dot(side);
    m_flyby_centre.setY(middle.getY());
    // The other kart comes from the right
    const Vec3 view = side * std::cos(FLYBY_VIEW_ANGLE) -
                      m_lesson_direction * std::sin(FLYBY_VIEW_ANGLE);
    m_flyby_player.setOrigin(m_flyby_centre - side * FLYBY_PLAYER_SIDE);
    m_flyby_player.setBasis(getKartRotation(view, Vec3(0.0f, 1.0f, 0.0f)));
    player->setEnergy(0.0f);
    setKartMotion(player, m_flyby_player, Vec3(0.0f, 0.0f, 0.0f));
    moveKartTo(player, m_flyby_player);
    m_flyby_player = player->getBody()->getCenterOfMassTransform();
    startFlybyPass();
}   // startFlyby

//-----------------------------------------------------------------------------
void TutorialWorld::startFlybyPass()
{
    m_flyby_heard    = false;
    m_demo_used      = false;
    m_flyby_distance = FLYBY_START;
    m_flyby_seen     = FLYBY_START;
    m_flyby_boring   = true;
    m_lesson_state   = LESSON_FLYBY;
    Relativity::setRaceRules(getDemoCLight(), DRIVING_MAX_BETA);
    AbstractKart* other = getOtherKart();
    ProjectileManager::get()->cleanup();
    other->decreaseShieldTime();
    other->getAttachment()->clear();
    getLocalPlayerKart(0)->getAttachment()->clear();
    // The graphics of invisible karts are not moved, but light from this pass
    // is needed. The start is only seen while time runs faster.
    other->getNode()->setVisible(true);
    const btTransform start = getRoadTransform(FLYBY_POSITION + FLYBY_START);
    setKartMotion(other, start, Vec3(0.0f, 0.0f, 0.0f));
    moveKartTo(other, start);
    setKartMotion(other, other->getBody()->getCenterOfMassTransform(),
                  m_lesson_direction * (FLYBY_BETA * getDemoCLight()));

    MessageQueue::discardStatic();
    const core::stringw text =
        _("Here comes a kart, slower than light. Its warp\n"
          "bubble will outrun that light: you see it twice!");
    MessageQueue::addStatic(MessageQueue::MT_GENERIC, text + getLookHint());
}   // startFlybyPass

//-----------------------------------------------------------------------------
/** Returns where on its way the other kart leaves the view of the player. If the
 *  player follows it by turning the view, this is later. */
float TutorialWorld::getFlybyEnd() const
{
    if (Camera::getNumCameras() == 0)
        return FLYBY_END;
    scene::ICameraSceneNode* camera = Camera::getCamera(0)->getCameraSceneNode();
    const Vec3 side = getSideOf(m_lesson_direction);
    const Vec3 eye = Vec3(camera->getPosition()) - m_flyby_centre;
    const Vec3 view = Vec3(camera->getTarget() - camera->getPosition());
    const float half_width =
        std::atan(std::tan(camera->getFOV() * 0.5f) * camera->getAspectRatio());
    // Looking elsewhere doesn't end the pass before it would have been seen
    const Vec3 ahead = Vec3(m_flyby_player.getBasis().getColumn(2));
    const float angle = half_width + std::max(
        std::atan2(view.dot(m_lesson_direction), view.dot(side)),
        std::atan2(ahead.dot(m_lesson_direction), ahead.dot(side)));
    // It never leaves a very wide view
    if (angle > 1.4f)
        return FLYBY_END;
    const float across = -eye.dot(side);
    return std::max(0.0f, std::min(FLYBY_END, FLYBY_OUT_OF_VIEW +
        eye.dot(m_lesson_direction) + across * std::tan(angle)));
}   // getFlybyEnd

//-----------------------------------------------------------------------------
void TutorialWorld::updateFlyby()
{
    AbstractKart* player = getLocalPlayerKart(0);
    AbstractKart* other  = getOtherKart();
    if (!player->getKartAnimation())
        setKartMotion(player, m_flyby_player, Vec3(0.0f, 0.0f, 0.0f));

    const float c_light = Relativity::getConfiguredNormalCLight();
    const Vec3 position = Vec3(other->getXYZ());
    m_flyby_distance = (position - m_flyby_centre).dot(m_lesson_direction);
    if (m_flyby_distance >= FLYBY_BUBBLE && !m_demo_used)
    {
        m_demo_used = true;
        Log::info("TutorialWorld", "Warp bubble at %.1f m with %.2f c.",
                  m_flyby_distance, other->getSpeed() / c_light);
        other->setPowerup(PowerupManager::POWERUP_WARP_BUBBLE, 1);
        other->getPowerup()->use();
        other->setPowerup(PowerupManager::POWERUP_NOTHING, 0);
    }
    if (ParkedController* parked =
        dynamic_cast<ParkedController*>(other->getController()))
    {
        parked->drive(true, getSteering(other, 0.0f),
                      other->isShielded() ? 1000.0f : FLYBY_BETA * c_light);
    }

    m_flyby_seen = m_flyby_distance;
    unsigned int num_images = 1;
#ifndef SERVER_ONLY
    core::vector3df seen;
    if (SP::getSeenKart(other->getNode(), &seen) > 0.0)
        m_flyby_seen = (Vec3(seen) - m_flyby_centre).dot(m_lesson_direction);
    // Before the first frame of this pass the last one is still seen
    m_flyby_seen = std::min(m_flyby_seen, m_flyby_distance);
    num_images = SP::getNumKartImages(other->getNode());
#endif
    m_flyby_boring = m_flyby_seen < FLYBY_VISIBLE;
    if (m_flyby_seen > getFlybyEnd())
    {
        startTry();
        return;
    }

    if (getTicksSinceStart() % 12 == 0)
    {
        Log::debug("TutorialWorld", "Passing at %.1f m seen at %.1f m, %d images, "
            "speed %.2f c, real time %.1f.", m_flyby_distance, m_flyby_seen,
            num_images, other->getSpeed() / c_light, StkTime::getRealTime());
    }
    if (!m_flyby_heard && num_images > 1)
    {
        m_flyby_heard = true;
        SFXManager::get()->quickSound("warpbubble_use");
        Log::info("TutorialWorld", "The kart splits in two.");
    }
}   // updateFlyby

//-----------------------------------------------------------------------------
/** Puts both karts where the demo starts. */
void TutorialWorld::placeDemoKarts()
{
    const PowerupDemo* demo = getPowerupDemo(m_demo);
    AbstractKart* player = getLocalPlayerKart(0);
    ProjectileManager::get()->cleanup();
    Track::getCurrentTrack()->getItemManager()->reset();
    for (PlayerAction action : { PA_ACCEL, PA_STEER_LEFT, PA_STEER_RIGHT,
                                 PA_LOOK_BACK })
        player->getController()->action(action, 0);
    for (AbstractKart* kart : { player, getOtherKart() })
    {
        if (!kart)
            continue;
        kart->setEnergy(0.0f);
        kart->decreaseShieldTime();
        kart->getAttachment()->clear();
        const btTransform& start =
            kart == player ? m_lesson_start : m_flyby_parked;
        setKartMotion(kart, start, Vec3(0.0f, 0.0f, 0.0f));
        moveKartTo(kart, start);
        kart->getNode()->setVisible(kart == player ||
            m_lesson_state == LESSON_TRY || demo->m_distance != 0.0f);
    }
    m_demo_player = player->getBody()->getCenterOfMassTransform();
    if (isChaseDemo(m_demo) && getOtherKart())
    {
        // A photon that was just used can still make one of them faster
        float speed = std::min(player->getCurrentMaxSpeed(),
                               getOtherKart()->getCurrentMaxSpeed());
        if (m_demo == PowerupManager::POWERUP_TIME_DILATION)
            speed = std::min(speed, DEMO_WAVE_BETA * getDemoCLight());
        for (AbstractKart* kart : { player, getOtherKart() })
        {
            setKartMotion(kart, kart->getBody()->getCenterOfMassTransform(),
                          m_lesson_direction * speed);
        }
    }
}   // placeDemoKarts

//-----------------------------------------------------------------------------
/** Puts both karts back, and lets the player read what happens next. */
void TutorialWorld::startDemo()
{
    AbstractKart* player = getLocalPlayerKart(0);
    m_demo_used    = false;
    m_demo_time    = StkTime::getRealTime();
    m_lesson_state = LESSON_DEMO;
    // After a restart it is still where startTry() has put it
    if (getPowerupDemo(m_demo)->m_distance == 0.0f)
    {
        m_flyby_parked = StandardRace::getRescueTransform(findNearestNode(
            m_lesson_gate + m_lesson_direction * FLYBY_PARKED));
    }

    placeDemoKarts();
    if (m_demo != PowerupManager::POWERUP_TIME_DILATION)
        player->setPowerup(m_demo, 1);
    if (const AbstractKart* other = getOtherKart())
    {
        const Vec3 p = Vec3(player->getXYZ()), o = Vec3(other->getXYZ());
        Log::info("TutorialWorld", "Demo: player %.1f %.1f %.1f (position "
            "%d), other kart %.1f %.1f %.1f (position %d).", p.getX(), p.getY(),
            p.getZ(), player->getPosition(), o.getX(), o.getY(), o.getZ(),
            other->getPosition());
    }

    MessageQueue::discardStatic();
    MessageQueue::addStatic(MessageQueue::MT_GENERIC,
        getDemoText(m_demo, /*is_used*/false) + getLookHint());
}   // startDemo

//-----------------------------------------------------------------------------
void TutorialWorld::updateDemo()
{
    const PowerupDemo* demo = getPowerupDemo(m_demo);
    AbstractKart* player = getLocalPlayerKart(0);
    AbstractKart* other  = getOtherKart();
    // The messages have to be read, so this is measured in real time
    const float time = (float)(StkTime::getRealTime() - m_demo_time);
    const bool drives = m_demo_used && demo->m_drive_delay >= 0.0f &&
                        time >= demo->m_drive_delay;
    const bool is_photon = m_demo == PowerupManager::POWERUP_PHOTON;
    const bool is_chase = isChaseDemo(m_demo);
    const float ahead = is_chase ? updateChase() : 0.0f;
    if (!is_chase && !drives && !player->getKartAnimation())
        setKartMotion(player, m_demo_player, Vec3(0.0f, 0.0f, 0.0f));
    if (drives)
        player->getController()->action(PA_ACCEL, Input::MAX_VALUE);

    if (!m_demo_used)
    {
        // The other kart has to be where the power-up will be used
        if (!is_chase && other && !other->getKartAnimation())
            setKartMotion(other, m_flyby_parked, Vec3(0.0f, 0.0f, 0.0f));
        if (time < demo->m_intro)
            return;
#ifndef SERVER_ONLY
        core::vector3df seen;
        if (other && SP::getSeenKart(other->getNode(), &seen) > 0.0)
        {
            const Vec3 start = Vec3(player->getXYZ());
            Log::info("TutorialWorld", "Demo: the other kart is %.1f m away "
                "and seen at %.1f m.",
                (Vec3(other->getXYZ()) - start).length(),
                (Vec3(seen) - start).length());
        }
#endif
        m_demo_used = true;
        m_demo_time = StkTime::getRealTime();
        m_demo_fall_end = -1.0;
        // The player sees at once what a wave does, but only much later what
        // happens to somebody behind. So here it is sent by the kart ahead.
        AbstractKart* user = other &&
            m_demo == PowerupManager::POWERUP_TIME_DILATION ? other : player;
        user->setPowerup(m_demo, 1);
        user->getPowerup()->use();
        user->setPowerup(PowerupManager::POWERUP_NOTHING, 0);
        if (m_demo == PowerupManager::POWERUP_ANTI_KARTICLE)
            player->getController()->action(PA_LOOK_BACK, Input::MAX_VALUE);
        MessageQueue::discardStatic();
        MessageQueue::addStatic(MessageQueue::MT_GENERIC,
                                getDemoText(m_demo, /*is_used*/true));
        Log::info("TutorialWorld", "Demo: used power-up %d.", (int)m_demo);
        return;
    }

    if (m_demo == PowerupManager::POWERUP_BLACK_HOLE)
    {
        // Shows the whole bar first. The other kart is straight ahead.
        BlackHole* hole = BlackHole::getHeld(player);
        if (hole && hole->getSwings() > 2.0f && hole->getSpin() == 0.0f)
        {
            hole->release();
            MessageQueue::discardStatic();
            MessageQueue::addStatic(MessageQueue::MT_GENERIC,
                _("Whoever falls in seems to freeze at the horizon,\n"
                  "and gets out when the black hole evaporates."));
        }
    }

#ifndef SERVER_ONLY
    // The player sees later that the other kart is free again
    if (m_demo == PowerupManager::POWERUP_BLACK_HOLE && other)
    {
        const double now = stk_config->ticks2Time(getTicksSinceStart());
        if (other->isSwallowed())
        {
            m_demo_fall     = other->getXYZ();
            m_demo_fall_end = now;
        }
        const double SHOWN_AFTER = 0.4;
        if (m_demo_fall_end >= 0.0 && time < MAX_DEMO_FALL_TIME &&
            !SP::isEventSeen(m_demo_fall, m_demo_fall_end + SHOWN_AFTER, player))
            return;
    }
#endif

    if ((time < demo->m_duration && !(is_photon && ahead > DEMO_PHOTON_AHEAD)) ||
        player->getKartAnimation() ||
        (other && other->getKartAnimation()))
        return;
    Log::info("TutorialWorld", "Demo: over, the player moved %.1f m, the "
        "other kart %.1f m.",
        (Vec3(player->getXYZ()) - Vec3(m_demo_player.getOrigin())).length(),
        other ? (Vec3(other->getXYZ()) -
                 Vec3(m_flyby_parked.getOrigin())).length() : 0.0f);
    startTry();
}   // updateDemo

//-----------------------------------------------------------------------------
/** How a kart has to steer to stay at a distance from the middle of the straight.
 *  Positive values are to the right. */
float TutorialWorld::getSteering(const AbstractKart* kart, float wanted) const
{
    const Vec3 side = getSideOf(m_lesson_direction);
    const Vec3 position = Vec3(kart->getXYZ());
    const Vec3 middle =
        Graph::get()->getQuad(findNearestNode(position))->getCenter();
    const float offset = (position - middle).dot(side);
    const float heading =
        Vec3(kart->getTrans().getBasis().getColumn(2)).dot(side);
    const float steer = 0.08f * (wanted - offset) - 1.5f * heading;
    return std::max(-0.4f, std::min(steer, 0.4f));
}   // getSteering

//-----------------------------------------------------------------------------
/** Both karts drive along the straight, with the photon at their highest speed
 *  without help, and with time dilation at a part of the speed of light. The
 *  other one is ahead of the player, until one of them uses the power-up.
 *  \return How far the player is ahead of the other kart. */
float TutorialWorld::updateChase()
{
    AbstractKart* player = getLocalPlayerKart(0);
    AbstractKart* other  = getOtherKart();
    if (!other)
        return 0.0f;
    const float ahead = (Vec3(player->getXYZ()) - Vec3(other->getXYZ()))
        .dot(m_lesson_direction);
    const float steer = getSteering(player, -DEMO_PHOTON_SIDE);
    Controller* controller = player->getController();
    // Where time is slow, the same part of the speed of light is a lower speed
    const float wanted_speed = m_demo == PowerupManager::POWERUP_PHOTON ?
        1000.0f : DEMO_WAVE_BETA * getDemoCLight();
    controller->action(PA_ACCEL,
        player->getSpeed() < wanted_speed * player->getLapse() ?
        Input::MAX_VALUE : 0);
    controller->action(PA_STEER_LEFT, 0);
    controller->action(PA_STEER_RIGHT, 0);
    controller->action(steer < 0.0f ? PA_STEER_LEFT : PA_STEER_RIGHT,
                       (int)(std::fabs(steer) * Input::MAX_VALUE));
    ParkedController* parked =
        dynamic_cast<ParkedController*>(other->getController());
    if (parked)
    {
        const float distance = getPowerupDemo(m_demo)->m_distance;
        // With time dilation both already have the same speed
        parked->drive(m_demo_used || -ahead < distance ||
                      m_demo != PowerupManager::POWERUP_PHOTON,
                      getSteering(other, DEMO_PHOTON_SIDE),
                      wanted_speed * other->getLapse());
    }
    static int ticks = 0;
    if (++ticks % 30 == 0)
    {
        Log::debug("TutorialWorld", "Chase: %.1f m ahead, speeds %.1f and "
            "%.1f of %.1f, lapses %.2f and %.2f, blinded for %d ticks.", ahead,
            player->getSpeed(), other->getSpeed(),
            player->getCurrentMaxSpeed(), player->getLapse(),
            other->getLapse(), other->getBlockedByPhotonTicks());
    }
    return ahead;
}   // updateChase

//-----------------------------------------------------------------------------
/** The demo starts again, but now the player drives and uses the power-up, for
 *  as long as wanted. The other kart races against the player. */
void TutorialWorld::startTry()
{
    AbstractKart* player = getLocalPlayerKart(0);
    AbstractKart* other  = getOtherKart();
    const PowerupDemo* demo = getPowerupDemo(m_demo);
    const bool was_flyby = m_lesson_state == LESSON_FLYBY;
    m_lesson_state = LESSON_TRY;
    m_demo_time    = StkTime::getRealTime();
    m_try_empty    = m_demo_time;

    if (was_flyby)
    {
        // The player was beside the road, looking across it
        m_lesson_start = getRoadTransform(DEMO_POSITION);
    }
    // The other kart wasn't there if it has nothing to do with the power-up
    if (was_flyby || (demo && demo->m_distance == 0.0f))
        m_flyby_parked = getRoadTransform(DEMO_POSITION + TRY_DISTANCE);
    if (m_demo == PowerupManager::POWERUP_TIME_DILATION)
        m_flyby_parked = getRoadTransform(DEMO_POSITION - TRY_DISTANCE);
    placeDemoKarts();
    if (other)
    {
        // Replaced again if the race is restarted, see Kart::reset
        other->setController(StandardRace::loadAIController(other));
    }
    player->setPowerup(m_demo, 1);

    InputDevice* device =
        input_manager->getDeviceManager()->getLatestUsedDevice();
    const core::stringw key = device && device->getConfiguration() ?
        device->getConfiguration()->getBindingAsString(PA_FIRE) :
        core::stringw(L"?");
    MessageQueue::discardStatic();
    //I18N: %s is the key to fire a power-up. Keep it short!
    MessageQueue::addStatic(MessageQueue::MT_ACHIEVEMENT,
        _("Your turn to drive! Fire with <%s>,\n"
          "and pause to go back to the guide.", key));
    m_shows_demo = false;
    resetLook();
    irr_driver->hidePointer();
    Log::info("TutorialWorld", "Demo: the player has control.");
}   // startTry

//-----------------------------------------------------------------------------
/** Moves the other kart ahead of the player, or behind if it is needed there. */
void TutorialWorld::placeOtherKart()
{
    AbstractKart* player = getLocalPlayerKart(0);
    AbstractKart* other  = getOtherKart();
    if (!other || other->getKartAnimation())
        return;
    const DriveGraph* graph = DriveGraph::get();
    const float lap = graph->getLapLength();
    const int player_node = findNearestNode(Vec3(player->getXYZ()));
    float wanted = graph->getDistanceFromStart(player_node) +
        (isForKartBehind(m_demo) ? -0.5f : 1.0f) *
        TRY_DISTANCE;
    wanted = std::fmod(wanted + lap, lap);
    int node = 0;
    for (int i = 0; i < (int)graph->getNumNodes(); i++)
    {
        if (std::fabs(graph->getDistanceFromStart(i) - wanted) <
            std::fabs(graph->getDistanceFromStart(node) - wanted))
            node = i;
    }
    const btTransform transform = StandardRace::getRescueTransform(node);
    setKartMotion(other, transform, Vec3(0.0f, 0.0f, 0.0f));
    moveKartTo(other, transform);
    // As fast as the player, otherwise the player drives past it at once
    const btTransform moved = other->getBody()->getCenterOfMassTransform();
    setKartMotion(other, moved, Vec3(moved.getBasis().getColumn(2)) *
                  std::max(0.0f, player->getSpeed()));
    other->getNode()->setVisible(true);
}   // placeOtherKart

//-----------------------------------------------------------------------------
void TutorialWorld::updateTry()
{
    AbstractKart* player = getLocalPlayerKart(0);
    const AbstractKart* other = getOtherKart();
    const double now = StkTime::getRealTime();
    if (m_demo_time > 0.0 && now >= m_demo_time + TRY_TEXT_DURATION)
    {
        m_demo_time = 0.0;
        MessageQueue::discardStatic();
    }
    if (player->getPowerup()->getType() != PowerupManager::POWERUP_NOTHING)
    {
        m_try_empty = now;
        return;
    }
    if (now < m_try_empty + TRY_REFILL_DELAY || player->getKartAnimation())
        return;
    player->setPowerup(m_demo, 1);
    Log::info("TutorialWorld", "Demo: new power-up.");
    if (!other)
        return;

    // There is nothing to aim at if the other kart is too far away
    const float lap = DriveGraph::get()->getLapLength();
    float ahead = getDistanceDownTrackForKart(other->getWorldKartId(), false) -
                  getDistanceDownTrackForKart(player->getWorldKartId(), false);
    ahead -= lap * std::floor(ahead / lap + 0.5f);
    const bool is_behind = isForKartBehind(m_demo);
    if (std::fabs(ahead) > TRY_MAX_DISTANCE ||
        (is_behind ? ahead : -ahead) > TRY_DISTANCE)
        placeOtherKart();
}   // updateTry

//-----------------------------------------------------------------------------
/** Returns to the help screen, see TutorialUtils::returnFromDemo. */
void TutorialWorld::finishDemo()
{
    m_lesson_state = LESSON_NONE;
    MessageQueue::discardStatic();
    scheduleExitRace();
}   // finishDemo

//-----------------------------------------------------------------------------
/** The old tutorial track rescues to start positions, i.e. it uses the functions
 *  of WorldWithRank instead of LinearWorld. */
unsigned int TutorialWorld::getNumberOfRescuePositions() const
{
    return hasOwnItems() ? StandardRace::getNumberOfRescuePositions()
                                : WorldWithRank::getNumberOfRescuePositions();
}   // getNumberOfRescuePositions

//-----------------------------------------------------------------------------
btTransform TutorialWorld::getRescueTransform(unsigned int index) const
{
    return hasOwnItems() ? StandardRace::getRescueTransform(index)
                                : WorldWithRank::getRescueTransform(index);
}   // getRescueTransform

//-----------------------------------------------------------------------------
unsigned int TutorialWorld::getRescuePositionIndex(AbstractKart *kart)
{
    if (hasOwnItems())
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
