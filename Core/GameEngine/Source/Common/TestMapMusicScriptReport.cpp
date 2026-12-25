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

#include "Common/TestMapMusicScriptReport.h"

#include "GameLogic/Scripts.h"
#include "GameLogic/SidesList.h"

#include <format>
#include <iostream>
#include <string>
#include <vector>

void TestMapMusicScriptReport::printScriptList(ScriptList& scriptList) const {
    std::vector<Script*> scripts;
    for (Script* script = scriptList.getScript(); script != nullptr; script = script->getNext()) {
        scripts.push_back(script);
    }
    for (ScriptGroup* scriptGroup = scriptList.getScriptGroup(); scriptGroup != nullptr;
         scriptGroup = scriptGroup->getNext()) {
        for (Script* script = scriptGroup->getScript(); script != nullptr; script = script->getNext()) {
            scripts.push_back(script);
        }
    }
    for (Script* script: scripts) {
        Bool setsMusic = FALSE;
        std::string timers;
        for (ScriptAction* action = script->getAction(); action != nullptr; action = action->getNext()) {
            if (action->getActionType() == ScriptAction::MUSIC_SET_TRACK) {
                setsMusic = TRUE;
            } else if (action->getActionType() == ScriptAction::SET_MILLISECOND_TIMER) {
                timers += std::format("{}{}={:.1f}",
                                      timers.empty() ? "" : ";",
                                      action->getParameter(0)->getString().str(),
                                      action->getParameter(1)->getReal());
            }
        }
        if (!setsMusic) {
            continue;
        }
        for (OrCondition* orCondition = script->getOrCondition(); orCondition != nullptr;
             orCondition = orCondition->getNextOrCondition()) {
            Condition* expired = nullptr;
            Condition* counter = nullptr;
            Condition* completed = nullptr;
            for (Condition* condition = orCondition->getFirstAndCondition(); condition != nullptr;
                 condition = condition->getNext()) {
                if (condition->getConditionType() == Condition::TIMER_EXPIRED) {
                    expired = condition;
                } else if (condition->getConditionType() == Condition::COUNTER) {
                    counter = condition;
                } else if (condition->getConditionType() == Condition::MUSIC_TRACK_HAS_COMPLETED) {
                    completed = condition;
                }
            }
            if (completed != nullptr) {
                std::cerr << std::format(
                    "TEST_MAP music_after_track script='{}' track='{}' counter='{}' value={:d} timers='{}'\n",
                    script->getName().str(),
                    completed->getParameter(0)->getString().str(),
                    counter != nullptr ? counter->getParameter(0)->getString().str() : "",
                    counter != nullptr ? counter->getParameter(2)->getInt() : -1,
                    timers.c_str());
            } else if (expired != nullptr && counter != nullptr) {
                std::cerr << std::format("TEST_MAP music_on_timer script='{}' timer='{}' counter='{}' value={:d}\n",
                                         script->getName().str(),
                                         expired->getParameter(0)->getString().str(),
                                         counter->getParameter(0)->getString().str(),
                                         counter->getParameter(2)->getInt());
            }
        }
    }
}

void TestMapMusicScriptReport::print() const {
    for (Int side = 0; side < TheSidesList->getNumSides(); ++side) {
        if (ScriptList* scriptList = TheSidesList->getSideInfo(side)->getScriptList()) {
            this->printScriptList(*scriptList);
        }
    }
}
