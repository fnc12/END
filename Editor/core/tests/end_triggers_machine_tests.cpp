// The EndTriggers compiler and virtual machine (END-TRIGGERS-DESIGN.md 9, 10.3): the arithmetic table
// at run time (every overflow and division case traps, the wrapping operators wrap), short-circuit
// and/or and the condition list, the instruction budget, failed marks (the run is aborted, what ran
// stays done, the trigger stays on and runs again), the order of a pass, engine events run when they
// are raised (also inside an action, up to the nesting limit), predefined variables and
// argument ranges through a mocked engine, the error report, the trigger rows of a map file, and the
// bytecode hashes every platform must compute (fixed values: the unit tests run on Linux, macOS and
// Windows).
#include "end_triggers_engine_functions_mock.h"
#include "end_triggers_fixtures.h"
#include "play/trigger_error_line_parser.h"

#include "end_triggers/checker.h"
#include "end_triggers/compiler.h"
#include "end_triggers/death_type_names.h"
#include "end_triggers/kind_of_names.h"
#include "end_triggers/linker.h"
#include "end_triggers/object_status_names.h"
#include "end_triggers/parser.h"
#include "end_triggers/position.h"
#include "end_triggers/program_writer.h"
#include "end_triggers/radar_event_type_names.h"
#include "end_triggers/runtime_error_printer.h"
#include "end_triggers/trigger_rows_reader.h"
#include "end_triggers/virtual_machine.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace etg;
using namespace end_triggers_tests;

namespace {
    // A checked and compiled set; a parse or checker error fails the test.
    Program compiled(std::string_view text) {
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

    // A program with its links and process, the start values applied.
    struct RunningSet {
        Program program;
        EngineFunctionsMock engineFunctionsMock;
        Links links;
        Process process;
        VirtualMachine virtualMachine;

        // The start values run with the default budget, the triggers with the given one.
        explicit RunningSet(std::string_view text, std::uint32_t instructionBudget = defaultInstructionBudget) :
            program(compiled(text)), virtualMachine(builtInFunctionTable(), instructionBudget) {
            this->links = Linker().link(this->program, this->engineFunctionsMock);
            StartResult startResult = VirtualMachine().start(this->program, this->links, this->engineFunctionsMock);
            REQUIRE_FALSE(startResult.runtimeError);
            this->process = std::move(startResult.process);
        }

        std::optional<RuntimeError> run(std::uint32_t triggerIndex, EventResponses eventResponses = {}) {
            return this->virtualMachine.runTrigger(this->program,
                                                   this->links,
                                                   this->process,
                                                   this->engineFunctionsMock,
                                                   triggerIndex,
                                                   eventResponses,
                                                   5);
        }

        PassResult pass(std::uint32_t frame) {
            return this->virtualMachine.runPass(this->program,
                                                this->links,
                                                this->process,
                                                this->engineFunctionsMock,
                                                frame);
        }

        // An engine event raised now, at frame 5.
        PassResult raise(std::string_view eventId, EventResponses eventResponses) {
            const FunctionId eventFunctionId = *builtInFunctionTable().findFunction(eventId);
            return this->virtualMachine.raiseEvent(this->program,
                                                   this->links,
                                                   this->process,
                                                   this->engineFunctionsMock,
                                                   eventFunctionId,
                                                   eventResponses,
                                                   5);
        }

        // object.did_die raised now, at frame 5.
        PassResult objectDidDie(EventResponses eventResponses) {
            return this->raise("object.did_die", eventResponses);
        }

        std::int32_t variable(std::string_view name) const {
            for (std::size_t index = 0; index < this->program.programVariables.size(); ++index) {
                if (this->program.programVariables.at(index).name == name) {
                    return this->process.variableValues.at(index);
                }
            }
            FAIL("no variable " + std::string(name));
            return 0;
        }

        // The engine's calls as names: "link <function id>" for a link, the function's id for a call, "read" and
        // "write" for a predefined variable, "has object <id>" for hasObject.
        std::vector<std::string> callNames() const {
            std::vector<std::string> names;
            for (const EngineFunctionsMock::Call& call: this->engineFunctionsMock.calls) {
                if (const auto* linkCall = std::get_if<EngineFunctionsMock::LinkCall>(&call)) {
                    names.push_back("link " +
                                    std::string(builtInFunctionTable().at(linkCall->linkRequest.functionId).id));
                } else if (const auto* callCall = std::get_if<EngineFunctionsMock::CallCall>(&call)) {
                    names.emplace_back(builtInFunctionTable().at(callCall->functionId).id);
                } else if (std::holds_alternative<EngineFunctionsMock::ReadPredefinedVariableCall>(call)) {
                    names.emplace_back("read");
                } else if (const auto* hasObjectCall = std::get_if<EngineFunctionsMock::HasObjectCall>(&call)) {
                    names.push_back("has object " + std::to_string(hasObjectCall->objectId));
                } else {
                    names.emplace_back("write");
                }
            }
            return names;
        }

        // The texts message.all showed, in order.
        std::vector<std::string> messages() const {
            std::vector<std::string> texts;
            for (const EngineFunctionsMock::CallCall& callCall: this->engineFunctionsMock.callsOf("message.all")) {
                texts.push_back(
                    this->program.textConstants.at(static_cast<std::size_t>(callCall.arguments.at(0))).utf8);
            }
            return texts;
        }

        // The objects area.contains was asked about, in order.
        std::vector<std::int32_t> containedObjects() const {
            std::vector<std::int32_t> objectIDs;
            for (const EngineFunctionsMock::CallCall& callCall: this->engineFunctionsMock.callsOf("area.contains")) {
                objectIDs.push_back(callCall.arguments.at(1));
            }
            return objectIDs;
        }

        // The radar events made: (object ID, the engine's RadarEventType enumerator), in order.
        std::vector<std::pair<std::int32_t, std::int32_t>> radarEvents() const {
            std::vector<std::pair<std::int32_t, std::int32_t>> events;
            for (const EngineFunctionsMock::CallCall& callCall:
                 this->engineFunctionsMock.callsOf("radar.create_event")) {
                events.emplace_back(callCall.arguments.at(0), callCall.arguments.at(1));
            }
            return events;
        }
    };

    // One trigger "T" on map.init with the given variables and actions (and conditions).
    std::string oneTrigger(std::string_view variables, std::string_view actions, std::string_view conditions = "") {
        std::string text = "etg 1\n\n";
        text += variables;
        text += "\ntrigger \"T\" {\n  events {\n    map.init()\n  }\n";
        if (!conditions.empty()) {
            text += "  conditions {\n";
            text += conditions;
            text += "  }\n";
        }
        text += "  actions {\n";
        text += actions;
        text += "  }\n}\n";
        return text;
    }

    struct ArithmeticCase {
        std::int32_t left = 0;
        std::string_view operatorText;
        std::int32_t right = 0;
        std::optional<std::int32_t> result;
        std::optional<RuntimeErrorKind> runtimeErrorKind;
    };

    constexpr std::int32_t minimum = std::numeric_limits<std::int32_t>::min();
    constexpr std::int32_t maximum = std::numeric_limits<std::int32_t>::max();
}

TEST_CASE("EndTriggers VM: the arithmetic table at run time", "[end_triggers][vm]") {
    const std::vector<ArithmeticCase> cases{
        {2147483646, "+", 1, maximum, std::nullopt},
        {maximum, "+", 1, std::nullopt, RuntimeErrorKind::overflow},
        {minimum, "+", -1, std::nullopt, RuntimeErrorKind::overflow},
        {5, "+", -7, -2, std::nullopt},
        {minimum, "-", 1, std::nullopt, RuntimeErrorKind::overflow},
        {maximum, "-", -1, std::nullopt, RuntimeErrorKind::overflow},
        {0, "-", -2147483647, maximum, std::nullopt},
        {0, "-", minimum, std::nullopt, RuntimeErrorKind::overflow},
        {65536, "*", 32768, std::nullopt, RuntimeErrorKind::overflow},
        {-65536, "*", 32768, minimum, std::nullopt},
        {1000000, "*", 1000000, std::nullopt, RuntimeErrorKind::overflow},
        {-1, "*", minimum, std::nullopt, RuntimeErrorKind::overflow},
        {-46341, "*", 46341, std::nullopt, RuntimeErrorKind::overflow},
        {46340, "*", -46340, -2147395600, std::nullopt},
        {maximum, "&+", 1, minimum, std::nullopt},
        {minimum, "&-", 1, maximum, std::nullopt},
        {65536, "&*", 65536, 0, std::nullopt},
        {1000000, "&*", 1000000, -727379968, std::nullopt},
        {-1, "&*", minimum, minimum, std::nullopt},
        {7, "/", 2, 3, std::nullopt},
        {-7, "/", 2, -3, std::nullopt},
        {7, "/", -2, -3, std::nullopt},
        {-7, "/", -2, 3, std::nullopt},
        {7, "/", 0, std::nullopt, RuntimeErrorKind::divisionByZero},
        {0, "/", 0, std::nullopt, RuntimeErrorKind::divisionByZero},
        {minimum, "/", -1, std::nullopt, RuntimeErrorKind::overflow},
        {minimum, "/", 1, minimum, std::nullopt},
        {7, "%", 2, 1, std::nullopt},
        {-7, "%", 2, -1, std::nullopt},
        {7, "%", -2, 1, std::nullopt},
        {-7, "%", -2, -1, std::nullopt},
        {7, "%", 0, std::nullopt, RuntimeErrorKind::divisionByZero},
        {minimum, "%", -1, std::nullopt, RuntimeErrorKind::overflow},
        {minimum, "%", 2, 0, std::nullopt},
    };
    for (const ArithmeticCase& arithmeticCase: cases) {
        const std::string variables = "variable integer A = " + std::to_string(arithmeticCase.left) +
                                      "\nvariable integer B = " + std::to_string(arithmeticCase.right) +
                                      "\nvariable integer R = 12345\n";
        const std::string actions = "    set R = A " + std::string(arithmeticCase.operatorText) + " B\n";
        RunningSet game(oneTrigger(variables, actions));
        INFO(std::to_string(arithmeticCase.left)
             << " " << arithmeticCase.operatorText << " " << std::to_string(arithmeticCase.right));
        const std::optional<RuntimeError> error = game.run(0);
        if (arithmeticCase.runtimeErrorKind) {
            REQUIRE(error);
            CHECK(error->runtimeErrorKind == *arithmeticCase.runtimeErrorKind);
            CHECK(error->firstOperand == arithmeticCase.left);
            CHECK(error->secondOperand == arithmeticCase.right);
            CHECK(game.variable("R") == 12345);  // the store did not run
        } else {
            CHECK_FALSE(error);
            CHECK(game.variable("R") == *arithmeticCase.result);
        }
    }

    // Unary minus traps on INT32_MIN only.
    RunningSet negateMinimum(
        oneTrigger("variable integer A = -2147483648\nvariable integer R = 0\n", "    set R = -A\n"));
    const std::optional<RuntimeError> error = negateMinimum.run(0);
    REQUIRE(error);
    CHECK(error->runtimeErrorKind == RuntimeErrorKind::overflow);
    RunningSet negateMaximum(
        oneTrigger("variable integer A = 2147483647\nvariable integer R = 0\n", "    set R = -A\n"));
    CHECK_FALSE(negateMaximum.run(0));
    CHECK(negateMaximum.variable("R") == -2147483647);

    // Comparisons, not, min, max, clamp at run time.
    RunningSet comparisons(
        oneTrigger("variable integer A = 3\nvariable integer B = 5\nvariable boolean L = false\n"
                   "variable boolean G = false\nvariable boolean E = true\nvariable boolean N = false\n"
                   "variable integer M = 0\nvariable integer X = 0\nvariable integer C = 0\n"
                   "variable integer K = 0\n",
                   "    set L = A < B\n    set G = A >= B\n    set E = A == B\n    set N = not (A != B)\n"
                   "    set M = min(A, B)\n    set X = max(A, B)\n    set C = clamp(A * 10, 0, B)\n"
                   "    set K = clamp(A, B, 0)\n"));
    CHECK_FALSE(comparisons.run(0));
    CHECK(comparisons.variable("L") == 1);
    CHECK(comparisons.variable("G") == 0);
    CHECK(comparisons.variable("E") == 0);
    CHECK(comparisons.variable("N") == 0);
    CHECK(comparisons.variable("M") == 3);
    CHECK(comparisons.variable("X") == 5);
    CHECK(comparisons.variable("C") == 5);
    CHECK(comparisons.variable("K") == 0);  // min(max(3, 5), 0): a low above high gives high
}

TEST_CASE("EndTriggers VM: and/or short-circuit, the condition list stops at the first false one",
          "[end_triggers][vm]") {
    const std::string variables = "variable integer Zero = 0\nvariable boolean R = false\nvariable integer Ran = 0\n";
    RunningSet andFalse(oneTrigger(variables, "    set R = Zero == 1 and 1 / Zero == 0\n"));
    CHECK_FALSE(andFalse.run(0));
    CHECK(andFalse.variable("R") == 0);

    RunningSet orTrue(oneTrigger(variables, "    set R = Zero == 0 or 1 / Zero == 0\n"));
    CHECK_FALSE(orTrue.run(0));
    CHECK(orTrue.variable("R") == 1);

    RunningSet andTrue(oneTrigger(variables, "    set R = Zero == 0 and 1 / Zero == 0\n"));
    const std::optional<RuntimeError> andTrueError = andTrue.run(0);
    REQUIRE(andTrueError);
    CHECK(andTrueError->runtimeErrorKind == RuntimeErrorKind::divisionByZero);

    RunningSet orFalse(oneTrigger(variables, "    set R = Zero == 1 or Zero == 0\n"));
    CHECK_FALSE(orFalse.run(0));
    CHECK(orFalse.variable("R") == 1);

    // An engine call on the right is not made when the left decides.
    const std::string dies = R"(etg 1

variable integer Zero = 0
variable boolean R = true

trigger "T" {
  events {
    object.did_die()
  }
  actions {
    set R = Zero == 1 and area.contains(area("Strait"), event.object())
    set R = Zero == 0 or area.contains(area("Strait"), event.object())
  }
}
)";
    RunningSet shortCircuit(dies);
    CHECK_FALSE(shortCircuit.run(0, EventResponses{42, 43}));
    const LinkRequest strait{*builtInFunctionTable().findFunction("area"), {LinkArgument{std::string("Strait")}}};
    CHECK(shortCircuit.engineFunctionsMock.calls ==
          std::vector<EngineFunctionsMock::Call>{EngineFunctionsMock::LinkCall{strait}});

    // Conditions: the first false one ends the run, the next one (a division by zero) is not
    // evaluated and the actions do not run.
    RunningSet conditions(oneTrigger(variables, "    set Ran = 1\n", "    Zero == 1\n    1 / Zero == 0\n"));
    CHECK_FALSE(conditions.run(0));
    CHECK(conditions.variable("Ran") == 0);
    RunningSet conditionsHold(oneTrigger(variables, "    set Ran = 1\n", "    Zero == 0\n    not (Zero == 1)\n"));
    CHECK_FALSE(conditionsHold.run(0));
    CHECK(conditionsHold.variable("Ran") == 1);
}

