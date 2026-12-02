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

#include "Common/INIException.h"
#include "Common/TestMap.h"
#include "Common/Xfer.h"
#include "GameClient/Color.h"
#include "GameClient/InGameUI.h"
#include "GameLogic/Damage.h"
#include "GameLogic/EndTriggerMapNames.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/LiveDepositTable.h"
#include "GameLogic/Object.h"

#include "end_triggers/checker.h"
#include "end_triggers/compiler.h"
#include "end_triggers/function_table.h"
#include "end_triggers/linker.h"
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
	reset();
	const etg::TriggerRowsReader triggerRowsReader;
	if (!triggerRowsReader.hasTriggerRows(mapContent))
		return;
	this->mapPath = mapPath;

	std::variant<etg::TriggerMap, std::string> read = triggerRowsReader.read(mapContent);
	if (const std::string *problem = std::get_if<std::string>(&read))
		refuse(*problem);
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
		refuse(where + " " + error.describe());
	}

	this->program = etg::Compiler().compile(triggerMap);
	this->programHash = etg::ProgramWriter().hash(*this->program);
	DEBUG_LOG(("EndTriggers::compile - '%s': %d triggers, %d variables, %d instructions, program %s", this->mapPath.c_str(),
		int(this->program->programTriggers.size()), int(this->program->programVariables.size()),
		int(this->program->instructions.size()), this->programHash.c_str()));
}

void EndTriggers::link()
{
	if (!isActive())
		return;
	this->endTriggerFunctions.clear();
	this->links = etg::Linker().link(*this->program, this->endTriggerFunctions);
	etg::StartResult startResult = this->virtualMachine.start(*this->program, this->links, this->endTriggerFunctions);
	this->process = std::move(startResult.process);
	this->started = true;
	if (startResult.runtimeError)
		reportStartError(*startResult.runtimeError);
}

void EndTriggers::update()
{
	if (!isActive())
		return;
	report(this->virtualMachine.runPass(*this->program, this->links, this->process, this->endTriggerFunctions, TheGameLogic->getFrame()));
}

void EndTriggers::raiseUnitDies(const Object &object, ObjectID killerID)
{
	if (!isActive() || !this->started)
		return;
	static const std::optional<etg::FunctionId> unitDies = etg::builtInFunctionTable().findFunction("unit.dies");
	etg::EventResponses eventResponses;
	eventResponses.unit = static_cast<std::int32_t>(object.getID());
	eventResponses.killer = static_cast<std::int32_t>(killerID);
	report(this->virtualMachine.raiseEvent(*this->program, this->links, this->process, this->endTriggerFunctions, unitDies.value(),
		eventResponses, TheGameLogic->getFrame()));
}

void EndTriggers::report(const etg::PassResult &passResult)
{
	for (const etg::TriggerFailure &triggerFailure : passResult.triggerFailures)
		report(triggerFailure);
}

void EndTriggers::report(const etg::TriggerFailure &triggerFailure)
{
	// Client output only, once per trigger and kind of error; the failed mark is in the process.
	const etg::RuntimeError &runtimeError = triggerFailure.runtimeError;
	if (!this->reportedErrors.insert({std::int64_t(triggerFailure.triggerIndex), runtimeError.runtimeErrorKind}).second)
		return;
	fprintf(stderr, "%s\n", this->runtimeErrorPrinter.logLine(*this->program, runtimeError).c_str());
	fflush(stderr);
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
	fprintf(stderr, "%s\n", this->runtimeErrorPrinter.logLine(*this->program, runtimeError).c_str());
	fflush(stderr);
}

void EndTriggers::printTestLines() const
{
	if (!isActive())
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
	if (!isActive())
		return;
	xferProcess(*xfer);
	TheLiveDepositTable->crc(xfer);
}

// ------------------------------------------------------------------------------------------------
/** Xfer method
	* Version Info:
	* 1: Initial version: whether the map has END triggers; then the program's hash (a guard: the
	*    process belongs to that program) and the process
	* 2: The process has no queued engine events (they run when raised, END-TRIGGERS-DESIGN.md 9.1).
	*    A version 1 save is refused: its program was compiled by virtual machine version 1 */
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

	Bool active = isActive();
	xfer->xferBool(&active);
	if (active != isActive())
	{
		DEBUG_CRASH(("EndTriggers::xfer - the save's map %s END triggers, the loaded map %s", active ? "has" : "has no",
			isActive() ? "has" : "has none"));
		throw XFER_INVALID_PARAMETERS;
	}
	if (!active)
		return;
	AsciiString hash(this->programHash.c_str());
	xfer->xferAsciiString(&hash);
	if (std::string_view(hash.str()) != this->programHash)
	{
		DEBUG_CRASH(("EndTriggers::xfer - the save's trigger program %s is not the map's %s", hash.str(), this->programHash.c_str()));
		throw XFER_INVALID_PARAMETERS;
	}
	xferProcess(*xfer);
}

void EndTriggers::loadPostProcess()
{
	// Nothing to resolve: the process holds values only (object IDs resolve when used).
}
