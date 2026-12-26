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

#include "GameLogic/SkirmishMusicScripts.h"

#include "GameLogic/Scripts.h"
#include "GameLogic/SidesList.h"

namespace {

    // The first condition of the given type in any of the script's OR clauses.
    Condition* findCondition(Script& script, Condition::ConditionType type) {
        for (OrCondition* orCondition = script.getOrCondition(); orCondition != nullptr;
             orCondition = orCondition->getNextOrCondition()) {
            for (Condition* condition = orCondition->getFirstAndCondition(); condition != nullptr;
                 condition = condition->getNext()) {
                if (condition->getConditionType() == type) {
                    return condition;
                }
            }
        }
        return nullptr;
    }

    ScriptAction* findAction(Script& script, ScriptAction::ScriptActionType type) {
        for (ScriptAction* action = script.getAction(); action != nullptr; action = action->getNext()) {
            if (action->getActionType() == type) {
                return action;
            }
        }
        return nullptr;
    }

    void appendAction(Script& script, ScriptAction* newAction) {
        ScriptAction* last = script.getAction();
        while (last->getNext() != nullptr) {
            last = last->getNext();
        }
        last->setNextAction(newAction);
    }

}  // namespace

//-------------------------------------------------------------------------------------------------
Int SkirmishMusicScripts::fix(SidesList& sidesList) {
    scripts.clear();
    for (Int side = 0; side < sidesList.getNumSkirmishSides(); ++side) {
        ScriptList* scriptList = sidesList.getSkirmishSideInfo(side)->getScriptList();
        if (scriptList != nullptr) {
            collect(*scriptList);
        }
    }
    const Int changes = shortenPauses() + fixRestartCounters();
    scripts.clear();
    return changes;
}

//-------------------------------------------------------------------------------------------------
void SkirmishMusicScripts::collect(ScriptList& scriptList) {
    for (Script* script = scriptList.getScript(); script != nullptr; script = script->getNext()) {
        scripts.push_back(script);
    }
    for (ScriptGroup* scriptGroup = scriptList.getScriptGroup(); scriptGroup != nullptr;
         scriptGroup = scriptGroup->getNext()) {
        for (Script* script = scriptGroup->getScript(); script != nullptr; script = script->getNext()) {
            scripts.push_back(script);
        }
    }
}

//-------------------------------------------------------------------------------------------------
Int SkirmishMusicScripts::shortenPauses() {
    Int changes = 0;
    for (Script* script: scripts) {
        Condition* completed = findCondition(*script, Condition::MUSIC_TRACK_HAS_COMPLETED);
        if (completed == nullptr || findAction(*script, ScriptAction::MUSIC_SET_TRACK) == nullptr) {
            continue;
        }
        // Its own timers: the restart after the last track.
        Bool hasOwnTimer = FALSE;
        for (ScriptAction* action = script->getAction(); action != nullptr; action = action->getNext()) {
            if (action->getActionType() != ScriptAction::SET_MILLISECOND_TIMER) {
                continue;
            }
            hasOwnTimer = TRUE;
            if (action->getParameter(1)->getReal() > PAUSE_SECONDS) {
                action->getParameter(1)->friend_setReal(PAUSE_SECONDS);
                ++changes;
            }
        }
        if (hasOwnTimer) {
            continue;
        }
        // Else the timer the completed track's script set when the track started: the next track's start.
        const AsciiString& track = completed->getParameter(0)->getString();
        for (Script* trackScript: scripts) {
            ScriptAction* setTrack = findAction(*trackScript, ScriptAction::MUSIC_SET_TRACK);
            ScriptAction* setTimer = findAction(*trackScript, ScriptAction::SET_MILLISECOND_TIMER);
            if (setTrack == nullptr || setTimer == nullptr || setTrack->getParameter(0)->getString() != track) {
                continue;
            }
            ScriptAction* pause = setTimer->duplicate();
            pause->getParameter(1)->friend_setReal(PAUSE_SECONDS);
            appendAction(*script, pause);
            ++changes;
            break;
        }
    }
    return changes;
}

//-------------------------------------------------------------------------------------------------
Int SkirmishMusicScripts::fixRestartCounters() {
    Int changes = 0;
    for (Script* timerScript: scripts) {
        ScriptAction* setTimer = findAction(*timerScript, ScriptAction::SET_MILLISECOND_TIMER);
        Condition* required = findCondition(*timerScript, Condition::COUNTER);
        if (setTimer == nullptr || required == nullptr ||
            findCondition(*timerScript, Condition::MUSIC_TRACK_HAS_COMPLETED) == nullptr ||
            required->getParameter(1)->getInt() != Parameter::EQUAL) {
            continue;
        }
        const AsciiString& timer = setTimer->getParameter(0)->getString();
        const AsciiString& counter = required->getParameter(0)->getString();
        const Int value = required->getParameter(2)->getInt();
        for (Script* script: scripts) {
            for (OrCondition* orCondition = script->getOrCondition(); orCondition != nullptr;
                 orCondition = orCondition->getNextOrCondition()) {
                Condition* expired = nullptr;
                Condition* waits = nullptr;
                for (Condition* condition = orCondition->getFirstAndCondition(); condition != nullptr;
                     condition = condition->getNext()) {
                    if (condition->getConditionType() == Condition::TIMER_EXPIRED &&
                        condition->getParameter(0)->getString() == timer) {
                        expired = condition;
                    } else if (condition->getConditionType() == Condition::COUNTER &&
                               condition->getParameter(0)->getString() == counter &&
                               condition->getParameter(1)->getInt() == Parameter::EQUAL) {
                        waits = condition;
                    }
                }
                if (expired != nullptr && waits != nullptr && waits->getParameter(2)->getInt() != value) {
                    waits->getParameter(2)->friend_setInt(value);
                    ++changes;
                }
            }
        }
    }
    return changes;
}
