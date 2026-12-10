#include "core/core_library.h"
#include "views/trigger_section_icon.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <algorithm>
#include <vector>

using namespace end_editor::client;

TEST_CASE("a trigger's text is colored by the core's own tokens", "[triggers][tokens]") {
    const CoreLibrary coreLibrary;
    const std::string text = "trigger \"Calm\" {\n  // quiet\n  actions {\n    TensionPoints = 10\n  }\n}\n";
    const auto tokens = coreLibrary.triggerTokens(text);
    REQUIRE_FALSE(tokens.empty());
    std::vector<std::string> kinds;
    for (const auto& token: tokens) {
        kinds.emplace_back(coreLibrary.triggerTokenKindName(token.kind));
    }
    CHECK(kinds.front() == "keyword");
    CHECK(text.substr(tokens.front().character_start, tokens.front().character_length) == "trigger");
    CHECK(kinds.at(1) == "text");
    CHECK(std::find(kinds.begin(), kinds.end(), "comment") != kinds.end());
    CHECK(std::find(kinds.begin(), kinds.end(), "number") != kinds.end());
    CHECK(coreLibrary.triggerTokens("").empty());
    // More tokens than the first guess of the buffer: all of them come back.
    std::string many;
    for (int index = 0; index < 200; ++index) {
        many += "1 ";
    }
    CHECK(coreLibrary.triggerTokens(many).size() == 200);
}

TEST_CASE("the trigger sections have the other clients' icons", "[triggers]") {
    CHECK(triggerSectionIcon("events") == "🚩");
    CHECK(triggerSectionIcon("conditions") == "❓");
    CHECK(triggerSectionIcon("actions") == "⚡");
    CHECK(triggerSectionIcon("then").empty());
}
