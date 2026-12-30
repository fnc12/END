// The saved form of the trigger process (END-TRIGGERS-DESIGN.md 9.8, etg::ProcessMapper): a save game keeps the
// process keyed by names, and a load restores it into the program compiled now from the save's own trigger set.
// The owner's playtest of 08/12/2026: a save of "Straight to Hormuz" made by a build of virtual machine version 3
// did not load in a build of version 4 (the program's hash covers the version): the state must come back by name
// when only the compiler changed, and a state that does not map must say why.
#include "end_triggers_fixtures.h"

#include "end_triggers/checker.h"
#include "end_triggers/compiler.h"
#include "end_triggers/parser.h"
#include "end_triggers/position.h"
#include "end_triggers/process_mapper.h"
#include "end_triggers/saved_process_records.h"
#include "end_triggers/saved_records_codec.h"
#include "end_triggers/program_writer.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

using namespace etg;
using namespace end_triggers_tests;

namespace {
    Program compiledSet(std::string_view text) {
        auto parseResult = Parser().parseTriggerMap(text);
        if (const auto* error = std::get_if<Error>(&parseResult)) {
            FAIL(error->describe() + "\n" + std::string(text));
        }
        const TriggerMap& triggerMap = std::get<Spanned<TriggerMap>>(parseResult).node;
        const std::vector<Error> errors = Checker().check(triggerMap);
        if (!errors.empty()) {
            FAIL(errors.front().describe() + "\n" + std::string(text));
        }
        return Compiler().compile(triggerMap);
    }

    std::uint32_t variableIndex(const Program& program, std::string_view name) {
        for (std::size_t index = 0; index < program.programVariables.size(); ++index) {
            if (program.programVariables.at(index).name == name) {
                return static_cast<std::uint32_t>(index);
            }
        }
        FAIL("no variable " + std::string(name));
        return 0;
    }

    std::uint32_t triggerIndex(const Program& program, std::string_view name) {
        for (std::size_t index = 0; index < program.programTriggers.size(); ++index) {
            if (program.programTriggers.at(index).name == name) {
                return static_cast<std::uint32_t>(index);
            }
        }
        FAIL("no trigger " + std::string(name));
        return 0;
    }

    // The first instruction of the trigger's actions block (written at a line path "actions/...").
    std::uint32_t firstActionInstruction(const Program& program, std::uint32_t trigger) {
        for (std::size_t index = 0; index < program.instructions.size(); ++index) {
            const InstructionSource& source = program.instructionSources.at(program.instructions.at(index).sourceIndex);
            if (source.triggerIndex == trigger && source.linePath.rfind("actions/", 0) == 0) {
                return static_cast<std::uint32_t>(index);
            }
        }
        FAIL("no action instruction");
        return 0;
    }

    // The Hormuz set in the middle of a game: tension 140 (level 1), "Calm" switched off, "Crisis" failed in
    // its actions, the map initialization done.
    Process playedHormuz(const Program& program) {
        Process process;
        process.variableValues.assign(program.programVariables.size(), 0);
        process.triggerStates.assign(program.programTriggers.size(), TriggerState{});
        process.variableValues.at(variableIndex(program, "TensionPoints")) = 140;
        process.variableValues.at(variableIndex(program, "TensionLevel")) = 1;
        process.triggerStates.at(triggerIndex(program, "Calm")).on = false;
        const std::uint32_t crisis = triggerIndex(program, "Crisis");
        process.triggerStates.at(crisis).failure =
            RuntimeError{RuntimeErrorKind::overflow, 3600, firstActionInstruction(program, crisis), 7, -2};
        process.mapInitialized = true;
        return process;
    }

    // The process a new game of the program starts with, as far as the save cares: every variable 0, every trigger
    // on as the set says (VirtualMachine::start before the initialization code).
    Process newGame(const Program& program) {
        Process process;
        process.variableValues.assign(program.programVariables.size(), 0);
        for (const ProgramTrigger& programTrigger: program.programTriggers) {
            process.triggerStates.push_back(TriggerState{programTrigger.initiallyOn, std::nullopt});
        }
        return process;
    }

