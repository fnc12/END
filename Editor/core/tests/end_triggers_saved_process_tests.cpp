// The saved form of the trigger process (END-TRIGGERS-DESIGN.md 9.8, etg::ProcessMapper): a save game keeps the
// process keyed by names, and a load restores it into the program compiled now from the save's own trigger set.
// The owner's playtest of 08/12/2026: a save of "Straight to Hormuz" made by a build of virtual machine version 3
// did not load in a build of version 4 (the program's hash covers the version): the state must come back by name
// when only the compiler changed, and a state that does not map must say why.
#include "end_triggers_fixtures.h"

#include "end_triggers/checker.h"
#include "end_triggers/compiler.h"
#include "end_triggers/parser.h"
#include "end_triggers/process_mapper.h"
#include "end_triggers/program_writer.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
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

    Process restored(const Program& program, std::string_view programHash, const SavedProcess& savedProcess) {
        std::variant<Process, std::string> result = ProcessMapper().restore(program, programHash, savedProcess);
        if (const std::string* problem = std::get_if<std::string>(&result)) {
            FAIL(*problem);
        }
        return std::get<Process>(result);
    }

    std::string refusal(const Program& program, std::string_view programHash, const SavedProcess& savedProcess) {
        std::variant<Process, std::string> result = ProcessMapper().restore(program, programHash, savedProcess);
        REQUIRE(std::holds_alternative<std::string>(result));
        return std::get<std::string>(result);
    }
}

TEST_CASE("EndTriggers saved process: the Hormuz set's state is saved by name and comes back the same", "[end_triggers][save]") {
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
    CHECK_FALSE(calm.on);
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

TEST_CASE("EndTriggers saved process: a save of the layout by place (save version 2) is named by the program's places",
          "[end_triggers][save]") {
    const Program program = compiledSet(hormuzTension());
    const std::string hash = ProgramWriter().hash(program);
    const Process process = playedHormuz(program);
    const ProcessMapper processMapper;

    SECTION("the same program: everything as saved") {
        std::variant<SavedProcess, std::string> named = processMapper.fromPlaces(program, hash, process);
        REQUIRE(std::holds_alternative<SavedProcess>(named));
        CHECK(restored(program, hash, std::get<SavedProcess>(named)) == process);
    }
    SECTION("another build's program: the values and states by place, the failed mark at its trigger's first instruction") {
        std::variant<SavedProcess, std::string> named = processMapper.fromPlaces(program, "another", process);
        REQUIRE(std::holds_alternative<SavedProcess>(named));
        const Process back = restored(program, hash, std::get<SavedProcess>(named));
        CHECK(back.variableValues == process.variableValues);
        CHECK(back.mapInitialized);
        CHECK_FALSE(back.triggerStates.at(triggerIndex(program, "Calm")).on);
        const std::uint32_t crisis = triggerIndex(program, "Crisis");
        REQUIRE(back.triggerStates.at(crisis).failure);
        const RuntimeError& failure = *back.triggerStates.at(crisis).failure;
        CHECK(failure.runtimeErrorKind == RuntimeErrorKind::overflow);
        CHECK(failure.frame == 3600);
        CHECK(failure.firstOperand == 7);
        CHECK(failure.secondOperand == -2);
        const InstructionSource& source = program.instructionSources.at(program.instructions.at(failure.instructionIndex).sourceIndex);
        CHECK(source.triggerIndex == crisis);
    }
    SECTION("other counts: refused with the reason") {
        Process shorter = process;
        shorter.variableValues.pop_back();
        std::variant<SavedProcess, std::string> named = processMapper.fromPlaces(program, "another", shorter);
        REQUIRE(std::holds_alternative<std::string>(named));
        CHECK(std::get<std::string>(named) == "the save has 1 variables, its trigger set compiled now has 2");
    }
}

TEST_CASE("EndTriggers saved process: a state that does not map is refused with the reason", "[end_triggers][save]") {
    const Program program = compiledSet(hormuzTension());
    const std::string hash = ProgramWriter().hash(program);
    const SavedProcess savedProcess = ProcessMapper().save(program, hash, playedHormuz(program));

    SECTION("a variable the program does not have") {
        SavedProcess renamed = savedProcess;
        renamed.variables.at(0).name = "Tension";
        CHECK(refusal(program, "another", renamed) == "the save's variable \"Tension\" is not in its trigger set compiled now");
    }
    SECTION("a variable of the program the save does not have") {
        SavedProcess fewer = savedProcess;
        fewer.variables.pop_back();
        CHECK(refusal(program, "another", fewer) ==
              "the variable \"TensionLevel\" of its trigger set compiled now is not in the save");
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
        CHECK(refusal(program, "another", renamed) == "the save's trigger \"Quiet\" is not in its trigger set compiled now");
    }
    SECTION("a trigger twice") {
        SavedProcess twice = savedProcess;
        twice.triggers.push_back(twice.triggers.front());
        CHECK(refusal(program, "another", twice) == "the save has the trigger \"" + twice.triggers.front().name + "\" twice");
    }
    SECTION("the same program with a failed mark outside it") {
        SavedProcess broken = savedProcess;
        broken.triggers.at(triggerIndex(program, "Crisis")).failure->instructionIndex = 999999;
        CHECK(refusal(program, hash, broken).find("names instruction 999999 of a program of") != std::string::npos);
    }
}

TEST_CASE("EndTriggers saved process: text and trigger values are kept as what they name", "[end_triggers][save]") {
    constexpr std::string_view text = R"(etg 1

variable text Note = "Hello"
variable trigger Next = trigger("B")

trigger "A" {
  events {
    map.init()
  }
  actions {
    set Note = "World"
  }
}

trigger "B" {
  events {
    map.init()
  }
  actions {
    set Next = trigger("A")
  }
}
)";
    const Program program = compiledSet(text);
    const std::string hash = ProgramWriter().hash(program);
    Process process;
    process.variableValues.assign(program.programVariables.size(), 0);
    process.triggerStates.assign(program.programTriggers.size(), TriggerState{});
    std::optional<std::int32_t> world;
    for (std::size_t index = 0; index < program.textConstants.size(); ++index) {
        if (program.textConstants.at(index).utf8 == "World") {
            world = static_cast<std::int32_t>(index);
        }
    }
    REQUIRE(world);
    process.variableValues.at(variableIndex(program, "Note")) = *world;
    process.variableValues.at(variableIndex(program, "Next")) = static_cast<std::int32_t>(triggerIndex(program, "A"));

    const SavedProcess savedProcess = ProcessMapper().save(program, hash, process);
    const SavedVariable& note = savedProcess.variables.at(variableIndex(program, "Note"));
    REQUIRE(note.text);
    CHECK(note.text->utf8 == "World");
    const SavedVariable& next = savedProcess.variables.at(variableIndex(program, "Next"));
    REQUIRE(next.triggerName);
    CHECK(*next.triggerName == "A");
    CHECK(restored(program, "another", savedProcess) == process);

    SavedProcess gone = savedProcess;
    gone.variables.at(variableIndex(program, "Note")).text->utf8 = "Bye";
    CHECK(refusal(program, "another", gone) == "the text \"Bye\" of the variable \"Note\" is not in its trigger set compiled now");
}
