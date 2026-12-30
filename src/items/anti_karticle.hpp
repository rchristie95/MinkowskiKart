//
//  Minkowski Kart - Swatter powerup
//

#ifndef HEADER_ANTI_KARTICLE_HPP
#define HEADER_ANTI_KARTICLE_HPP

#include "config/stk_config.hpp"
#include "graphics/irr_driver.hpp"
#include "graphics/relativistic_vfx.hpp"
#include "guiengine/engine.hpp"
#include "items/flyable.hpp"
#include "io/xml_node.hpp"
#include "karts/abstract_kart.hpp"
#include "karts/controller/kart_control.hpp"
#include "karts/kart_model.hpp"
#include "karts/kart_properties.hpp"
#include "achievements/achievements_status.hpp"
#include "modes/world.hpp"
#include "physics/physical_object.hpp"
#include "race/race_manager.hpp"
#include "relativity/relativity_math.hpp"
#include "relativity/spacetime_field.hpp"

#include <ge_render_info.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

/**
 * Projectile-like mirrored kart clone spawned by the anti-karticle powerup.
 */
class AntiKarticle : public Flyable
{
private:
    float m_visual_distance;

    /** How far the middle of its body is above the ground. */
    float m_half_height;

protected:
    float m_last_speed;
    float m_last_steer;

    /** Where the owner was and how it drove at some time. */
    struct OwnerControls
    {
        Vec3  m_xyz;
        float m_speed;
        float m_steer;
        Vec3  m_forward;
        bool  m_known = false;
    };
    /** One for each tick since this was fired. A rewind goes back to an older
     *  tick, and then overwrites all that follow. */
    std::vector<OwnerControls> m_owner_history;

private:
    /** Where it was at the end of the last step. */
    Vec3 m_last_position;
    bool m_has_last_position;

    void limitStep(int ticks);
#ifndef SERVER_ONLY
    std::unique_ptr<KartModel> m_clone_model;
#endif

    void updateMirroredMotion(int ticks);
    void createCloneVisual();

protected:
    void recordOwner();
    size_t findSeenControls(float* c_light, float* lapse) const;
    void launch(const btTransform* place);
    virtual void copyDelayedControls();
    virtual void steer(Vec3* forward, const Vec3& up, float dt) const;

private:
    static float& lifetime()
    {
        static float value = 10.0f;
        return value;
    }

public:
    AntiKarticle(AbstractKart *kart);
    virtual ~AntiKarticle();

    static void init(const XMLNode &node, scene::IMesh *model);

    virtual void onFireFlyable() OVERRIDE;
    virtual bool updateAndDelete(int ticks) OVERRIDE;
    virtual void updateGraphics(float dt) OVERRIDE;
    virtual bool hit(AbstractKart *kart, PhysicalObject *obj = NULL) OVERRIDE;
    virtual void restoreState(BareNetworkString *buffer, int count) OVERRIDE;
};

// ----------------------------------------------------------------------------
inline AntiKarticle::AntiKarticle(AbstractKart *kart)
        : Flyable(kart, PowerupManager::POWERUP_ANTI_KARTICLE, 50.0f),
          m_visual_distance(0.0f),
          m_half_height(0.0f),
          m_last_speed(0.0f),
          m_last_steer(0.0f),
          m_has_last_position(false)
{
    createCloneVisual();
}   // AntiKarticle

// ----------------------------------------------------------------------------
inline AntiKarticle::~AntiKarticle()
{
#ifndef SERVER_ONLY
    m_clone_model.reset();
#endif
}   // ~AntiKarticle

// ----------------------------------------------------------------------------
inline void AntiKarticle::init(const XMLNode &node, scene::IMesh *model)
{
    Flyable::init(node, model, PowerupManager::POWERUP_ANTI_KARTICLE);
    float configured_lifetime = 10.0f;
    node.get("lifetime", &configured_lifetime);
    lifetime() = configured_lifetime;
}   // init

