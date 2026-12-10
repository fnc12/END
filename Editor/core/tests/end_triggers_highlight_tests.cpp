// The text form's colors (etg::Highlighter, the C ABI's end_editor_trigger_tokens): every kind of
// token, names told apart by the function table, a half-typed text read to its end with its
// unreadable pieces as errors, the three units of a token's place (UTF-8, UTF-16, characters), line
// breaks of both kinds, and the C ABI's buffer contract.
#include "end_editor/editor_core_c.h"
#include "end_triggers/highlighter.h"
#include "end_triggers/parser.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace etg;

namespace {
    const Highlighter highlighter;

    // Each token as its text and kind name: "set:keyword".
    std::vector<std::string> described(std::string_view text) {
        std::vector<std::string> result;
        for (const HighlightToken& highlightToken: highlighter.highlight(text)) {
            result.push_back(std::string(text.substr(highlightToken.byteStart, highlightToken.byteLength)) + ":" +
                             std::string(highlightKindName(highlightToken.highlightKind)));
        }
        return result;
    }

    using Lines = std::vector<std::string>;
}

TEST_CASE("Highlighter: a whole trigger, every kind of token", "[end_triggers][highlight]") {
    constexpr std::string_view text = R"(etg 1
variable integer Count = 0
variable area Gate = area("Gate")
initial DepositAmount[object_type("TechOilDerrick")] = 150
// before the trigger
trigger "First shot" initially_off {
  events {
    object.did_die()
  }
  conditions {
    object.is_structure(event.object()) and not (Count >= 3)
  }
  actions {
    set Count = Count &+ 1; message.all("shot \"one\"")
    if Count % 2 == 0 {
      oil.set_income(start_player(1), -5)
    } else {
      trigger.enable(trigger("Next"), true)
    }
  }
}
)";
    // The highlighter reads what the parser reads.
    REQUIRE(std::holds_alternative<Spanned<TriggerMap>>(Parser().parseTriggerMap(text)));
    CHECK(described(text) == Lines{
                                 "etg:keyword",
                                 "1:number",
                                 "variable:keyword",
                                 "integer:type",
                                 "Count:variable",
                                 "=:operator",
                                 "0:number",
                                 "variable:keyword",
                                 "area:type",
                                 "Gate:variable",
                                 "=:operator",
                                 "area:function",
                                 "(:punctuation",
                                 "\"Gate\":text",
                                 "):punctuation",
                                 "initial:keyword",
                                 "DepositAmount:predefined_variable",
                                 "[:punctuation",
                                 "object_type:function",
                                 "(:punctuation",
                                 "\"TechOilDerrick\":text",
                                 "):punctuation",
                                 "]:punctuation",
                                 "=:operator",
                                 "150:number",
                                 "// before the trigger:comment",
                                 "trigger:keyword",
                                 "\"First shot\":text",
                                 "initially_off:keyword",
                                 "{:punctuation",
                                 "events:keyword",
                                 "{:punctuation",
                                 "object.did_die:event",
                                 "(:punctuation",
                                 "):punctuation",
                                 "}:punctuation",
                                 "conditions:keyword",
                                 "{:punctuation",
                                 "object.is_structure:condition",
                                 "(:punctuation",
                                 "event.object:function",
                                 "(:punctuation",
                                 "):punctuation",
                                 "):punctuation",
                                 "and:keyword",
                                 "not:keyword",
                                 "(:punctuation",
                                 "Count:variable",
                                 ">=:operator",
                                 "3:number",
                                 "):punctuation",
                                 "}:punctuation",
                                 "actions:keyword",
                                 "{:punctuation",
                                 "set:keyword",
                                 "Count:variable",
                                 "=:operator",
                                 "Count:variable",
                                 "&+:operator",
                                 "1:number",
                                 ";:punctuation",
                                 "message.all:action",
                                 "(:punctuation",
                                 "\"shot \\\"one\\\"\":text",
                                 "):punctuation",
                                 "if:keyword",
                                 "Count:variable",
                                 "%:operator",
                                 "2:number",
                                 "==:operator",
                                 "0:number",
                                 "{:punctuation",
                                 "oil.set_income:action",
                                 "(:punctuation",
                                 "start_player:function",
                                 "(:punctuation",
                                 "1:number",
                                 "):punctuation",
                                 ",:punctuation",
                                 "-:operator",
                                 "5:number",
                                 "):punctuation",
                                 "}:punctuation",
                                 "else:keyword",
                                 "{:punctuation",
                                 "trigger.enable:action",
                                 "(:punctuation",
                                 "trigger:function",
                                 "(:punctuation",
                                 "\"Next\":text",
                                 "):punctuation",
                                 ",:punctuation",
                                 "true:keyword",
                                 "):punctuation",
                                 "}:punctuation",
                                 "}:punctuation",
                                 "}:punctuation",
                             });
}