    RestoredProcess
    restoredWithNewGameValues(const Program& program, std::string_view programHash, const SavedProcess& savedProcess) {
        std::variant<RestoredProcess, std::string> result =
            ProcessMapper().restore(program, programHash, savedProcess, newGame(program));
        if (const std::string* problem = std::get_if<std::string>(&result)) {
            FAIL(*problem);
        }
        return std::get<RestoredProcess>(result);
    }

    Process restored(const Program& program, std::string_view programHash, const SavedProcess& savedProcess) {
        const RestoredProcess restoredProcess = restoredWithNewGameValues(program, programHash, savedProcess);
        CHECK(restoredProcess.newGameValues.empty());
        return restoredProcess.process;
    }

    // The instruction after the wait written at that line path of the trigger: where a run suspended there resumes.
    std::uint32_t afterWait(const Program& program, std::uint32_t trigger, std::string_view linePath) {
        for (std::size_t index = 0; index < program.instructions.size(); ++index) {
            const Instruction& instruction = program.instructions.at(index);
            const InstructionSource& source = program.instructionSources.at(instruction.sourceIndex);
            if (std::holds_alternative<Suspend>(instruction.operation) && source.triggerIndex == trigger &&
                source.linePath == linePath) {
                return static_cast<std::uint32_t>(index + 1);
            }
        }
        FAIL("no wait at " + std::string(linePath));
        return 0;
    }

    // A set of format version 2 whose trigger "Dies" waits twice, the second time inside an if; the trigger "Other"
    // comes first when withOther is true (another program of the same triggers: other instruction places).
    std::string waitingSet(bool withOther, std::string_view firstAction = "wait(1)") {
        std::string text = "etg 2\n\nvariable integer Count = 0\n\n";
        if (withOther) {
            text += "trigger \"Other\" {\n  events {\n    map.init()\n  }\n  actions {\n    set Count = Count + 7\n"
                    "    wait(3)\n  }\n}\n\n";
        }
        text += "trigger \"Dies\" {\n  events {\n    object.did_die()\n  }\n  actions {\n    ";
        text += firstAction;
        text += "\n    set Count = 1\n    if Count > 0 {\n      wait(2.5)\n    }\n  }\n}\n";
        return text;
    }

    std::string refusal(const Program& program, std::string_view programHash, const SavedProcess& savedProcess) {
        std::variant<RestoredProcess, std::string> result =
            ProcessMapper().restore(program, programHash, savedProcess, newGame(program));
        REQUIRE(std::holds_alternative<std::string>(result));
        return std::get<std::string>(result);
    }
}

TEST_CASE("EndTriggers saved process: the Hormuz set's state is saved by name and comes back the same",
          "[end_triggers][save]") {
    const Program program = compiledSet(hormuzTension());
    const std::string hash = ProgramWriter().hash(program);
    const Process process = playedHormuz(program);
    const SavedProcess savedProcess = ProcessMapper().save(program, hash, process);

    CHECK(savedProcess.programHash == hash);
    REQUIRE(savedProcess.variables.size() == 2);
    CHECK(savedProcess.variables.at(0).name == "TensionPoints");
    CHECK(savedProcess.variables.at(0).value == 140);
    CHECK(savedProcess.variables.at(1).name == "TensionLevel");
    CHECK(savedProcess.variables.at(1).value == 1);
    const SavedTrigger& calm = savedProcess.triggers.at(triggerIndex(program, "Calm"));
    CHECK(calm.name == "Calm");
    CHECK(calm.on == false);
    const SavedTrigger& crisis = savedProcess.triggers.at(triggerIndex(program, "Crisis"));
    REQUIRE(crisis.failure);
    CHECK(crisis.failure->linePath.rfind("actions/", 0) == 0);

    CHECK(restored(program, hash, savedProcess) == process);
}