TEST_CASE("EndTriggers VM: if and else", "[end_triggers][vm]") {
    const std::string variables = "variable integer A = 9\nvariable integer R = 0\n";
    const std::string actions =
        "    if A >= 8 {\n      set R = 1\n    } else {\n      set R = 2\n    }\n    set A = A + 1\n";
    RunningSet high(oneTrigger(variables, actions));
    CHECK_FALSE(high.run(0));
    CHECK(high.variable("R") == 1);
    CHECK(high.variable("A") == 10);
    RunningSet low(oneTrigger("variable integer A = 2\nvariable integer R = 0\n", actions));
    CHECK_FALSE(low.run(0));
    CHECK(low.variable("R") == 2);
    RunningSet withoutElse(
        oneTrigger("variable integer A = 2\nvariable integer R = 0\n", "    if A >= 8 {\n      set R = 1\n    }\n"));
    CHECK_FALSE(withoutElse.run(0));
    CHECK(withoutElse.variable("R") == 0);
}

TEST_CASE("EndTriggers VM: the instruction budget aborts a run", "[end_triggers][vm]") {
    // set A = 1 is two instructions (load, store), so a budget of 3 stops in the second line.
    RunningSet game(oneTrigger("variable integer A = 0\nvariable integer B = 0\n", "    set A = 1\n    set B = 2\n"),
                    3);
    const std::optional<RuntimeError> error = game.run(0);
    REQUIRE(error);
    CHECK(error->runtimeErrorKind == RuntimeErrorKind::instructionBudget);
    CHECK(error->firstOperand == 3);
    CHECK(game.variable("A") == 1);  // what ran before stays done
    CHECK(game.variable("B") == 0);
    CHECK(game.process.triggerStates.at(0).failure == error);
    RunningSet enough(oneTrigger("variable integer A = 0\nvariable integer B = 0\n", "    set A = 1\n    set B = 2\n"),
                      5);
    CHECK_FALSE(enough.run(0));
    CHECK(enough.variable("B") == 2);
}

TEST_CASE("EndTriggers VM: a failed trigger is marked, stays on and runs again; the others run", "[end_triggers][vm]") {
    const std::string text = R"(etg 1

variable integer Big = 2147483647
variable integer Count = 0
variable integer Other = 0

trigger "Overflows" {
  events {
    time.every(1)
  }
  actions {
    set Count = Count + 1
    set Big = Big + Count
  }
}

trigger "Counts" {
  events {
    time.every(1)
  }
  actions {
    set Other = Other + 1
  }
}
)";
    RunningSet game(text);
    const PassResult first = game.pass(30);
    REQUIRE(first.triggerFailures.size() == 1);
    CHECK(first.triggerFailures.at(0).triggerIndex == 0);
    CHECK(first.triggerFailures.at(0).runtimeError.frame == 30);
    CHECK(first.triggerFailures.at(0).runtimeError.runtimeErrorKind == RuntimeErrorKind::overflow);
    CHECK(game.variable("Count") == 1);
    CHECK(game.variable("Other") == 1);
    CHECK(game.process.triggerStates.at(0).on);
    REQUIRE(game.process.triggerStates.at(0).failure);
    CHECK(game.process.triggerStates.at(0).failure->frame == 30);

    const PassResult second = game.pass(60);
    REQUIRE(second.triggerFailures.size() == 1);
    CHECK(second.triggerFailures.at(0).runtimeError.frame == 60);
    CHECK(game.variable("Count") == 2);
    CHECK(game.variable("Other") == 2);
    CHECK(game.process.triggerStates.at(0).failure->frame == 30);  // the first error is kept
    CHECK_FALSE(game.process.triggerStates.at(1).failure);

    // Not a multiple of the period: nothing runs.
    CHECK(game.pass(61).triggerFailures.empty());
    CHECK(game.variable("Other") == 2);
}

TEST_CASE("EndTriggers VM: a pass runs map.init once, then periodic events; an engine event runs when raised",
          "[end_triggers][vm]") {
    const std::string text = R"(etg 1

variable integer Log = 0

trigger "Init" {
  events {
    map.init()
  }
  actions {
    set Log = Log * 10 + 1
  }
}

trigger "Dies" {
  events {
    object.did_die()
  }
  actions {
    if area.contains(area("Strait"), event.object()) {
      set Log = Log * 10 + 2
    }
  }
}

trigger "Every second" {
  events {
    time.every(1)
  }
  actions {
    set Log = Log * 10 + 3
    trigger.enable(trigger("Dies"), false)
  }
}

trigger "Off" initially_off {
  events {
    map.init()
  }
  actions {
    set Log = 9
  }
}

trigger "Disabled" disabled {
  events {
    map.init()
  }
  actions {
    set Log = 8
  }
}
)";
    RunningSet game(text);
    CHECK(game.pass(0).triggerFailures.empty());
    CHECK(game.variable("Log") == 1);  // init; no periodic event at frame 0
    CHECK(game.process.mapInitialized);

    // Each death runs its trigger at once, with that object as event.object().
    CHECK(game.objectDidDie(EventResponses{11, 0}).triggerFailures.empty());
    CHECK(game.variable("Log") == 12);
    CHECK(game.objectDidDie(EventResponses{12, 0}).triggerFailures.empty());
    CHECK(game.variable("Log") == 122);
    CHECK(game.containedObjects() == std::vector<std::int32_t>{11, 12});

    CHECK(game.pass(30).triggerFailures.empty());
    CHECK(game.variable("Log") == 1223);  // no second map.init; the periodic trigger turns Dies off
    CHECK_FALSE(game.process.triggerStates.at(1).on);
    CHECK(game.objectDidDie(EventResponses{13, 0}).triggerFailures.empty());
    CHECK(game.variable("Log") == 1223);  // Dies is off
    CHECK(game.containedObjects() == std::vector<std::int32_t>{11, 12});
}

TEST_CASE("EndTriggers VM: the object events and conditions in the engine's terms", "[end_triggers][vm]") {
    const std::string text = R"(etg 1

variable integer Structures = 0
variable integer Exploded = 0
variable integer Scored = 0
variable integer WillDestroy = 0
variable integer DidDestroy = 0
variable integer DestroyedSeen = 0
variable integer Any = 0

trigger "Structures" {
  events {
    object.did_die()
  }
  conditions {
    object.is_kind_of(event.object(), kind_of("STRUCTURE"))
  }
  actions {
    set Structures = Structures + 1
  }
}

trigger "Exploded" {
  events {
    object.did_die()
  }
  conditions {
    event.death_type() == death_type("EXPLODED")
  }
  actions {
    set Exploded = Exploded + 1
  }
}

trigger "Scored" {
  events {
    object.did_die()
  }
  conditions {
    event.kill_scored()
  }
  actions {
    set Scored = Scored + 1
  }
}

trigger "Will destroy" {
  events {
    object.will_destroy()
  }
  actions {
    set WillDestroy = WillDestroy * 10 + 1
    if object.is_kind_of(event.object(), kind_of("STRUCTURE")) {
      set WillDestroy = WillDestroy + 1
    }
  }
}

trigger "Did destroy" {
  events {
    object.did_destroy()
  }
  actions {
    set DidDestroy = DidDestroy * 10 + 1
    if object.test_status(event.object(), object_status("DESTROYED")) {
      set DestroyedSeen = DestroyedSeen + 1
    }
  }
}

trigger "Any of the three" {
  events {
    object.did_die()
    object.will_destroy()
    object.did_destroy()
  }
  actions {
    set Any = Any + 1
  }
}
)";
    RunningSet game(text);
    constexpr std::int32_t structure = 7;  // KindOfType KINDOF_STRUCTURE
    constexpr std::int32_t destroyed = 1;  // ObjectStatusTypes OBJECT_STATUS_DESTROYED
    constexpr std::int32_t exploded = 4;  // DeathType DEATH_EXPLODED
    // The names link to the engine's enumerators.
    CHECK(std::find(kindOfNames.begin(), kindOfNames.end(), "STRUCTURE") - kindOfNames.begin() == structure);
    CHECK(std::find(objectStatusNames.begin(), objectStatusNames.end(), "DESTROYED") - objectStatusNames.begin() ==
          destroyed);
    CHECK(std::find(deathTypeNames.begin(), deathTypeNames.end(), "EXPLODED") - deathTypeNames.begin() == exploded);
    game.engineFunctionsMock.kindsOf = {{11, structure}};
    CHECK(game.pass(0).triggerFailures.empty());

    // object 11, a structure, explodes and the kill is scored; object 12 (debris) dies a normal
    // death without a killer.
    CHECK(game.objectDidDie(EventResponses{11, 30, exploded, 1}).triggerFailures.empty());
    CHECK(game.objectDidDie(EventResponses{12, 0, 0, 0}).triggerFailures.empty());
    CHECK(game.variable("Structures") == 1);
    CHECK(game.variable("Exploded") == 1);
    CHECK(game.variable("Scored") == 1);
    CHECK(game.variable("WillDestroy") == 0);
    CHECK(game.variable("DidDestroy") == 0);
    CHECK(game.variable("Any") == 2);

    // Each destroy event runs only its own triggers, with its object; DESTROYED is set by then.
    CHECK(game.raise("object.will_destroy", EventResponses{12, 0, 0, 0}).triggerFailures.empty());
    CHECK(game.variable("WillDestroy") == 1);  // 12 is no structure
    CHECK(game.variable("DidDestroy") == 0);
    game.engineFunctionsMock.statuses = {{12, destroyed}};
    CHECK(game.raise("object.did_destroy", EventResponses{12, 0, 0, 0}).triggerFailures.empty());
    CHECK(game.raise("object.will_destroy", EventResponses{11, 0, 0, 0}).triggerFailures.empty());
    CHECK(game.raise("object.did_destroy", EventResponses{11, 0, 0, 0}).triggerFailures.empty());
    CHECK(game.variable("WillDestroy") == 12);  // then 11, a structure
    CHECK(game.variable("DidDestroy") == 11);
    CHECK(game.variable("DestroyedSeen") == 1);  // only 12 was DESTROYED in the mock
    CHECK(game.variable("Structures") == 1);
    CHECK(game.variable("Any") == 6);

    // The calls the engine got: the enumerators as typed values, not names.
    const std::vector<std::string> calls = game.callNames();
    CHECK(std::count(calls.begin(), calls.end(), "link kind_of") == 1);
    CHECK(std::count(calls.begin(), calls.end(), "object.is_kind_of") == 4);
    CHECK(std::count(calls.begin(), calls.end(), "object.test_status") == 2);
    CHECK(std::count(calls.begin(), calls.end(), "event.death_type") == 0);
}

TEST_CASE("EndTriggers VM: an event raised inside an action runs its triggers inside that action",
          "[end_triggers][vm]") {
    const std::string text = R"(etg 1

variable integer Log = 0
variable boolean Seen = false

trigger "Kills" {
  events {
    map.init()
  }
  actions {
    set Log = Log * 10 + 1
    message.all("kill")
    set Log = Log * 10 + 3
  }
}

trigger "Dies" {
  events {
    object.did_die()
  }
  actions {
    set Log = Log * 10 + 2
    set Seen = area.contains(area("Strait"), event.object())
  }
}
)";
    RunningSet game(text);
    std::vector<std::uint32_t> depths;
    std::vector<TriggerFailure> nestedFailures;
    game.engineFunctionsMock.onMessage = [&game, &depths, &nestedFailures] {
        depths.push_back(game.virtualMachine.nestedRuns());
        const PassResult passResult = game.objectDidDie(EventResponses{21, 4});
        nestedFailures.insert(nestedFailures.end(),
                              passResult.triggerFailures.begin(),
                              passResult.triggerFailures.end());
    };
    CHECK(game.pass(0).triggerFailures.empty());
    CHECK(game.variable("Log") == 123);  // Dies ran inside message.all, before the rest of Kills
    CHECK(game.containedObjects() == std::vector<std::int32_t>{21});  // its own event.object()
    CHECK(depths == std::vector<std::uint32_t>{1});
    CHECK(nestedFailures.empty());
    CHECK(game.virtualMachine.nestedRuns() == 0);
}

TEST_CASE("EndTriggers VM: an event raised too deep runs nothing and fails the innermost run", "[end_triggers][vm]") {
    const std::string text = R"(etg 1

variable integer Depth = 0
variable integer After = 0

trigger "Chain" {
  events {
    object.did_die()
  }
  actions {
    set Depth = Depth + 1
    message.all("again")
    set After = After + 1
  }
}
)";
    RunningSet game(text);
    const FunctionId objectDidDieId = *builtInFunctionTable().findFunction("object.did_die");
    std::vector<TriggerFailure> nestedFailures;
    game.engineFunctionsMock.onMessage = [&game, &nestedFailures] {
        const PassResult passResult = game.objectDidDie(EventResponses{31, 0});
        nestedFailures.insert(nestedFailures.end(),
                              passResult.triggerFailures.begin(),
                              passResult.triggerFailures.end());
    };
    // Each run raises the event again. The event raised by the eighth run is refused and that run
    // fails at its message.all; the seven runs around it go on and do their last line.
    CHECK(game.objectDidDie(EventResponses{31, 0}).triggerFailures.empty());
    CHECK(game.variable("Depth") == static_cast<std::int32_t>(maximumNestedRuns));
    CHECK(game.variable("After") == static_cast<std::int32_t>(maximumNestedRuns) - 1);
    REQUIRE(nestedFailures.size() == 1);
    const TriggerFailure triggerFailure = nestedFailures.at(0);
    CHECK(triggerFailure.triggerIndex == 0);
    CHECK(triggerFailure.runtimeError.runtimeErrorKind == RuntimeErrorKind::eventDepth);
    CHECK(triggerFailure.runtimeError.frame == 5);
    CHECK(triggerFailure.runtimeError.firstOperand == static_cast<std::int32_t>(maximumNestedRuns));
    CHECK(triggerFailure.runtimeError.secondOperand == objectDidDieId);
    CHECK(game.process.triggerStates.at(0).failure == triggerFailure.runtimeError);
    CHECK(game.process.triggerStates.at(0).on);
    CHECK(game.virtualMachine.nestedRuns() == 0);
    CHECK(RuntimeErrorPrinter().describe(game.program, triggerFailure.runtimeError) ==
          "Trigger \"Chain\" failed: engine events nested too deep in actions/1 (message.all(\"again\"): "
          "object.did_die raised inside 8 nested runs)");
    CHECK(runtimeErrorKindName(RuntimeErrorKind::eventDepth) == "event_depth");

    // The same again: the same depth, the first error kept.
    CHECK(game.objectDidDie(EventResponses{31, 0}).triggerFailures.empty());
    CHECK(game.variable("Depth") == 2 * static_cast<std::int32_t>(maximumNestedRuns));
    CHECK(nestedFailures.size() == 2);
    CHECK(game.process.triggerStates.at(0).failure == triggerFailure.runtimeError);
}

TEST_CASE("EndTriggers VM: a failed run of an engine event is marked and reported by its raise", "[end_triggers][vm]") {
    const std::string text = R"(etg 1

variable integer Big = 2147483647
variable integer Seen = 0

trigger "Overflows" {
  events {
    object.did_die()
  }
  actions {
    set Seen = Seen + 1
    set Big = Big + 1
  }
}

trigger "Counts" {
  events {
    object.did_die()
  }
  actions {
    set Seen = Seen + 10
  }
}
)";
    RunningSet game(text);
    const PassResult first = game.objectDidDie(EventResponses{41, 0});
    REQUIRE(first.triggerFailures.size() == 1);
    CHECK(first.triggerFailures.at(0).triggerIndex == 0);
    CHECK(first.triggerFailures.at(0).runtimeError.runtimeErrorKind == RuntimeErrorKind::overflow);
    CHECK(first.triggerFailures.at(0).runtimeError.frame == 5);
    CHECK(game.variable("Seen") == 11);  // the failed run's first line stays done; the next trigger runs
    CHECK(game.process.triggerStates.at(0).on);
    CHECK(game.process.triggerStates.at(0).failure == first.triggerFailures.at(0).runtimeError);
    CHECK(game.objectDidDie(EventResponses{42, 0}).triggerFailures.size() == 1);
    CHECK(game.variable("Seen") == 22);

    // The instruction budget counts per run of an event too.
    RunningSet tight(text, 3);
    const PassResult budget = tight.objectDidDie(EventResponses{43, 0});
    REQUIRE(budget.triggerFailures.size() == 2);
    CHECK(budget.triggerFailures.at(0).runtimeError.runtimeErrorKind == RuntimeErrorKind::instructionBudget);
    CHECK(budget.triggerFailures.at(1).runtimeError.runtimeErrorKind == RuntimeErrorKind::instructionBudget);
}