TEST_CASE("Highlighter: a half-typed text is read to its end", "[end_triggers][highlight]") {
    SECTION("an unknown function, and a dotted name without its call yet") {
        CHECK(described("object.did_dye() and object.di") ==
              Lines{"object.did_dye:error", "(:punctuation", "):punctuation", "and:keyword", "object.di:error"});
        CHECK(described("nothing(1)") == Lines{"nothing:error", "(:punctuation", "1:number", "):punctuation"});
    }
    SECTION("a text without its closing quote colors the rest of its line only") {
        CHECK(described("message.all(\"hello )\nset X = 1") == Lines{"message.all:action",
                                                                     "(:punctuation",
                                                                     "\"hello ):error",
                                                                     "set:keyword",
                                                                     "X:variable",
                                                                     "=:operator",
                                                                     "1:number"});
    }
    SECTION("a bad escape: the text to its closing quote, then on") {
        CHECK(described(R"(message.all("a\nb", 2))") == Lines{"message.all:action",
                                                              "(:punctuation",
                                                              R"("a\nb":error)",
                                                              ",:punctuation",
                                                              "2:number",
                                                              "):punctuation"});
    }
    SECTION("stray characters, one each, the reading going on after them") {
        CHECK(described("X ! @ é = 1") ==
              Lines{"X:variable", "!:error", "@:error", "é:error", "=:operator", "1:number"});
        CHECK(described("a.b.") == Lines{"a.b:error", ".:error"});
    }
    SECTION("invalid UTF-8 in a comment colors the comment") {
        CHECK(described("X // ok \xff no\nY") == Lines{"X:variable", "// ok \xff no:error", "Y:variable"});
    }
    SECTION("nothing, spaces, blank lines") {
        CHECK(highlighter.highlight("").empty());
        CHECK(highlighter.highlight(" \t\n\r\n\n").empty());
    }
}

TEST_CASE("Highlighter: names", "[end_triggers][highlight]") {
    // A keyword used as a call is a function when the table has it, trigger("T") and trigger "T".
    CHECK(described("trigger(\"T\") trigger") ==
          Lines{"trigger:function", "(:punctuation", "\"T\":text", "):punctuation", "trigger:keyword"});
    // A keyword before '(' that the table has no function of stays a keyword: not (X), if (X).
    CHECK(described("not (X)") == Lines{"not:keyword", "(:punctuation", "X:variable", "):punctuation"});
    // A type name is a type only after "variable"; elsewhere a name.
    CHECK(described("variable boolean integer") == Lines{"variable:keyword", "boolean:type", "integer:variable"});
    CHECK(described("variable player P") == Lines{"variable:keyword", "player:type", "P:variable"});
    CHECK(described("x_1 _t DepositAmount") ==
          Lines{"x_1:variable", "_t:variable", "DepositAmount:predefined_variable"});
    CHECK(described("map.init() time.every(5) object.will_destroy()") == Lines{"map.init:event",
                                                                               "(:punctuation",
                                                                               "):punctuation",
                                                                               "time.every:event",
                                                                               "(:punctuation",
                                                                               "5:number",
                                                                               "):punctuation",
                                                                               "object.will_destroy:event",
                                                                               "(:punctuation",
                                                                               "):punctuation"});
    CHECK(described("a<=b<c>d>=e!=f/g*h-i+j &- k &* l") ==
          Lines{"a:variable", "<=:operator", "b:variable", "<:operator",  "c:variable", ">:operator",
                "d:variable", ">=:operator", "e:variable", "!=:operator", "f:variable", "/:operator",
                "g:variable", "*:operator",  "h:variable", "-:operator",  "i:variable", "+:operator",
                "j:variable", "&-:operator", "k:variable", "&*:operator", "l:variable"});
}

