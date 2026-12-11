// The END triggers chunk of a save game outlives new builds (END-TRIGGERS-DESIGN.md 9.13): records of named fields
// (SavedRecordsCodec, SavedProcessRecords), one migration per save version run as a chain (SavedProcessMigrator), and
// what the save does not hold takes the new game's value (ProcessMapper::restore). The owner, 11/12/2026: when the
// set of END triggers changed, his old saves broke; a new kind of trigger or an added field must never make an old
// save unloadable, and what a build does not know must be refused with a clear message, not a crash or garbage.
#include "end_triggers/checker.h"
#include "end_triggers/compiler.h"
#include "end_triggers/parser.h"
#include "end_triggers/process_mapper.h"
#include "end_triggers/program_writer.h"
#include "end_triggers/saved_process_migrator.h"
#include "end_triggers/saved_process_records.h"
#include "end_triggers/saved_process_version.h"
#include "end_triggers/saved_records_codec.h"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

using namespace etg;

namespace {
    // The trigger set of the build that saved: one variable, two triggers.
    constexpr std::string_view setBefore = R"(etg 1

variable integer Score = 0

trigger "Count" {
  events {
    time.every(30)
  }
  actions {
    set Score = Score + 1
  }
}

trigger "Reset" initially_off {
  events {
    time.every(900)
  }
  actions {
    set Score = 0
  }
}
)";

    // The same set after it changed: a new variable and a new trigger (a new kind of trigger, its event
    // object.did_die) between the old ones.
    constexpr std::string_view setAfter = R"(etg 1

variable integer Score = 0
variable integer Bonus = 5

trigger "Count" {
  events {
    time.every(30)
  }
  actions {
    set Score = Score + 1
  }
}

trigger "Deaths" initially_off {
  events {
    object.did_die()
  }
  actions {
    set Bonus = Bonus + 1
  }
}