TEST_CASE("EndTriggers VM: predefined variables, links and argument ranges through the engine", "[end_triggers][vm]") {
    const std::string text = R"(etg 1

variable integer Level = 3
variable integer Read = 0

initial DepositAmount[object_type("GLABlackMarket")] = 50

trigger "Oil income" {
  events {
    map.init()
  }
  actions {
    set DepositAmount[object_type("TechOilDerrick")] = 100 + 20 * Level
    set Read = DepositAmount[object_type("TechOilDerrick")] + DepositAmount[object_type("GLABlackMarket")]
    message.all("Oil is expensive")
    message.all(label("MAP:HormuzCrisis"))
  }
}

trigger "Too much" {
  events {
    map.init()
  }
  actions {
    set DepositAmount[object_type("TechOilDerrick")] = Level * 100000
  }
}

trigger "No such type" {
  events {
    map.init()
  }
  actions {
    set DepositAmount[object_type("Bunker")] = 5
  }
}

trigger "Income argument" {
  events {
    map.init()
  }
  actions {
    oil.set_income(object_type(""), Level - 4)
  }
}
)";
    RunningSet game(text);
    CHECK(game.engineFunctionsMock.depositAmounts.at(9) == 50);  // the initial value, applied at the start
    CHECK_FALSE(game.run(0));
    CHECK(game.engineFunctionsMock.depositAmounts.at(7) == 160);
    CHECK(game.variable("Read") == 210);
    CHECK(game.messages() == std::vector<std::string>{"Oil is expensive", "MAP:HormuzCrisis"});
    CHECK(game.program.textConstants.at(1).textKind == TextKind::label);

    const std::optional<RuntimeError> tooMuch = game.run(1);
    REQUIRE(tooMuch);
    CHECK(tooMuch->runtimeErrorKind == RuntimeErrorKind::outOfRange);
    CHECK(tooMuch->firstOperand == 300000);
    CHECK(game.engineFunctionsMock.depositAmounts.at(7) == 160);

    const std::optional<RuntimeError> noSuchType = game.run(2);
    REQUIRE(noSuchType);
    CHECK(noSuchType->runtimeErrorKind == RuntimeErrorKind::noSuchEntry);

    const std::optional<RuntimeError> argument = game.run(3);
    REQUIRE(argument);
    CHECK(argument->runtimeErrorKind == RuntimeErrorKind::outOfRange);
    CHECK(argument->firstOperand == -1);
    CHECK(argument->secondOperand == 1);
    CHECK(game.engineFunctionsMock.depositAmounts.at(9) == 50);  // the action was not called

    // Each distinct constant call is linked once, in the order of first use.
    std::vector<std::string> links;
    for (const LinkRequest& linkRequest: game.program.linkRequests) {
        links.push_back(std::get<std::string>(linkRequest.linkArguments.at(0).value));
    }
    CHECK(links == std::vector<std::string>{"GLABlackMarket", "TechOilDerrick", "Bunker", ""});
}

namespace {
    // The engine's enumerator of a KindOf name, as the game links kind_of("...").
    std::int32_t kindOfIndex(std::string_view name) {
        return static_cast<std::int32_t>(std::find(kindOfNames.begin(), kindOfNames.end(), name) - kindOfNames.begin());
    }

    // What the Hormuz set (scripts/qa/maps/hormuz/hormuz.etg) does in a pass, worked out by hand from
    // END-TRIGGERS-DESIGN.md 13 and 13.3: in file order, "Calm" (every 10 s) before "Oil price" and
    // "Crisis" (every 5 s). The level rises at the death that takes the points to the next hundred and
    // falls only when the points are a whole level below its threshold (to 0 at 0 points).
    struct HormuzModel {
        std::int32_t tensionPoints = 0;
        std::int32_t tensionLevel = 0;
        std::int32_t depositAmount = 100;  // the set's initial DepositAmount
        bool crisisOn = true;
        int crisisMessages = 0;

        void pass(std::uint32_t frame) {
            if (frame % 300 == 0) {
                this->tensionPoints = std::max(0, this->tensionPoints - 5);
                if (this->tensionPoints == 0) {
                    this->tensionLevel = 0;
                } else {
                    this->tensionLevel = std::min(this->tensionLevel, this->tensionPoints / 100 + 1);
                }
            }
            if (frame % 150 == 0) {
                this->depositAmount = 100 + 20 * this->tensionLevel;
                if (this->tensionLevel < 8) {
                    this->crisisOn = true;
                }
                if (this->crisisOn && this->tensionLevel >= 8) {
                    ++this->crisisMessages;
                    this->crisisOn = false;
                }
            }
        }

        // A unit (10) or a structure (50) died in one of the areas; true when that raised the level (the
        // set makes a radar event there).
        bool died(std::int32_t points) {
            this->tensionPoints = std::min(1000, this->tensionPoints + points);
            if (this->tensionPoints / 100 > this->tensionLevel) {
                this->tensionLevel = this->tensionPoints / 100;
                return true;
            }
            return false;
        }
    };
}

TEST_CASE("EndTriggers VM: the Hormuz set through the engine: tension, radar events, oil price, income display, "
          "crisis",
          "[end_triggers][vm]") {
    const std::string text = hormuzTension();
    RunningSet game(text);
    EngineFunctionsMock& engineFunctionsMock = game.engineFunctionsMock;
    const std::int32_t center = engineFunctionsMock.areas.at("Center");
    const std::int32_t oilNorthWest = engineFunctionsMock.areas.at("Oil NW");
    const std::int32_t oilSouthEast = engineFunctionsMock.areas.at("Oil SE");
    const std::int32_t suppliesSouthWest = engineFunctionsMock.areas.at("Supplies SW");
    const std::int32_t suppliesNorthEast = engineFunctionsMock.areas.at("Supplies NE");
    const std::int32_t infantry = kindOfIndex("INFANTRY");
    const std::int32_t vehicle = kindOfIndex("VEHICLE");
    const std::int32_t structure = kindOfIndex("STRUCTURE");
    const std::int32_t score = kindOfIndex("SCORE");
    const std::int32_t scoreDestroy = kindOfIndex("SCORE_DESTROY");
    const std::int32_t rebuildHole = kindOfIndex("REBUILD_HOLE");
    REQUIRE(static_cast<std::size_t>(rebuildHole) < kindOfNames.size());
    // RADAR_EVENT_INFORMATION, as the game links radar_event_type("INFORMATION").
    const std::int32_t information =
        static_cast<std::int32_t>(std::find(radarEventTypeNames.begin(), radarEventTypeNames.end(), "INFORMATION") -
                                  radarEventTypeNames.begin()) +
        1;
    CHECK(information == 4);
    // The players: 101 and 102 play a side, 1 is the civilians (PlyrCivilian), 0 the neutral player.
    const std::int32_t firstPlayer = 101;
    const std::int32_t secondPlayer = 102;
    const std::int32_t civilians = 1;
    const std::int32_t neutral = 0;
    engineFunctionsMock.playableSides = {firstPlayer, secondPlayer};

    // The start value: $100 from the load (initial), not the INI's 200 until the first price at 5 s.
    CHECK(engineFunctionsMock.depositAmounts.at(7) == 100);
    // map.init: the income of TechOilDerrick (link 7) on screen with the map's label.
    CHECK(game.pass(0).triggerFailures.empty());
    CHECK(engineFunctionsMock.incomeDisplays == std::map<std::int32_t, std::string>{{7, "MAP:HormuzOilIncome"}});
    CHECK(engineFunctionsMock.depositAmounts.at(7) == 100);

    // Who dies where, and what it adds: a unit (INFANTRY or VEHICLE with SCORE or SCORE_DESTROY) 10, a
    // structure of a playable side 50 in any of the five areas; debris (no KindOf of these), a body a dying
    // soldier leaves (INFANTRY without SCORE), a GLA hole (REBUILD_HOLE), a civilian or neutral structure,
    // or anything outside the areas nothing. The death that raises the level makes a radar event there.
    struct Death {
        std::int32_t objectID = 0;
        std::vector<std::int32_t> kindsOf;
        std::int32_t area = 0;
        std::int32_t player = -1;
        std::int32_t added = 0;
    };

    const std::vector<Death> deaths{
        {11, {infantry, score}, center, firstPlayer, 10},
        {12, {vehicle, score}, center, secondPlayer, 10},
        {13, {}, center, neutral, 0},  // debris of a barracks
        {14, {structure, score}, center, firstPlayer, 50},
        {15, {structure}, oilNorthWest, secondPlayer, 50},  // 120: level 1 (a GLA building: SCORE_CREATE only)
        {16, {infantry, score}, oilSouthEast, firstPlayer, 10},
        {17, {vehicle, scoreDestroy}, suppliesSouthWest, firstPlayer, 10},
        {18, {infantry, score}, suppliesNorthEast, secondPlayer, 10},
        {19, {vehicle, score}, 0, firstPlayer, 0},
        {20, {structure, score}, 0, firstPlayer, 0},
        {21, {infantry}, center, firstPlayer, 0},  // a FlamingInfantry
        {22, {structure, rebuildHole, scoreDestroy}, oilNorthWest, secondPlayer, 0},  // the hole of 15
        {23, {structure}, center, civilians, 0},  // a civilian building
        {24, {structure}, oilSouthEast, neutral, 0},  // a tech building of nobody
        {25, {vehicle}, center, civilians, 0},  // a civilian car
        {26, {structure, score}, oilSouthEast, secondPlayer, 50},  // 200: level 2
    };
    std::int32_t expectedPoints = 0;
    std::vector<std::pair<std::int32_t, std::int32_t>> expectedRadarEvents;
    for (const Death& death: deaths) {
        for (const std::int32_t kindOf: death.kindsOf) {
            engineFunctionsMock.kindsOf.insert({death.objectID, kindOf});
        }
        if (death.area != 0) {
            engineFunctionsMock.objectAreas[death.objectID] = death.area;
        }
        if (death.player >= 0) {
            engineFunctionsMock.controllingPlayers[death.objectID] = death.player;
        }
        CHECK(game.objectDidDie(EventResponses{death.objectID, 0}).triggerFailures.empty());
        if ((expectedPoints + death.added) / 100 > expectedPoints / 100) {
            expectedRadarEvents.emplace_back(death.objectID, information);
        }
        expectedPoints += death.added;
        INFO("object " << death.objectID);
        CHECK(game.variable("TensionPoints") == expectedPoints);
        CHECK(game.variable("TensionLevel") == expectedPoints / 100);  // at once, not at the next price
        CHECK(game.radarEvents() == expectedRadarEvents);
    }
    CHECK(expectedPoints == 200);
    CHECK(expectedRadarEvents ==
          std::vector<std::pair<std::int32_t, std::int32_t>>{{15, information}, {26, information}});

    // Then every 5 s for 100 minutes: the decay, the level, the price formula and the crisis message,
    // frame by frame as the model has them. At 40 s twenty structures die in Oil NW (the value stops at
    // 1000, and the structures that take it no higher make no radar event); the tension falls by itself,
    // at 800 s (620 points, level 7) four structures in the middle bring it up to level 8 again: the
    // message comes once each time the level reaches 8. At 1845 s, at level 3 with 295 points, a unit
    // death in the middle takes the points to 305: still level 3, no radar event (the level did not rise;
    // without the hysteresis that death would have taken the level from 2 to 3).
    HormuzModel model;
    model.tensionPoints = expectedPoints;
    model.tensionLevel = expectedPoints / 100;
    std::int32_t nextObjectID = 100;
    std::vector<std::int32_t> levels;
    for (std::uint32_t frame = 150; frame <= 180000; frame += 150) {
        if (frame == 1200 || frame == 24000 || frame == 55350) {
            const int count = frame == 1200 ? 20 : frame == 24000 ? 4 : 1;
            for (int index = 0; index < count; ++index) {
                const std::int32_t objectID = nextObjectID++;
                if (frame == 55350) {
                    engineFunctionsMock.kindsOf.insert({objectID, infantry});
                    engineFunctionsMock.kindsOf.insert({objectID, score});
                } else {
                    engineFunctionsMock.kindsOf.insert({objectID, structure});
                    engineFunctionsMock.kindsOf.insert({objectID, score});
                }
                engineFunctionsMock.controllingPlayers[objectID] = firstPlayer;
                engineFunctionsMock.objectAreas[objectID] = frame == 1200 ? oilNorthWest : center;
                CHECK(game.objectDidDie(EventResponses{objectID, 0}).triggerFailures.empty());
                if (model.died(frame == 55350 ? 10 : 50)) {
                    expectedRadarEvents.emplace_back(objectID, information);
                }
            }
            CHECK(game.variable("TensionPoints") == model.tensionPoints);
            CHECK(game.variable("TensionLevel") == model.tensionLevel);
            CHECK(game.radarEvents() == expectedRadarEvents);
        }
        INFO("frame " << frame);
        REQUIRE(game.pass(frame).triggerFailures.empty());
        model.pass(frame);
        REQUIRE(game.variable("TensionPoints") == model.tensionPoints);
        REQUIRE(game.variable("TensionLevel") == model.tensionLevel);
        REQUIRE(engineFunctionsMock.depositAmounts.at(7) == model.depositAmount);
        REQUIRE(static_cast<int>(game.messages().size()) == model.crisisMessages);
        if (levels.empty() || levels.back() != model.tensionLevel) {
            levels.push_back(model.tensionLevel);
        }
    }
    CHECK(model.crisisMessages == 2);
    CHECK(game.messages() == std::vector<std::string>{"MAP:HormuzCrisis", "MAP:HormuzCrisis"});
    CHECK(model.tensionPoints == 0);  // never below 0
    CHECK(model.tensionLevel == 0);
    CHECK(engineFunctionsMock.depositAmounts.at(7) == 100);
    CHECK(engineFunctionsMock.depositAmounts.at(9) == 20);  // only TechOilDerrick has the price
    CHECK(engineFunctionsMock.incomeDisplays.size() == 1);
    // The 20 in Oil NW take the tension from 185 (level 2) to 1000 (eight levels, the last eleven no
    // higher), the 4 in the middle from 620 (level 7) to 820 (one level); the unit at 1845 s none.
    CHECK(game.radarEvents().size() == 2 + 8 + 1);
    // The level never flickers: after a rise it steps down one level at a time, each a whole level below
    // its threshold (10 at 1000, 9 below 900, ...).
    CHECK(levels == std::vector<std::int32_t>{2, 10, 9, 8, 7, 8, 7, 6, 5, 4, 3, 2, 1, 0});
}

TEST_CASE("EndTriggers VM: radar.create_event takes its object and the engine's RadarEventType", "[end_triggers][vm]") {
    RunningSet game(R"(etg 1

trigger "T" {
  events {
    object.did_die()
  }
  actions {
    radar.create_event(event.object(), radar_event_type("UNDER_ATTACK"))
    radar.create_event(event.object(), radar_event_type("FAKE"))
  }
}
)");
    CHECK(game.objectDidDie(EventResponses{42, 0}).triggerFailures.empty());
    CHECK(game.radarEvents() == std::vector<std::pair<std::int32_t, std::int32_t>>{{42, 3}, {42, 10}});
    const std::vector<std::string> calls = game.callNames();
    CHECK(std::count(calls.begin(), calls.end(), "link radar_event_type") == 2);
    CHECK(std::count(calls.begin(), calls.end(), "radar.create_event") == 2);
}