TEST_CASE("EndTriggers saved process: a program another build compiled from the same set gets the state by name",
          "[end_triggers][save]") {
    // The save's program hash is another build's (virtual machine version 3, as the owner's save): its failed
    // mark's instruction means nothing here and is found again by the trigger and the line path.
    const Program program = compiledSet(hormuzTension());
    const std::string hash = ProgramWriter().hash(program);
    const Process process = playedHormuz(program);
    SavedProcess savedProcess = ProcessMapper().save(program, hash, process);
    savedProcess.programHash = "138113f2-the-program-of-another-build";
    savedProcess.triggers.at(triggerIndex(program, "Crisis")).failure->instructionIndex = 999999;
    // The saved order need not be the program's.
    std::swap(savedProcess.variables.at(0), savedProcess.variables.at(1));
    std::swap(savedProcess.triggers.front(), savedProcess.triggers.back());

    CHECK(restored(program, hash, savedProcess) == process);
}

TEST_CASE("EndTriggers saved process: a state the program does not have is refused with the reason",
          "[end_triggers][save]") {
    const Program program = compiledSet(hormuzTension());
    const std::string hash = ProgramWriter().hash(program);
    const SavedProcess savedProcess = ProcessMapper().save(program, hash, playedHormuz(program));

    SECTION("a variable the program does not have") {
        SavedProcess renamed = savedProcess;
        renamed.variables.at(0).name = "Tension";
        CHECK(refusal(program, "another", renamed) ==
              "the save's variable \"Tension\" is not in its trigger set compiled now");
    }
    SECTION("a variable of another type") {
        SavedProcess retyped = savedProcess;
        retyped.variables.at(1).valueType = ValueType::boolean;
        CHECK(refusal(program, "another", retyped) ==
              "the variable \"TensionLevel\" is boolean in the save and integer in its trigger set compiled now");
    }
    SECTION("a trigger the program does not have") {
        SavedProcess renamed = savedProcess;
        renamed.triggers.at(triggerIndex(program, "Calm")).name = "Quiet";
        CHECK(refusal(program, "another", renamed) ==
              "the save's trigger \"Quiet\" is not in its trigger set compiled now");
    }
    SECTION("a trigger twice") {
        SavedProcess twice = savedProcess;
        twice.triggers.push_back(twice.triggers.front());
        CHECK(refusal(program, "another", twice) ==
              "the save has the trigger \"" + twice.triggers.front().name + "\" twice");
    }
    SECTION("the same program with a failed mark outside it") {
        SavedProcess broken = savedProcess;
        broken.triggers.at(triggerIndex(program, "Crisis")).failure->instructionIndex = 999999;
        CHECK(refusal(program, hash, broken).find("names instruction 999999 of a program of") != std::string::npos);
    }
}

