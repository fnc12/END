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

// TheEndTriggers: the END triggers of the map being played (see
// EndTriggers.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameLogic/EndTriggers.h"

#include "Common/GameState.h"
#include "Common/GameEngine.h"
#include "Common/GlobalData.h"
#include "Common/INIException.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/SaveLoadFailureReason.h"
#include "Common/TestMap.h"
#include "Common/ThingTemplate.h"
#include "Common/Xfer.h"
#include "GameClient/Color.h"
#include "GameClient/InGameUI.h"
#include "GameLogic/Damage.h"
#include "GameLogic/EndTriggerMapNames.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/LiveDepositTable.h"
#include "GameLogic/Object.h"
#include "GameLogic/ReplayTrace.h"

#include "end_triggers/checker.h"
#include "end_triggers/compiler.h"
#include "end_triggers/death_type_names.h"
#include "end_triggers/function_table.h"
#include "end_triggers/kind_of_names.h"
#include "end_triggers/linker.h"
#include "end_triggers/object_status_names.h"
#include "end_triggers/process_mapper.h"
#include "end_triggers/save_refusal.h"
#include "end_triggers/saved_process_migrator.h"
#include "end_triggers/saved_process_records.h"
#include "end_triggers/saved_process_version.h"
#include "end_triggers/saved_records_codec.h"
#include "end_triggers/program_writer.h"
#include "end_triggers/start_result.h"
#include "end_triggers/trigger_rows_reader.h"

#include <cstdio>
#include <format>
#include <iostream>
#include <string>
#include <variant>
#include <vector>

namespace {
    EndTriggers theEndTriggers;
}

EndTriggers* TheEndTriggers = &theEndTriggers;

bool EndTriggers::isActive() const {
    return this->program.has_value();
}

void EndTriggers::reset() {
    this->program.reset();
    this->programHash.clear();
    this->links = etg::Links{};
    this->process = etg::Process{};
    this->started = false;
    this->endTriggerFunctions.clear();
    this->mapPath.clear();
    this->reportedErrors.clear();
    this->scoredKillVictimID = INVALID_ID;
    this->scoredKillFrame = 0;
    this->listenedEvents.clear();
    this->endTriggerOrders.clear();
    this->endTriggerClientEffects.reset();
}

EndTriggerClientEffects& EndTriggers::clientEffects() {
    return this->endTriggerClientEffects;
}

void EndTriggers::giveOrders() {
    if (!this->isActive()) {
        return;
    }
    this->endTriggerOrders.giveAll();
}

void EndTriggers::refuse(std::string_view message) const {
    std::string text = "Error in map '" + this->mapPath + "', ";
    text += message;
    std::cerr << std::format("[EndTriggers] ERROR {}\n", text) << std::flush;
    throw INIException(text.c_str());
}

void EndTriggers::compile(const end_map::MapContent& mapContent, std::string_view mapPath) {
    this->reset();
    const etg::TriggerRowsReader triggerRowsReader;
    if (!triggerRowsReader.hasTriggerRows(mapContent)) {
        return;
    }
    this->mapPath = mapPath;

    std::variant<etg::TriggerMap, std::string> read = triggerRowsReader.read(mapContent);
    if (const std::string* problem = std::get_if<std::string>(&read)) {
        this->refuse(*problem);
    }
    const etg::TriggerMap& triggerMap = std::get<etg::TriggerMap>(read);

    // Type errors are compile errors; one that reaches the game is refused like a format error.
    const EndTriggerMapNames endTriggerMapNames(this->endTriggerFunctions);
    etg::CheckOptions checkOptions;
    checkOptions.game = etg::Game::zeroHour;
    checkOptions.mapNames = &endTriggerMapNames;
    const std::vector<etg::Error> errors = etg::Checker().check(triggerMap, checkOptions);
    if (!errors.empty()) {
        const etg::Error& error = errors.front();
        std::string where = "the trigger set";
        if (error.triggerIndex) {
            const auto& entry = triggerMap.triggers.at(*error.triggerIndex);
            if (const auto* trigger = std::get_if<etg::Spanned<etg::Trigger>>(&entry)) {
                where = "trigger \"" + trigger->node.name + "\"";
            }
        }
        this->refuse(where + " " + error.describe());
    }

    // The engine's KindOf, ObjectStatus and DeathType names the checker took are the game's own.
    const std::string differentNames = this->endTriggerFunctions.checkEngineNames();
    if (!differentNames.empty()) {
        this->refuse("the trigger library's " + differentNames + " names are not this game's");
    }

    this->program = etg::Compiler().compile(triggerMap);
    this->programHash = etg::ProgramWriter().hash(*this->program);
    for (const etg::ProgramTrigger& programTrigger: this->program->programTriggers) {
        for (const etg::TriggerEvent& triggerEvent: programTrigger.triggerEvents) {
            if (const auto* engineEvent = std::get_if<etg::EngineEvent>(&triggerEvent.event)) {
                this->listenedEvents.insert(engineEvent->functionId);
            }
        }
    }
    DEBUG_LOG(("EndTriggers::compile - '%s': %d triggers, %d variables, %d instructions, program %s",
               this->mapPath.c_str(),
               int(this->program->programTriggers.size()),
               int(this->program->programVariables.size()),
               int(this->program->instructions.size()),
               this->programHash.c_str()));
}