// ----------------------------------------------------------------------------
inline void AntiKarticle::createCloneVisual()
{
#ifndef SERVER_ONLY
    if (GUIEngine::isNoGraphics())
        return;

    scene::ISceneNode *placeholder = getNode();
    if (placeholder)
        irr_driver->removeNode(placeholder);
    setNode(NULL);

    if (!m_owner || !m_owner->getKartProperties())
        return;

    std::shared_ptr<GE::GERenderInfo> render_info =
        std::make_shared<GE::GERenderInfo>(0.0f, true);
    render_info->setInvertColor(true);

    m_clone_model.reset(
        m_owner->getKartProperties()->getKartModelCopy(render_info));
    if (!m_clone_model)
        return;

    m_clone_model->setKart(m_owner);
    scene::ISceneNode *clone_node =
        m_clone_model->attachModel(true/*animated*/, false/*human_player*/);
    if (!clone_node)
    {
        m_clone_model.reset();
        return;
    }
    m_clone_model->setDefaultSuspension();
    setNode(clone_node);
#endif
}   // createCloneVisual

// ----------------------------------------------------------------------------
/** \param place Where it starts, driving forwards. NULL if it starts behind its
 *         owner, driving backwards. */
inline void AntiKarticle::launch(const btTransform* place)
{
    Flyable::onFireFlyable();

    m_visual_distance = 0.0f;
    m_last_speed = std::fabs(m_owner->getSpeed());
    m_last_steer = -m_owner->getControls().getSteer();
    if (Relativity::isEnabled())
    {
        // Not faster than light, not even in a warp bubble
        m_last_speed = std::min(m_last_speed, 0.99f *
            Spacetime::getLocalCLight(m_owner->getXYZ(),
                stk_config->ticks2Time(
                    World::getWorld()->getTicksSinceStart())));
    }

    m_extend = Vec3(m_owner->getKartWidth(), m_owner->getKartHeight(),
                    m_owner->getKartLength());
    m_max_height = std::max(1.0f, m_owner->getKartHeight() * 0.55f);
    m_min_height = 0.05f;
    m_average_height = m_owner->getKartHeight() * 0.35f;

    // One that drives forwards is hardly faster than the karts next to it, so it
    // reaches a bit further
    const float reach = place ? 0.35f : 0.0f;
    const float half_width =
        std::max(0.35f, m_owner->getKartWidth() * 0.45f) + reach;
    const float half_height = std::max(0.25f, m_owner->getKartHeight() * 0.35f);
    m_half_height = half_height;
    const float half_length =
        std::max(0.45f, m_owner->getKartLength() * 0.45f) + reach;
    const float spawn_offset =
        place ? 0.0f : m_owner->getKartLength() * 0.5f + half_length;

    createPhysics(spawn_offset, btVector3(0.0f, 0.0f, m_last_speed),
                  new btBoxShape(btVector3(half_width, half_height, half_length)),
                  0.4f /*restitution*/,
                  -70.0f * m_owner->getNormal() /*gravity*/,
                  false /*rotates*/,
                  !place /*turn around*/, place);

    setAdjustUpVelocity(false);
    m_body->setActivationState(DISABLE_DEACTIVATION);
    m_body->setAngularFactor(0.0f);
    m_body->clearForces();

    m_max_lifespan = stk_config->time2Ticks(lifetime());
}   // launch

// ----------------------------------------------------------------------------
inline void AntiKarticle::onFireFlyable()
{
    launch(NULL);

    if (RelativisticVFXManager::get())
    {
        const btVector3 forward =
            m_owner->getTrans().getBasis().getColumn(2).normalized();
        const uint32_t seed =
            (uint32_t)(World::getWorld()->getTicksSinceStart() * 1103515245u) ^
            (uint32_t)(m_owner->getWorldKartId() * 2654435761u);
        RelativisticVFXManager::get()->triggerPairProduction(
            m_owner, getXYZ(), forward, m_owner->getNormal(), seed);
    }
}   // onFireFlyable

// ----------------------------------------------------------------------------
/** Notes where the owner is and how it drives in this step. */
inline void AntiKarticle::recordOwner()
{
    const size_t now = m_ticks_since_thrown;
    if (m_owner_history.size() <= now)
        m_owner_history.resize(now + 1);
    OwnerControls& latest = m_owner_history[now];
    latest.m_xyz   = m_owner->getXYZ();
    // Relative to the light there
    latest.m_speed = std::fabs(m_owner->getSpeed()) / m_owner->getLapse();
    latest.m_steer = m_owner->getControls().getSteer();
    latest.m_forward = m_owner->getTrans().getBasis().getColumn(2);
    latest.m_known = true;
}   // recordOwner