trigger "Reset" initially_off {
  events {
    time.every(900)
  }
  actions {
    set Score = 0
  }
}
)";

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

    // The process a new game of the program starts with after its initialization: Bonus starts at 5, every
    // trigger on or off as the set says.
    Process newGame(const Program& program) {
        Process process;
        process.variableValues.assign(program.programVariables.size(), 0);
        for (std::size_t index = 0; index < program.programVariables.size(); ++index) {
            if (program.programVariables.at(index).name == "Bonus") {
                process.variableValues.at(index) = 5;
            }
        }
        for (const ProgramTrigger& programTrigger: program.programTriggers) {
            process.triggerStates.push_back(TriggerState{programTrigger.initiallyOn, std::nullopt});
        }
        return process;
    }

    // The set before the change in the middle of a game: Score 12, "Count" switched off, "Reset" switched on and
    // failed (overflow at frame 600), the map initialization done.
    Process playedBefore(const Program& program) {
        Process process = newGame(program);
        process.variableValues.at(variableIndex(program, "Score")) = 12;
        process.triggerStates.at(triggerIndex(program, "Count")).on = false;
        TriggerState& reset = process.triggerStates.at(triggerIndex(program, "Reset"));
        reset.on = true;
        reset.failure = RuntimeError{RuntimeErrorKind::overflow, 600, 0, 7, -2};
        process.mapInitialized = true;
        return process;
    }

    // The save chunk's bytes as the saving build writes them (EndTriggers::xfer, save version 4).
    std::string savedBytes(const Program& program, const Process& process) {
        const SavedProcess savedProcess = ProcessMapper().save(program, ProgramWriter().hash(program), process);
        return SavedRecordsCodec().encode(SavedProcessRecords().records(savedProcess));
    }

    // What a load does with a chunk of the given version's records (EndTriggers::xfer): migrate, name, restore.
    std::variant<RestoredProcess, SaveRefusal>
    loaded(std::vector<SavedRecord> savedRecords, std::uint32_t version, const Program& program) {
        std::variant<std::vector<SavedRecord>, SaveRefusal> migrated =
            SavedProcessMigrator().migrate(std::move(savedRecords), version, program);
        if (const auto* saveRefusal = std::get_if<SaveRefusal>(&migrated)) {
            return *saveRefusal;
        }
        std::variant<SavedProcess, SaveRefusal> named =
            SavedProcessRecords().savedProcess(std::get<std::vector<SavedRecord>>(migrated));
        if (const auto* saveRefusal = std::get_if<SaveRefusal>(&named)) {
            return *saveRefusal;
        }
        std::variant<RestoredProcess, std::string> restored = ProcessMapper().restore(program,
                                                                                      ProgramWriter().hash(program),
                                                                                      std::get<SavedProcess>(named),
                                                                                      newGame(program));
        if (const auto* problem = std::get_if<std::string>(&restored)) {
            return SaveRefusal{SaveRefusalKind::notMapped, *problem};
        }
        return std::get<RestoredProcess>(restored);
    }

    std::variant<RestoredProcess, SaveRefusal>
    loadedBytes(std::string_view bytes, std::uint32_t version, const Program& program) {
        std::variant<std::vector<SavedRecord>, SaveRefusal> decoded = SavedRecordsCodec().decode(bytes);
        if (const auto* saveRefusal = std::get_if<SaveRefusal>(&decoded)) {
            return *saveRefusal;
        }
        return loaded(std::get<std::vector<SavedRecord>>(decoded), version, program);
    }

    RestoredProcess restoredProcess(const std::variant<RestoredProcess, SaveRefusal>& result) {
        if (const auto* saveRefusal = std::get_if<SaveRefusal>(&result)) {
            FAIL(saveRefusal->reason);
        }
        return std::get<RestoredProcess>(result);
    }

    SaveRefusal refusal(const std::variant<RestoredProcess, SaveRefusal>& result) {
        REQUIRE(std::holds_alternative<SaveRefusal>(result));
        return std::get<SaveRefusal>(result);
    }

    std::string hexadecimal(std::string_view bytes) {
        constexpr std::string_view digits = "0123456789abcdef";
        std::string text;
        for (const char byte: bytes) {
            text += digits.at(static_cast<std::uint8_t>(byte) >> 4);
            text += digits.at(static_cast<std::uint8_t>(byte) & 0x0F);
        }
        return text;
    }

    std::string fromHexadecimal(std::string_view text) {
        std::string bytes;
        for (std::size_t index = 0; index + 1 < text.size(); index += 2) {
            bytes += static_cast<char>(std::stoi(std::string(text.substr(index, 2)), nullptr, 16));
        }
        return bytes;
    }

    // A chunk of save version 4 as it is written: the records of a hand-made process (no game content).
    SavedProcess goldenProcess() {
        SavedProcess savedProcess;
        savedProcess.programHash = "ab12";
        savedProcess.mapInitialized = true;
        savedProcess.variables.push_back(SavedVariable{"Score", ValueType::integer, -3});
        SavedTrigger reset;
        reset.name = "Reset";
        reset.on = false;
        reset.failure = SavedFailure{RuntimeErrorKind::divisionByZero, 600, 4, "actions/0", 7, -2};
        savedProcess.triggers.push_back(reset);
        return savedProcess;
    }

    // Its bytes, written once by this build and kept: every later build must read them the same.
    constexpr std::string_view goldenBytes =
        "030000000700000070726f63657373020000000c00000070726f6772616d5f686173687404000000616231320f000000"
        "6d61705f696e697469616c697a65646201080000007661726961626c6503000000040000006e616d6574050000005363"
        "6f726504000000747970657407000000696e74656765720500000076616c756569fdffffffffffffff07000000747269"
        "6767657208000000040000006e616d6574050000005265736574020000006f6e62000c0000006661696c7572655f6b69"
        "6e6474100000006469766973696f6e5f62795f7a65726f0d0000006661696c7572655f6672616d656958020000000000"
        "00130000006661696c7572655f696e737472756374696f6e690400000000000000110000006661696c7572655f6c696e"
        "655f706174687409000000616374696f6e732f30150000006661696c7572655f66697273745f6f706572616e64690700"
        "000000000000160000006661696c7572655f7365636f6e645f6f706572616e6469feffffffffffffff";

    SavedRecord* findRecord(std::vector<SavedRecord>& savedRecords, std::string_view kind, std::string_view name) {
        for (SavedRecord& savedRecord: savedRecords) {
            if (savedRecord.kind != kind) {
                continue;
            }
            for (const SavedField& savedField: savedRecord.savedFields) {
                const auto* text = std::get_if<std::string>(&savedField.savedValue);
                if (savedField.name == "name" && text != nullptr && *text == name) {
                    return &savedRecord;
                }
            }
        }
        FAIL("no " + std::string(kind) + " record " + std::string(name));
        return nullptr;
    }
}