void EndTriggers::link() {
    if (!this->isActive()) {
        return;
    }
    this->endTriggerFunctions.clear();
    this->links = etg::Linker().link(*this->program, this->endTriggerFunctions);
    etg::StartResult startResult = this->virtualMachine.start(*this->program, this->links, this->endTriggerFunctions);
    this->process = std::move(startResult.process);
    this->started = true;
    if (startResult.runtimeError) {
        this->reportStartError(*startResult.runtimeError);
    }
    this->traceProcess();
}

void EndTriggers::traceProcess() const {
    // -replayTrace: the variables and trigger states that changed.
    if (TheReplayTrace->isOn()) {
        TheReplayTrace->endTriggersRan(*this->program, this->process);
    }
}

void EndTriggers::update() {
    if (!this->isActive()) {
        return;
    }
    if (TheGlobalData != nullptr && TheGlobalData->m_headless) {
        this->printResumedRuns(TheGameLogic->getFrame());
    }
    this->report(this->virtualMachine.runPass(*this->program,
                                              this->links,
                                              this->process,
                                              this->endTriggerFunctions,
                                              TheGameLogic->getFrame()));
    this->traceProcess();
}

void EndTriggers::printResumedRuns(UnsignedInt frame) const {
    // The pass resumes them in this order (etg::VirtualMachine::runPass, after map.init and the periodic triggers).
    for (const etg::SuspendedRun& suspendedRun: this->process.suspendedRuns) {
        if (suspendedRun.resumeFrame > frame) {
            continue;
        }
        const std::string line = std::format("TEST_MAP trigger_resumed trigger=\"{}\" frame={} line_path={}\n",
                                             this->program->programTriggers.at(suspendedRun.triggerIndex).name,
                                             frame,
                                             this->waitLinePath(suspendedRun));
        fputs(line.c_str(), stderr);
    }
}

std::string EndTriggers::waitLinePath(const etg::SuspendedRun& suspendedRun) const {
    // The instruction before the place a run resumes at is its wait (etg::CompilePass).
    const etg::Program& program = *this->program;
    const etg::Instruction& waitInstruction = program.instructions.at(suspendedRun.resumeInstruction - 1);
    return program.instructionSources.at(waitInstruction.sourceIndex).linePath;
}

bool EndTriggers::canRaiseObjectEvents() const {
    return this->isActive() && this->started && !(TheGameState != nullptr && TheGameState->isInLoadGame());
}

void EndTriggers::raise(etg::FunctionId eventFunctionId,
                        const Object& object,
                        const etg::EventResponses& eventResponses) {
    if (TheGlobalData != nullptr && TheGlobalData->m_headless) {
        const std::string_view eventId = etg::builtInFunctionTable().at(eventFunctionId).id;
        fprintf(stderr,
                "TEST_MAP object_event event=%.*s frame=%u id=%u type=%s death_type=%d killer=%d kill_scored=%d",
                int(eventId.size()),
                eventId.data(),
                TheGameLogic->getFrame(),
                unsigned(object.getID()),
                object.getTemplate()->getName().str(),
                int(eventResponses.deathType),
                int(eventResponses.killer),
                int(eventResponses.killScored));
        if (eventFunctionId == this->objectDidTakeDamageID) {
            fprintf(stderr,
                    " attacker=%d attacking_player=%d",
                    int(eventResponses.attacker),
                    int(eventResponses.attackingPlayer));
        }
        fprintf(stderr, "\n");
    }
    this->runEvent(eventFunctionId, eventResponses);
}

