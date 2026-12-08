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

// GeneralsX @feature fnc12 02/12/2026 TheEndTriggers: the END triggers of the map being played (see
// EndTriggers.h).

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameLogic/EndTriggers.h"

#include "Common/GameState.h"
#include "Common/GlobalData.h"
#include "Common/INIException.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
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
#include "end_triggers/program_writer.h"
#include "end_triggers/start_result.h"
#include "end_triggers/trigger_rows_reader.h"

#include <variant>
#include <vector>

namespace
{
	EndTriggers theEndTriggers;
}

EndTriggers *TheEndTriggers = &theEndTriggers;

bool EndTriggers::isActive() const
{
	return this->program.has_value();
}

void EndTriggers::reset()
{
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
	this->listensToDamage = false;
}

void EndTriggers::refuse(std::string_view message) const
{
	std::string text = "Error in map '" + this->mapPath + "', ";
	text += message;
	fprintf(stderr, "[EndTriggers] ERROR %s\n", text.c_str());
	fflush(stderr);
	throw INIException(text.c_str());
}

void EndTriggers::compile(const end_map::MapContent &mapContent, std::string_view mapPath)
{
	this->reset();
	const etg::TriggerRowsReader triggerRowsReader;
	if (!triggerRowsReader.hasTriggerRows(mapContent))
		return;
	this->mapPath = mapPath;

	std::variant<etg::TriggerMap, std::string> read = triggerRowsReader.read(mapContent);
	if (const std::string *problem = std::get_if<std::string>(&read))
		this->refuse(*problem);
	const etg::TriggerMap &triggerMap = std::get<etg::TriggerMap>(read);

	// Type errors are compile errors; one that reaches the game is refused like a format error.
	const EndTriggerMapNames endTriggerMapNames(this->endTriggerFunctions);
	etg::CheckOptions checkOptions;
	checkOptions.game = etg::Game::zeroHour;
	checkOptions.mapNames = &endTriggerMapNames;
	const std::vector<etg::Error> errors = etg::Checker().check(triggerMap, checkOptions);
	if (!errors.empty())
	{
		const etg::Error &error = errors.front();
		std::string where = "the trigger set";
		if (error.triggerIndex)
		{
			const auto &entry = triggerMap.triggers.at(*error.triggerIndex);
			if (const auto *trigger = std::get_if<etg::Spanned<etg::Trigger>>(&entry))
				where = "trigger \"" + trigger->node.name + "\"";
		}
		this->refuse(where + " " + error.describe());
	}

	// The engine's KindOf, ObjectStatus and DeathType names the checker took are the game's own.
	const std::string differentNames = this->endTriggerFunctions.checkEngineNames();
	if (!differentNames.empty())
		this->refuse("the trigger library's " + differentNames + " names are not this game's");

	this->program = etg::Compiler().compile(triggerMap);
	this->programHash = etg::ProgramWriter().hash(*this->program);
	for (const etg::ProgramTrigger &programTrigger : this->program->programTriggers)
	{
		for (const etg::TriggerEvent &triggerEvent : programTrigger.triggerEvents)
		{
			const auto *engineEvent = std::get_if<etg::EngineEvent>(&triggerEvent.event);
			if (engineEvent != nullptr && engineEvent->functionId == this->objectDidTakeDamageID)
				this->listensToDamage = true;
		}
	}
	DEBUG_LOG(("EndTriggers::compile - '%s': %d triggers, %d variables, %d instructions, program %s", this->mapPath.c_str(),
		int(this->program->programTriggers.size()), int(this->program->programVariables.size()),
		int(this->program->instructions.size()), this->programHash.c_str()));
}

void EndTriggers::link()
{
	if (!this->isActive())
		return;
	this->endTriggerFunctions.clear();
	this->links = etg::Linker().link(*this->program, this->endTriggerFunctions);
	etg::StartResult startResult = this->virtualMachine.start(*this->program, this->links, this->endTriggerFunctions);
	this->process = std::move(startResult.process);
	this->started = true;
	if (startResult.runtimeError)
		this->reportStartError(*startResult.runtimeError);
	this->traceProcess();
}

void EndTriggers::traceProcess() const
{
	// GeneralsX @feature fnc12 03/12/2026 -replayTrace: the variables and trigger states that changed.
	if (TheReplayTrace->isOn())
		TheReplayTrace->endTriggersRan(*this->program, this->process);
}