TEST_CASE(
    "END triggers save: a save made before the trigger set changed loads; what it lacks takes the new game's value",
    "[end_triggers][save]") {
    const Program before = compiledSet(setBefore);
    const Program after = compiledSet(setAfter);
    REQUIRE(ProgramWriter().hash(before) != ProgramWriter().hash(after));
    const std::string bytes = savedBytes(before, playedBefore(before));

    const RestoredProcess restored = restoredProcess(loadedBytes(bytes, savedProcessVersion, after));
    const Process& process = restored.process;
    CHECK(process.variableValues.at(variableIndex(after, "Score")) == 12);
    CHECK(process.variableValues.at(variableIndex(after, "Bonus")) == 5);
    CHECK_FALSE(process.triggerStates.at(triggerIndex(after, "Count")).on);
    CHECK_FALSE(process.triggerStates.at(triggerIndex(after, "Deaths")).on);
    CHECK_FALSE(process.triggerStates.at(triggerIndex(after, "Deaths")).failure);
    const TriggerState& reset = process.triggerStates.at(triggerIndex(after, "Reset"));
    CHECK(reset.on);
    REQUIRE(reset.failure);
    CHECK(reset.failure->runtimeErrorKind == RuntimeErrorKind::overflow);
    CHECK(reset.failure->frame == 600);
    CHECK(process.mapInitialized);
    CHECK(restored.newGameValues == std::vector<std::string>{"the variable \"Bonus\"", "the trigger \"Deaths\""});
}

TEST_CASE("END triggers save: the same build's save comes back exactly", "[end_triggers][save]") {
    const Program program = compiledSet(setBefore);
    const Process played = playedBefore(program);
    const RestoredProcess restored =
        restoredProcess(loadedBytes(savedBytes(program, played), savedProcessVersion, program));
    CHECK(restored.process == played);
    CHECK(restored.newGameValues.empty());
}

TEST_CASE("END triggers save: the version 4 format stays readable (a golden chunk)", "[end_triggers][save]") {
    const std::vector<SavedRecord> records = SavedProcessRecords().records(goldenProcess());
    const std::string written = SavedRecordsCodec().encode(records);
    INFO("written now: " << hexadecimal(written));
    CHECK(hexadecimal(written) == goldenBytes);

    std::variant<std::vector<SavedRecord>, SaveRefusal> decoded =
        SavedRecordsCodec().decode(fromHexadecimal(goldenBytes));
    REQUIRE(std::holds_alternative<std::vector<SavedRecord>>(decoded));
    CHECK(std::get<std::vector<SavedRecord>>(decoded) == records);
    std::variant<SavedProcess, SaveRefusal> named =
        SavedProcessRecords().savedProcess(std::get<std::vector<SavedRecord>>(decoded));
    REQUIRE(std::holds_alternative<SavedProcess>(named));
    CHECK(std::get<SavedProcess>(named) == goldenProcess());
}

TEST_CASE("END triggers save: a field added later is only missing from an older save", "[end_triggers][save]") {
    const Program program = compiledSet(setBefore);
    std::vector<SavedRecord> records =
        SavedProcessRecords().records(ProcessMapper().save(program, "another", playedBefore(program)));
    // A save that has no "on" for Count and no value or type for Score (as if those fields came later).
    std::vector<SavedField>& count = findRecord(records, "trigger", "Count")->savedFields;
    std::erase_if(count, [](const SavedField& savedField) {
        return savedField.name == "on";
    });
    std::vector<SavedField>& score = findRecord(records, "variable", "Score")->savedFields;
    std::erase_if(score, [](const SavedField& savedField) {
        return savedField.name != "name";
    });

    const RestoredProcess restored = restoredProcess(loaded(records, savedProcessVersion, program));
    CHECK(restored.process.triggerStates.at(triggerIndex(program, "Count")).on);
    CHECK(restored.process.variableValues.at(variableIndex(program, "Score")) == 0);
    CHECK(restored.newGameValues ==
          std::vector<std::string>{"the value of the variable \"Score\"", "the on/off state of the trigger \"Count\""});
}

