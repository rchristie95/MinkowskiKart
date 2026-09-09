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

/** Gameplay state for one expanding time-dilation wave.
 *
 * The visual ripple is driven separately by RelativisticVFXManager.  This
 * object owns the authoritative wavefront and victim state so moving karts,
 * shields, rollback, and network snapshots all use the same simulation.
 */
class TimeDilationWaveProjectile : public Rewinder
{
private:
    AbstractKart*       m_owner;
    Vec3                m_origin;
    Vec3                m_velocity;
    int                 m_age_ticks;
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
    void affectKart(AbstractKart* kart, float distance);

public:
    TimeDilationWaveProjectile(AbstractKart* owner, const Vec3& origin,
                                const Vec3& velocity);

    void setNetworkIdentity(const std::string& identity)
        { setUniqueIdentity(identity); }

    bool update(int ticks);
    bool isFinished() const { return m_finished; }
    void refire(const Vec3& origin, const Vec3& velocity);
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
