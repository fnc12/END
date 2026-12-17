/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

// Overridable.h //////////////////////////////////////////////////////////////////////////////////
// Electronic Arts Pacific
// Do Not Distribute

#pragma once

#include "Common/GameMemory.h"

/*
	In order for something to live in an OVERRIDE<> object, it must be derived from Overridable
	(publicly).

	This is useful for things like templates, where we want to override the template and make sure
	that all instances get the updated values (for instance, via map.ini)
*/

class Overridable : public MemoryPoolObject {
    MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE(Overridable, "Overridable")

  private:
    // GeneralsX @refactor fnc12 06/12/2026 Default member initializers.
    Overridable* m_nextOverride = nullptr;
    Bool m_isOverride = false;

  public:
    Overridable() = default;

    // return a constant version of m_nextOverride, which can be null if there is no
    // override
    const Overridable* getNextOverride() const {
        return m_nextOverride;
    }

    // recursively ask if there is a next override, and if not, return this.
    const Overridable* getFinalOverride() const {
        if (m_nextOverride) {
            return m_nextOverride->getFinalOverride();
        }
        return this;
    }

    // set the next override on this object. This currently makes no attempt to prevent leaks.
    // it probably shouldn't because doing so could cause infinite loops
    void setNextOverride(Overridable* nextOverridable) {
        m_nextOverride = nextOverridable;
    }

    // useful for the LocomotorStore to cleanup overrides.
    Overridable* friend_getNextOverride() {
        return m_nextOverride;
    }

    // useful for the LocomotorStore to create an override dangling off the final override.
    Overridable* friend_getFinalOverride() {
        if (m_nextOverride) {
            return m_nextOverride->friend_getFinalOverride();
        }
        return this;
    }

    // useful for the LocomotorStore to create an override dangling off the final override.
    const Overridable* friend_getFinalOverride() const {
        if (m_nextOverride) {
            return m_nextOverride->friend_getFinalOverride();
        }
        return this;
    }

    // used by ini-parsing functions to mark specific Overridables as overrides
    void markAsOverride() {
        m_isOverride = true;
    }

    // GeneralsX @feature fnc12 06/12/2026 Whether this was made as an override (or, for a template that is the
    // first of its name, made by a map's INI): ThingFactory parses a map's second definition into it.
    Bool isOverride() const {
        return m_isOverride;
    }

    // GeneralsX @bugfix fnc12 07/12/2026 Puts back where this stands in its override chain: its next override and
    // whether it is one. A copy of another template's values (ThingTemplate::copyFrom, an ObjectReskin) took the
    // other's chain, so a map's reskinned unit was no longer marked as the map's own (an Object block completing it
    // made a second template) and kept a pointer into its original's overrides.
    void restoreOverrideState(Overridable* nextOverride, Bool isOverride) {
        m_nextOverride = nextOverride;
        m_isOverride = isOverride;
    }

    // used in factory reset() calls at the end of a game to clean up overrides.  Can return nullptr
    // if the first Overridable is itself an override
    Overridable* deleteOverrides() {
        if (m_isOverride) {
            deleteInstance(this);
            return nullptr;
        } else if (m_nextOverride) {
            m_nextOverride = m_nextOverride->deleteOverrides();
        }
        return this;
    }
};

// cleans up and dangling overrides.
// GeneralsX @refactor fnc12 07/12/2026 The standard inline, not the compiler keyword __inline.
inline Overridable::~Overridable() {
    deleteInstance(m_nextOverride);
}
