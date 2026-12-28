// The END trigger runtime errors of a test play as the editor reads them from the game's output
// (END-TRIGGERS-DESIGN.md 9.9, 10.3): TriggerErrorLineParser on good lines, UTF-8 names and
// malformed lines (refused, never half read), and PlayLogReader following a growing log.
#include "play/play_log_reader.h"
#include "play/trigger_error_line_parser.h"
#include "temporary_folder.h"

#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <vector>

using namespace end_editor;
using namespace end_editor_tests;

namespace {
    PlayTriggerError read(std::string_view line) {
        const TriggerErrorLineParser triggerErrorLineParser;
        auto triggerErrorLineResult = triggerErrorLineParser.parse(line);
        INFO(line);
        if (const auto* triggerErrorLineRefusal = std::get_if<TriggerErrorLineRefusal>(&triggerErrorLineResult)) {
            FAIL(triggerErrorLineRefusal->reason);
        }
        return std::get<PlayTriggerError>(triggerErrorLineResult);
    }

    std::string refusal(std::string_view line) {
        const TriggerErrorLineParser triggerErrorLineParser;
        const auto triggerErrorLineResult = triggerErrorLineParser.parse(line);
        INFO(line);
        REQUIRE(std::holds_alternative<TriggerErrorLineRefusal>(triggerErrorLineResult));
        return std::get<TriggerErrorLineRefusal>(triggerErrorLineResult).reason;
    }

    // The line of design 9.9.
    constexpr std::string_view designLine =
        R"(TRIGGER_ERROR frame=300 trigger="Overflows" path=actions/0 line=7 column=15 length=10 kind=overflow )"
        R"x(message="Trigger \"Overflows\" failed: integer overflow in actions/0 (Big + 1000: 2147483000 + 1000)")x";

    void append(const std::filesystem::path& path, std::string_view text) {
        std::ofstream(path, std::ios::binary | std::ios::app) << text;
    }

    std::vector<std::string> readLines(PlayLogReader& playLogReader, bool ended) {
        std::vector<std::string> lines;
        playLogReader.read(ended, [&](std::string_view line) {
            lines.emplace_back(line);
        });
        return lines;
    }
}

TEST_CASE("Play errors: a TRIGGER_ERROR line reads into its fields") {
    const auto playTriggerError = read(designLine);
    CHECK(playTriggerError.frame == 300);
    CHECK(playTriggerError.triggerName == "Overflows");
    CHECK(playTriggerError.linePath == "actions/0");
    CHECK(playTriggerError.line == 7);
    CHECK(playTriggerError.column == 15);
    CHECK(playTriggerError.length == 10);
    CHECK(playTriggerError.runtimeErrorKind == etg::RuntimeErrorKind::overflow);
    CHECK(playTriggerError.message ==
          "Trigger \"Overflows\" failed: integer overflow in actions/0 (Big + 1000: 2147483000 + 1000)");

    // A Windows log's \r, every kind, a start value's empty trigger, a nested path.
    CHECK(read(std::string(designLine) + "\r") == playTriggerError);
    const std::vector<std::pair<std::string_view, etg::RuntimeErrorKind>> kinds{
        {"overflow", etg::RuntimeErrorKind::overflow},
        {"division_by_zero", etg::RuntimeErrorKind::divisionByZero},
        {"out_of_range", etg::RuntimeErrorKind::outOfRange},
        {"no_such_entry", etg::RuntimeErrorKind::noSuchEntry},
        {"instruction_budget", etg::RuntimeErrorKind::instructionBudget},
        {"event_depth", etg::RuntimeErrorKind::eventDepth},
        {"too_many_waits", etg::RuntimeErrorKind::tooManyWaits}};
    for (const auto& [name, runtimeErrorKind]: kinds) {
        const auto kindError = read(
            "TRIGGER_ERROR frame=1 trigger=\"\" path=variables/2 line=1 column=1 length=1 kind=" + std::string(name) +
            " message=\"m\"");
        CHECK(kindError.runtimeErrorKind == runtimeErrorKind);
        CHECK(kindError.triggerName.empty());
        CHECK(kindError.linePath == "variables/2");
    }
    const auto nested =
        read(R"(TRIGGER_ERROR frame=4294967295 trigger="T" path=actions/2/then/0/else/1 line=2147483647 )"
             R"(column=0 length=0 kind=division_by_zero message="")");
    CHECK(nested.frame == 4294967295u);
    CHECK(nested.linePath == "actions/2/then/0/else/1");
    CHECK(nested.line == 2147483647);
    CHECK(nested.message.empty());

    // Fields in another order, extra spaces and fields of a later game are fine.
    const auto reordered = read(R"(TRIGGER_ERROR  kind=overflow message="M" seed=7 note="a \"b\"" frame=3 )"
                                R"(trigger="T" path=actions/0 line=1 column=2 length=3 )");
    CHECK(reordered.frame == 3);
    CHECK(reordered.message == "M");
    CHECK(reordered.length == 3);
}