void EndTriggers::update()
{
	if (!this->isActive())
		return;
	this->report(this->virtualMachine.runPass(*this->program, this->links, this->process, this->endTriggerFunctions, TheGameLogic->getFrame()));
	this->traceProcess();
}

bool EndTriggers::canRaiseObjectEvents() const
{
	return this->isActive() && this->started && !(TheGameState != nullptr && TheGameState->isInLoadGame());
}

void EndTriggers::raise(etg::FunctionId eventFunctionId, const Object &object, const etg::EventResponses &eventResponses)
{
	if (TheGlobalData != nullptr && TheGlobalData->m_headless)
	{
		const std::string_view eventId = etg::builtInFunctionTable().at(eventFunctionId).id;
		fprintf(stderr, "TEST_MAP object_event event=%.*s frame=%u id=%u type=%s death_type=%d killer=%d kill_scored=%d",
			int(eventId.size()), eventId.data(), TheGameLogic->getFrame(), unsigned(object.getID()), object.getTemplate()->getName().str(),
			int(eventResponses.deathType), int(eventResponses.killer), int(eventResponses.killScored));
		if (eventFunctionId == this->objectDidTakeDamageID)
			fprintf(stderr, " attacker=%d attacking_player=%d", int(eventResponses.attacker), int(eventResponses.attackingPlayer));
		fprintf(stderr, "\n");
	}
	this->report(this->virtualMachine.raiseEvent(*this->program, this->links, this->process, this->endTriggerFunctions, eventFunctionId,
		eventResponses, TheGameLogic->getFrame()));
	this->traceProcess();
}

void EndTriggers::noteScoredKill(const Object &victim)
{
	if (!this->isActive())
		return;
	this->scoredKillVictimID = victim.getID();
	this->scoredKillFrame = TheGameLogic->getFrame();
}

void EndTriggers::raiseObjectDidDie(const Object &object, const DamageInfo &damageInfo)
{
	if (!this->isActive())
		return;
	// The note of Object::scoreTheKill belongs to this death or to none (END-TRIGGERS-DESIGN.md 9.1).
	const bool killScored = this->scoredKillVictimID == object.getID() && this->scoredKillFrame == TheGameLogic->getFrame();
	this->scoredKillVictimID = INVALID_ID;
	if (!this->canRaiseObjectEvents())
		return;
	etg::EventResponses eventResponses;
	eventResponses.object = static_cast<std::int32_t>(object.getID());
	eventResponses.killer = static_cast<std::int32_t>(damageInfo.in.m_sourceID);
	eventResponses.deathType = static_cast<std::int32_t>(damageInfo.in.m_deathType);
	eventResponses.killScored = killScored ? 1 : 0;
	this->raise(this->objectDidDieID, object, eventResponses);
}

void EndTriggers::raiseObjectDidTakeDamage(const Object &object, const DamageInfo &damageInfo)
{
	if (!this->listensToDamage || !this->canRaiseObjectEvents())
		return;
	etg::EventResponses eventResponses;
	eventResponses.object = static_cast<std::int32_t>(object.getID());
	// The source's player now; a source that no longer exists leaves the player the damage was dealt as.
	const Object *attacker = TheGameLogic->findObjectByID(damageInfo.in.m_sourceID);
	const Player *attackingPlayer = nullptr;
	if (attacker != nullptr)
	{
		eventResponses.attacker = static_cast<std::int32_t>(attacker->getID());
		attackingPlayer = attacker->getControllingPlayer();
	}
	else if (damageInfo.in.m_sourcePlayerMask != 0 && ThePlayerList != nullptr)
	{
		// Not PlayerList::getPlayerFromMask: it wants one player's mask exactly and crashes a debug build else.
		for (Int index = 0; index < ThePlayerList->getPlayerCount() && attackingPlayer == nullptr; ++index)
		{
			const Player *candidate = ThePlayerList->getNthPlayer(index);
			if (candidate != nullptr && BitIsSet(damageInfo.in.m_sourcePlayerMask, candidate->getPlayerMask()))
				attackingPlayer = candidate;
		}
	}
	if (attackingPlayer != nullptr)
		eventResponses.attackingPlayer = static_cast<std::int32_t>(attackingPlayer->getPlayerIndex());
	this->raise(this->objectDidTakeDamageID, object, eventResponses);
}

void EndTriggers::raiseObjectWillDestroy(const Object &object)
{
	if (!this->canRaiseObjectEvents())
		return;
	etg::EventResponses eventResponses;
	eventResponses.object = static_cast<std::int32_t>(object.getID());
	this->raise(this->objectWillDestroyID, object, eventResponses);
}