TEST_CASE("END triggers save: what this build does not know is refused with a clear message", "[end_triggers][save]") {
    const Program program = compiledSet(setBefore);
    const std::vector<SavedRecord> records = SavedProcessRecords().records(
        ProcessMapper().save(program, ProgramWriter().hash(program), playedBefore(program)));
    const std::string unknownMessage =
        "This save holds END trigger data this version of END does not know, so it cannot be loaded.";

    SECTION("a record kind a newer build added") {
        std::vector<SavedRecord> newer = records;
        newer.push_back(SavedRecord{"timer", {SavedField{"name", std::string("Countdown")}}});
        const SaveRefusal saveRefusal = refusal(loaded(newer, savedProcessVersion, program));
        CHECK(saveRefusal.saveRefusalKind == SaveRefusalKind::unknownContent);
        CHECK(saveRefusal.reason == "the END triggers records hold a \"timer\" record, which this build does not know");
        CHECK(saveRefusal.playerMessage() == unknownMessage);
    }
    SECTION("a field a newer build added") {
        std::vector<SavedRecord> newer = records;
        findRecord(newer, "trigger", "Count")->savedFields.push_back(SavedField{"runs", std::int64_t{3}});
        const SaveRefusal saveRefusal = refusal(loaded(newer, savedProcessVersion, program));
        CHECK(saveRefusal.saveRefusalKind == SaveRefusalKind::unknownContent);
        CHECK(saveRefusal.reason == "the record \"trigger\" has the field \"runs\", which this build does not know");
        CHECK(saveRefusal.playerMessage() == unknownMessage);
    }
    SECTION("a value type a newer build added") {
        std::vector<SavedRecord> newer = records;
        for (SavedField& savedField: findRecord(newer, "variable", "Score")->savedFields) {
            if (savedField.name == "type") {
                savedField.savedValue = std::string("vector");
            }
        }
        const SaveRefusal saveRefusal = refusal(loaded(newer, savedProcessVersion, program));
        CHECK(saveRefusal.saveRefusalKind == SaveRefusalKind::unknownContent);
        CHECK(saveRefusal.reason == "the variable \"Score\" has the type \"vector\", which this build does not know");
    }
    SECTION("a runtime error a newer build added") {
        std::vector<SavedRecord> newer = records;
        for (SavedField& savedField: findRecord(newer, "trigger", "Reset")->savedFields) {
            if (savedField.name == "failure_kind") {
                savedField.savedValue = std::string("stack_overflow");
            }
        }
        const SaveRefusal saveRefusal = refusal(loaded(newer, savedProcessVersion, program));
        CHECK(saveRefusal.saveRefusalKind == SaveRefusalKind::unknownContent);
        CHECK(saveRefusal.reason ==
              "the trigger \"Reset\" failed with \"stack_overflow\", a runtime error this build does not know");
    }
    SECTION("a newer save version") {
        const SaveRefusal saveRefusal = refusal(loaded(records, savedProcessVersion + 1, program));
        CHECK(saveRefusal.saveRefusalKind == SaveRefusalKind::newerVersion);
        CHECK(saveRefusal.playerMessage() ==
              "This save was made by a newer version of END and cannot be loaded by this one.");
    }
    SECTION("version 1, written only by dev builds") {
        CHECK(refusal(loaded(records, 1, program)).saveRefusalKind == SaveRefusalKind::olderVersion);
    }
    SECTION("a trigger only the save has") {
        std::vector<SavedRecord> other = records;
        other.push_back(SavedRecord{"trigger", {SavedField{"name", std::string("Gone")}, SavedField{"on", true}}});
        const SaveRefusal saveRefusal = refusal(loaded(other, savedProcessVersion, program));
        CHECK(saveRefusal.saveRefusalKind == SaveRefusalKind::notMapped);
        CHECK(saveRefusal.reason == "the save's trigger \"Gone\" is not in its trigger set compiled now");
        CHECK(saveRefusal.playerMessage() ==
              "This save's END trigger state does not fit its map's triggers, so it cannot be loaded.");
    }
    SECTION("damaged bytes") {
        const std::string bytes = SavedRecordsCodec().encode(records);
        const SaveRefusal cut = refusal(loadedBytes(bytes.substr(0, bytes.size() - 3), savedProcessVersion, program));
        CHECK(cut.saveRefusalKind == SaveRefusalKind::damaged);
        CHECK(cut.playerMessage() == "This save's END trigger data is damaged, so it cannot be loaded.");
        const SaveRefusal longer = refusal(loadedBytes(bytes + "x", savedProcessVersion, program));
        CHECK(longer.reason == "the END triggers records: 1 bytes after the last record");
        CHECK(refusal(loadedBytes(std::string("\xff\xff\xff\x7f", 4), savedProcessVersion, program)).saveRefusalKind ==
              SaveRefusalKind::damaged);
    }
    SECTION("a field of the wrong type") {
        std::vector<SavedRecord> wrong = records;
        for (SavedField& savedField: findRecord(wrong, "trigger", "Count")->savedFields) {
            if (savedField.name == "on") {
                savedField.savedValue = std::int64_t{1};
            }
        }
        const SaveRefusal saveRefusal = refusal(loaded(wrong, savedProcessVersion, program));
        CHECK(saveRefusal.saveRefusalKind == SaveRefusalKind::damaged);
        CHECK(saveRefusal.reason == "the record \"trigger\": the field \"on\" is not a boolean");
    }
}