TEST_CASE("ProcessMapper", "[save]") {
    SECTION("an object variable is saved as a variable record with the type's name and comes back by name") {
        const Program program = compiledSet("etg 2\n\nvariable object Creature = no_object()\n");
        const std::string hash = ProgramWriter().hash(program);
        Process process = newGame(program);
        process.variableValues.at(variableIndex(program, "Creature")) = 42;
        process.mapInitialized = true;
        const SavedProcess savedProcess = ProcessMapper().save(program, hash, process);
        REQUIRE(savedProcess.variables.size() == 1);
        CHECK(savedProcess.variables.at(0).valueType == ValueType::object);

        const SavedProcessRecords savedProcessRecords;
        const std::vector<SavedRecord> savedRecords = savedProcessRecords.records(savedProcess);
        const std::vector<SavedRecord> expectedRecords{
            SavedRecord{
                "process",
                {SavedField{"program_hash", SavedValue{hash}}, SavedField{"map_initialized", SavedValue{true}}}},
            SavedRecord{"variable",
                        {SavedField{"name", SavedValue{std::string("Creature")}},
                         SavedField{"type", SavedValue{std::string("object")}},
                         SavedField{"value", SavedValue{std::int64_t{42}}}}}};
        CHECK(savedRecords == expectedRecords);

        const SavedRecordsCodec savedRecordsCodec;
        const auto decoded = savedRecordsCodec.decode(savedRecordsCodec.encode(savedRecords));
        REQUIRE(std::holds_alternative<std::vector<SavedRecord>>(decoded));
        const auto loaded = savedProcessRecords.savedProcess(std::get<std::vector<SavedRecord>>(decoded));
        REQUIRE(std::holds_alternative<SavedProcess>(loaded));
        CHECK(std::get<SavedProcess>(loaded) == savedProcess);
        CHECK(restored(program, hash, std::get<SavedProcess>(loaded)) == process);
    }
    SECTION("a position variable is saved as its cell with the type's name and comes back by name") {
        const Program program = compiledSet("etg 2\n\nvariable position Seen = no_position()\n");
        const std::string hash = ProgramWriter().hash(program);
        Process process = newGame(program);
        const std::int32_t cell = Position{-250, 6250}.cell();
        process.variableValues.at(variableIndex(program, "Seen")) = cell;
        process.mapInitialized = true;
        const SavedProcess savedProcess = ProcessMapper().save(program, hash, process);
        REQUIRE(savedProcess.variables.size() == 1);
        CHECK(savedProcess.variables.at(0).valueType == ValueType::position);

        const SavedProcessRecords savedProcessRecords;
        const std::vector<SavedRecord> savedRecords = savedProcessRecords.records(savedProcess);
        const std::vector<SavedRecord> expectedRecords{
            SavedRecord{
                "process",
                {SavedField{"program_hash", SavedValue{hash}}, SavedField{"map_initialized", SavedValue{true}}}},
            SavedRecord{"variable",
                        {SavedField{"name", SavedValue{std::string("Seen")}},
                         SavedField{"type", SavedValue{std::string("position")}},
                         SavedField{"value", SavedValue{std::int64_t{cell}}}}}};
        CHECK(savedRecords == expectedRecords);

        const SavedRecordsCodec savedRecordsCodec;
        const auto decoded = savedRecordsCodec.decode(savedRecordsCodec.encode(savedRecords));
        REQUIRE(std::holds_alternative<std::vector<SavedRecord>>(decoded));
        const auto loaded = savedProcessRecords.savedProcess(std::get<std::vector<SavedRecord>>(decoded));
        REQUIRE(std::holds_alternative<SavedProcess>(loaded));
        CHECK(std::get<SavedProcess>(loaded) == savedProcess);
        CHECK(restored(program, hash, std::get<SavedProcess>(loaded)) == process);
    }
    SECTION("a fixed variable is saved as its exact Q16.16 cell with the type's name and comes back bit for bit") {
        const Program program = compiledSet("etg 2\n\nvariable fixed Pause = 1.5\n");
        const std::string hash = ProgramWriter().hash(program);
        const std::int32_t cell = GENERATE(std::int32_t{-125611},
                                           std::int32_t{7},
                                           std::numeric_limits<std::int32_t>::min(),
                                           std::numeric_limits<std::int32_t>::max());
        Process process = newGame(program);
        process.variableValues.at(variableIndex(program, "Pause")) = cell;
        process.mapInitialized = true;
        const SavedProcess savedProcess = ProcessMapper().save(program, hash, process);
        REQUIRE(savedProcess.variables.size() == 1);
        CHECK(savedProcess.variables.at(0).valueType == ValueType::fixed);

        const SavedProcessRecords savedProcessRecords;
        const std::vector<SavedRecord> savedRecords = savedProcessRecords.records(savedProcess);
        const std::vector<SavedRecord> expectedRecords{
            SavedRecord{
                "process",
                {SavedField{"program_hash", SavedValue{hash}}, SavedField{"map_initialized", SavedValue{true}}}},
            SavedRecord{"variable",
                        {SavedField{"name", SavedValue{std::string("Pause")}},
                         SavedField{"type", SavedValue{std::string("fixed")}},
                         SavedField{"value", SavedValue{std::int64_t{cell}}}}}};
        CHECK(savedRecords == expectedRecords);

        const SavedRecordsCodec savedRecordsCodec;
        const auto decoded = savedRecordsCodec.decode(savedRecordsCodec.encode(savedRecords));
        REQUIRE(std::holds_alternative<std::vector<SavedRecord>>(decoded));
        const auto loaded = savedProcessRecords.savedProcess(std::get<std::vector<SavedRecord>>(decoded));
        REQUIRE(std::holds_alternative<SavedProcess>(loaded));
        CHECK(std::get<SavedProcess>(loaded) == savedProcess);
        const Process restoredProcess = restored(program, hash, std::get<SavedProcess>(loaded));
        CHECK(restoredProcess == process);
        CHECK(restoredProcess.variableValues.at(variableIndex(program, "Pause")) == cell);
    }
    SECTION(
        "a suspended run is saved as a suspended_run record: its trigger's name, its wait's line path, its frame and "
        "its responses by name; it comes back exactly, in its order") {
        const Program program = compiledSet(waitingSet(false));
        const std::string hash = ProgramWriter().hash(program);
        const std::uint32_t dies = triggerIndex(program, "Dies");
        Process process = newGame(program);
        process.mapInitialized = true;
        const EventResponses responses{42, 7, 3, 1, 9, 2, 1};
        process.suspendedRuns = {SuspendedRun{dies, afterWait(program, dies, "actions/2/then/0"), 1234, responses},
                                 SuspendedRun{dies, afterWait(program, dies, "actions/0"), 900, EventResponses{}}};
        const SavedProcess savedProcess = ProcessMapper().save(program, hash, process);
        const std::vector<SavedSuspendedRun> expectedRuns{
            SavedSuspendedRun{"Dies", "actions/2/then/0", 1234, responses},
            SavedSuspendedRun{"Dies", "actions/0", 900, EventResponses{}}};
        CHECK(savedProcess.suspendedRuns == expectedRuns);

        const SavedProcessRecords savedProcessRecords;
        const std::vector<SavedRecord> savedRecords = savedProcessRecords.records(savedProcess);
        REQUIRE(savedRecords.size() == 5);
        const SavedRecord expectedRecord{"suspended_run",
                                         {SavedField{"trigger", SavedValue{std::string("Dies")}},
                                          SavedField{"line_path", SavedValue{std::string("actions/2/then/0")}},
                                          SavedField{"resume_frame", SavedValue{std::int64_t{1234}}},
                                          SavedField{"object", SavedValue{std::int64_t{42}}},
                                          SavedField{"killer", SavedValue{std::int64_t{7}}},
                                          SavedField{"death_type", SavedValue{std::int64_t{3}}},
                                          SavedField{"kill_scored", SavedValue{std::int64_t{1}}},
                                          SavedField{"attacker", SavedValue{std::int64_t{9}}},
                                          SavedField{"attacking_player", SavedValue{std::int64_t{2}}},
                                          SavedField{"player", SavedValue{std::int64_t{1}}}}};
        CHECK(savedRecords.at(3) == expectedRecord);
        CHECK(savedRecords.at(4).kind == "suspended_run");

        const SavedRecordsCodec savedRecordsCodec;
        const auto decoded = savedRecordsCodec.decode(savedRecordsCodec.encode(savedRecords));
        REQUIRE(std::holds_alternative<std::vector<SavedRecord>>(decoded));
        const auto loaded = savedProcessRecords.savedProcess(std::get<std::vector<SavedRecord>>(decoded));
        REQUIRE(std::holds_alternative<SavedProcess>(loaded));
        CHECK(std::get<SavedProcess>(loaded) == savedProcess);
        CHECK(restored(program, hash, std::get<SavedProcess>(loaded)) == process);
    }
    SECTION("a process with no suspended run saves no suspended_run record") {
        const Program program = compiledSet(waitingSet(false));
        const std::string hash = ProgramWriter().hash(program);
        Process process = newGame(program);
        const std::vector<SavedRecord> savedRecords =
            SavedProcessRecords().records(ProcessMapper().save(program, hash, process));
        CHECK(std::none_of(savedRecords.begin(), savedRecords.end(), [](const SavedRecord& savedRecord) {
            return savedRecord.kind == "suspended_run";
        }));
    }
}

