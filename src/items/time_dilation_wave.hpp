//
// Minkowski Kart - deterministic expanding time-dilation wave.
//
#ifndef HEADER_TIME_DILATION_WAVE_HPP
#define HEADER_TIME_DILATION_WAVE_HPP

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "graphics/relativistic_vfx.hpp"
#include "network/rewinder.hpp"
#include "utils/cpp2011.hpp"
#include "utils/vec3.hpp"

class AbstractKart;
class BareNetworkString;

/** A wave of time dilation, and the region of slow time behind it.
 *
 *  The front starts at the origin and moves at the speed of light. Where it has
 *  passed, the lapse (see spacetime_field.hpp) is reduced for DURATION, so the
 *  end of the region is a second front, which is as fast. The region reaches up
 *  to RADIUS, where its effect has faded out, and is the same for everybody.
 *  Nobody can escape from a front at the speed of light, so there would be no
 *  reason to start one without the calm zone: it moves away from the origin along
 *  the road like the owner, and time in it is normal. But it doesn't know where
 *  the owner really is, so whoever stops or turns back gets out of it.
 *
 *  All of this follows from the origin, the direction and the age of the wave,
 *  which are part of the state for rewinds. The visual ripple is driven
 *  separately by RelativisticVFXManager.
 */
class TimeDilationWaveProjectile : public Rewinder
{
public:
    /** The way of the zone that is left out: straight lines from the origin over
     *  these points, which are relative to it. */
    struct CalmZone
    {
        btVector3 m_points[3];
        /** The zone reaches from CALM_SLOWEST of this speed to this speed. 0 if
         *  there is no zone. */
        float     m_top_speed;
    };
    /** The end of a wormhole where the wave comes out again. It goes on from
     *  there as if both mouths were the same place. Only the first wormhole
     *  that is reached counts. */
    struct Exit
    {
        /** Relative to the origin of the wave. */
        btVector3 m_offset;
        /** The way from the origin to the other mouth. 0 if there is no exit. */
        float     m_distance;
        /** The way of the owner if it uses the wormhole, too. */
        CalmZone  m_calm;
        Exit() : m_offset(0.0f, 0.0f, 0.0f), m_distance(0.0f)
        {
            for (int i = 0; i < 3; i++)
                m_calm.m_points[i].setValue(0.0f, 0.0f, 0.0f);
            m_calm.m_top_speed = 0.0f;
        }
    };
    /** How much later the front reaches a place than without other sources of
     *  gravity: like light it is slower near black holes. (Other waves don't slow it
     *  down.)
     *  It is stored for some directions around the vertical axis. */
    struct Delay
    {
        static const int SECTORS = 64;
        static const int STEPS = 10;
        /** False if nothing has slowed it down yet: all are 0. */
        bool  m_active;
        /** In seconds, at the distances (i + 1) * RADIUS / STEPS. */
        float m_times[SECTORS][STEPS];
        Delay() : m_active(false)
        {
            for (int i = 0; i < SECTORS * STEPS; i++)
                m_times[i / STEPS][i % STEPS] = 0.0f;
        }
        static float getSector(const btVector3& offset);
        float get(const btVector3& offset) const;
        float getFront(float sector, float age) const;
        float getMax() const;
    };
private:
    AbstractKart*       m_owner;
    Vec3                m_origin;
    /** Where the owner was driving, or 0 for a wave without a calm zone. */
    Vec3                m_direction;
    /** Follows from the origin and the direction. */
    CalmZone            m_calm;
    Exit                m_exit;
    Delay               m_delay;
    /** The direction of the calm zone at the exit. */
    Vec3                m_exit_direction;
    int                 m_age_ticks;
    /** World ticks when it started. */
    int                 m_start_ticks;
    bool                m_finished;
    bool                m_active;
    bool                m_has_confirmed_state;
    std::vector<uint8_t> m_affected;
    // Position at the end of the previous simulation update.  Keeping this
    // in the rewinder state is what makes a moving kart crossing the front
    // deterministic across rollback/replay.
    std::vector<Vec3>   m_previous_positions;

    static std::string makeIdentity(AbstractKart* owner, int created_ticks);
    void ensureKartCapacity();
    void hitShield(AbstractKart* kart);
    void findExit(float previous_radius, float current_radius,
                  const Delay& previous_delay);
    void updateDelay(float age, float dt);
    void showDelay() const;
    void showExit() const;

public:
    TimeDilationWaveProjectile(AbstractKart* owner, const Vec3& origin,
                                const Vec3& direction);

    void setNetworkIdentity(const std::string& identity)
        { setUniqueIdentity(identity); }

    bool update(int ticks);
    bool isFinished() const { return m_finished; }
    void refire(const Vec3& origin, const Vec3& direction);
    float getLapse(const btVector3& position, float time) const;
    static float getDuration();
    static Vec3 getCalmDirection(const AbstractKart* owner);
    static CalmZone findCalmZone(const AbstractKart* owner, const Vec3& origin,
                                 const Vec3& direction);
    static float computeLapse(const btVector3& offset, float age,
                              float c_light, float duration,
                              const CalmZone& calm, const Exit& exit,
                              const Delay* delay = nullptr);
    void resetKartPosition(unsigned int kart_id, const Vec3& position);

    static bool crossedWavefront(const Vec3& previous_position,
                                const Vec3& current_position,
                                const Vec3& previous_center,
                                const Vec3& current_center,
                                float previous_radius, float current_radius,
                                float* contact_distance = nullptr);
    static void unitTesting();

    virtual void saveTransform() OVERRIDE;
    virtual void computeError() OVERRIDE;
    virtual BareNetworkString* saveState(std::vector<std::string>* ru)
        OVERRIDE;
    virtual void restoreState(BareNetworkString* buffer, int count) OVERRIDE;
    virtual void undoEvent(BareNetworkString* buffer) OVERRIDE {}
    virtual void rewindToEvent(BareNetworkString* buffer) OVERRIDE {}
    virtual void undoState(BareNetworkString* buffer) OVERRIDE {}
};

#endif
