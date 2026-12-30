//
//  Minkowski Kart - Check line in one of two slits
//
//  This program is free software; you can redistribute it and/or
//  modify it under the terms of the GNU General Public License
//  as published by the Free Software Foundation; either version 3
//  of the License, or (at your option) any later version.

#ifndef HEADER_CHECK_SLIT_HPP
#define HEADER_CHECK_SLIT_HPP

#include "tracks/check_line.hpp"

#include <map>

/**
 * \brief One of two slits next to each other. A kart that drives through one of
 *  them creates its antikart in the other, see SlitAntiKarticle. In scene.xml:
 *
 *  <check-lap kind="lap" same-group="0" other-ids="1 5 6"/>
 *  ...
 *  <check-line kind="slit" p1="..." p2="..." mirror-id="6" same-group="5 6"
 *              end-p1="..." end-p2="..."/>
 *
 *  p1, p2:         Left and right end of the line, as for all check lines.
 *  mirror-id:      Index of the line in the other slit. The mirror is the plane
 *                  halfway between the middles of both lines.
 *  end-p1, end-p2: Antikarts vanish when they get to this line. Optional.
 *  same-group:     Both slits, so that a kart gets at most one antikart until
 *                  another check structure (usually the lap line) has both in
 *                  its other-ids.
 *
 *  The line only works from p1-p2 towards the end line, and not on reversed
 *  tracks. It is no part of the way that has to be driven for a lap. If
 *  another kart is just where the antikart would appear, it appears a bit later.
 * \ingroup tracks
 */
class CheckSlit : public CheckLine
{
private:
    /** Index of the check line in the other slit. */
    int  m_mirror_id;

    /** A point of the end line, and the direction in which it is crossed. */
    Vec3 m_end;
    Vec3 m_ahead;
    bool m_has_end;

    /** Karts whose antikart is not created yet, and until when it can be. Only
     *  used where antikarts are created, so not by clients. */
    std::map<unsigned int, int> m_waiting_until;

    bool getMirror(Vec3* point, Vec3* normal) const;
    bool createAntiKarticle(unsigned int kart_index) const;

public:
                 CheckSlit(const XMLNode &node, unsigned int index);
    virtual bool isTriggered(const Vec3 &old_pos, const Vec3 &new_pos,
                             int kart_index) OVERRIDE;
    virtual void reset(const Track &track) OVERRIDE;
    virtual void update(float dt) OVERRIDE;
    virtual void trigger(unsigned int kart_index) OVERRIDE;
    // ------------------------------------------------------------------------
    /** Rescues and the order of karts must not depend on it. */
    virtual bool triggeringCheckline() const OVERRIDE { return false; }
    // ------------------------------------------------------------------------
    Vec3         mirrorDirection(const Vec3& direction) const;
    bool         isBehindEnd(const Vec3& xyz) const;
    // ------------------------------------------------------------------------
    virtual CheckStructure* clone() OVERRIDE
    {
        CheckSlit* cs = new CheckSlit(*this);
        cs->dropDebugLine();
        return cs;
    }
};   // CheckSlit

#endif