// ----------------------------------------------------------------------------
/** What the owner does is only known here when its light arrives.
 *  \param c_light Speed of light here, or 0 without relativistic effects.
 *  \param lapse How fast time goes here.
 *  \return The latest step of the owner that can be seen, or the first that is
 *          known. */
inline size_t AntiKarticle::findSeenControls(float* c_light, float* lapse) const
{
    const size_t now = m_ticks_since_thrown;
    size_t seen = now;
    *c_light = 0.0f;
    *lapse = 1.0f;
    if (Relativity::isEnabled())
    {
        const float time =
            stk_config->ticks2Time(World::getWorld()->getTicksSinceStart());
        *c_light = Spacetime::getLocalCLight(getXYZ(), time);
        *lapse = Spacetime::getLapse(getXYZ(), time);
        // A client that joined later doesn't know what was before that
        while (seen > 0 && m_owner_history[seen - 1].m_known &&
               (m_owner_history[seen].m_xyz - getXYZ()).length() >
               *c_light * stk_config->ticks2Time((int)(now - seen)))
            seen--;
    }
    return seen;
}   // findSeenControls

// ----------------------------------------------------------------------------
inline void AntiKarticle::copyDelayedControls()
{
    recordOwner();
    float c_light, lapse;
    const size_t seen = findSeenControls(&c_light, &lapse);
    m_last_speed = m_owner_history[seen].m_speed * lapse;
    m_last_steer = -m_owner_history[seen].m_steer;
    if (c_light > 0.0f)
        m_last_speed = std::min(m_last_speed, 0.99f * c_light);
}   // copyDelayedControls

// ----------------------------------------------------------------------------
/** Turns its direction in one step. */
inline void AntiKarticle::steer(Vec3* forward, const Vec3& up, float dt) const
{
    const float wheel_base = std::max(1.0f, m_owner->getKartLength());
    const float max_steer = m_owner->getMaxSteerAngle();
    const float yaw_delta =
        (m_last_speed / wheel_base) * std::tan(m_last_steer * max_steer) * dt;
    if (std::isfinite((double)yaw_delta) && std::fabs(yaw_delta) > 0.00001f)
        *forward = forward->rotate(up, yaw_delta);
}   // steer

// ----------------------------------------------------------------------------
inline void AntiKarticle::updateMirroredMotion(int ticks)
{
    if (!m_body || !m_owner || m_owner->isEliminated())
        return;

    const float dt = stk_config->ticks2Time(ticks);
    copyDelayedControls();

    btTransform trans = getTrans();
    Vec3 forward = trans.getBasis().getColumn(2);
    if (forward.length2() < 0.0001f)
        forward = -m_owner->getTrans().getBasis().getColumn(2);
    forward.normalize();

    Vec3 up = TerrainInfo::getNormal();
    if (up.length2() < 0.0001f)
        up = m_owner->getNormal();
    up.normalize();

    steer(&forward, up, dt);
    forward.normalize();

    Vec3 right = up.cross(forward);
    if (right.length2() < 0.0001f)
        right = btVector3(1.0f, 0.0f, 0.0f);
    right.normalize();
    up = forward.cross(right);
    up.normalize();

    btMatrix3x3 basis(right.getX(), up.getX(), forward.getX(),
                      right.getY(), up.getY(), forward.getY(),
                      right.getZ(), up.getZ(), forward.getZ());
    trans.setBasis(basis);

    m_body->setCenterOfMassTransform(trans);
    m_motion_state->setWorldTransform(trans);
    setTrans(trans);
    setVelocity(forward * m_last_speed);
    m_body->activate(true);
}   // updateMirroredMotion

// ----------------------------------------------------------------------------
inline bool AntiKarticle::updateAndDelete(int ticks)
{
    limitStep(ticks);
    const bool can_be_deleted = Flyable::updateAndDelete(ticks);
    if (can_be_deleted)
        return true;

    updateMirroredMotion(ticks);
    if (m_body && m_has_server_state && !hasAnimation())
    {
        m_last_position = m_body->getWorldTransform().getOrigin();
        m_has_last_position = true;
    }
    return false;
}   // updateAndDelete