void EndTriggers::runEvent(etg::FunctionId eventFunctionId, const etg::EventResponses& eventResponses) {
    this->report(this->virtualMachine.raiseEvent(*this->program,
                                                 this->links,
                                                 this->process,
                                                 this->endTriggerFunctions,
                                                 eventFunctionId,
                                                 eventResponses,
                                                 TheGameLogic->getFrame()));
    this->traceProcess();
}

void EndTriggers::noteScoredKill(const Object& victim) {
    if (!this->isActive()) {
        return;
    }
    this->scoredKillVictimID = victim.getID();
    this->scoredKillFrame = TheGameLogic->getFrame();
}

void EndTriggers::raiseObjectDidDie(const Object& object, const DamageInfo& damageInfo) {
    if (!this->isActive()) {
        return;
    }
    // The note of Object::scoreTheKill belongs to this death or to none (END-TRIGGERS-DESIGN.md 9.1).
    const bool killScored =
        this->scoredKillVictimID == object.getID() && this->scoredKillFrame == TheGameLogic->getFrame();
    this->scoredKillVictimID = INVALID_ID;
    if (!this->canRaiseObjectEvents()) {
        return;
    }
    etg::EventResponses eventResponses;
    eventResponses.object = static_cast<std::int32_t>(object.getID());
    eventResponses.killer = static_cast<std::int32_t>(damageInfo.in.m_sourceID);
    eventResponses.deathType = static_cast<std::int32_t>(damageInfo.in.m_deathType);
    eventResponses.killScored = killScored ? 1 : 0;
    this->raise(this->objectDidDieID, object, eventResponses);
}

bool EndTriggers::listensTo(etg::FunctionId eventFunctionId) const {
    return this->listenedEvents.contains(eventFunctionId);
}

void EndTriggers::raiseObjectDidTakeDamage(const Object& object, const DamageInfo& damageInfo) {
    if (!this->listensTo(this->objectDidTakeDamageID) || !this->canRaiseObjectEvents()) {
        return;
    }
    etg::EventResponses eventResponses;
    eventResponses.object = static_cast<std::int32_t>(object.getID());
    // The source's player now; a source that no longer exists leaves the player the damage was dealt as.
    const Object* attacker = TheGameLogic->findObjectByID(damageInfo.in.m_sourceID);
    const Player* attackingPlayer = nullptr;
    if (attacker != nullptr) {
        eventResponses.attacker = static_cast<std::int32_t>(attacker->getID());
        attackingPlayer = attacker->getControllingPlayer();
    } else if (damageInfo.in.m_sourcePlayerMask != 0 && ThePlayerList != nullptr) {
        // Not PlayerList::getPlayerFromMask: it wants one player's mask exactly and crashes a debug build else.
        for (Int index = 0; index < ThePlayerList->getPlayerCount() && attackingPlayer == nullptr; ++index) {
            const Player* candidate = ThePlayerList->getNthPlayer(index);
            if (candidate != nullptr && BitIsSet(damageInfo.in.m_sourcePlayerMask, candidate->getPlayerMask())) {
                attackingPlayer = candidate;
            }
        }
    }
    if (attackingPlayer != nullptr) {
        eventResponses.attackingPlayer = static_cast<std::int32_t>(attackingPlayer->getPlayerIndex());
    }
    this->raise(this->objectDidTakeDamageID, object, eventResponses);
}

void EndTriggers::raiseObjectDidFinishFight(const Object& object) {
    if (!this->listensTo(this->objectDidFinishFightID) || !this->canRaiseObjectEvents()) {
        return;
    }
    etg::EventResponses eventResponses;
    eventResponses.object = static_cast<std::int32_t>(object.getID());
    this->raise(this->objectDidFinishFightID, object, eventResponses);
}