TEST_CASE("ProcessMapper", "[restore]") {
    const Program savingProgram = compiledSet(waitingSet(false));
    const std::string savingHash = ProgramWriter().hash(savingProgram);
    const std::uint32_t savingDies = triggerIndex(savingProgram, "Dies");
    Process savingProcess = newGame(savingProgram);
    savingProcess.mapInitialized = true;
    savingProcess.suspendedRuns = {
        SuspendedRun{savingDies, afterWait(savingProgram, savingDies, "actions/2/then/0"), 1234, EventResponses{42}}};
    const SavedProcess savedProcess = ProcessMapper().save(savingProgram, savingHash, savingProcess);
    SECTION("into a program of other instruction places, a suspended run resumes after the wait at its line path") {
        const Program program = compiledSet(waitingSet(true));
        const std::uint32_t dies = triggerIndex(program, "Dies");
        REQUIRE(afterWait(program, dies, "actions/2/then/0") !=
                afterWait(savingProgram, savingDies, "actions/2/then/0"));
        const RestoredProcess restoredProcess =
            restoredWithNewGameValues(program, ProgramWriter().hash(program), savedProcess);
        const std::vector<SuspendedRun> expectedRuns{
            SuspendedRun{dies, afterWait(program, dies, "actions/2/then/0"), 1234, EventResponses{42}}};
        CHECK(restoredProcess.process.suspendedRuns == expectedRuns);
    }
    SECTION("a wait the trigger no longer has at that line path refuses the save") {
        const Program program = compiledSet(waitingSet(false, "message.all(\"no wait\")"));
        SavedProcess moved = savedProcess;
        moved.suspendedRuns.at(0).linePath = "actions/0";
        CHECK(refusal(program, ProgramWriter().hash(program), moved) ==
              "the save's run waiting at actions/0 of the trigger \"Dies\" has no wait there in its trigger set "
              "compiled now");
    }
    SECTION("a suspended run of a trigger the program does not have refuses the save") {
        const Program program = compiledSet(waitingSet(false));
        SavedProcess renamed = savedProcess;
        renamed.suspendedRuns.at(0).triggerName = "Gone";
        CHECK(refusal(program, ProgramWriter().hash(program), renamed) ==
              "the save's run waiting in the trigger \"Gone\" is not in its trigger set compiled now");
    }
}