TEST_CASE("EndTriggers VM: the object's controlling player and whether it is a playable side", "[end_triggers][vm]") {
    RunningSet game(R"(etg 1

variable integer PlayableDeaths = 0
variable integer FirstSlotDeaths = 0

trigger "T" {
  events {
    object.did_die()
  }
  conditions {
    player.is_playable_side(object.controlling_player(event.object()))
  }
  actions {
    set PlayableDeaths = PlayableDeaths + 1
    if object.controlling_player(event.object()) == player(1) {
      set FirstSlotDeaths = FirstSlotDeaths + 1
    }
  }
}
)");
    EngineFunctionsMock& engineFunctionsMock = game.engineFunctionsMock;
    // player(1) links to 101 in the mock; 102 is another slot's player; 1 the civilians (not a side).
    engineFunctionsMock.controllingPlayers = {{41, 101}, {42, 102}, {43, 1}};
    engineFunctionsMock.playableSides = {101, 102};
    for (const std::int32_t objectID: {41, 42, 43, 44}) {  // 44: no object, no player (-1)
        CHECK(game.objectDidDie(EventResponses{objectID, 0}).triggerFailures.empty());
    }
    CHECK(game.variable("PlayableDeaths") == 2);
    CHECK(game.variable("FirstSlotDeaths") == 1);
    const std::vector<std::string> calls = game.callNames();
    CHECK(std::count(calls.begin(), calls.end(), "object.controlling_player") == 4 + 2);
    CHECK(std::count(calls.begin(), calls.end(), "player.is_playable_side") == 4);
}

TEST_CASE("EndTriggers VM: the Hormuz set's first shot: the first hit between two sides in an area raises the price",
          "[end_triggers][vm]") {
    RunningSet game(hormuzTension());
    EngineFunctionsMock& engineFunctionsMock = game.engineFunctionsMock;
    // Objects 51 (player 101) and 52 (player 102) in Center, 53 (player 101) outside every area, 54 the civilians'.
    const std::int32_t center = engineFunctionsMock.areas.at("Center");
    engineFunctionsMock.playableSides = {101, 102};
    engineFunctionsMock.controllingPlayers = {{51, 101}, {52, 102}, {53, 101}, {54, 1}};
    engineFunctionsMock.objectAreas = {{51, center}, {52, center}, {54, center}};
    CHECK(game.pass(0).triggerFailures.empty());
    const auto hit = [&](std::int32_t objectID, std::int32_t attacker, std::int32_t attackingPlayer) {
        EventResponses eventResponses;
        eventResponses.object = objectID;
        eventResponses.attacker = attacker;
        eventResponses.attackingPlayer = attackingPlayer;
        CHECK(game.raise("object.did_take_damage", eventResponses).triggerFailures.empty());
    };
    // Nothing counts: outside the areas, self-damage, a civilian hit or hitting, no source.
    hit(53, 52, 102);
    hit(51, 0, 101);
    hit(54, 52, 102);
    hit(51, 0, 1);
    hit(51, 0, -1);
    CHECK(game.variable("TensionPoints") == 0);
    CHECK(game.variable("TensionLevel") == 0);
    CHECK(game.radarEvents().empty());
    CHECK(engineFunctionsMock.depositAmounts.at(7) == 100);
    // The first hit between the two sides in Center: level 1 and $120 at once, with the level's radar event.
    hit(51, 52, 102);
    CHECK(game.variable("TensionPoints") == 100);
    CHECK(game.variable("TensionLevel") == 1);
    CHECK(engineFunctionsMock.depositAmounts.at(7) == 120);
    CHECK(game.radarEvents().size() == 1);
    // The tension is up: a later hit (its attacker already gone, only its player known) changes nothing.
    hit(52, 0, 101);
    CHECK(game.variable("TensionPoints") == 100);
    CHECK(game.radarEvents().size() == 1);
}

TEST_CASE("EndTriggers VM: min, max, clamp; players linked or called; the income display shown and hidden",
          "[end_triggers][vm]") {
    RunningSet game(oneTrigger("variable integer A = -2\nvariable integer B = 7\nvariable integer Smaller = 0\n"
                               "variable integer Larger = 0\nvariable integer High = 0\nvariable integer Low = 0\n"
                               "variable integer Linked = 0\nvariable integer Called = 0\n",
                               "    set Smaller = min(A, B)\n    set Larger = max(A, B)\n"
                               "    set High = clamp(B, 0, 3)\n    set Low = clamp(A, 0, 3)\n"
                               "    if start_player(2) == player(2) {\n      set Linked = 1\n    }\n"
                               "    if player(A + 4) == start_player(2) {\n      set Called = 1\n    }\n"
                               "    oil.show_income(object_type(\"GLABlackMarket\"), \"Market\")\n"
                               "    oil.show_income(object_type(\"\"), label(\"MAP:Oil\"))\n"
                               "    oil.hide_income(object_type(\"GLABlackMarket\"))\n"));
    CHECK_FALSE(game.run(0));
    CHECK(game.variable("Smaller") == -2);
    CHECK(game.variable("Larger") == 7);
    CHECK(game.variable("High") == 3);
    CHECK(game.variable("Low") == 0);
    CHECK(game.variable("Linked") == 1);  // both linked at the load: 102 and 102
    CHECK(game.variable("Called") == 1);  // player(A + 4) called at run time: 102
    const std::vector<std::string> calls = game.callNames();
    CHECK(std::count(calls.begin(), calls.end(), "link start_player") == 1);
    CHECK(std::count(calls.begin(), calls.end(), "link player") == 1);
    CHECK(std::count(calls.begin(), calls.end(), "player") == 1);
    CHECK(std::count(calls.begin(), calls.end(), "start_player") == 0);
    CHECK(std::count(calls.begin(), calls.end(), "min") == 0);  // the library computes them
    CHECK(game.engineFunctionsMock.incomeDisplays == std::map<std::int32_t, std::string>{{0, "MAP:Oil"}});

    // A slot outside 1..8 at run time is a runtime error, like any argument outside its range.
    RunningSet outside(oneTrigger("variable integer A = 9\nvariable integer Seen = 0\n",
                                  "    if player(A) == player(1) {\n      set Seen = 1\n    }\n"));
    const std::optional<RuntimeError> runtimeError = outside.run(0);
    REQUIRE(runtimeError);
    CHECK(runtimeError->runtimeErrorKind == RuntimeErrorKind::outOfRange);
    CHECK(runtimeError->firstOperand == 9);
    CHECK(outside.variable("Seen") == 0);
}

TEST_CASE("EndTriggers VM: the error report and its machine-readable line", "[end_triggers][vm]") {
    RunningSet game(
        oneTrigger("variable integer Tension = 3000\nvariable integer R = 0\n", "    set R = Tension * 1000000\n"));
    const std::optional<RuntimeError> error = game.run(0);
    REQUIRE(error);
    const RuntimeErrorPrinter runtimeErrorPrinter;
    CHECK(runtimeErrorPrinter.describe(game.program, *error) ==
          "Trigger \"T\" failed: integer overflow in actions/0 (Tension * 1000000: 3000 * 1000000)");
    CHECK(runtimeErrorPrinter.logLine(game.program, *error) ==
          "TRIGGER_ERROR frame=5 trigger=\"T\" path=actions/0 line=11 column=13 length=17 kind=overflow "
          "message=\"Trigger \\\"T\\\" failed: integer overflow in actions/0 (Tension * 1000000: 3000 * 1000000)\"");
    // What the editor reads back from it (play.log of a test play).
    const end_editor::TriggerErrorLineParser triggerErrorLineParser;
    const auto triggerErrorLineResult = triggerErrorLineParser.parse(runtimeErrorPrinter.logLine(game.program, *error));
    REQUIRE(std::holds_alternative<end_editor::PlayTriggerError>(triggerErrorLineResult));
    const auto& playTriggerError = std::get<end_editor::PlayTriggerError>(triggerErrorLineResult);
    CHECK(playTriggerError.frame == error->frame);
    CHECK(playTriggerError.triggerName == "T");
    CHECK(playTriggerError.linePath == "actions/0");
    CHECK(playTriggerError.line == 11);
    CHECK(playTriggerError.column == 13);
    CHECK(playTriggerError.length == 17);
    CHECK(playTriggerError.runtimeErrorKind == RuntimeErrorKind::overflow);
    CHECK(playTriggerError.message == runtimeErrorPrinter.describe(game.program, *error));
}

TEST_CASE("EndTriggers VM: the trigger rows of a map file", "[end_triggers][vm]") {
    end_map::MapContent mapContent;
    const TriggerRowsReader triggerRowsReader;
    CHECK_FALSE(triggerRowsReader.hasTriggerRows(mapContent));
    mapContent.triggerVariables.push_back(end_map::TriggerVariableRow{0, "Level", "integer", "2"});
    mapContent.triggers.push_back(end_map::TriggerRow{
        0,
        "Every",
        "",
        true,
        true,
        "trigger \"Every\" {\n  events {\n    time.every(2)\n  }\n  actions {\n    set Level = Level + 1\n  }\n}\n"});
    CHECK(triggerRowsReader.hasTriggerRows(mapContent));
    auto read = triggerRowsReader.read(mapContent);
    REQUIRE(std::holds_alternative<TriggerMap>(read));
    const TriggerMap& triggerMap = std::get<TriggerMap>(read);
    CHECK(Checker().check(triggerMap).empty());
    const Program program = Compiler().compile(triggerMap);
    CHECK(std::get<PeriodicEvent>(program.programTriggers.at(0).triggerEvents.at(0).event).periodFrames == 60);

    mapContent.triggers.at(0).text = "trigger \"Every\" {\n  events {\n    time.every(2\n  }\n}\n";
    auto broken = triggerRowsReader.read(mapContent);
    REQUIRE(std::holds_alternative<std::string>(broken));
    CHECK(std::get<std::string>(broken).starts_with("trigger \"Every\" (triggers row 0): 3:"));

    mapContent.triggers.at(0).text = "trigger \"Other\" {\n  events {\n  }\n  actions {\n  }\n}\n";
    auto mismatched = triggerRowsReader.read(mapContent);
    REQUIRE(std::holds_alternative<std::string>(mismatched));
    CHECK(std::get<std::string>(mismatched) ==
          "trigger \"Every\" (triggers row 0): its name, category or flags are not those of its text");

    mapContent.triggers.clear();
    mapContent.triggerVariables.at(0).type = "float";
    auto badType = triggerRowsReader.read(mapContent);
    REQUIRE(std::holds_alternative<std::string>(badType));
    CHECK(std::get<std::string>(badType) == "variable \"Level\" (trigger_variables row 0): no type \"float\"");
}

TEST_CASE("EndTriggers VM: the bytecode is deterministic and its hash is the same on every platform",
          "[end_triggers][vm]") {
    const ProgramWriter programWriter;
    const Program designProgram = compiled(designExample);
    CHECK(programWriter.hash(designProgram) == programWriter.hash(compiled(designExample)));
    CHECK(designProgram == compiled(designExample));

    // Fixed values: a change of the compiler, the instruction set or the byte layout changes them
    // (and must bump virtualMachineVersion); a platform that computes another value would desync. The
    // program also holds its source texts, so a change of the fixture's text changes it too (02/12/2026:
    // event.unit() and unit.is_structure became event.object() and object.is_structure; 08/12/2026:
    // virtualMachineVersion 4, object.did_take_damage; 27/12/2026: virtualMachineVersion 5, object variables).
    CHECK(programWriter.hash(designProgram) == "389eb18982bfe441a2b26b51fd03608c3a27c7305e9e38f0bf60367dc3ace956");
    const std::string arithmetic =
        oneTrigger("variable integer A = -2147483648\nvariable integer B = 7\n"
                   "variable integer R = 0\nvariable boolean S = false\n",
                   "    set R = (A &+ B) &* 3 - B / 2 % 5\n    set S = R < B or not (A == B) and true\n"
                   "    if S {\n      set R = -R\n    } else {\n      set R = clamp(R, 0, 9)\n    }\n",
                   "    A != B\n");
    CHECK(programWriter.hash(compiled(arithmetic)) ==
          "9af43fc048d0cbcb5de2723a1154eb6d41378149d44ad81e4f703ae616342224");
    // Decimal numbers (END-SANDWORM-PLAN.md 5.5): their literals, the fixed operators and fixed(n).
    std::string fixedArithmetic =
        oneTrigger("variable fixed Pause = 1.5\nvariable fixed Rest = -0.0001\nvariable integer Count = 3\n",
                   "    set Pause = (Pause * 2 - Rest) / fixed(Count) + 0.25\n"
                   "    if Pause >= 1 and -Rest < Pause {\n      set Rest = 0\n    }\n");
    fixedArithmetic.replace(0, 5, "etg 2");
    CHECK(programWriter.hash(compiled(fixedArithmetic)) ==
          "3df59ac5029225b18585e27e9c77296acf35da4075b97c74dcbc56eaa9ce31aa");
    // wait(seconds) (END-SANDWORM-PLAN.md 5.5): a Suspend after its seconds, also inside an if.
    std::string waits = oneTrigger("variable fixed Pause = 1.5\nvariable integer Count = 3\n",
                                   "    wait(Pause * 2)\n    set Count = 1\n"
                                   "    if Count > 0 {\n      wait(2)\n    }\n");
    waits.replace(0, 5, "etg 2");
    CHECK(programWriter.hash(compiled(waits)) == "c090b8fc34410c71cd66d00e99b1ad008a9ea0a1a782e882b482f73fe5b36886");
}

namespace {
    // A set of format version 2 with the object variable Creature and one trigger on map.init that sets it.
    std::string creatureSet(std::string_view actions) {
        std::string text = oneTrigger("variable object Creature = no_object()\n", actions);
        text.replace(0, 5, "etg 2");
        return text;
    }

    // A set of format version 2 with the position variables Home (the waypoint "Home") and Seen (no position),
    // the integer Far, the object variable Creature and one trigger on map.init.
    std::string positionSet(std::string_view actions) {
        std::string text = oneTrigger("variable position Home = waypoint(\"Home\")\n"
                                      "variable position Seen = no_position()\n"
                                      "variable integer Far = 0\n"
                                      "variable object Creature = no_object()\n",
                                      actions);
        text.replace(0, 5, "etg 2");
        return text;
    }

    // A set of format version 2 with the fixed variables Pause (1.5) and Two (the integer literal 2 read as 2.0), the
    // integer Count (3) and one trigger on map.init.
    std::string fixedSet(std::string_view actions) {
        std::string text = oneTrigger("variable fixed Pause = 1.5\n"
                                      "variable fixed Two = 2\n"
                                      "variable integer Count = 3\n",
                                      actions);
        text.replace(0, 5, "etg 2");
        return text;
    }

    // The instructions of a program that hold an operation of that kind, counted.
    template<class OperationKind>
    std::ptrdiff_t instructionsOf(const Program& program) {
        return std::count_if(program.instructions.begin(),
                             program.instructions.end(),
                             [](const Instruction& instruction) {
                                 return std::holds_alternative<OperationKind>(instruction.operation);
                             });
    }

    // Whether a program calls the function of that id (CallFunction), counted.
    std::ptrdiff_t callsOf(const Program& program, std::string_view functionId) {
        const FunctionId wanted = *builtInFunctionTable().findFunction(functionId);
        return std::count_if(program.instructions.begin(),
                             program.instructions.end(),
                             [wanted](const Instruction& instruction) {
                                 const auto* callFunction = std::get_if<CallFunction>(&instruction.operation);
                                 return callFunction && callFunction->functionId == wanted;
                             });
    }

