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

#pragma once

#include "Common/Snapshot.h"
#include "GameLogic/LiveDepositEntry.h"

#include <optional>
#include <vector>

class ThingTemplate;

// GeneralsX @feature fnc12 02/12/2026 The live deposit table (docs/WORKDIR/planning/END-TRIGGERS-DESIGN.md
// 8.2): what every object of a type with an AutoDepositUpdate pays per payout, one value per type for
// every player ("oil has one price per barrel"). Built at every map load after the map's INI layer,
// one entry per object template with an AutoDepositUpdate in the thing factory's order (logic state,
// the same on every client), each a copy of its INI DepositAmount. AutoDepositUpdate::getIncome reads
// the entry of its object's type; the legacy OIL_DERRICK_SET_INCOME actions and the trigger system's
// DepositAmount write it. Saved in save games (by template name, never name keys); in the logic CRC
// only on maps with END triggers (EndTriggers::crc), so the CRC of every other map is unchanged.
class LiveDepositTable : public Snapshot {
  public:
    // The table of the map being loaded, from the thing factory (the INI layer is applied).
    void build();

    void clear();

    // The entry of a type: its own (the same final template), else the first entry of a type it is
    // equivalent to (a reskin, a build variation). None for a type without an AutoDepositUpdate.
    std::optional<Int> amountOf(const ThingTemplate& thingTemplate) const;

    // Sets the amount of every entry of a type equivalent to the given one; returns whether there
    // was any.
    bool setAmountOf(const ThingTemplate& thingTemplate, Int amount);

    // Sets the amount of every entry.
    void setEveryAmount(Int amount);

    std::vector<LiveDepositEntry>& entries();

    const std::vector<LiveDepositEntry>& entries() const;

    // The table in the logic CRC (EndTriggers::crc calls it on maps with END triggers).
    void crc(Xfer* xfer) override;

    // Save games: the amounts by template name.
    void xfer(Xfer* xfer) override;

    void loadPostProcess() override;

  private:
    bool sameType(const ThingTemplate& leftThingTemplate, const ThingTemplate& rightThingTemplate) const;

    std::vector<LiveDepositEntry> depositEntries;
};

extern LiveDepositTable* TheLiveDepositTable;
