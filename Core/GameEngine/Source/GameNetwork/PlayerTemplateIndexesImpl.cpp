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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameNetwork/PlayerTemplateIndexesImpl.h"

#include "Common/PlayerTemplate.h"

#include <string>

PlayerTemplateIndexesImpl::PlayerTemplateIndexesImpl(const PlayerTemplateStore& playerTemplateStore)
    : playerTemplateStore(playerTemplateStore) {}

std::optional<Int> PlayerTemplateIndexesImpl::findPlayerTemplateIndex(std::string_view playerTemplateName) const {
    // compareNoCase needs a terminated text.
    const std::string terminatedName(playerTemplateName);
    for (Int index = 0; index < this->playerTemplateStore.getPlayerTemplateCount(); ++index) {
        if (const PlayerTemplate* playerTemplate = this->playerTemplateStore.getNthPlayerTemplate(index)) {
            if (playerTemplate->getName().compareNoCase(terminatedName.c_str()) == 0) {
                return index;
            }
        }
    }
    return std::nullopt;
}