    // The index of a plain text constant of the program.
    std::int32_t textConstantIndex(const Program& program, std::string_view utf8) {
        for (std::size_t index = 0; index < program.textConstants.size(); ++index) {
            if (program.textConstants.at(index).utf8 == utf8) {
                return static_cast<std::int32_t>(index);
            }
        }
        FAIL("no text constant " + std::string(utf8));
        return 0;
    }
}

TEST_CASE("Compiler", "[compile]") {
    SECTION("object_named is called when it runs, never linked at the load") {
        const Program program = compiled(creatureSet("    set Creature = object_named(\"Creature\")\n"));
        CHECK(program.linkRequests.empty());
        const FunctionId objectNamed = *builtInFunctionTable().findFunction("object_named");
        const auto callsObjectNamed = [objectNamed](const Instruction& instruction) {
            const auto* callFunction = std::get_if<CallFunction>(&instruction.operation);
            return callFunction && callFunction->functionId == objectNamed;
        };
        CHECK(std::count_if(program.instructions.begin(), program.instructions.end(), callsObjectNamed) == 1);
    }
    SECTION("no_object() is the constant 0, the engine's INVALID_ID") {
        const Program program = compiled(creatureSet("    set Creature = no_object()\n"));
        CHECK(program.linkRequests.empty());
        CHECK(
            std::none_of(program.instructions.begin(), program.instructions.end(), [](const Instruction& instruction) {
                return std::holds_alternative<CallFunction>(instruction.operation);
            }));
    }
    SECTION("waypoint is linked once per load, also as an initial value; no_position() is a constant") {
        const Program program = compiled(positionSet("    set Seen = waypoint(\"Home\")\n"
                                                     "    set Seen = no_position()\n"));
        const FunctionId waypoint = *builtInFunctionTable().findFunction("waypoint");
        const std::vector<LinkRequest> expectedLinkRequests{LinkRequest{waypoint, {LinkArgument{std::string("Home")}}}};
        CHECK(program.linkRequests == expectedLinkRequests);
        CHECK(
            std::none_of(program.instructions.begin(), program.instructions.end(), [](const Instruction& instruction) {
                return std::holds_alternative<CallFunction>(instruction.operation);
            }));
        const auto loadsNoPosition = [](const Instruction& instruction) {
            const auto* loadInteger = std::get_if<LoadInteger>(&instruction.operation);
            return loadInteger && loadInteger->value == noPositionValue;
        };
        CHECK(std::count_if(program.instructions.begin(), program.instructions.end(), loadsNoPosition) == 2);
    }
    SECTION("object.position is called each time it runs; distance is computed by the library") {
        const Program program = compiled(positionSet("    set Seen = object.position(Creature)\n"
                                                     "    set Far = distance(Seen, Home)\n"));
        CHECK(callsOf(program, "object.position") == 1);
        CHECK(callsOf(program, "distance") == 1);
        CHECK(builtInFunctionTable().at(*builtInFunctionTable().findFunction("distance")).builtin == Builtin::distance);
    }
    SECTION("object.facing_angle and object.current_waypoint are called each time they run; math.deg_to_rad and "
            "math.rad_to_deg are computed by the library") {
        std::string text = oneTrigger("variable fixed Turn = 0.0\nvariable position Next = no_position()\n",
                                      "    set Turn = math.rad_to_deg(object.facing_angle(no_object()))\n"
                                      "    set Turn = math.deg_to_rad(Turn)\n"
                                      "    set Next = object.current_waypoint(no_object())\n");
        text.replace(0, 5, "etg 2");
        const Program program = compiled(text);
        CHECK(callsOf(program, "object.facing_angle") == 1);
        CHECK(callsOf(program, "object.current_waypoint") == 1);
        CHECK(callsOf(program, "math.rad_to_deg") == 1);
        CHECK(callsOf(program, "math.deg_to_rad") == 1);
        CHECK(program.linkRequests.empty());
        CHECK(builtInFunctionTable().at(*builtInFunctionTable().findFunction("math.deg_to_rad")).builtin ==
              Builtin::degreesToRadians);
        CHECK(builtInFunctionTable().at(*builtInFunctionTable().findFunction("math.rad_to_deg")).builtin ==
              Builtin::radiansToDegrees);
    }
    SECTION("the orders are called each time they run") {
        const Program program = compiled(positionSet("    object.attack(Creature, Creature)\n"
                                                     "    object.stop(Creature)\n"
                                                     "    object.move_to(Creature, Home)\n"
                                                     "    object.move_to(Creature, waypoint(\"Home\"))\n"));
        CHECK(callsOf(program, "object.attack") == 1);
        CHECK(callsOf(program, "object.stop") == 1);
        CHECK(callsOf(program, "object.move_to") == 2);
    }
    SECTION("the attack-move orders are called each time they run") {
        const Program program = compiled(positionSet("    object.attack_move_to(Creature, Home)\n"
                                                     "    object.attack_move_to(Creature, waypoint(\"Home\"))\n"
                                                     "    object.attack_move_path(Creature, \"Home\")\n"));
        CHECK(callsOf(program, "object.attack_move_to") == 2);
        CHECK(callsOf(program, "object.attack_move_path") == 1);
    }
    SECTION("object.create is called each time it runs, as an action line and as a value") {
        const Program program =
            compiled(positionSet("    object.create(object_type(\"AmericaInfantryRanger\"), start_player(1), Home)\n"
                                 "    set Creature = object.create(object_type(\"AmericaInfantryRanger\"), "
                                 "start_player(1), Home)\n"));
        CHECK(callsOf(program, "object.create") == 2);
    }
    SECTION("side and difficulty are linked once per load; player.side, player.difficulty and player.are_allies are "
            "called each time they run") {
        const Program program = compiled(oneTrigger("variable integer Matches = 0\n",
                                                    "    if player.side(player(1)) == side(\"America\") {\n"
                                                    "      set Matches = Matches + 1\n"
                                                    "    }\n"
                                                    "    if player.difficulty(player(2)) == difficulty(\"hard\") {\n"
                                                    "      set Matches = Matches + 1\n"
                                                    "    }\n"
                                                    "    if player.are_allies(player(1), player(2)) {\n"
                                                    "      set Matches = Matches + 1\n"
                                                    "    }\n"));
        const FunctionId side = *builtInFunctionTable().findFunction("side");
        const FunctionId difficulty = *builtInFunctionTable().findFunction("difficulty");
        const FunctionId player = *builtInFunctionTable().findFunction("player");
        const std::vector<LinkRequest> expectedLinkRequests{
            LinkRequest{player, {LinkArgument{std::int32_t(1)}}},
            LinkRequest{side, {LinkArgument{std::string("America")}}},
            LinkRequest{player, {LinkArgument{std::int32_t(2)}}},
            LinkRequest{difficulty, {LinkArgument{std::string("hard")}}}};
        CHECK(program.linkRequests == expectedLinkRequests);
        CHECK(callsOf(program, "side") == 0);
        CHECK(callsOf(program, "difficulty") == 0);
        CHECK(callsOf(program, "player.side") == 1);
        CHECK(callsOf(program, "player.difficulty") == 1);
        CHECK(callsOf(program, "player.are_allies") == 1);
    }
    SECTION("an integer literal where a fixed number is expected is loaded as one; + - * / of fixed numbers are "
            "ApplyFixedOperator, their comparisons and - the integer instructions") {
        const Program program = compiled(fixedSet("    set Pause = Pause * 2\n"
                                                  "    set Pause = 1 - Pause / Two + -Pause\n"
                                                  "    if Pause < 3 {\n      set Count = Count * 2\n    }\n"));
        const auto loads = [&program](std::int32_t value) {
            return std::count_if(program.instructions.begin(),
                                 program.instructions.end(),
                                 [value](const Instruction& instruction) {
                                     const auto* loadInteger = std::get_if<LoadInteger>(&instruction.operation);
                                     return loadInteger && loadInteger->value == value;
                                 });
        };
        CHECK(loads(98304) == 1);  // 1.5
        CHECK(loads(131072) == 2);  // the initial 2 of Two and Pause * 2
        CHECK(loads(65536) == 1);  // 1 - ...
        CHECK(loads(196608) == 1);  // Pause < 3
        CHECK(loads(2) == 1);  // Count * 2 stays an integer
        std::vector<BinaryOperator> fixedOperators;
        std::vector<BinaryOperator> integerOperators;
        for (const Instruction& instruction: program.instructions) {
            if (const auto* applyFixedOperator = std::get_if<ApplyFixedOperator>(&instruction.operation)) {
                fixedOperators.push_back(applyFixedOperator->binaryOperator);
            } else if (const auto* applyBinaryOperator = std::get_if<ApplyBinaryOperator>(&instruction.operation)) {
                integerOperators.push_back(applyBinaryOperator->binaryOperator);
            }
        }
        CHECK(fixedOperators == std::vector<BinaryOperator>{BinaryOperator::multiply,
                                                            BinaryOperator::divide,
                                                            BinaryOperator::subtract,
                                                            BinaryOperator::add});
        CHECK(integerOperators == std::vector<BinaryOperator>{BinaryOperator::less, BinaryOperator::multiply});
        CHECK(instructionsOf<ApplyUnaryOperator>(program) == 1);
    }
    SECTION("fixed(n) is computed by the library when it runs, never linked") {
        const Program program = compiled(fixedSet("    set Pause = fixed(Count)\n"));
        CHECK(program.linkRequests.empty());
        CHECK(callsOf(program, "fixed") == 1);
        CHECK(builtInFunctionTable().at(*builtInFunctionTable().findFunction("fixed")).builtin ==
              Builtin::fixedOfInteger);
    }
    SECTION("wait computes its seconds as a fixed number into register 0, then suspends at its own line; the next line "
            "starts right after the suspend") {
        const Program program = compiled(fixedSet("    wait(2)\n"
                                                  "    set Count = 1\n"
                                                  "    if Count > 0 {\n      wait(Pause)\n    }\n"));
        std::vector<std::string> suspendPaths;
        for (std::size_t index = 0; index < program.instructions.size(); ++index) {
            const Instruction& instruction = program.instructions.at(index);
            const auto* suspend = std::get_if<Suspend>(&instruction.operation);
            if (!suspend) {
                continue;
            }
            CHECK(suspend->secondsRegister == 0);
            suspendPaths.push_back(program.instructionSources.at(instruction.sourceIndex).linePath);
            const Instruction& next = program.instructions.at(index + 1);
            CHECK(program.instructionSources.at(next.sourceIndex).linePath != suspendPaths.back());
        }
        CHECK(suspendPaths == std::vector<std::string>{"actions/0", "actions/2/then/0"});
        const auto* first =
            std::get_if<LoadInteger>(&program.instructions.at(program.programTriggers.at(0).actionsEntry).operation);
        REQUIRE(first);
        CHECK(first->value == 131072);  // the integer literal 2 read as 2.0
        CHECK(callsOf(program, "wait") == 0);  // no call: the virtual machine suspends the run itself
        CHECK(builtInFunctionTable().at(*builtInFunctionTable().findFunction("wait")).builtin == Builtin::waitSeconds);
    }
}

