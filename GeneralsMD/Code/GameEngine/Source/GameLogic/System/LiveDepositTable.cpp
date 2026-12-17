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

// GeneralsX @feature fnc12 02/12/2026 The live deposit table (see LiveDepositTable.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameLogic/LiveDepositTable.h"

#include "Common/ThingFactory.h"
#include "Common/ThingTemplate.h"
#include "Common/Xfer.h"
#include "GameLogic/Module/AutoDepositUpdate.h"

namespace {
    LiveDepositTable theLiveDepositTable;
}

LiveDepositTable* TheLiveDepositTable = &theLiveDepositTable;

void LiveDepositTable::build() {
    clear();
    if (TheThingFactory == nullptr) {
        return;
    }
    for (const ThingTemplate* thingTemplate = TheThingFactory->firstTemplate(); thingTemplate != nullptr;
         thingTemplate = thingTemplate->friend_getNextTemplate()) {
        // The module data the map's INI layer made: the final override's.
        const ThingTemplate* finalTemplate = static_cast<const ThingTemplate*>(thingTemplate->getFinalOverride());
        const ModuleInfo& moduleInfo = finalTemplate->getBehaviorModuleInfo();
        for (Int index = 0; index < moduleInfo.getCount(); ++index) {
            if (moduleInfo.getNthName(index).compare("AutoDepositUpdate") != 0) {
                continue;
            }
            const AutoDepositUpdateModuleData* moduleData =
                static_cast<const AutoDepositUpdateModuleData*>(moduleInfo.getNthData(index));
            if (moduleData == nullptr) {
                continue;
            }
            this->depositEntries.push_back(
                LiveDepositEntry{*thingTemplate, moduleData->m_depositAmount, moduleData->m_depositAmount});
            break;
        }
    }
}

void LiveDepositTable::clear() {
    this->depositEntries.clear();
}

bool LiveDepositTable::sameType(const ThingTemplate& leftThingTemplate, const ThingTemplate& rightThingTemplate) const {
    return leftThingTemplate.getFinalOverride() == rightThingTemplate.getFinalOverride();
}

std::optional<Int> LiveDepositTable::amountOf(const ThingTemplate& thingTemplate) const {
    for (const LiveDepositEntry& liveDepositEntry: this->depositEntries) {
        if (sameType(liveDepositEntry.thingTemplate.get(), thingTemplate)) {
            return liveDepositEntry.amount;
        }
    }
    for (const LiveDepositEntry& liveDepositEntry: this->depositEntries) {
        if (liveDepositEntry.thingTemplate.get().isEquivalentTo(&thingTemplate)) {
            return liveDepositEntry.amount;
        }
    }
    return std::nullopt;
}

bool LiveDepositTable::setAmountOf(const ThingTemplate& thingTemplate, Int amount) {
    bool found = false;
    for (LiveDepositEntry& liveDepositEntry: this->depositEntries) {
        if (liveDepositEntry.thingTemplate.get().isEquivalentTo(&thingTemplate)) {
            liveDepositEntry.amount = amount;
            found = true;
        }
    }
    return found;
}

void LiveDepositTable::setEveryAmount(Int amount) {
    for (LiveDepositEntry& liveDepositEntry: this->depositEntries) {
        liveDepositEntry.amount = amount;
    }
}

std::vector<LiveDepositEntry>& LiveDepositTable::entries() {
    return this->depositEntries;
}

const std::vector<LiveDepositEntry>& LiveDepositTable::entries() const {
    return this->depositEntries;
}

void LiveDepositTable::crc(Xfer* xfer) {
    for (LiveDepositEntry& liveDepositEntry: this->depositEntries) {
        xfer->xferInt(&liveDepositEntry.amount);
    }
}

// ------------------------------------------------------------------------------------------------
/** Xfer method
	* Version Info:
	* 1: Initial version: the number of entries, then each entry's template name and amount */
// ------------------------------------------------------------------------------------------------
void LiveDepositTable::xfer(Xfer* xfer) {
    XferVersion currentVersion = 1;
    XferVersion version = currentVersion;
    xfer->xferVersion(&version, currentVersion);

    UnsignedInt count = static_cast<UnsignedInt>(this->depositEntries.size());
    xfer->xferUnsignedInt(&count);
    if (xfer->getXferMode() == XFER_LOAD) {
        // The table of the loaded map was built at its load; the save's amounts go to the entries of
        // the same names (the map is the one embedded in the save, so they are the same entries).
        for (UnsignedInt index = 0; index < count; ++index) {
            AsciiString name;
            Int amount = 0;
            xfer->xferAsciiString(&name);
            xfer->xferInt(&amount);
            for (LiveDepositEntry& liveDepositEntry: this->depositEntries) {
                if (liveDepositEntry.thingTemplate.get().getName() == name) {
                    liveDepositEntry.amount = amount;
                }
            }
        }
        return;
    }
    for (LiveDepositEntry& liveDepositEntry: this->depositEntries) {
        AsciiString name = liveDepositEntry.thingTemplate.get().getName();
        xfer->xferAsciiString(&name);
        xfer->xferInt(&liveDepositEntry.amount);
    }
}

void LiveDepositTable::loadPostProcess() {
    // Nothing to resolve: the entries point at templates of the loaded map, the amounts are values.
}
