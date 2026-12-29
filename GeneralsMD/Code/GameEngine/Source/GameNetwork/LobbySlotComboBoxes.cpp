/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 fnc12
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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameNetwork/LobbySlotComboBoxes.h"

#include "Common/PlayerTemplate.h"
#include "GameClient/ComboBoxEntriesImpl.h"
#include "GameClient/ComboBoxNextEntry.h"
#include "GameClient/GameWindow.h"
#include "GameNetwork/GameInfo.h"
#include "GameNetwork/LobbySlotRules.h"
#include "GameNetwork/LobbySlotStateCycle.h"
#include "GameNetwork/PlayerTemplateIndexesImpl.h"

LobbySlotComboBoxes::LobbySlotComboBoxes(SlotWindows playerComboBoxes,
                                         SlotWindows colorComboBoxes,
                                         SlotWindows playerTemplateComboBoxes,
                                         SlotWindows teamComboBoxes) :
    playerComboBoxes(playerComboBoxes), colorComboBoxes(colorComboBoxes),
    playerTemplateComboBoxes(playerTemplateComboBoxes), teamComboBoxes(teamComboBoxes) {}

void LobbySlotComboBoxes::takeRightClicks() const {
    for (const SlotWindows comboBoxes:
         {this->playerComboBoxes, this->colorComboBoxes, this->playerTemplateComboBoxes, this->teamComboBoxes}) {
        for (GameWindow* comboBox: comboBoxes) {
            if (comboBox != nullptr) {
                comboBox->winSetStatus(WIN_STATUS_RIGHT_CLICK);
            }
        }
    }
}

bool LobbySlotComboBoxes::selectNextEntry(const GameWindow& control, const GameInfo& gameInfo) const {
    if (const Int slotIndex = this->findSlot(this->playerComboBoxes, control); slotIndex >= 0) {
        return this->selectNextPlayerState(*this->playerComboBoxes[slotIndex], slotIndex, gameInfo);
    }
    for (const SlotWindows comboBoxes: {this->colorComboBoxes, this->playerTemplateComboBoxes, this->teamComboBoxes}) {
        if (const Int slotIndex = this->findSlot(comboBoxes, control); slotIndex >= 0) {
            ComboBoxEntriesImpl comboBoxEntries(*comboBoxes[slotIndex]);
            const ComboBoxNextEntry comboBoxNextEntry;
            return comboBoxNextEntry.selectNext(comboBoxEntries, [](Int) {
                return true;
            });
        }
    }
    return false;
}

Int LobbySlotComboBoxes::findSlot(SlotWindows comboBoxes, const GameWindow& control) const {
    for (Int slotIndex = 0; slotIndex < MAX_SLOTS; ++slotIndex) {
        if (comboBoxes[slotIndex] == &control) {
            return slotIndex;
        }
    }
    return -1;
}

bool LobbySlotComboBoxes::selectNextPlayerState(GameWindow& playerComboBox,
                                                Int slotIndex,
                                                const GameInfo& gameInfo) const {
    const GameSlot* gameSlot = gameInfo.getConstSlot(slotIndex);
    if (gameSlot == nullptr) {
        return false;
    }
    const SlotState currentState = gameSlot->getState();
    const PlayerTemplateIndexesImpl playerTemplateIndexes(*ThePlayerTemplateStore);
    const LobbySlotRules lobbySlotRules(gameInfo.getMapSlotRules(), playerTemplateIndexes);
    const LobbySlotStateCycle lobbySlotStateCycle(lobbySlotRules);
    ComboBoxEntriesImpl comboBoxEntries(playerComboBox);
    const ComboBoxNextEntry comboBoxNextEntry;
    return comboBoxNextEntry.selectNext(comboBoxEntries, [&](Int index) {
        // Entries past Hard are no state (a human's name).
        return index <= SLOT_BRUTAL_AI && lobbySlotStateCycle.offers(slotIndex, currentState, SlotState(index));
    });
}