TEST_CASE("VirtualMachine", "[runPass]") {
    SECTION("map.init finds a placed object by its name and keeps it in an object variable") {
        RunningSet runningSet(creatureSet("    set Creature = object_named(\"Creature\")\n"));
        CHECK(runningSet.engineFunctionsMock.calls.empty());
        CHECK(runningSet.variable("Creature") == 0);
        runningSet.engineFunctionsMock.objectsByName = {{"Creature", 42}};
        runningSet.pass(0);
        const FunctionId objectNamed = *builtInFunctionTable().findFunction("object_named");
        const std::vector<EngineFunctionsMock::Call> expectedCalls{
            EngineFunctionsMock::CallCall{objectNamed, {textConstantIndex(runningSet.program, "Creature")}}};
        CHECK(runningSet.engineFunctionsMock.calls == expectedCalls);
        CHECK(runningSet.variable("Creature") == 42);
    }
    SECTION("a name with no object gives no object") {
        RunningSet runningSet(creatureSet("    set Creature = object_named(\"Creature\")\n"));
        runningSet.pass(0);
        CHECK(runningSet.engineFunctionsMock.callsOf("object_named").size() == 1);
        CHECK(runningSet.variable("Creature") == 0);
    }
    SECTION("an object variable compares with no_object()") {
        RunningSet runningSet(creatureSet("    set Creature = object_named(\"Creature\")\n"
                                          "    if Creature != no_object() {\n"
                                          "      message.all(\"found\")\n"
                                          "    }\n"));
        runningSet.engineFunctionsMock.objectsByName = {{"Creature", 42}};
        runningSet.pass(0);
        CHECK(runningSet.messages() == std::vector<std::string>{"found"});
    }
    SECTION("a position variable starts at its waypoint, linked by the engine at the load") {
        RunningSet runningSet(positionSet(""));
        const FunctionId waypoint = *builtInFunctionTable().findFunction("waypoint");
        const std::vector<EngineFunctionsMock::Call> expectedCalls{
            EngineFunctionsMock::LinkCall{LinkRequest{waypoint, {LinkArgument{std::string("Home")}}}}};
        CHECK(runningSet.engineFunctionsMock.calls == expectedCalls);
        CHECK(runningSet.variable("Home") == Position{1000, 2000}.cell());
        CHECK(runningSet.variable("Seen") == noPositionValue);
    }
    SECTION("map.init reads an object's position and measures to the waypoint without the engine") {
        RunningSet runningSet(positionSet("    set Creature = object_named(\"Creature\")\n"
                                          "    set Seen = object.position(Creature)\n"
                                          "    set Far = distance(Seen, Home)\n"
                                          "    if Seen != Home {\n"
                                          "      message.all(\"away\")\n"
                                          "    }\n"));
        runningSet.engineFunctionsMock.calls.clear();
        runningSet.engineFunctionsMock.objectsByName = {{"Creature", 42}};
        runningSet.engineFunctionsMock.objectPositions = {{42, Position{1300, 2400}.cell()}};
        runningSet.pass(0);
        const FunctionId objectNamed = *builtInFunctionTable().findFunction("object_named");
        const FunctionId objectPosition = *builtInFunctionTable().findFunction("object.position");
        const FunctionId messageToAll = *builtInFunctionTable().findFunction("message.all");
        const std::vector<EngineFunctionsMock::Call> expectedCalls{
            EngineFunctionsMock::CallCall{objectNamed, {textConstantIndex(runningSet.program, "Creature")}},
            EngineFunctionsMock::CallCall{objectPosition, {42}},
            EngineFunctionsMock::CallCall{messageToAll, {textConstantIndex(runningSet.program, "away")}}};
        CHECK(runningSet.engineFunctionsMock.calls == expectedCalls);
        CHECK(runningSet.variable("Seen") == Position{1300, 2400}.cell());
        CHECK(runningSet.variable("Far") == 500);
    }
    SECTION("no object has no position, and the distance to no position is -1") {
        RunningSet runningSet(positionSet("    set Seen = object.position(Creature)\n"
                                          "    set Far = distance(Seen, Home)\n"
                                          "    if Seen == no_position() {\n"
                                          "      message.all(\"nowhere\")\n"
                                          "    }\n"));
        runningSet.pass(0);
        CHECK(runningSet.variable("Seen") == noPositionValue);
        CHECK(runningSet.variable("Far") == -1);
        CHECK(runningSet.messages() == std::vector<std::string>{"nowhere"});
    }
    SECTION("object.create as an action line asks the engine for the object and drops what it gives") {
        RunningSet runningSet(
            positionSet("    object.create(object_type(\"AmericaInfantryRanger\"), start_player(1), Home)\n"));
        runningSet.engineFunctionsMock.calls.clear();
        runningSet.engineFunctionsMock.createdObject = 42;
        runningSet.pass(0);
        const FunctionId objectCreate = *builtInFunctionTable().findFunction("object.create");
        const std::vector<EngineFunctionsMock::Call> expectedCalls{
            EngineFunctionsMock::CallCall{objectCreate, {8, 101, Position{1000, 2000}.cell()}}};
        CHECK(runningSet.engineFunctionsMock.calls == expectedCalls);
        CHECK(runningSet.variable("Creature") == 0);
    }
    SECTION("player.defeat asks the engine to defeat the player, also no player") {
        RunningSet runningSet(positionSet("    player.defeat(start_player(2))\n"
                                          "    player.defeat(object.controlling_player(Creature))\n"));
        runningSet.engineFunctionsMock.calls.clear();
        runningSet.pass(0);
        const FunctionId defeatPlayer = *builtInFunctionTable().findFunction("player.defeat");
        const FunctionId controllingPlayer = *builtInFunctionTable().findFunction("object.controlling_player");
        const std::vector<EngineFunctionsMock::Call> expectedCalls{
            EngineFunctionsMock::CallCall{defeatPlayer, {102}},
            EngineFunctionsMock::CallCall{controllingPlayer, {0}},
            EngineFunctionsMock::CallCall{defeatPlayer, {-1}}};
        CHECK(runningSet.engineFunctionsMock.calls == expectedCalls);
    }
    SECTION("the sounds, the music and the camera ask the engine with the name, the player, the position and the "
            "seconds as fixed cells, also no player and no position") {
        RunningSet runningSet(positionSet("    sound.play(\"Respawn\")\n"
                                          "    sound.play_for(\"Respawn\", start_player(1))\n"
                                          "    sound.play_at(\"Respawn\", Home)\n"
                                          "    sound.play_for(\"Respawn\", object.controlling_player(Creature))\n"
                                          "    sound.play_at(\"Respawn\", Seen)\n"
                                          "    music.play(\"Reggaeton\")\n"
                                          "    music.restore()\n"
                                          "    camera.move_to(start_player(1), Home, 1.5, 0.5, 0.25)\n"
                                          "    camera.move_to(start_player(1), no_position(), 2, 0.0, 0.0)\n"));
        runningSet.engineFunctionsMock.calls.clear();
        runningSet.pass(0);
        const FunctionId playSound = *builtInFunctionTable().findFunction("sound.play");
        const FunctionId playSoundFor = *builtInFunctionTable().findFunction("sound.play_for");
        const FunctionId playSoundAt = *builtInFunctionTable().findFunction("sound.play_at");
        const FunctionId controllingPlayer = *builtInFunctionTable().findFunction("object.controlling_player");
        const FunctionId playMusic = *builtInFunctionTable().findFunction("music.play");
        const FunctionId restoreMusic = *builtInFunctionTable().findFunction("music.restore");
        const FunctionId moveCamera = *builtInFunctionTable().findFunction("camera.move_to");
        const std::int32_t respawn = textConstantIndex(runningSet.program, "Respawn");
        const std::int32_t home = Position{1000, 2000}.cell();
        const std::vector<EngineFunctionsMock::Call> expectedCalls{
            EngineFunctionsMock::CallCall{playSound, {respawn}},
            EngineFunctionsMock::CallCall{playSoundFor, {respawn, 101}},
            EngineFunctionsMock::CallCall{playSoundAt, {respawn, home}},
            EngineFunctionsMock::CallCall{controllingPlayer, {0}},
            EngineFunctionsMock::CallCall{playSoundFor, {respawn, -1}},
            EngineFunctionsMock::CallCall{playSoundAt, {respawn, noPositionValue}},
            EngineFunctionsMock::CallCall{playMusic, {textConstantIndex(runningSet.program, "Reggaeton")}},
            EngineFunctionsMock::CallCall{restoreMusic, {}},
            EngineFunctionsMock::CallCall{moveCamera, {101, home, 98304, 32768, 16384}},
            EngineFunctionsMock::CallCall{moveCamera, {101, noPositionValue, 131072, 0, 0}}};
        CHECK(runningSet.engineFunctionsMock.calls == expectedCalls);
    }
    SECTION("the orders ask the engine with the object, the target and the position, also no object and no position") {
        RunningSet runningSet(positionSet("    set Creature = object_named(\"Creature\")\n"
                                          "    object.attack(Creature, object_named(\"Victim\"))\n"
                                          "    object.stop(Creature)\n"
                                          "    object.move_to(Creature, Home)\n"
                                          "    object.attack(no_object(), Creature)\n"
                                          "    object.move_to(Creature, no_position())\n"));
        runningSet.engineFunctionsMock.objectsByName = {{"Creature", 7}, {"Victim", 9}};
        runningSet.engineFunctionsMock.calls.clear();
        runningSet.pass(0);
        const FunctionId objectNamed = *builtInFunctionTable().findFunction("object_named");
        const FunctionId attack = *builtInFunctionTable().findFunction("object.attack");
        const FunctionId stop = *builtInFunctionTable().findFunction("object.stop");
        const FunctionId moveTo = *builtInFunctionTable().findFunction("object.move_to");
        const std::vector<EngineFunctionsMock::Call> expectedCalls{
            EngineFunctionsMock::CallCall{objectNamed, {textConstantIndex(runningSet.program, "Creature")}},
            EngineFunctionsMock::CallCall{objectNamed, {textConstantIndex(runningSet.program, "Victim")}},
            EngineFunctionsMock::CallCall{attack, {7, 9}},
            EngineFunctionsMock::CallCall{stop, {7}},
            EngineFunctionsMock::CallCall{moveTo, {7, Position{1000, 2000}.cell()}},
            EngineFunctionsMock::CallCall{attack, {0, 7}},
            EngineFunctionsMock::CallCall{moveTo, {7, noPositionValue}}};
        CHECK(runningSet.engineFunctionsMock.calls == expectedCalls);
        CHECK(runningSet.variable("Creature") == 7);
    }
    SECTION("the attack-move orders ask the engine with the object and the position or the waypoint's name, also no "
            "object and no position") {
        RunningSet runningSet(
            positionSet("    set Creature = object_named(\"Creature\")\n"
                        "    object.attack_move_to(Creature, Home)\n"
                        "    object.attack_move_to(Creature, object.position(object_named(\"Victim\")))\n"
                        "    object.attack_move_path(Creature, \"Home\")\n"
                        "    object.attack_move_to(no_object(), Home)\n"
                        "    object.attack_move_to(Creature, no_position())\n"
                        "    object.attack_move_path(no_object(), \"Home\")\n"));
        runningSet.engineFunctionsMock.objectsByName = {{"Creature", 7}, {"Victim", 9}};
        runningSet.engineFunctionsMock.objectPositions = {{9, Position{300, 400}.cell()}};
        runningSet.engineFunctionsMock.calls.clear();
        runningSet.pass(0);
        const FunctionId objectNamed = *builtInFunctionTable().findFunction("object_named");
        const FunctionId objectPosition = *builtInFunctionTable().findFunction("object.position");
        const FunctionId attackMoveTo = *builtInFunctionTable().findFunction("object.attack_move_to");
        const FunctionId attackMovePath = *builtInFunctionTable().findFunction("object.attack_move_path");
        const std::int32_t home = textConstantIndex(runningSet.program, "Home");
        const std::vector<EngineFunctionsMock::Call> expectedCalls{
            EngineFunctionsMock::CallCall{objectNamed, {textConstantIndex(runningSet.program, "Creature")}},
            EngineFunctionsMock::CallCall{attackMoveTo, {7, Position{1000, 2000}.cell()}},
            EngineFunctionsMock::CallCall{objectNamed, {textConstantIndex(runningSet.program, "Victim")}},
            EngineFunctionsMock::CallCall{objectPosition, {9}},
            EngineFunctionsMock::CallCall{attackMoveTo, {7, Position{300, 400}.cell()}},
            EngineFunctionsMock::CallCall{attackMovePath, {7, home}},
            EngineFunctionsMock::CallCall{attackMoveTo, {0, Position{1000, 2000}.cell()}},
            EngineFunctionsMock::CallCall{attackMoveTo, {7, noPositionValue}},
            EngineFunctionsMock::CallCall{attackMovePath, {0, home}}};
        CHECK(runningSet.engineFunctionsMock.calls == expectedCalls);
    }
    SECTION("object.create as a value gives the object it made, or no object when it made none") {
        const std::int32_t createdObject = GENERATE(42, 0);
        RunningSet runningSet(positionSet("    set Creature = object.create(object_type(\"AmericaInfantryRanger\"), "
                                          "start_player(1), no_position())\n"
                                          "    if Creature == no_object() {\n"
                                          "      message.all(\"none\")\n"
                                          "    }\n"));
        runningSet.engineFunctionsMock.calls.clear();
        runningSet.engineFunctionsMock.createdObject = createdObject;
        runningSet.pass(0);
        const FunctionId objectCreate = *builtInFunctionTable().findFunction("object.create");
        std::vector<EngineFunctionsMock::Call> expectedCalls{
            EngineFunctionsMock::CallCall{objectCreate, {8, 101, noPositionValue}}};
        if (createdObject == 0) {
            const FunctionId messageToAll = *builtInFunctionTable().findFunction("message.all");
            expectedCalls.push_back(
                EngineFunctionsMock::CallCall{messageToAll, {textConstantIndex(runningSet.program, "none")}});
        }
        CHECK(runningSet.engineFunctionsMock.calls == expectedCalls);
        CHECK(runningSet.variable("Creature") == createdObject);
    }
    SECTION("player.side, player.difficulty and player.are_allies ask the engine and compare with the linked names") {
        const bool allies = GENERATE(true, false);
        RunningSet runningSet(oneTrigger("variable integer Matches = 0\n",
                                         "    if player.side(player(1)) == side(\"America\") {\n"
                                         "      set Matches = Matches + 1\n"
                                         "    }\n"
                                         "    if player.side(player(2)) == side(\"America\") {\n"
                                         "      set Matches = Matches + 10\n"
                                         "    }\n"
                                         "    if player.difficulty(player(2)) == difficulty(\"hard\") {\n"
                                         "      set Matches = Matches + 100\n"
                                         "    }\n"
                                         "    if player.difficulty(player(1)) == difficulty(\"hard\") {\n"
                                         "      set Matches = Matches + 1000\n"
                                         "    }\n"
                                         "    if player.are_allies(player(1), player(2)) {\n"
                                         "      set Matches = Matches + 10000\n"
                                         "    }\n"));
        // player(N) links to 100 + N in the mock, side("America") to 2, difficulty("hard") to 2 (DIFFICULTY_HARD).
        EngineFunctionsMock& engineFunctionsMock = runningSet.engineFunctionsMock;
        engineFunctionsMock.playerSides = {{101, 2}, {102, 3}};
        engineFunctionsMock.playerDifficulties = {{101, 0}, {102, 2}};
        if (allies) {
            engineFunctionsMock.alliances = {{101, 102}};
        }
        engineFunctionsMock.calls.clear();
        runningSet.pass(0);
        const FunctionId playerSide = *builtInFunctionTable().findFunction("player.side");
        const FunctionId playerDifficulty = *builtInFunctionTable().findFunction("player.difficulty");
        const FunctionId playersAreAllies = *builtInFunctionTable().findFunction("player.are_allies");
        const std::vector<EngineFunctionsMock::Call> expectedCalls{
            EngineFunctionsMock::CallCall{playerSide, {101}},
            EngineFunctionsMock::CallCall{playerSide, {102}},
            EngineFunctionsMock::CallCall{playerDifficulty, {102}},
            EngineFunctionsMock::CallCall{playerDifficulty, {101}},
            EngineFunctionsMock::CallCall{playersAreAllies, {101, 102}}};
        CHECK(engineFunctionsMock.calls == expectedCalls);
        if (allies) {
            CHECK(runningSet.variable("Matches") == 10101);
        } else {
            CHECK(runningSet.variable("Matches") == 101);
        }
    }
    SECTION("the side and the difficulty of no player are none: equal to each other, to no named one") {
        RunningSet runningSet(oneTrigger("variable integer Matches = 0\n",
                                         "    if player.side(player(4)) == player.side(player(5)) {\n"
                                         "      set Matches = Matches + 1\n"
                                         "    }\n"
                                         "    if player.side(player(4)) == side(\"America\") {\n"
                                         "      set Matches = Matches + 10\n"
                                         "    }\n"
                                         "    if player.difficulty(player(4)) == difficulty(\"easy\") {\n"
                                         "      set Matches = Matches + 100\n"
                                         "    }\n"));
        runningSet.pass(0);
        CHECK(runningSet.variable("Matches") == 1);
    }
    SECTION("fixed numbers at run time: + - * / by the trap rules, the comparisons, - and fixed(n)") {
        RunningSet runningSet(fixedSet("    set Pause = Pause * Two + 0.25\n"
                                       "    set Two = Pause / 3 - fixed(Count)\n"
                                       "    if Pause > 3 and -Two > 1.9166 {\n"
                                       "      set Count = 0\n"
                                       "    }\n"));
        CHECK(runningSet.variable("Pause") == 98304);
        CHECK(runningSet.variable("Two") == 131072);
        runningSet.pass(0);
        CHECK(runningSet.variable("Pause") == 212992);  // 3.25
        CHECK(runningSet.variable("Two") == -125611);  // 3.25 / 3 = 1.0833 (rounded to the nearest), minus 3.0
        CHECK(runningSet.variable("Count") == 0);  // -Two is 1.9167 and a bit
        CHECK(runningSet.engineFunctionsMock.calls.empty());
    }
    SECTION("a constant folds to what the run computes: * and / round to the nearest cell, halfway to the even one") {
        const auto [leftText, operatorText, rightText, value] =
            GENERATE(table<std::string_view, std::string_view, std::string_view, std::int32_t>({
                {"0.0001", "*", "0.5", 4},  // 3.5 steps
                {"-0.5", "*", "0.0001", -4},
                {"0.0001", "*", "0.25", 2},  // 1.75 steps
                {"-0.0001", "*", "0.25", -2},
                {"2.0", "/", "3.0", 43691},  // 43690.67 steps
                {"-2.0", "/", "3.0", -43691},
                {"0.0001", "/", "2.0", 4},  // 3.5 steps
                {"-0.0001", "/", "2.0", -4},
                {"1.0", "/", "3.0", 21845},  // 21845.33 steps
            }));
        const std::string expression = std::string(leftText) + " " + std::string(operatorText) + " ";
        std::string set = oneTrigger("variable fixed Left = " + std::string(leftText) + "\n" +
                                         "variable fixed Right = " + std::string(rightText) + "\n" +
                                         "variable fixed Folded = " + expression + std::string(rightText) + "\n" +
                                         "variable fixed Computed = 0.0\n",
                                     "    set Computed = Left " + std::string(operatorText) + " Right\n");
        set.replace(0, 5, "etg 2");
        INFO(set);
        RunningSet runningSet(set);
        CHECK(runningSet.variable("Folded") == value);
        runningSet.pass(0);
        CHECK(runningSet.variable("Computed") == value);
    }
    SECTION("a fixed operation outside the fixed numbers, or a division by zero, fails the run") {
        const auto [actions, runtimeErrorKind, firstOperand, secondOperand] =
            GENERATE(table<std::string_view, RuntimeErrorKind, std::int32_t, std::int32_t>({
                {"    set Pause = Pause * 30000\n", RuntimeErrorKind::overflow, 98304, 1966080000},
                {"    set Pause = Pause + fixed(32767)\n", RuntimeErrorKind::overflow, 98304, 2147418112},
                {"    set Pause = Pause / fixed(Count - 3)\n", RuntimeErrorKind::divisionByZero, 98304, 0},
                {"    set Pause = fixed(Count * 20000)\n", RuntimeErrorKind::outOfRange, 60000, 0},
            }));
        INFO(actions);
        RunningSet runningSet(fixedSet(actions));
        const std::optional<RuntimeError> error = runningSet.run(0);
        REQUIRE(error);
        CHECK(error->runtimeErrorKind == runtimeErrorKind);
        CHECK(error->firstOperand == firstOperand);
        CHECK(error->secondOperand == secondOperand);
        CHECK(runningSet.variable("Pause") == 98304);  // the store did not run
    }
    SECTION("the error report of a fixed operation names it a fixed overflow and writes its operands as decimals") {
        RunningSet runningSet(fixedSet("    set Pause = Pause * 30000\n"));
        const std::optional<RuntimeError> error = runningSet.run(0);
        REQUIRE(error);
        CHECK(RuntimeErrorPrinter().describe(runningSet.program, *error) ==
              "Trigger \"T\" failed: fixed overflow in actions/0 (Pause * 30000: 1.5 * 30000.0)");
    }
    SECTION("a wait suspends the run after its line; the pass of the frame it ends resumes the run there") {
        RunningSet runningSet(fixedSet("    set Count = 1\n"
                                       "    wait(1.5)\n"
                                       "    set Count = 2\n"
                                       "    wait(Pause * 2)\n"
                                       "    set Count = 3\n"));
        CHECK(runningSet.pass(0).triggerFailures.empty());
        CHECK(runningSet.variable("Count") == 1);
        REQUIRE(runningSet.process.suspendedRuns.size() == 1);
        const SuspendedRun& suspendedRun = runningSet.process.suspendedRuns.at(0);
        CHECK(suspendedRun.triggerIndex == 0);
        CHECK(suspendedRun.resumeFrame == 45);
        CHECK(suspendedRun.eventResponses == EventResponses{});
        const Instruction& waitInstruction = runningSet.program.instructions.at(suspendedRun.resumeInstruction - 1);
        CHECK(std::holds_alternative<Suspend>(waitInstruction.operation));
        CHECK(runningSet.program.instructionSources.at(waitInstruction.sourceIndex).linePath == "actions/1");
        runningSet.pass(44);
        CHECK(runningSet.variable("Count") == 1);
        runningSet.pass(45);
        CHECK(runningSet.variable("Count") == 2);
        REQUIRE(runningSet.process.suspendedRuns.size() == 1);
        CHECK(runningSet.process.suspendedRuns.at(0).resumeFrame == 135);  // 3.0 s later
        runningSet.pass(134);
        CHECK(runningSet.variable("Count") == 2);
        runningSet.pass(135);
        CHECK(runningSet.variable("Count") == 3);
        CHECK(runningSet.process.suspendedRuns.empty());
        CHECK(runningSet.virtualMachine.nestedRuns() == 0);
    }
    SECTION("the frames of a wait are its seconds times 30, rounded up, computed from the exact fixed number") {
        const auto [seconds, frames] = GENERATE(table<std::string_view, std::uint32_t>({
            {"1", 30},
            {"10", 300},
            {"1.5", 45},
            {"0.0001", 1},
            {"0.0333", 1},
            {"0.0334", 2},
            {"0.05", 2},
            {"32767.9999", 983040},
        }));
        INFO(seconds);
        RunningSet runningSet(fixedSet("    wait(" + std::string(seconds) + ")\n"));
        runningSet.pass(7);
        REQUIRE(runningSet.process.suspendedRuns.size() == 1);
        CHECK(runningSet.process.suspendedRuns.at(0).resumeFrame == 7 + frames);
    }
    SECTION("a wait of no time or less fails the run with out_of_range and suspends nothing") {
        const auto [actions, seconds] = GENERATE(table<std::string_view, std::int32_t>({
            {"    wait(0)\n", 0},
            {"    wait(-1.5)\n", -98304},
            {"    wait(Pause - Pause)\n", 0},
            {"    wait(Pause - Two)\n", -32768},
        }));
        INFO(actions);
        RunningSet runningSet(fixedSet(std::string(actions) + "    set Count = 9\n"));
        const std::optional<RuntimeError> error = runningSet.run(0);
        REQUIRE(error);
        CHECK(error->runtimeErrorKind == RuntimeErrorKind::outOfRange);
        CHECK(error->firstOperand == seconds);
        CHECK(runningSet.process.suspendedRuns.empty());
        CHECK(runningSet.variable("Count") == 3);
    }
    SECTION("the error report of a wait of no time names its seconds") {
        RunningSet runningSet(fixedSet("    wait(Pause - Pause)\n"));
        const std::optional<RuntimeError> error = runningSet.run(0);
        REQUIRE(error);
        CHECK(
            RuntimeErrorPrinter().describe(runningSet.program, *error) ==
            "Trigger \"T\" failed: value out of range in actions/0 (wait(Pause - Pause): seconds = 0.0, allowed above "
            "0)");
    }
    SECTION("runs due in one frame resume in the order they were suspended, after map.init and the periodic triggers") {
        RunningSet runningSet(R"(etg 2

variable integer Order = 0
variable integer Ticks = 0
variable integer SeenTicks = 0

trigger "Tick" {
  events {
    time.every(1)
  }
  actions {
    set Ticks = Ticks + 1
  }
}

trigger "A" {
  events {
    map.init()
  }
  actions {
    wait(1)
    set Order = Order * 10 + 1
    set SeenTicks = Ticks
  }
}

trigger "B" {
  events {
    map.init()
  }
  actions {
    wait(0.5)
    wait(0.5)
    set Order = Order * 10 + 3
  }
}

trigger "C" {
  events {
    map.init()
  }
  actions {
    wait(1)
    set Order = Order * 10 + 2
  }
}
)");
        runningSet.pass(0);
        CHECK(runningSet.process.suspendedRuns.size() == 3);
        runningSet.pass(15);
        CHECK(runningSet.variable("Order") == 0);
        runningSet.pass(30);
        CHECK(runningSet.variable("Order") == 123);  // A and C were suspended at frame 0, B again at 15
        CHECK(runningSet.variable("SeenTicks") == 1);  // Tick ran first in the pass of frame 30
        CHECK(runningSet.process.suspendedRuns.empty());
    }
    SECTION("several runs of one trigger wait at once, each on its own") {
        RunningSet runningSet(R"(etg 2

variable integer Started = 0
variable integer Done = 0

trigger "Every second" {
  events {
    time.every(1)
  }
  actions {
    set Started = Started + 1
    wait(2.5)
    set Done = Done + 1
  }
}
)");
        for (std::uint32_t frame = 0; frame <= 150; ++frame) {
            runningSet.pass(frame);
            if (frame == 90) {
                CHECK(runningSet.process.suspendedRuns.size() == 3);
                CHECK(runningSet.variable("Done") == 0);
            }
            if (frame == 105) {
                CHECK(runningSet.variable("Done") == 1);
            }
        }
        CHECK(runningSet.variable("Started") == 5);
        CHECK(runningSet.variable("Done") == 2);  // the runs of 30 and 60 at 105 and 135
        CHECK(runningSet.process.suspendedRuns.size() == 3);
    }
    SECTION("trigger.enable stops the trigger's new runs, never one that waits") {
        RunningSet runningSet(fixedSet("    set Count = Count + 1\n"
                                       "    trigger.enable(trigger(\"T\"), false)\n"
                                       "    wait(1)\n"
                                       "    set Count = Count + 10\n"));
        runningSet.pass(0);
        CHECK(runningSet.variable("Count") == 4);
        CHECK_FALSE(runningSet.process.triggerStates.at(0).on);
        CHECK_FALSE(runningSet.run(0));  // off: no new run
        CHECK(runningSet.process.suspendedRuns.size() == 1);
        runningSet.pass(30);
        CHECK(runningSet.variable("Count") == 14);
    }
    SECTION("a wait inside an if resumes inside its block") {
        const bool holds = GENERATE(true, false);
        RunningSet runningSet(fixedSet(std::string("    if ") + (holds ? "Count > 0" : "Count < 0") +
                                       " {\n      wait(1)\n      set Count = Count * 2\n    } else {\n"
                                       "      set Count = Count * 5\n    }\n"
                                       "    set Count = Count + 100\n"));
        runningSet.pass(0);
        if (holds) {
            CHECK(runningSet.variable("Count") == 3);
            runningSet.pass(30);
            CHECK(runningSet.variable("Count") == 106);
        } else {
            CHECK(runningSet.variable("Count") == 115);
            CHECK(runningSet.process.suspendedRuns.empty());
        }
    }
    SECTION("a resumed run that fails marks its trigger failed, and its pass reports it") {
        RunningSet runningSet(fixedSet("    wait(1)\n    set Count = Count / (Count - 3)\n"));
        CHECK(runningSet.pass(0).triggerFailures.empty());
        const PassResult passResult = runningSet.pass(30);
        REQUIRE(passResult.triggerFailures.size() == 1);
        CHECK(passResult.triggerFailures.at(0).triggerIndex == 0);
        CHECK(passResult.triggerFailures.at(0).runtimeError.runtimeErrorKind == RuntimeErrorKind::divisionByZero);
        CHECK(passResult.triggerFailures.at(0).runtimeError.frame == 30);
        REQUIRE(runningSet.process.triggerStates.at(0).failure);
        CHECK(runningSet.process.suspendedRuns.empty());
    }
    SECTION("past the limit of runs that wait, a wait fails its run with too_many_waits") {
        RunningSet runningSet(fixedSet("    wait(1)\n    set Count = 9\n"));
        runningSet.process.suspendedRuns.assign(maximumSuspendedRuns, SuspendedRun{0, 0, 1000, EventResponses{}});
        const std::optional<RuntimeError> error = runningSet.run(0);
        REQUIRE(error);
        CHECK(error->runtimeErrorKind == RuntimeErrorKind::tooManyWaits);
        CHECK(error->firstOperand == static_cast<std::int32_t>(maximumSuspendedRuns));
        CHECK(runningSet.process.suspendedRuns.size() == maximumSuspendedRuns);
        CHECK(runningSet.variable("Count") == 3);
        CHECK(RuntimeErrorPrinter().describe(runningSet.program, *error) ==
              "Trigger \"T\" failed: too many waits in actions/0 (wait(1): " + std::to_string(maximumSuspendedRuns) +
                  " runs wait already)");
        runningSet.process.suspendedRuns.pop_back();
        CHECK_FALSE(runningSet.run(0));
        CHECK(runningSet.process.suspendedRuns.size() == maximumSuspendedRuns);
    }
    SECTION("a hero map's money: map.init sets every player's cash bounty, every 30 s each player gets the income, "
            "and the triggers read a player's money") {
        RunningSet runningSet(R"(etg 2

variable integer KillBountyPercent = 20
variable integer IncomePerHalfMinute = 50
variable integer Seen = 0

trigger "Money rules" {
  events {
    map.init()
  }
  actions {
    player.set_cash_bounty(player(1), KillBountyPercent)
    player.set_cash_bounty(player(2), KillBountyPercent)
  }
}

trigger "Income" {
  events {
    time.every(30)
  }
  actions {
    player.add_money(player(1), IncomePerHalfMinute)
    player.add_money(player(2), IncomePerHalfMinute)
    set Seen = player.money(player(1))
  }
}
)");
        runningSet.engineFunctionsMock.calls.clear();
        runningSet.engineFunctionsMock.playerMoneys = {{101, 350}};
        const FunctionId setCashBounty = *builtInFunctionTable().findFunction("player.set_cash_bounty");
        const FunctionId addMoney = *builtInFunctionTable().findFunction("player.add_money");
        const FunctionId money = *builtInFunctionTable().findFunction("player.money");
        SECTION("the start: the cash bounty only") {
            runningSet.pass(0);
            const std::vector<EngineFunctionsMock::Call> expectedCalls{
                EngineFunctionsMock::CallCall{setCashBounty, {101, 20}},
                EngineFunctionsMock::CallCall{setCashBounty, {102, 20}}};
            CHECK(runningSet.engineFunctionsMock.calls == expectedCalls);
            CHECK(runningSet.variable("Seen") == 0);
        }
        SECTION("at 30 s the income, and the money read") {
            runningSet.process.mapInitialized = true;
            runningSet.pass(900);
            const std::vector<EngineFunctionsMock::Call> expectedCalls{
                EngineFunctionsMock::CallCall{addMoney, {101, 50}},
                EngineFunctionsMock::CallCall{addMoney, {102, 50}},
                EngineFunctionsMock::CallCall{money, {101}}};
            CHECK(runningSet.engineFunctionsMock.calls == expectedCalls);
            CHECK(runningSet.variable("Seen") == 350);
        }
        SECTION("between the periods nothing") {
            runningSet.process.mapInitialized = true;
            runningSet.pass(899);
            CHECK(runningSet.engineFunctionsMock.calls.empty());
        }
        SECTION("an amount out of its range stops the trigger before the call") {
            runningSet.process.mapInitialized = true;
            runningSet.process.variableValues.at(1) = 2000000;
            CHECK_FALSE(runningSet.pass(900).triggerFailures.empty());
            CHECK(runningSet.engineFunctionsMock.calls.empty());
        }
    }
}