void EndTriggers::raiseObjectDidDestroy(const Object &object)
{
	if (!this->canRaiseObjectEvents())
		return;
	etg::EventResponses eventResponses;
	eventResponses.object = static_cast<std::int32_t>(object.getID());
	this->raise(this->objectDidDestroyID, object, eventResponses);
}

void EndTriggers::report(const etg::PassResult &passResult)
{
	for (const etg::TriggerFailure &triggerFailure : passResult.triggerFailures)
		this->report(triggerFailure);
}

void EndTriggers::report(const etg::TriggerFailure &triggerFailure)
{
	// Client output only, once per trigger and kind of error; the failed mark is in the process.
	const etg::RuntimeError &runtimeError = triggerFailure.runtimeError;
	if (!this->reportedErrors.insert({std::int64_t(triggerFailure.triggerIndex), runtimeError.runtimeErrorKind}).second)
		return;
	const std::string logLine = this->runtimeErrorPrinter.logLine(*this->program, runtimeError);
	fprintf(stderr, "%s\n", logLine.c_str());
	fflush(stderr);
	// GeneralsX @feature fnc12 03/12/2026 -replayTrace: an "error" line.
	if (TheReplayTrace->isOn())
		TheReplayTrace->endTriggerError(logLine);
	if (TestMap::isTestPlay() && TheInGameUI != nullptr)
	{
		// A test play from the editor: a red line on screen.
		const std::string message = this->runtimeErrorPrinter.describe(*this->program, runtimeError);
		UnicodeString text;
		text.translate(AsciiString(message.c_str()));
		const RGBColor red = {1.0f, 0.2f, 0.2f};
		TheInGameUI->messageNoFormat(&red, text);
	}
}

void EndTriggers::reportStartError(const etg::RuntimeError &runtimeError)
{
	if (!this->reportedErrors.insert({-1, runtimeError.runtimeErrorKind}).second)
		return;
	const std::string logLine = this->runtimeErrorPrinter.logLine(*this->program, runtimeError);
	fprintf(stderr, "%s\n", logLine.c_str());
	fflush(stderr);
	// GeneralsX @feature fnc12 03/12/2026 -replayTrace: an "error" line.
	if (TheReplayTrace->isOn())
		TheReplayTrace->endTriggerError(logLine);
}

void EndTriggers::printTestLines() const
{
	if (!this->isActive())
	{
		fprintf(stderr, "TEST_MAP end_triggers active=no missing_functions=%s\n",
			this->endTriggerFunctions.missingImplementations().empty() ? "-" : this->endTriggerFunctions.missingImplementations().c_str());
		return;
	}
	// GeneralsX @refactor fnc12 02/12/2026 The program is named after its type.
	const etg::Program &program = *this->program;
	fprintf(stderr, "TEST_MAP end_triggers active=yes triggers=%d variables=%d instructions=%d links=%d program=%s missing_functions=%s\n",
		int(program.programTriggers.size()), int(program.programVariables.size()), int(program.instructions.size()),
		int(program.linkRequests.size()), this->programHash.c_str(),
		this->endTriggerFunctions.missingImplementations().empty() ? "-" : this->endTriggerFunctions.missingImplementations().c_str());
	// The engine's KindOf, ObjectStatus and DeathType names against the trigger library's (a map that
	// gets here had them the same: compile() refuses it otherwise).
	const std::string differentNames = this->endTriggerFunctions.checkEngineNames();
	fprintf(stderr, "TEST_MAP end_triggers_engine_names kind_of=%d object_status=%d death_type=%d different=%s\n",
		int(etg::kindOfNames.size()), int(etg::objectStatusNames.size()), int(etg::deathTypeNames.size()),
		differentNames.empty() ? "-" : differentNames.c_str());
	for (std::size_t index = 0; index < program.programVariables.size(); ++index)
	{
		fprintf(stderr, "TEST_MAP trigger_variable name=%s value=%d\n", program.programVariables.at(index).name.c_str(),
			int(this->process.variableValues.at(index)));
	}
	for (std::size_t index = 0; index < program.programTriggers.size(); ++index)
	{
		const etg::TriggerState &triggerState = this->process.triggerStates.at(index);
		std::string failure = "-";
		if (triggerState.failure)
			failure = this->runtimeErrorPrinter.describe(program, *triggerState.failure);
		fprintf(stderr, "TEST_MAP trigger name=\"%s\" on=%d failed=%d failed_frame=%u failure=%s\n",
			program.programTriggers.at(index).name.c_str(), triggerState.on ? 1 : 0, triggerState.failure ? 1 : 0,
			triggerState.failure ? triggerState.failure->frame : 0u, failure.c_str());
	}
}

