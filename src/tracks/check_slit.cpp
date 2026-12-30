//
//  Minkowski Kart - Check line in one of two slits
//
//  This program is free software; you can redistribute it and/or
//  modify it under the terms of the GNU General Public License
//  as published by the Free Software Foundation; either version 3
//  of the License, or (at your option) any later version.

#include "tracks/check_slit.hpp"

#include "config/stk_config.hpp"
#include "io/xml_node.hpp"
#include "items/powerup.hpp"
#include "items/projectile_manager.hpp"
#include "karts/abstract_kart.hpp"
#include "modes/world.hpp"
#include "network/network_config.hpp"
#include "race/race_manager.hpp"
#include "tracks/check_manager.hpp"
#include "tracks/track.hpp"
#include "utils/log.hpp"

#include <cmath>

namespace
{
    /** While another kart is closer to its place, an antikart has to wait. */
    const float MIN_GAP  = 0.8f;
    /** After so many seconds there is none. */
    const float MAX_WAIT = 1.0f;
}

// ----------------------------------------------------------------------------
CheckSlit::CheckSlit(const XMLNode &node, unsigned int index)
         : CheckLine(node, index)
{
    m_mirror_id = -1;
    node.get("mirror-id", &m_mirror_id);

    const Vec3 middle = (getLeftPoint() + getRightPoint()) * 0.5f;
    Vec3 end_left, end_right;
    m_has_end = node.get("end-p1", &end_left) == 1 &&
                node.get("end-p2", &end_right) == 1;
    // From left to right and upwards make the driving direction
    m_ahead = Vec3(getRightPoint() - getLeftPoint())
        .cross(Vec3(0.0f, 1.0f, 0.0f)).normalized();
    m_end = middle;
    if (m_has_end)
    {
        m_end = (end_left + end_right) * 0.5f;
        m_ahead = Vec3(end_right - end_left)
            .cross(Vec3(0.0f, 1.0f, 0.0f)).normalized();
        if (m_ahead.dot(m_end - middle) < 0.0f)
            m_ahead = -m_ahead;
    }
}   // CheckSlit

// ----------------------------------------------------------------------------
bool CheckSlit::isTriggered(const Vec3 &old_pos, const Vec3 &new_pos,
                            int kart_index)
{
    return CheckLine::isTriggered(old_pos, new_pos, kart_index) &&
        !RaceManager::get()->getReverseTrack() &&
        m_ahead.dot(new_pos - old_pos) > 0.0f;
}   // isTriggered

// ----------------------------------------------------------------------------
/** The plane halfway between both slits. */
bool CheckSlit::getMirror(Vec3* point, Vec3* normal) const
{
    const CheckManager* cm = Track::getCurrentTrack()->getCheckManager();
    if (m_mirror_id < 0 || m_mirror_id >= (int)cm->getCheckStructureCount())
        return false;
    const CheckSlit* other =
        dynamic_cast<const CheckSlit*>(cm->getCheckStructure(m_mirror_id));
    if (!other || other == this)
        return false;
    const Vec3 here = (getLeftPoint() + getRightPoint()) * 0.5f;
    const Vec3 there = (other->getLeftPoint() + other->getRightPoint()) * 0.5f;
    *point = (here + there) * 0.5f;
    *normal = there - here;
    if (normal->length2() < 0.01f)
        return false;
    normal->normalize();
    return true;
}   // getMirror

// ----------------------------------------------------------------------------
Vec3 CheckSlit::mirrorDirection(const Vec3& direction) const
{
    Vec3 point, normal;
    if (!getMirror(&point, &normal))
        return direction;
    return direction - normal * (2.0f * normal.dot(direction));
}   // mirrorDirection

// ----------------------------------------------------------------------------
bool CheckSlit::isBehindEnd(const Vec3& xyz) const
{
    return m_has_end && m_ahead.dot(xyz - m_end) > 0.0f;
}   // isBehindEnd

// ----------------------------------------------------------------------------
void CheckSlit::reset(const Track &track)
{
    CheckLine::reset(track);
    m_waiting_until.clear();
}   // reset

// ----------------------------------------------------------------------------
void CheckSlit::update(float dt)
{
    CheckLine::update(dt);
    const int now = World::getWorld()->getTicksSinceStart();
    for (auto it = m_waiting_until.begin(); it != m_waiting_until.end();)
    {
        if (now > it->second || createAntiKarticle(it->first))
            it = m_waiting_until.erase(it);
        else
            it++;
    }
}   // update

// ----------------------------------------------------------------------------
void CheckSlit::trigger(unsigned int kart_index)
{
    CheckLine::trigger(kart_index);

    // Only a server knows for sure when a kart was here, and it never rewinds.
    // Clients get the antikart with its state.
    if (NetworkConfig::get()->isNetworking() &&
        NetworkConfig::get()->isClient())
        return;
    // There are no items in time trials
    if (RaceManager::get()->isTimeTrialMode())
        return;
    m_waiting_until[kart_index] = World::getWorld()->getTicksSinceStart() +
        stk_config->time2Ticks(MAX_WAIT);
}   // trigger

// ----------------------------------------------------------------------------
/** Creates the antikart of a kart at its mirror image.
 *  \return False if there is no room for it now. */
bool CheckSlit::createAntiKarticle(unsigned int kart_index) const
{
    World* world = World::getWorld();
    AbstractKart* kart = world->getKart(kart_index);
    // Nobody hits others after the race
    if (kart->isGhostKart() || kart->isEliminated() ||
        kart->hasFinishedRace() || kart->getKartAnimation())
        return true;

    Vec3 point, normal;
    if (!getMirror(&point, &normal))
    {
        Log::warn("CheckSlit", "Line %d has no other slit.", getIndex());
        return true;
    }
    const btTransform& trans = kart->getTrans();
    const Vec3 xyz = trans.getOrigin();
    // A mirrored transform is left-handed, so only two axes are mirrored
    const Vec3 up = mirrorDirection(trans.getBasis().getColumn(1)).normalized();
    const Vec3 forward =
        mirrorDirection(trans.getBasis().getColumn(2)).normalized();
    const Vec3 right = up.cross(forward);
    btTransform start;
    start.setBasis(btMatrix3x3(right.getX(), up.getX(), forward.getX(),
                               right.getY(), up.getY(), forward.getY(),
                               right.getZ(), up.getZ(), forward.getZ()));
    start.setOrigin(xyz - normal * (2.0f * normal.dot(xyz - point)));

    // Nobody could avoid an antikart that appears inside of him
    for (unsigned int i = 0; i < world->getNumKarts(); i++)
    {
        const AbstractKart* other = world->getKart(i);
        if (i == kart_index || other->isEliminated() || other->isGhostKart())
            continue;
        const Vec3 at = start.inverse()(other->getXYZ());
        const float width = 0.5f * (kart->getKartWidth() + other->getKartWidth());
        const float length =
            0.5f * (kart->getKartLength() + other->getKartLength());
        if (fabsf(at.getX()) < width + MIN_GAP && fabsf(at.getY()) < 2.0f &&
            fabsf(at.getZ()) < length + MIN_GAP)
            return false;
    }
    ProjectileManager::get()->newSlitAntiKarticle(kart, getIndex(), start);
    if (Powerup::isBalanceLogged())
    {
        Log::info("Balance", "antikart kart %d slit %d time %.2f", kart_index,
                  getIndex(), world->getTime());
    }
    return true;
}   // createAntiKarticle
