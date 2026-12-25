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

#include "Common/TestMapTemplateTextReport.h"

#include "Common/ThingTemplate.h"
#include "Common/Upgrade.h"
#include "GameClient/ControlBar.h"
#include "GameClient/GameText.h"

#include <format>
#include <iostream>
#include <string_view>

void TestMapTemplateTextReport::print(UnsignedInt objectId,
                                      const ThingTemplate& thingTemplate,
                                      Bool followBuilds) const {
    const std::string_view missingPrefix = "MISSING:";
    AsciiString displayName;
    displayName.translate(thingTemplate.getDisplayName());
    const Bool displayNameFound = displayName.isNotEmpty() &&
                                  std::string_view(displayName.str()).substr(0, missingPrefix.size()) != missingPrefix;
    std::cerr << std::format("TEST_MAP list_text object={:d} template={} field=display_name label=- found={}\n",
                             objectId,
                             thingTemplate.getName().str(),
                             displayNameFound ? "yes" : "no");
    if (TheControlBar == nullptr || TheGameText == nullptr) {
        return;
    }
    const auto printLabel = [&](const CommandButton& button, std::string_view field, const AsciiString& label) {
        if (label.isEmpty()) {
            return;
        }
        Bool exists = FALSE;
        TheGameText->fetch(label, &exists);
        std::cerr << std::format("TEST_MAP list_text object={:d} template={} field={}:{} label={} found={}\n",
                                 objectId,
                                 thingTemplate.getName().str(),
                                 button.getName().str(),
                                 field,
                                 label.str(),
                                 exists ? "yes" : "no");
    };
    const CommandSet* commandSet = TheControlBar->findCommandSet(thingTemplate.friend_getCommandSetString());
    for (Int slot = 0; commandSet != nullptr && slot < MAX_COMMANDS_PER_SET; ++slot) {
        const CommandButton* button = commandSet->getCommandButton(slot);
        if (button == nullptr) {
            continue;
        }
        printLabel(*button, "text", button->getTextLabel());
        printLabel(*button, "description", button->getDescriptionLabel());
        if (const UpgradeTemplate* upgrade = button->getUpgradeTemplate()) {
            printLabel(*button, "upgrade", upgrade->getDisplayNameLabel());
        }
        const ThingTemplate* unit = button->getThingTemplate();
        if (followBuilds && button->getCommandType() == GUI_COMMAND_UNIT_BUILD && unit != nullptr) {
            this->print(objectId, *unit, FALSE);
        }
    }
}
