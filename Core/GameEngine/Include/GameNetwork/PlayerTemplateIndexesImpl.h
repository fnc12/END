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

#include "GameNetwork/PlayerTemplateIndexes.h"

class PlayerTemplateStore;

// The indexes of a PlayerTemplateStore's factions (the game's ThePlayerTemplateStore).
class PlayerTemplateIndexesImpl final : public PlayerTemplateIndexes {
  public:
    explicit PlayerTemplateIndexesImpl(const PlayerTemplateStore& playerTemplateStore);

    // The names are compared ignoring case, as PlayerTemplateStore::getTemplateNumByName does.
    std::optional<Int> findPlayerTemplateIndex(std::string_view playerTemplateName) const override;

  private:
    const PlayerTemplateStore& playerTemplateStore;
};