void EndTriggers::raiseObjectDidBuyItem(const Object& hero) {
    if (!this->canRaiseObjectEvents()) {
        return;
    }
    etg::EventResponses eventResponses;
    eventResponses.object = static_cast<std::int32_t>(hero.getID());
    this->raise(this->objectDidBuyItemID, hero, eventResponses);
}

void EndTriggers::raisePlayerDidGainLevel(const Player& player) {
    if (!this->canRaiseObjectEvents()) {
        return;
    }
    if (TheGlobalData != nullptr && TheGlobalData->m_headless) {
        std::cerr << std::format(
            "TEST_MAP player_event event=player.did_gain_level frame={:d} player={:d} level={:d}\n",
            TheGameLogic->getFrame(),
            player.getPlayerIndex(),
            player.getRankLevel());
    }
    etg::EventResponses eventResponses;
    eventResponses.player = static_cast<std::int32_t>(player.getPlayerIndex());
    this->runEvent(this->playerDidGainLevelID, eventResponses);
}

void EndTriggers::raiseObjectWillDestroy(const Object& object) {
    if (!this->canRaiseObjectEvents()) {
        return;
    }
    etg::EventResponses eventResponses;
    eventResponses.object = static_cast<std::int32_t>(object.getID());
    this->raise(this->objectWillDestroyID, object, eventResponses);
}

void EndTriggers::raiseObjectDidDestroy(const Object& object) {
    if (!this->canRaiseObjectEvents()) {
        return;
    }
    etg::EventResponses eventResponses;
    eventResponses.object = static_cast<std::int32_t>(object.getID());
    this->raise(this->objectDidDestroyID, object, eventResponses);
}

void EndTriggers::report(const etg::PassResult& passResult) {
    for (const etg::TriggerFailure& triggerFailure: passResult.triggerFailures) {
        this->report(triggerFailure);
    }
}

void EndTriggers::report(const etg::TriggerFailure& triggerFailure) {
    // Client output only, once per trigger and kind of error; the failed mark is in the process.
    const etg::RuntimeError& runtimeError = triggerFailure.runtimeError;
    if (!this->reportedErrors.insert({std::int64_t(triggerFailure.triggerIndex), runtimeError.runtimeErrorKind})
             .second) {
        return;
    }
    const std::string logLine = this->runtimeErrorPrinter.logLine(*this->program, runtimeError);
    fprintf(stderr, "%s\n", logLine.c_str());
    fflush(stderr);
    // -replayTrace: an "error" line.
    if (TheReplayTrace->isOn()) {
        TheReplayTrace->endTriggerError(logLine);
    }
    const TestMap* testMap = TheGameEngine != nullptr ? TheGameEngine->getTestMap() : nullptr;
    if (testMap != nullptr && testMap->isTestPlay() && TheInGameUI != nullptr) {
        // A test play from the editor: a red line on screen.
        const std::string message = this->runtimeErrorPrinter.describe(*this->program, runtimeError);
        UnicodeString text;
        text.translate(AsciiString(message.c_str()));
        const RGBColor red = {1.0f, 0.2f, 0.2f};
        TheInGameUI->messageNoFormat(&red, text);
    }
}

void EndTriggers::reportStartError(const etg::RuntimeError& runtimeError) {
    if (!this->reportedErrors.insert({-1, runtimeError.runtimeErrorKind}).second) {
        return;
    }
    const std::string logLine = this->runtimeErrorPrinter.logLine(*this->program, runtimeError);
    fprintf(stderr, "%s\n", logLine.c_str());
    fflush(stderr);
    // -replayTrace: an "error" line.
    if (TheReplayTrace->isOn()) {
        TheReplayTrace->endTriggerError(logLine);
    }
}