TEST_CASE("Play errors: UTF-8 names and the text form's escapes") {
    const auto playTriggerError =
        read("TRIGGER_ERROR frame=9 trigger=\"Нефть «доход» \\\"x\\\" \\\\ 石油\" "
             "path=conditions/0 line=3 column=5 length=4 kind=out_of_range "
             "message=\"Trigger \\\"Нефть «доход» \\\\\\\"x\\\\\\\" \\\\\\\\ 石油\\\" failed\"");
    CHECK(playTriggerError.triggerName == "Нефть «доход» \"x\" \\ 石油");
    CHECK(playTriggerError.message == "Trigger \"Нефть «доход» \\\"x\\\" \\\\ 石油\" failed");
    CHECK(playTriggerError.linePath == "conditions/0");
    CHECK(refusal("TRIGGER_ERROR frame=9 trigger=\"\xC3\x28\" path=actions/0 line=1 column=1 length=1 kind=overflow "
                  "message=\"m\"") == "the text of trigger is not UTF-8");
    CHECK(refusal("TRIGGER_ERROR frame=9 trigger=\"T\" path=actions/0 line=1 column=1 length=1 kind=overflow "
                  "message=\"\xED\xA0\x80\"") == "the text of message is not UTF-8");
}

TEST_CASE("Play errors: malformed lines are refused, never half read") {
    CHECK(refusal("") == "not a TRIGGER_ERROR line");
    CHECK(refusal("TEST_MAP ok frames=2430") == "not a TRIGGER_ERROR line");
    CHECK(refusal("TRIGGER_ERROR") == "not a TRIGGER_ERROR line");
    CHECK(refusal(" TRIGGER_ERROR frame=1") == "not a TRIGGER_ERROR line");
    CHECK(refusal("TRIGGER_ERROR ") == "no field frame");
    // The line cut anywhere.
    for (std::size_t length = std::string_view("TRIGGER_ERROR ").size(); length < designLine.size(); ++length) {
        INFO(length);
        CHECK_FALSE(refusal(designLine.substr(0, length)).empty());
    }
    const std::string tail = " path=actions/0 line=1 column=1 length=1 kind=overflow message=\"m\"";
    CHECK(refusal("TRIGGER_ERROR frame=-1 trigger=\"T\"" + tail) == "the field frame is not a number");
    CHECK(refusal("TRIGGER_ERROR frame=+1 trigger=\"T\"" + tail) == "the field frame is not a number");
    CHECK(refusal("TRIGGER_ERROR frame=4294967296 trigger=\"T\"" + tail) == "the field frame is not a number");
    CHECK(refusal("TRIGGER_ERROR frame=12x trigger=\"T\"" + tail) == "the field frame is not a number");
    CHECK(refusal("TRIGGER_ERROR frame= trigger=\"T\"" + tail) == "the field frame is not a number");
    CHECK(refusal("TRIGGER_ERROR frame=\"1\" trigger=\"T\"" + tail) == "the field frame is quoted");
    CHECK(refusal("TRIGGER_ERROR frame=1 trigger=T" + tail) == "the field trigger is not a quoted text");
    CHECK(refusal("TRIGGER_ERROR frame=1 trigger=\"T" + tail) ==
          "no space after the text of trigger");  // closed by the message's first quote
    CHECK(refusal("TRIGGER_ERROR frame=1 trigger=\"T\\n\"" + tail) ==
          "the text of trigger is not closed or has a bad escape");
    CHECK(refusal("TRIGGER_ERROR frame=1 trigger=\"T\"x" + tail) == "no space after the text of trigger");
    CHECK(refusal("TRIGGER_ERROR frame=1 frame=2 trigger=\"T\"" + tail) == "the field frame twice");
    CHECK(refusal("TRIGGER_ERROR frame=1 trigger=\"T\" path=actions/0 line=2147483648 column=1 length=1 "
                  "kind=overflow message=\"m\"") == "the field line is too large");
    CHECK(refusal("TRIGGER_ERROR frame=1 trigger=\"T\" path=actions/0 line=1 column=1 length=1 kind=crash "
                  "message=\"m\"") == "no error kind crash");
    CHECK(refusal("TRIGGER_ERROR frame=1 trigger=\"T\" path=actions/0 line=1 column=1 length=1 kind=overflow") ==
          "no field message");
    CHECK(refusal("TRIGGER_ERROR frame=1 =2 trigger=\"T\"" + tail) == "a field without a name and '='");
    CHECK(refusal("TRIGGER_ERROR frame trigger=\"T\"" + tail) == "a field without a name and '='");
    CHECK(refusal("TRIGGER_ERROR frame=1 trigger=\"T\" path=actions/0 line=1 column=1 length=1 kind=overflow "
                  "message=\"m") == "the text of message is not closed or has a bad escape");
    CHECK(refusal("TRIGGER_ERROR frame=1 trigger=\"T\" path=actions/0 line=1 column=1 length=1 kind=overflow "
                  "message=\"m\\") == "the text of message is not closed or has a bad escape");
}