TEST_CASE("SavedProcessRecords", "[savedProcess]") {
    const SavedRecord process{
        "process",
        {SavedField{"program_hash", SavedValue{std::string("hash")}}, SavedField{"map_initialized", SavedValue{true}}}};
    SECTION("a suspended_run record without its responses gets the responses of no event") {
        const std::vector<SavedRecord> savedRecords{
            process,
            SavedRecord{"suspended_run",
                        {SavedField{"trigger", SavedValue{std::string("Dies")}},
                         SavedField{"line_path", SavedValue{std::string("actions/0")}},
                         SavedField{"resume_frame", SavedValue{std::int64_t{60}}}}}};
        const auto loaded = SavedProcessRecords().savedProcess(savedRecords);
        REQUIRE(std::holds_alternative<SavedProcess>(loaded));
        const std::vector<SavedSuspendedRun> expectedRuns{SavedSuspendedRun{"Dies", "actions/0", 60, EventResponses{}}};
        CHECK(std::get<SavedProcess>(loaded).suspendedRuns == expectedRuns);
        CHECK(std::get<SavedProcess>(loaded).suspendedRuns.at(0).eventResponses.player == -1);
    }
    SECTION("a suspended_run record without its trigger, line path or frame is refused") {
        const std::string_view missing = GENERATE("trigger", "line_path", "resume_frame");
        SavedRecord suspendedRun{"suspended_run",
                                 {SavedField{"trigger", SavedValue{std::string("Dies")}},
                                  SavedField{"line_path", SavedValue{std::string("actions/0")}},
                                  SavedField{"resume_frame", SavedValue{std::int64_t{60}}}}};
        std::erase_if(suspendedRun.savedFields, [missing](const SavedField& savedField) {
            return savedField.name == missing;
        });
        const auto loaded = SavedProcessRecords().savedProcess({process, suspendedRun});
        REQUIRE(std::holds_alternative<SaveRefusal>(loaded));
        CHECK(std::get<SaveRefusal>(loaded).saveRefusalKind == SaveRefusalKind::damaged);
    }
}