void EndTriggers::printTestLines() const {
    if (!this->isActive()) {
        fprintf(stderr,
                "TEST_MAP end_triggers active=no missing_functions=%s\n",
                this->endTriggerFunctions.missingImplementations().empty()
                    ? "-"
                    : this->endTriggerFunctions.missingImplementations().c_str());
        return;
    }
    // The program is named after its type.
    const etg::Program& program = *this->program;
    fprintf(stderr,
            "TEST_MAP end_triggers active=yes triggers=%d variables=%d instructions=%d links=%d program=%s "
            "missing_functions=%s\n",
            int(program.programTriggers.size()),
            int(program.programVariables.size()),
            int(program.instructions.size()),
            int(program.linkRequests.size()),
            this->programHash.c_str(),
            this->endTriggerFunctions.missingImplementations().empty()
                ? "-"
                : this->endTriggerFunctions.missingImplementations().c_str());
    // The engine's KindOf, ObjectStatus and DeathType names against the trigger library's (a map that
    // gets here had them the same: compile() refuses it otherwise).
    const std::string differentNames = this->endTriggerFunctions.checkEngineNames();
    fprintf(stderr,
            "TEST_MAP end_triggers_engine_names kind_of=%d object_status=%d death_type=%d different=%s\n",
            int(etg::kindOfNames.size()),
            int(etg::objectStatusNames.size()),
            int(etg::deathTypeNames.size()),
            differentNames.empty() ? "-" : differentNames.c_str());
    for (std::size_t index = 0; index < program.programVariables.size(); ++index) {
        fprintf(stderr,
                "TEST_MAP trigger_variable name=%s value=%d\n",
                program.programVariables.at(index).name.c_str(),
                int(this->process.variableValues.at(index)));
    }
    for (std::size_t index = 0; index < program.programTriggers.size(); ++index) {
        const etg::TriggerState& triggerState = this->process.triggerStates.at(index);
        std::string failure = "-";
        if (triggerState.failure) {
            failure = this->runtimeErrorPrinter.describe(program, *triggerState.failure);
        }
        fprintf(stderr,
                "TEST_MAP trigger name=\"%s\" on=%d failed=%d failed_frame=%u failure=%s\n",
                program.programTriggers.at(index).name.c_str(),
                triggerState.on ? 1 : 0,
                triggerState.failure ? 1 : 0,
                triggerState.failure ? triggerState.failure->frame : 0u,
                failure.c_str());
    }
    for (const etg::SuspendedRun& suspendedRun: this->process.suspendedRuns) {
        const std::string line = std::format("TEST_MAP suspended_run trigger=\"{}\" resume_frame={} line_path={}\n",
                                             program.programTriggers.at(suspendedRun.triggerIndex).name,
                                             suspendedRun.resumeFrame,
                                             this->waitLinePath(suspendedRun));
        fputs(line.c_str(), stderr);
    }
}

void EndTriggers::xferProcess(Xfer& xfer, etg::Process& process) const {
    // The process by place, in the program's order: the logic CRC, and the save layout of version 2. A load
    // takes the counts it reads (etg::SavedProcessMigrator's step 2 checks them against the program).
    UnsignedInt variableCount = static_cast<UnsignedInt>(process.variableValues.size());
    xfer.xferUnsignedInt(&variableCount);
    if (xfer.getXferMode() == XFER_LOAD) {
        if (variableCount > maximumSavedCount) {
            throw XFER_INVALID_PARAMETERS;
        }
        process.variableValues.assign(variableCount, 0);
    }
    for (std::int32_t& value: process.variableValues) {
        Int cell = value;
        xfer.xferInt(&cell);
        value = cell;
    }

    UnsignedInt triggerCount = static_cast<UnsignedInt>(process.triggerStates.size());
    xfer.xferUnsignedInt(&triggerCount);
    if (xfer.getXferMode() == XFER_LOAD) {
        if (triggerCount > maximumSavedCount) {
            throw XFER_INVALID_PARAMETERS;
        }
        process.triggerStates.assign(triggerCount, etg::TriggerState{});
    }
    for (etg::TriggerState& triggerState: process.triggerStates) {
        Bool on = triggerState.on;
        xfer.xferBool(&on);
        triggerState.on = on;
        Bool failed = triggerState.failure.has_value();
        xfer.xferBool(&failed);
        if (!failed) {
            triggerState.failure.reset();
            continue;
        }
        etg::RuntimeError runtimeError = triggerState.failure.value_or(etg::RuntimeError{});
        UnsignedByte kind = static_cast<UnsignedByte>(runtimeError.runtimeErrorKind);
        UnsignedInt frame = runtimeError.frame;
        UnsignedInt instructionIndex = runtimeError.instructionIndex;
        Int firstOperand = runtimeError.firstOperand;
        Int secondOperand = runtimeError.secondOperand;
        xfer.xferUnsignedByte(&kind);
        xfer.xferUnsignedInt(&frame);
        xfer.xferUnsignedInt(&instructionIndex);
        xfer.xferInt(&firstOperand);
        xfer.xferInt(&secondOperand);
        if (kind > static_cast<UnsignedByte>(etg::RuntimeErrorKind::tooManyWaits)) {
            throw XFER_INVALID_PARAMETERS;
        }
        triggerState.failure = etg::RuntimeError{static_cast<etg::RuntimeErrorKind>(kind),
                                                 frame,
                                                 instructionIndex,
                                                 firstOperand,
                                                 secondOperand};
    }

    Bool mapInitialized = process.mapInitialized;
    xfer.xferBool(&mapInitialized);
    process.mapInitialized = mapInitialized;
}