// ----------------------------------------------------------------------------
/** If it is a bit inside of the road or a wall, the physics moves it out within a
 *  few steps, whatever its speed is. This must not be faster than light. */
inline void AntiKarticle::limitStep(int ticks)
{
    if (!m_body || !m_has_server_state || hasAnimation() ||
        !Relativity::isEnabled())
    {
        m_has_last_position = false;
        return;
    }
    if (!m_has_last_position)
        return;
    btTransform t = m_body->getWorldTransform();
    const btVector3 step = t.getOrigin() - m_last_position;
    const float max_step = 0.99f * stk_config->ticks2Time(ticks) *
        Spacetime::getLocalCLight(m_last_position, stk_config->ticks2Time(
            World::getWorld()->getTicksSinceStart()));
    const float length = step.length();
    if (length <= max_step)
        return;
    t.setOrigin(m_last_position + step * (max_step / length));
    m_body->setCenterOfMassTransform(t);
    m_body->setInterpolationWorldTransform(t);
    m_motion_state->setWorldTransform(t);
}   // limitStep

// ----------------------------------------------------------------------------
inline void AntiKarticle::restoreState(BareNetworkString *buffer, int count)
{
    Flyable::restoreState(buffer, count);
    // It isn't known where it was one step before
    m_has_last_position = false;
}   // restoreState

// ----------------------------------------------------------------------------
inline void AntiKarticle::updateGraphics(float dt)
{
    Flyable::updateGraphics(dt);

#ifndef SERVER_ONLY
    // The origin of a kart model is on the ground, not in the middle of the body
    if (getNode())
    {
        const Vec3 up = getTrans().getBasis().getColumn(1);
        getNode()->setPosition(getNode()->getPosition() -
            Vec3(up * m_half_height).toIrrVector());
        getNode()->updateAbsolutePosition();
    }

    // The clone model is bound to (but not owned by) the firing kart and can
    // outlive it (the projectile lives up to lifetime() seconds, easily past
    // an owner that finishes, is eliminated, or is rescued). Driving the clone
    // dereferences m_owner->getVehicle() down in KartModel::update(), so only
    // do it while the owner and its physics body are still alive - otherwise
    // we read a torn-down vehicle and crash (intermittently, depending on
    // whether the freed memory has been reused).
    if (m_clone_model && m_owner && !m_owner->isEliminated() &&
        m_owner->getVehicle())
    {
        const float distance = m_last_speed * dt;
        m_visual_distance += distance;
        m_clone_model->update(dt, -distance, m_last_steer, -m_last_speed,
                              0.0f);
    }
#endif
}   // updateGraphics

// ----------------------------------------------------------------------------
inline bool AntiKarticle::hit(AbstractKart *kart, PhysicalObject *obj)
{
    if (hasHit())
        return false;
    if (kart && !isOwnerImmunity(kart) && m_has_server_state &&
        !hasAnimation())
    {
        // Consume the clone on its first kart contact, including a shield.
        // The physics callback's return value alone does not delete flyables.
        if (!Flyable::hit(kart, obj))
            return false;
        if (kart->isShielded())
        {
            kart->decreaseShieldTime();
            return true;
        }
        if (!kart->getKartAnimation())
        {
            explode(kart, obj, false/*secondary_hits*/);
            // Not if it is invulnerable or in the same team
            if (kart->getKartAnimation())
            {
                countForAchievements(AchievementsStatus::ANTI_KARTICLE_HIT,
                                     kart);
                if (RaceManager::get()->isLinearRaceMode())
                {
                    countForAchievements(
                        AchievementsStatus::ANTI_KARTICLE_HIT_1RACE, kart);
                }
            }
        }
        return true;
    }

    if (!kart && !obj && m_max_lifespan > -1 &&
        (int)m_ticks_since_thrown > m_max_lifespan)
    {
        return Flyable::hit(NULL, NULL);
    }

    return false;
}   // hit

#endif
