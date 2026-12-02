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

#include "Common/GameType.h"
#include "Common/Snapshot.h"
#include "GameLogic/EndTriggerFunctions.h"

#include "end_map/map_content.h"
#include "end_triggers/links.h"
#include "end_triggers/pass_result.h"
#include "end_triggers/process.h"
#include "end_triggers/program.h"
#include "end_triggers/runtime_error_kind.h"
#include "end_triggers/runtime_error_printer.h"
#include "end_triggers/trigger_failure.h"
#include "end_triggers/virtual_machine.h"

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>

class Object;

// GeneralsX @feature fnc12 02/12/2026 TheEndTriggers: the END triggers of the map being played
// (docs/WORKDIR/planning/END-TRIGGERS-DESIGN.md 4, 9, 10). The map load compiles the trigger rows of
// TheEndMap after the INI layer and the terrain (object types and areas exist then), links them after
// TheScriptEngine->newMap() (the players exist) and starts the process; ScriptEngine::update runs one
// pass per logic frame right after the EA scripts (map.init, time.every); Object::onDie raises
// unit.dies, whose triggers run at once, while the dying object is still whole. A map without trigger
// rows (every EA map) has no END triggers: nothing runs, nothing is added to the logic CRC.
//
// Determinism: the program is the same on every client, the pass has a fixed place in the frame,
// Object::onDie runs in game logic only, in the same order on every client, the virtual machine
// computes in integers only and the engine functions read logic state only. The process (variables,
// on/off, failed marks) and the live deposit table are in the logic CRC under their own marker, and
// the process is saved (CHUNK_EndTriggers) with the program's hash as a guard. Runtime errors are
// reported as client output only (stderr once per trigger and kind, a red line on screen in a test
// play); the failed mark is logic state.
class EndTriggers : public Snapshot
{
public:
	// Reads, checks and compiles the map's trigger rows. A row that does not read, or a checker error,
	// ends the map load like a malformed map.ini (10.1, 10.2): an INIException with the map, the
	// trigger and the line.
	void compile(const end_map::MapContent &mapContent, std::string_view mapPath);

	// Links the program to this game and starts the process (the start values are applied).
	void link();

	// The pass of the current logic frame.
	void update();

	// An object dies (Object::onDie, before its die modules): the unit.dies triggers run now, with the
	// object as event.unit() and the killer as event.killer() (END-TRIGGERS-DESIGN.md 9.1).
	void raiseUnitDies(const Object &object, ObjectID killerID);

	void reset();

	// Whether the map being played has END triggers.
	bool isActive() const;

	// -headless -testMap: the process as TEST_MAP lines (the variables, each trigger's state).
	void printTestLines() const;

	// The logic CRC: the process and the live deposit table (only called when active).
	void crc(Xfer *xfer) override;

	// Save games: whether there are triggers, the program's hash and the process.
	void xfer(Xfer *xfer) override;

	void loadPostProcess() override;

private:
	// GeneralsX @refactor fnc12 02/12/2026 The Xfer by reference (the Snapshot overrides take the pointer).
	void xferProcess(Xfer &xfer);

	void report(const etg::TriggerFailure &triggerFailure);

	// Every failure of a pass or of a raised event.
	void report(const etg::PassResult &passResult);

	void reportStartError(const etg::RuntimeError &runtimeError);

	// The INIException of a refused trigger set, after the [EndTriggers] ERROR line on stderr.
	[[noreturn]] void refuse(std::string_view message) const;

	std::optional<etg::Program> program;

	std::string programHash;

	etg::Links links;

	etg::Process process;

	// Whether the process is started (link()): an event raised before has no process to run on.
	bool started = false;

	EndTriggerFunctions endTriggerFunctions;

	etg::VirtualMachine virtualMachine;

	etg::RuntimeErrorPrinter runtimeErrorPrinter;

	std::string mapPath;

	// What was reported already: a trigger (or the start values) and the kind of error.
	std::set<std::pair<std::int64_t, etg::RuntimeErrorKind>> reportedErrors;
};

extern EndTriggers *TheEndTriggers;