void EndTriggers::xferText(Xfer& xfer, std::string& text) const {
    // Any length (AsciiString's xfer stops at 255 bytes), UTF-8 as it is.
    UnsignedInt length = static_cast<UnsignedInt>(text.size());
    xfer.xferUnsignedInt(&length);
    if (xfer.getXferMode() == XFER_LOAD) {
        if (length > maximumSavedTextLength) {
            throw XFER_INVALID_PARAMETERS;
        }
        text.assign(length, '\0');
    }
    if (length > 0) {
        xfer.xferUser(text.data(), static_cast<Int>(length));
    }
}

void EndTriggers::readVersion3Process(Xfer& xfer, etg::SavedProcess& savedProcess) const {
    // The fixed layout of save version 3. The value type and the runtime error kind are cast from their saved
    // numbers unchecked: etg::SavedProcessRecords::version3Records keeps them as numbers, and the migration
    // names them by the enumerations as version 3 had them.
    this->xferText(xfer, savedProcess.programHash);

    UnsignedInt variableCount = 0;
    xfer.xferUnsignedInt(&variableCount);
    if (variableCount > maximumSavedCount) {
        throw XFER_INVALID_PARAMETERS;
    }
    savedProcess.variables.assign(variableCount, etg::SavedVariable{});
    for (etg::SavedVariable& savedVariable: savedProcess.variables) {
        this->xferText(xfer, savedVariable.name);
        UnsignedByte valueType = 0;
        xfer.xferUnsignedByte(&valueType);
        savedVariable.valueType = static_cast<etg::ValueType>(valueType);
        Int value = 0;
        xfer.xferInt(&value);
        savedVariable.value = value;
    }

    UnsignedInt triggerCount = 0;
    xfer.xferUnsignedInt(&triggerCount);
    if (triggerCount > maximumSavedCount) {
        throw XFER_INVALID_PARAMETERS;
    }
    savedProcess.triggers.assign(triggerCount, etg::SavedTrigger{});
    for (etg::SavedTrigger& savedTrigger: savedProcess.triggers) {
        this->xferText(xfer, savedTrigger.name);
        Bool on = TRUE;
        xfer.xferBool(&on);
        savedTrigger.on = on != FALSE;
        Bool failed = FALSE;
        xfer.xferBool(&failed);
        if (!failed) {
            continue;
        }
        etg::SavedFailure savedFailure;
        UnsignedByte kind = 0;
        Int firstOperand = 0;
        Int secondOperand = 0;
        xfer.xferUnsignedByte(&kind);
        xfer.xferUnsignedInt(&savedFailure.frame);
        xfer.xferUnsignedInt(&savedFailure.instructionIndex);
        this->xferText(xfer, savedFailure.linePath);
        xfer.xferInt(&firstOperand);
        xfer.xferInt(&secondOperand);
        savedFailure.runtimeErrorKind = static_cast<etg::RuntimeErrorKind>(kind);
        savedFailure.firstOperand = firstOperand;
        savedFailure.secondOperand = secondOperand;
        savedTrigger.failure = std::move(savedFailure);
    }

    Bool mapInitialized = FALSE;
    xfer.xferBool(&mapInitialized);
    savedProcess.mapInitialized = mapInitialized != FALSE;
}

