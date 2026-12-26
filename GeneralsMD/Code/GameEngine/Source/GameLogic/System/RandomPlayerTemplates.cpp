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

#include "GameLogic/RandomPlayerTemplates.h"

#include "Common/PlayerTemplate.h"
#include "GameClient/ChallengeGenerals.h"

RandomPlayerTemplates::RandomPlayerTemplates(const PlayerTemplateStore& playerTemplateStore,
                                             const ChallengeGenerals* challengeGenerals) :
    playerTemplateStore(playerTemplateStore), challengeGenerals(challengeGenerals) {}

std::vector<Int> RandomPlayerTemplates::find(Bool oldFactionsOnly) const {
    std::vector<Int> playerTemplateIndexes;
    for (Int index = 0; index < this->playerTemplateStore.getPlayerTemplateCount(); ++index) {
        const PlayerTemplate* playerTemplate = this->playerTemplateStore.getNthPlayerTemplate(index);
        if (playerTemplate == nullptr || playerTemplate->getStartingBuilding().isEmpty()) {
            continue;
        }
        if (oldFactionsOnly && !playerTemplate->isOldFaction()) {
            continue;
        }
        // The disabled generals are never picked (the lobby offers them neither, GUIUtil.cpp), the boss general
        // never, so that every platform picks from the same factions.
        Bool startsLocked = FALSE;
        if (this->challengeGenerals != nullptr) {
            if (const GeneralPersona* general =
                    this->challengeGenerals->getGeneralByTemplateName(playerTemplate->getName())) {
                startsLocked = !general->isStartingEnabled();
            }
        }
        if (playerTemplate->getName().compareNoCase("FactionBossGeneral") == 0) {
            startsLocked = TRUE;
        }
        if (startsLocked) {
            continue;
        }
        playerTemplateIndexes.push_back(index);
    }
    return playerTemplateIndexes;
}