TEST_CASE("Play errors: the log is followed as it grows, a whole line at a time") {
    TemporaryFolder temporaryFolder("play-log-reader");
    const auto path = temporaryFolder.path() / "play.log";
    PlayLogReader playLogReader;
    CHECK_FALSE(playLogReader.following());
    CHECK(readLines(playLogReader, false).empty());
    playLogReader.follow(path.string());
    CHECK(playLogReader.following());
    CHECK(readLines(playLogReader, false).empty());  // not written yet

    append(path, "first\r\nsec");
    CHECK(readLines(playLogReader, false) == std::vector<std::string>{"first\r"});
    CHECK(readLines(playLogReader, false).empty());  // the second line is not whole yet
    append(path, "ond\n\nthird");
    CHECK(readLines(playLogReader, false) == std::vector<std::string>{"second", ""});
    // The game ended: its last line is whole without a line break.
    CHECK(readLines(playLogReader, true) == std::vector<std::string>{"third"});
    CHECK(readLines(playLogReader, true).empty());

    // A line longer than the longest one read is skipped, up to its line break, also across reads.
    append(path, std::string(PlayLogReader::longestLine + 1, 'x'));
    CHECK(readLines(playLogReader, false).empty());
    append(path, "yyy\nafter\n");
    CHECK(readLines(playLogReader, false) == std::vector<std::string>{"after"});

    // Written again from its start (a new test play): read again from there.
    std::ofstream(path, std::ios::binary | std::ios::trunc) << "new\n";
    CHECK(readLines(playLogReader, false) == std::vector<std::string>{"new"});

    // A large log is read a part per read.
    std::string many;
    for (int index = 0; index < 100000; ++index) {
        many += "line " + std::to_string(index) + " of a long log\n";
    }
    REQUIRE(many.size() > PlayLogReader::readSize);
    append(path, many);
    std::size_t lineCount = 0;
    int reads = 0;
    bool more = true;
    while (more) {
        more = playLogReader.read(false, [&](std::string_view) {
            ++lineCount;
        });
        ++reads;
    }
    CHECK(lineCount == 100000);
    CHECK(reads >= 2);

    playLogReader.stop();
    CHECK_FALSE(playLogReader.following());
}
