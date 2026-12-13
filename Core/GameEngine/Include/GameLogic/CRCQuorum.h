/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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

// GeneralsX @feature fnc12 13/12/2026 Whether a frame's CRCs are enough to compare (GameLogic::processCommandList):
// every connected slot sends its CRC, except a dedicated host (GameInfo::isDedicatedHostSlot), which may send none:
// a lightweight host that does not simulate has no CRC. When a dedicated host does send one, it counts and is compared
// like any other (the simulating bot host). Standalone (no engine types): Tests/Catch2/crc_quorum_tests.cpp.

#pragma once

class CRCQuorum
{
public:
	// connectedSlots: the connected slots, the host's included; receivedCRCs: the CRCs of this frame from them;
	// dedicatedHostConnected: slot 0 is a connected dedicated host; dedicatedHostSentCRC: one of the CRCs is its.
	bool isMet(int connectedSlots, int receivedCRCs, bool dedicatedHostConnected, bool dedicatedHostSentCRC) const;

	// The CRCs the frame needs.
	int required(int connectedSlots, bool dedicatedHostConnected, bool dedicatedHostSentCRC) const;
};
