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
}