TEST_CASE("END triggers save: a version 3 save (enumerations by number) migrates to the names",
          "[end_triggers][save]") {
    const Program program = compiledSet(setBefore);
    const Process played = playedBefore(program);
    const std::string hash = ProgramWriter().hash(program);
    const SavedProcess savedProcess = ProcessMapper().save(program, hash, played);

    std::variant<std::vector<SavedRecord>, SaveRefusal> migrated =
        SavedProcessMigrator().migrate(SavedProcessRecords().version3Records(savedProcess), 3, program);
    REQUIRE(std::holds_alternative<std::vector<SavedRecord>>(migrated));
    CHECK(std::get<std::vector<SavedRecord>>(migrated) == SavedProcessRecords().records(savedProcess));
    CHECK(restoredProcess(loaded(SavedProcessRecords().version3Records(savedProcess), 3, program)).process == played);

    SECTION("a number outside version 3's enumeration is damage") {
        SavedProcess broken = savedProcess;
        broken.triggers.at(triggerIndex(program, "Reset")).failure->runtimeErrorKind =
            static_cast<RuntimeErrorKind>(200);
        const SaveRefusal saveRefusal = refusal(loaded(SavedProcessRecords().version3Records(broken), 3, program));
        CHECK(saveRefusal.saveRefusalKind == SaveRefusalKind::damaged);
    }
}

TEST_CASE("END triggers save: a version 2 save (by place) runs the chain 2 to 3 to 4", "[end_triggers][save]") {
    const Program program = compiledSet(setBefore);
    const std::string hash = ProgramWriter().hash(program);
    const Process played = playedBefore(program);

    SECTION("the same program: everything as saved") {
        const RestoredProcess restored =
            restoredProcess(loaded(SavedProcessRecords().version2Records(hash, played), 2, program));
        CHECK(restored.process == played);
    }
    SECTION("another build's program: the values and states by place, the failed mark at its trigger") {
        const RestoredProcess restored =
            restoredProcess(loaded(SavedProcessRecords().version2Records("another", played), 2, program));
        CHECK(restored.process.variableValues == played.variableValues);
        CHECK(restored.process.mapInitialized);
        CHECK_FALSE(restored.process.triggerStates.at(triggerIndex(program, "Count")).on);
        const std::uint32_t reset = triggerIndex(program, "Reset");
        REQUIRE(restored.process.triggerStates.at(reset).failure);
        const RuntimeError& failure = *restored.process.triggerStates.at(reset).failure;
        CHECK(failure.runtimeErrorKind == RuntimeErrorKind::overflow);
        CHECK(failure.frame == 600);
        CHECK(failure.firstOperand == 7);
        CHECK(failure.secondOperand == -2);
        CHECK(
            program.instructionSources.at(program.instructions.at(failure.instructionIndex).sourceIndex).triggerIndex ==
            reset);
    }
    SECTION("other counts: refused with the reason") {
        Process shorter = played;
        shorter.variableValues.pop_back();
        const SaveRefusal saveRefusal =
            refusal(loaded(SavedProcessRecords().version2Records("another", shorter), 2, program));
        CHECK(saveRefusal.saveRefusalKind == SaveRefusalKind::notMapped);
        CHECK(saveRefusal.reason == "the save has 0 variables, its trigger set compiled now has 1");
    }
}
