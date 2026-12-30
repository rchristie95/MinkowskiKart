//
//  Minkowski Kart - Antikart that comes out of the other slit
//
//  This program is free software; you can redistribute it and/or
//  modify it under the terms of the GNU General Public License
//  as published by the Free Software Foundation; either version 3
//  of the License, or (at your option) any later version.

#ifndef HEADER_SLIT_ANTI_KARTICLE_HPP
#define HEADER_SLIT_ANTI_KARTICLE_HPP

#include "items/anti_karticle.hpp"

class CheckSlit;

/**
 * The mirror image of a kart that drives through a double slit, see CheckSlit.
 * It drives forwards through the other slit, and turns like the mirror image of
 * its owner as soon as the light of the owner arrives.
 * \ingroup items
 */
class SlitAntiKarticle : public AntiKarticle
{
private:
    /** Index of the check line of the owner's slit, or -1 if a client doesn't
     *  know it yet. */
    int m_slit;

    /** Where it starts. */
    btTransform m_start;

    /** The direction that it has to take now, if any light of its owner
     *  arrived. */
    Vec3 m_mirrored_forward;
    bool m_has_seen_owner;

    /** If a kart was hit. Without that it only vanishes. */
    bool m_has_hit_kart;

    /** The flash and the sound of its creation are only shown once. */
    bool m_has_flashed;

    const CheckSlit* getSlit() const;

protected:
    virtual void copyDelayedControls() OVERRIDE;
    virtual void steer(Vec3* forward, const Vec3& up, float dt) const OVERRIDE;

public:
    SlitAntiKarticle(AbstractKart* kart, int slit, const btTransform& start);
    virtual void onFireFlyable() OVERRIDE;
    virtual bool updateAndDelete(int ticks) OVERRIDE;
    virtual void updateGraphics(float dt) OVERRIDE;
    virtual bool hit(AbstractKart* kart, PhysicalObject* obj = NULL) OVERRIDE;
    virtual HitEffect* getHitEffect() const OVERRIDE;
    virtual BareNetworkString* saveState(std::vector<std::string>* ru) OVERRIDE;
    virtual void restoreState(BareNetworkString* buffer, int count) OVERRIDE;
};   // SlitAntiKarticle

#endif