void EndTriggers::xferProcess(Xfer &xfer)
{
	UnsignedInt variableCount = static_cast<UnsignedInt>(this->process.variableValues.size());
	xfer.xferUnsignedInt(&variableCount);
	if (variableCount != this->process.variableValues.size())
		throw XFER_INVALID_PARAMETERS;
	for (std::int32_t &value : this->process.variableValues)
	{
		Int cell = value;
		xfer.xferInt(&cell);
		value = cell;
	}

	UnsignedInt triggerCount = static_cast<UnsignedInt>(this->process.triggerStates.size());
	xfer.xferUnsignedInt(&triggerCount);
	if (triggerCount != this->process.triggerStates.size())
		throw XFER_INVALID_PARAMETERS;
	for (etg::TriggerState &triggerState : this->process.triggerStates)
	{
		Bool on = triggerState.on;
		xfer.xferBool(&on);
		triggerState.on = on;
		Bool failed = triggerState.failure.has_value();
		xfer.xferBool(&failed);
		if (!failed)
		{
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
		if (kind > static_cast<UnsignedByte>(etg::RuntimeErrorKind::eventDepth) || instructionIndex >= this->program->instructions.size())
			throw XFER_INVALID_PARAMETERS;
		triggerState.failure = etg::RuntimeError{static_cast<etg::RuntimeErrorKind>(kind), frame, instructionIndex, firstOperand, secondOperand};
	}

	Bool mapInitialized = this->process.mapInitialized;
	xfer.xferBool(&mapInitialized);
	this->process.mapInitialized = mapInitialized;
}

void EndTriggers::crc(Xfer *xfer)
{
	if (!this->isActive())
		return;
	this->xferProcess(*xfer);
	TheLiveDepositTable->crc(xfer);
}

// ------------------------------------------------------------------------------------------------
/** Xfer method
	* Version Info:
	* 1: Initial version: whether the map has END triggers; then the program's hash (a guard: the
	*    process belongs to that program) and the process
	* 2: The process has no queued engine events (they run when raised, END-TRIGGERS-DESIGN.md 9.1).
	*    A version 1 save is refused: its program was compiled by virtual machine version 1
	* (Virtual machine version 3, the object events and the engine enumerations, keeps this layout: a
	*  map without END triggers saves and loads as before. The program's hash covers the virtual
	*  machine version, so a save of a map with END triggers made by a version 2 build is refused by
	*  the hash guard, with an error line, never run by rules it was not made for.) */
// ------------------------------------------------------------------------------------------------
void EndTriggers::xfer(Xfer *xfer)
{
	XferVersion currentVersion = 2;
	XferVersion version = currentVersion;
	xfer->xferVersion(&version, currentVersion);
	if (version < currentVersion)
	{
		// Only dev builds wrote version 1: such a save is refused, not converted (its queued events would
		// have to run in a pass that no longer exists).
		fprintf(stderr, "[EndTriggers] ERROR the save game is from a build that queued engine events (END triggers save "
			"version %d, this build reads %d); it cannot be loaded\n", int(version), int(currentVersion));
		fflush(stderr);
		throw XFER_INVALID_PARAMETERS;
	}

	Bool active = this->isActive();
	xfer->xferBool(&active);
	if (active != this->isActive())
	{
		DEBUG_CRASH(("EndTriggers::xfer - the save's map %s END triggers, the loaded map %s", active ? "has" : "has no",
			this->isActive() ? "has" : "has none"));
		throw XFER_INVALID_PARAMETERS;
	}
	if (!active)
		return;
	AsciiString hash(this->programHash.c_str());
	xfer->xferAsciiString(&hash);
	if (std::string_view(hash.str()) != this->programHash)
	{
		fprintf(stderr, "[EndTriggers] ERROR the save game's END trigger program %s is not the map's %s (another trigger "
			"set, or a build of another virtual machine version); it cannot be loaded\n", hash.str(), this->programHash.c_str());
		fflush(stderr);
		DEBUG_CRASH(("EndTriggers::xfer - the save's trigger program %s is not the map's %s", hash.str(), this->programHash.c_str()));
		throw XFER_INVALID_PARAMETERS;
	}
	this->xferProcess(*xfer);
}

void EndTriggers::loadPostProcess()
{
	// Nothing to resolve: the process holds values only (object IDs resolve when used).
}