TEST_CASE("Highlighter: a token's place in bytes, UTF-16 units and characters", "[end_triggers][highlight]") {
    // "é" is 2 bytes, 1 unit, 1 character; "油" 3 bytes, 1 unit, 1 character; "😀" 4 bytes, 2 units,
    // 1 character. CRLF line breaks count as two of each.
    const std::string text = "// é\r\nmessage.all(\"油😀\") X";
    const auto tokens = highlighter.highlight(text);
    REQUIRE(tokens.size() == 6);
    CHECK(tokens.at(0) == HighlightToken{HighlightKind::comment, 0, 5, 0, 4, 0, 4});
    CHECK(tokens.at(1) == HighlightToken{HighlightKind::action, 7, 11, 6, 11, 6, 11});
    CHECK(tokens.at(2) == HighlightToken{HighlightKind::punctuation, 18, 1, 17, 1, 17, 1});
    CHECK(tokens.at(3) == HighlightToken{HighlightKind::text, 19, 9, 18, 5, 18, 4});
    CHECK(tokens.at(4) == HighlightToken{HighlightKind::punctuation, 28, 1, 23, 1, 22, 1});
    CHECK(tokens.at(5) == HighlightToken{HighlightKind::variable, 30, 1, 25, 1, 24, 1});
}

TEST_CASE("Highlighter: a line's tokens depend only on that line", "[end_triggers][highlight]") {
    // What lets a client color again only the lines an edit touched: a line read alone gives the
    // tokens it has inside the whole text (moved by the line's start).
    const std::string first = "trigger \"T\" {";
    const std::string second = "  message.all(\"a // b\") // c";
    const auto whole = highlighter.highlight(first + "\n" + second);
    const auto alone = highlighter.highlight(second);
    REQUIRE(whole.size() == 3 + alone.size());
    for (std::size_t index = 0; index < alone.size(); ++index) {
        HighlightToken moved = alone.at(index);
        const auto shift = static_cast<std::uint32_t>(first.size() + 1);
        moved.byteStart += shift;
        moved.utf16Start += shift;
        moved.characterStart += shift;
        CHECK(whole.at(3 + index) == moved);
    }
    // A name's kind looks only at its own line: no call or type across a line break.
    CHECK(described("nothing\n(1)") == Lines{"nothing:variable", "(:punctuation", "1:number", "):punctuation"});
    CHECK(described("variable\nboolean") == Lines{"variable:keyword", "boolean:variable"});
}

TEST_CASE("end_editor_trigger_tokens: the C ABI", "[end_triggers][highlight]") {
    const std::string text = "set X = \"é\"";
    // How many first, then the tokens; a short array gets the first ones and the full count.
    CHECK(end_editor_trigger_tokens(text.data(), int(text.size()), nullptr, 0) == 4);
    std::vector<EndEditorTriggerToken> tokens(2);
    CHECK(end_editor_trigger_tokens(text.data(), int(text.size()), tokens.data(), 2) == 4);
    CHECK(tokens.at(0).kind == END_EDITOR_TOKEN_KEYWORD);
    CHECK(tokens.at(1).kind == END_EDITOR_TOKEN_VARIABLE);
    tokens.resize(4);
    CHECK(end_editor_trigger_tokens(text.data(), int(text.size()), tokens.data(), 4) == 4);
    const EndEditorTriggerToken& last = tokens.at(3);
    CHECK(last.kind == END_EDITOR_TOKEN_TEXT);
    CHECK((last.byte_start == 8 && last.byte_length == 4));
    CHECK((last.utf16_start == 8 && last.utf16_length == 3));
    CHECK((last.character_start == 8 && last.character_length == 3));
    CHECK(end_editor_trigger_tokens(nullptr, 5, tokens.data(), 4) == 0);
    CHECK(end_editor_trigger_tokens(text.data(), 0, tokens.data(), 4) == 0);
    // The kinds' names are the library's, in the same order.
    for (int kind = 0; kind < int(highlightKindNames.size()); ++kind) {
        CHECK(std::string_view(end_editor_trigger_token_kind_name(kind)) == highlightKindNames.at(std::size_t(kind)));
    }
    CHECK(std::string_view(end_editor_trigger_token_kind_name(END_EDITOR_TOKEN_ERROR)) == "error");
    CHECK(std::string_view(end_editor_trigger_token_kind_name(-1)).empty());
    CHECK(std::string_view(end_editor_trigger_token_kind_name(14)).empty());
}