void EndTriggers::crc(Xfer* xfer) {
    if (!this->isActive()) {
        return;
    }
    this->xferProcess(*xfer, this->process);
    // Only when runs wait: the CRC of every game without a wait stays what it was (END-SANDWORM-PLAN.md 7).
    if (!this->process.suspendedRuns.empty()) {
        this->crcSuspendedRuns(*xfer);
    }
    TheLiveDepositTable->crc(xfer);
}

void EndTriggers::crcSuspendedRuns(Xfer& xfer) const {
    UnsignedInt runCount = static_cast<UnsignedInt>(this->process.suspendedRuns.size());
    xfer.xferUnsignedInt(&runCount);
    for (const etg::SuspendedRun& suspendedRun: this->process.suspendedRuns) {
        UnsignedInt triggerIndex = suspendedRun.triggerIndex;
        UnsignedInt resumeInstruction = suspendedRun.resumeInstruction;
        UnsignedInt resumeFrame = suspendedRun.resumeFrame;
        const etg::EventResponses& eventResponses = suspendedRun.eventResponses;
        Int object = eventResponses.object;
        Int killer = eventResponses.killer;
        Int deathType = eventResponses.deathType;
        Int killScored = eventResponses.killScored;
        Int attacker = eventResponses.attacker;
        Int attackingPlayer = eventResponses.attackingPlayer;
        xfer.xferUnsignedInt(&triggerIndex);
        xfer.xferUnsignedInt(&resumeInstruction);
        xfer.xferUnsignedInt(&resumeFrame);
        xfer.xferInt(&object);
        xfer.xferInt(&killer);
        xfer.xferInt(&deathType);
        xfer.xferInt(&killScored);
        xfer.xferInt(&attacker);
        xfer.xferInt(&attackingPlayer);
    }
}

void EndTriggers::refuseSave(const etg::SaveRefusal& saveRefusal) const {
    fprintf(stderr,
            "[EndTriggers] ERROR the save game's END trigger state cannot be loaded: %s\n",
            saveRefusal.reason.c_str());
    fflush(stderr);
    SaveLoadFailureReason::set(saveRefusal.playerMessage());
    throw XFER_INVALID_PARAMETERS;
}

// ------------------------------------------------------------------------------------------------
/** Xfer method
	* Version Info (etg::savedProcessVersion, END-TRIGGERS-DESIGN.md 9.12, 9.13):
	* 1: Initial version: whether the map has END triggers; then the program's hash (a guard: the
	*    process belongs to that program) and the process. Written only by dev builds; refused
	* 2: The process has no queued engine events (they run when raised, END-TRIGGERS-DESIGN.md 9.1)
	* 3: The process keyed by names in a fixed layout (each variable by name and type, each trigger's
	*    on/off and failed mark by the trigger's name, the mark with its line path), after the hash of the
	*    program that ran it; the value type and the runtime error kind as their enumerators' numbers
	* 4: Records of named fields (etg::SavedRecord, etg::SavedRecordsCodec), every kind and enumeration by
	*    its name: a field added later is only missing from an older save (the new game's value), a record
	*    or field a newer build added is refused by name.
	* A load reads its version's layout into records and runs the migrations from that version on
	* (etg::SavedProcessMigrator, one step per version), then restores the state by name into the program
	* this build compiled from the save's own trigger set (the map it embeds) over the new game's process
	* (etg::ProcessMapper). Anything that does not load is refused with a message for the player and the
	* reason in the log. (A map without END triggers saves and loads as before: only the "no triggers" flag.) */
