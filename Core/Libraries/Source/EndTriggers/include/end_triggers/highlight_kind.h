#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace etg {

    // What a piece of the text form is, for the editor's colors (Highlighter). The numbers are the
    // editor core's C ABI (end_editor_trigger_tokens): new kinds go at the end.
    enum class HighlightKind : std::uint8_t {
        keyword,  // etg, trigger, events, set, if, and, true, ...
        typeName,  // variable <integer> X = 0
        event,  // a function of the table that is an event: object.did_die
        condition,  // a call that gives a boolean: object.is_alive
        action,  // an action: message.all
        function,  // a call that gives another value: object_type, event.object
        predefinedVariable,  // DepositAmount
        variable,  // a map variable's name (or any other name)
        text,  // "a text", the quotes included
        number,
        comment,  // "//" to the end of the line
        operatorSymbol,  // = == != < <= > >= + - * / % &+ &- &*
        punctuation,  // ( ) [ ] { } , ;
        error,  // what the text form cannot read: a stray character, a text without its closing
        // quote, a bad escape, a call of a function the table does not have
    };

    // The names of the kinds, in the order of HighlightKind (the C ABI's
    // end_editor_trigger_token_kind_name).
    inline constexpr std::array<std::string_view, 14> highlightKindNames{
        "keyword",
        "type",
        "event",
        "condition",
        "action",
        "function",
        "predefined_variable",
        "variable",
        "text",
        "number",
        "comment",
        "operator",
        "punctuation",
        "error",
    };

    constexpr std::string_view highlightKindName(HighlightKind highlightKind) {
        return highlightKindNames.at(static_cast<std::size_t>(highlightKind));
    }
}