TEST_CASE("VirtualMachine", "[raiseEvent]") {
    const std::string_view waitingDeaths = R"(etg 2

variable object Victim = no_object()
variable object Killer = no_object()
variable boolean Scored = false
variable integer Log = 0

trigger "Kills" {
  events {
    map.init()
  }
  actions {
    set Log = Log * 10 + 1
    message.all("kill")
    set Log = Log * 10 + 3
  }
}

trigger "Dies" {
  events {
    object.did_die()
  }
  actions {
    set Log = Log * 10 + 2
    wait(1)
    set Log = Log * 10 + 4
    set Victim = event.object()
    set Killer = event.killer()
    set Scored = event.kill_scored()
  }
}
)";
    SECTION("a run of an engine event that waits is suspended on its own: the run that raised it goes on, and it "
            "resumes in the pass") {
        RunningSet runningSet(waitingDeaths);
        runningSet.engineFunctionsMock.onMessage = [&runningSet] {
            runningSet.objectDidDie(EventResponses{21, 4, 0, 1});
        };
        CHECK(runningSet.pass(0).triggerFailures.empty());
        CHECK(runningSet.variable("Log") == 123);
        REQUIRE(runningSet.process.suspendedRuns.size() == 1);
        CHECK(runningSet.process.suspendedRuns.at(0).triggerIndex == 1);
        CHECK(runningSet.process.suspendedRuns.at(0).resumeFrame == 35);  // raised at frame 5
        CHECK(runningSet.process.suspendedRuns.at(0).eventResponses == EventResponses{21, 4, 0, 1});
        CHECK(runningSet.virtualMachine.nestedRuns() == 0);
        runningSet.pass(35);
        CHECK(runningSet.variable("Log") == 1234);
        CHECK(runningSet.variable("Victim") == 21);
        CHECK(runningSet.variable("Killer") == 4);
        CHECK(runningSet.variable("Scored") == 1);
    }
    SECTION("after a wait, an object of the event's responses that is gone answers no object") {
        const auto [gone, victim, killer] = GENERATE(table<std::set<std::int32_t>, std::int32_t, std::int32_t>({
            {{}, 21, 4},
            {{21}, 0, 4},
            {{4}, 21, 0},
            {{21, 4}, 0, 0},
        }));
        RunningSet runningSet(waitingDeaths);
        runningSet.objectDidDie(EventResponses{21, 4, 0, 1});
        CHECK(runningSet.variable("Log") == 2);
        runningSet.engineFunctionsMock.goneObjects = gone;
        runningSet.engineFunctionsMock.calls.clear();
        runningSet.process.mapInitialized = true;  // the pass resumes only
        runningSet.pass(35);
        CHECK(runningSet.variable("Log") == 24);
        CHECK(runningSet.variable("Victim") == victim);
        CHECK(runningSet.variable("Killer") == killer);
        CHECK(runningSet.variable("Scored") == 1);  // not an object: as it was
        const std::vector<EngineFunctionsMock::Call> expectedCalls{EngineFunctionsMock::HasObjectCall{21},
                                                                   EngineFunctionsMock::HasObjectCall{4}};
        CHECK(runningSet.engineFunctionsMock.calls == expectedCalls);
    }
    SECTION("object.did_finish_fight runs its triggers with the object: they read its waypoint and its facing and "
            "send it on") {
        RunningSet runningSet(R"(etg 2

variable fixed Facing = 0.0
variable fixed Turn = 0.0
variable integer Finished = 0

trigger "Go on" {
  events {
    object.did_finish_fight()
  }
  conditions {
    object.current_waypoint(event.object()) == waypoint("Home")
  }
  actions {
    set Finished = Finished + 1
    set Facing = math.rad_to_deg(object.facing_angle(event.object()))
    set Turn = math.deg_to_rad(90)
    object.attack_move_path(event.object(), "Home")
  }
}
)");
        runningSet.engineFunctionsMock.currentWaypoints = {{7, Position{1000, 2000}.cell()}};
        runningSet.engineFunctionsMock.facingAngles = {{7, 102944}};
        runningSet.engineFunctionsMock.calls.clear();
        const FunctionId currentWaypoint = *builtInFunctionTable().findFunction("object.current_waypoint");
        const FunctionId facingAngle = *builtInFunctionTable().findFunction("object.facing_angle");
        const FunctionId attackMovePath = *builtInFunctionTable().findFunction("object.attack_move_path");
        SECTION("an object walking to that waypoint") {
            CHECK(runningSet.raise("object.did_finish_fight", EventResponses{7}).triggerFailures.empty());
            const std::vector<EngineFunctionsMock::Call> expectedCalls{
                EngineFunctionsMock::CallCall{currentWaypoint, {7}},
                EngineFunctionsMock::CallCall{facingAngle, {7}},
                EngineFunctionsMock::CallCall{attackMovePath, {7, textConstantIndex(runningSet.program, "Home")}}};
            CHECK(runningSet.engineFunctionsMock.calls == expectedCalls);
            CHECK(runningSet.variable("Finished") == 1);
            CHECK(runningSet.variable("Facing") == 5898257);  // a quarter turn: 90.0003 degrees
            CHECK(runningSet.variable("Turn") == 102944);
        }
        SECTION("an object that follows no path") {
            CHECK(runningSet.raise("object.did_finish_fight", EventResponses{8}).triggerFailures.empty());
            const std::vector<EngineFunctionsMock::Call> expectedCalls{
                EngineFunctionsMock::CallCall{currentWaypoint, {8}}};
            CHECK(runningSet.engineFunctionsMock.calls == expectedCalls);
            CHECK(runningSet.variable("Finished") == 0);
        }
    }
    SECTION("object.did_buy_item runs its triggers with the hero: they read his charges of the item") {
        RunningSet runningSet(R"(etg 2

variable integer Bought = 0
variable integer HealKits = 0

trigger "Hero bought" {
  events {
    object.did_buy_item()
  }
  actions {
    set Bought = Bought + 1
    set HealKits = object.item_charges(event.object(), "Upgrade_CorridorsHealKit")
  }
}
)");
        runningSet.engineFunctionsMock.itemCharges = {{{7, "Upgrade_CorridorsHealKit"}, 2}};
        runningSet.engineFunctionsMock.calls.clear();
        const FunctionId itemCharges = *builtInFunctionTable().findFunction("object.item_charges");
        SECTION("a hero with two heal kits") {
            CHECK(runningSet.raise("object.did_buy_item", EventResponses{7}).triggerFailures.empty());
            const std::vector<EngineFunctionsMock::Call> expectedCalls{
                EngineFunctionsMock::CallCall{itemCharges,
                                              {7, textConstantIndex(runningSet.program, "Upgrade_CorridorsHealKit")}}};
            CHECK(runningSet.engineFunctionsMock.calls == expectedCalls);
            CHECK(runningSet.variable("Bought") == 1);
            CHECK(runningSet.variable("HealKits") == 2);
        }
        SECTION("a hero without one") {
            CHECK(runningSet.raise("object.did_buy_item", EventResponses{8}).triggerFailures.empty());
            const std::vector<EngineFunctionsMock::Call> expectedCalls{
                EngineFunctionsMock::CallCall{itemCharges,
                                              {8, textConstantIndex(runningSet.program, "Upgrade_CorridorsHealKit")}}};
            CHECK(runningSet.engineFunctionsMock.calls == expectedCalls);
            CHECK(runningSet.variable("Bought") == 1);
            CHECK(runningSet.variable("HealKits") == 0);
        }
    }
    SECTION("player.take_inventory and player.give_inventory: the dead hero's items kept by his player, given to the "
            "next hero") {
        RunningSet runningSet(R"(etg 2

trigger "Hero dies" {
  events {
    object.did_die()
  }
  actions {
    player.take_inventory(player(1), event.object())
  }
}

trigger "Hero comes" {
  events {
    object.did_buy_item()
  }
  actions {
    player.give_inventory(player(1), event.object())
  }
}
)");
        runningSet.engineFunctionsMock.calls.clear();
        const FunctionId takeInventory = *builtInFunctionTable().findFunction("player.take_inventory");
        const FunctionId giveInventory = *builtInFunctionTable().findFunction("player.give_inventory");
        SECTION("the death: the player takes the dead hero's items") {
            CHECK(runningSet.raise("object.did_die", EventResponses{7}).triggerFailures.empty());
            const std::vector<EngineFunctionsMock::Call> expectedCalls{
                EngineFunctionsMock::CallCall{takeInventory, {101, 7}}};
            CHECK(runningSet.engineFunctionsMock.calls == expectedCalls);
        }
        SECTION("the next hero: the player gives him the items") {
            CHECK(runningSet.raise("object.did_buy_item", EventResponses{9}).triggerFailures.empty());
            const std::vector<EngineFunctionsMock::Call> expectedCalls{
                EngineFunctionsMock::CallCall{giveInventory, {101, 9}}};
            CHECK(runningSet.engineFunctionsMock.calls == expectedCalls);
        }
    }
    SECTION("object.select asks the engine with the object, also no object") {
        RunningSet runningSet(R"(etg 2

trigger "Hero comes" {
  events {
    object.did_buy_item()
  }
  actions {
    object.select(event.object())
    object.select(no_object())
  }
}
)");
        runningSet.engineFunctionsMock.calls.clear();
        CHECK(runningSet.raise("object.did_buy_item", EventResponses{9}).triggerFailures.empty());
        const FunctionId selectObject = *builtInFunctionTable().findFunction("object.select");
        const std::vector<EngineFunctionsMock::Call> expectedCalls{EngineFunctionsMock::CallCall{selectObject, {9}},
                                                                   EngineFunctionsMock::CallCall{selectObject, {0}}};
        CHECK(runningSet.engineFunctionsMock.calls == expectedCalls);
    }
    SECTION("player.did_gain_level runs its triggers with the player: they read its level and set its hero's health "
            "and damage") {
        RunningSet runningSet(R"(etg 2

variable object Hero = no_object()
variable integer Gained = 0

trigger "Hero grows" {
  events {
    player.did_gain_level()
  }
  conditions {
    event.player() == player(1)
  }
  actions {
    set Gained = Gained + 1
    object.set_max_health(Hero, 200 + 50 * (player.level(event.player()) - 1))
    object.set_damage_bonus(Hero, 10 * (player.level(event.player()) - 1))
  }
}
)");
        runningSet.engineFunctionsMock.playerLevels = {{101, 4}};
        runningSet.engineFunctionsMock.calls.clear();
        const FunctionId level = *builtInFunctionTable().findFunction("player.level");
        const FunctionId setMaxHealth = *builtInFunctionTable().findFunction("object.set_max_health");
        const FunctionId setDamageBonus = *builtInFunctionTable().findFunction("object.set_damage_bonus");
        EventResponses responses;
        SECTION("the hero's player") {
            responses.player = 101;
            CHECK(runningSet.raise("player.did_gain_level", responses).triggerFailures.empty());
            const std::vector<EngineFunctionsMock::Call> expectedCalls{
                EngineFunctionsMock::CallCall{level, {101}},
                EngineFunctionsMock::CallCall{setMaxHealth, {0, 350}},
                EngineFunctionsMock::CallCall{level, {101}},
                EngineFunctionsMock::CallCall{setDamageBonus, {0, 30}}};
            CHECK(runningSet.engineFunctionsMock.calls == expectedCalls);
            CHECK(runningSet.variable("Gained") == 1);
        }
        SECTION("another player") {
            responses.player = 102;
            CHECK(runningSet.raise("player.did_gain_level", responses).triggerFailures.empty());
            CHECK(runningSet.engineFunctionsMock.calls.empty());
            CHECK(runningSet.variable("Gained") == 0);
        }
        SECTION("a health out of its range stops the trigger before the call") {
            runningSet.engineFunctionsMock.playerLevels = {{101, -10}};
            responses.player = 101;
            CHECK_FALSE(runningSet.raise("player.did_gain_level", responses).triggerFailures.empty());
            const std::vector<EngineFunctionsMock::Call> expectedCalls{EngineFunctionsMock::CallCall{level, {101}}};
            CHECK(runningSet.engineFunctionsMock.calls == expectedCalls);
        }
    }
    SECTION("object.did_die of an enemy structure pays every player of the killer's alliance (a hero map's structure "
            "bounty): the triggers read the killer's player and give money") {
        RunningSet runningSet(R"(etg 2

variable integer StructureTeamBounty = 200
variable player BountyPlayer = player(1)

trigger "Structure bounty" {
  events {
    object.did_die()
  }
  conditions {
    object.is_structure(event.object())
  }
  actions {
    set BountyPlayer = object.controlling_player(event.killer())
    if BountyPlayer != object.controlling_player(event.object()) and not player.are_allies(BountyPlayer, object.controlling_player(event.object())) {
      if player(1) == BountyPlayer or player.are_allies(player(1), BountyPlayer) {
        player.add_money(player(1), StructureTeamBounty)
      }
      if player(2) == BountyPlayer or player.are_allies(player(2), BountyPlayer) {
        player.add_money(player(2), StructureTeamBounty)
      }
      if player(3) == BountyPlayer or player.are_allies(player(3), BountyPlayer) {
        player.add_money(player(3), StructureTeamBounty)
      }
    }
  }
}
)");
        // Players 1 and 2 are allies, 3 their enemy; the towers 31 (player 3's) and 52 (player 2's), the units 41
        // (player 1's) and 42 (player 3's).
        runningSet.engineFunctionsMock.alliances = {{101, 102}, {102, 101}};
        runningSet.engineFunctionsMock.controllingPlayers = {{31, 103}, {41, 101}, {42, 103}, {52, 102}};
        runningSet.engineFunctionsMock.structures = {31, 52};
        runningSet.engineFunctionsMock.calls.clear();
        const FunctionId isStructure = *builtInFunctionTable().findFunction("object.is_structure");
        const FunctionId controllingPlayer = *builtInFunctionTable().findFunction("object.controlling_player");
        const FunctionId areAllies = *builtInFunctionTable().findFunction("player.are_allies");
        const FunctionId addMoney = *builtInFunctionTable().findFunction("player.add_money");
        SECTION("player 1's unit destroys player 3's tower: players 1 and 2 get the bounty, 3 nothing") {
            CHECK(runningSet.objectDidDie(EventResponses{31, 41, 0, 1}).triggerFailures.empty());
            const std::vector<EngineFunctionsMock::Call> expectedCalls{
                EngineFunctionsMock::CallCall{isStructure, {31}},
                EngineFunctionsMock::CallCall{controllingPlayer, {41}},
                EngineFunctionsMock::CallCall{controllingPlayer, {31}},
                EngineFunctionsMock::CallCall{controllingPlayer, {31}},
                EngineFunctionsMock::CallCall{areAllies, {101, 103}},
                EngineFunctionsMock::CallCall{addMoney, {101, 200}},
                EngineFunctionsMock::CallCall{areAllies, {102, 101}},
                EngineFunctionsMock::CallCall{addMoney, {102, 200}},
                EngineFunctionsMock::CallCall{areAllies, {103, 101}}};
            CHECK(runningSet.engineFunctionsMock.calls == expectedCalls);
            CHECK(runningSet.variable("BountyPlayer") == 101);
        }
        SECTION("a structure destroyed by its own player's object pays nobody") {
            CHECK(runningSet.objectDidDie(EventResponses{31, 42, 0, 1}).triggerFailures.empty());
            const std::vector<EngineFunctionsMock::Call> expectedCalls{
                EngineFunctionsMock::CallCall{isStructure, {31}},
                EngineFunctionsMock::CallCall{controllingPlayer, {42}},
                EngineFunctionsMock::CallCall{controllingPlayer, {31}}};
            CHECK(runningSet.engineFunctionsMock.calls == expectedCalls);
        }
        SECTION("a structure destroyed by an ally's object pays nobody") {
            CHECK(runningSet.objectDidDie(EventResponses{52, 41, 0, 1}).triggerFailures.empty());
            const std::vector<EngineFunctionsMock::Call> expectedCalls{
                EngineFunctionsMock::CallCall{isStructure, {52}},
                EngineFunctionsMock::CallCall{controllingPlayer, {41}},
                EngineFunctionsMock::CallCall{controllingPlayer, {52}},
                EngineFunctionsMock::CallCall{controllingPlayer, {52}},
                EngineFunctionsMock::CallCall{areAllies, {101, 102}}};
            CHECK(runningSet.engineFunctionsMock.calls == expectedCalls);
        }
        SECTION("a structure with no killer (no player) pays nobody") {
            CHECK(runningSet.objectDidDie(EventResponses{31, 0, 0, 1}).triggerFailures.empty());
            const std::vector<EngineFunctionsMock::Call> expectedCalls{
                EngineFunctionsMock::CallCall{isStructure, {31}},
                EngineFunctionsMock::CallCall{controllingPlayer, {0}},
                EngineFunctionsMock::CallCall{controllingPlayer, {31}},
                EngineFunctionsMock::CallCall{controllingPlayer, {31}},
                EngineFunctionsMock::CallCall{areAllies, {-1, 103}},
                EngineFunctionsMock::CallCall{areAllies, {101, -1}},
                EngineFunctionsMock::CallCall{areAllies, {102, -1}},
                EngineFunctionsMock::CallCall{areAllies, {103, -1}}};
            CHECK(runningSet.engineFunctionsMock.calls == expectedCalls);
            CHECK(runningSet.variable("BountyPlayer") == -1);
        }
        SECTION("a unit killed pays no structure bounty") {
            CHECK(runningSet.objectDidDie(EventResponses{41, 42, 0, 1}).triggerFailures.empty());
            const std::vector<EngineFunctionsMock::Call> expectedCalls{
                EngineFunctionsMock::CallCall{isStructure, {41}}};
            CHECK(runningSet.engineFunctionsMock.calls == expectedCalls);
        }
    }
}