// ------------------------------------------------------------------------------------------------
void EndTriggers::xfer(Xfer* xfer) {
    // The version byte is read as it is (xferVersion throws a generic error on
    // a newer one): the migrator refuses a newer or a too old version with the player's message.
    XferVersion version = static_cast<XferVersion>(etg::savedProcessVersion);
    xfer->xferUnsignedByte(&version);

    Bool active = this->isActive();
    if (xfer->getXferMode() == XFER_LOAD && version > etg::savedProcessVersion) {
        this->refuseSave(etg::SaveRefusal{etg::SaveRefusalKind::newerVersion,
                                          "the END triggers save version " + std::to_string(version) +
                                              " is newer than this build's " +
                                              std::to_string(etg::savedProcessVersion)});
    }
    xfer->xferBool(&active);
    if (active != this->isActive()) {
        this->refuseSave(etg::SaveRefusal{etg::SaveRefusalKind::notMapped,
                                          std::string("the save's map ") + (active ? "has" : "has no") +
                                              " END triggers, the loaded map " +
                                              (this->isActive() ? "has" : "has none")});
    }
    if (!active) {
        return;
    }

    const etg::ProcessMapper processMapper;
    const etg::SavedProcessRecords savedProcessRecords;
    const etg::SavedRecordsCodec savedRecordsCodec;
    if (xfer->getXferMode() != XFER_LOAD) {
        // Orders never wait from one frame to the next (EndTriggerOrders), so there are none to save.
        DEBUG_ASSERTCRASH(this->endTriggerOrders.isEmpty(), ("EndTriggers::xfer - orders still waiting"));
        const etg::SavedProcess savedProcess = processMapper.save(*this->program, this->programHash, this->process);
        std::string bytes = savedRecordsCodec.encode(savedProcessRecords.records(savedProcess));
        this->xferText(*xfer, bytes);
        return;
    }

    std::vector<etg::SavedRecord> savedRecords;
    if (version == 2) {
        AsciiString hash;
        xfer->xferAsciiString(&hash);
        etg::Process placedProcess;
        this->xferProcess(*xfer, placedProcess);
        savedRecords = savedProcessRecords.version2Records(hash.str(), placedProcess);
    } else if (version == 3) {
        etg::SavedProcess version3Process;
        this->readVersion3Process(*xfer, version3Process);
        savedRecords = savedProcessRecords.version3Records(version3Process);
    } else if (version >= etg::oldestSavedProcessVersion) {
        std::string bytes;
        this->xferText(*xfer, bytes);
        std::variant<std::vector<etg::SavedRecord>, etg::SaveRefusal> decoded = savedRecordsCodec.decode(bytes);
        if (const etg::SaveRefusal* saveRefusal = std::get_if<etg::SaveRefusal>(&decoded)) {
            this->refuseSave(*saveRefusal);
        }
        savedRecords = std::move(std::get<std::vector<etg::SavedRecord>>(decoded));
    }

    std::variant<std::vector<etg::SavedRecord>, etg::SaveRefusal> migrated =
        etg::SavedProcessMigrator().migrate(std::move(savedRecords), version, *this->program);
    if (const etg::SaveRefusal* saveRefusal = std::get_if<etg::SaveRefusal>(&migrated)) {
        this->refuseSave(*saveRefusal);
    }
    std::variant<etg::SavedProcess, etg::SaveRefusal> named =
        savedProcessRecords.savedProcess(std::get<std::vector<etg::SavedRecord>>(migrated));
    if (const etg::SaveRefusal* saveRefusal = std::get_if<etg::SaveRefusal>(&named)) {
        this->refuseSave(*saveRefusal);
    }
    const etg::SavedProcess& savedProcess = std::get<etg::SavedProcess>(named);

    // The process the map's load started (its initial values, each trigger on as the set says) gives what the
    // save does not hold.
    std::variant<etg::RestoredProcess, std::string> restored =
        processMapper.restore(*this->program, this->programHash, savedProcess, this->process);
    if (const std::string* problem = std::get_if<std::string>(&restored)) {
        this->refuseSave(etg::SaveRefusal{etg::SaveRefusalKind::notMapped, *problem});
    }
    etg::RestoredProcess& restoredProcess = std::get<etg::RestoredProcess>(restored);
    this->process = std::move(restoredProcess.process);
    if (savedProcess.programHash != this->programHash) {
        fprintf(stderr,
                "[EndTriggers] the save game's END trigger program %s was compiled by another build; its trigger set, "
                "compiled by this one as %s, goes on with the saved state restored by name (END triggers save version "
                "%d)\n",
                savedProcess.programHash.c_str(),
                this->programHash.c_str(),
                int(version));
        fflush(stderr);
    }
    for (const std::string& newGameValue: restoredProcess.newGameValues) {
        fprintf(stderr,
                "[EndTriggers] the save game does not hold %s: it takes the new game's\n",
                newGameValue.c_str());
    }
    fflush(stderr);
}

void EndTriggers::loadPostProcess() {
    // Nothing to resolve: the process holds values only (object IDs resolve when used).
}
