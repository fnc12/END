#include "line_parser.h"

#include "end_triggers/parser.h"

#include <algorithm>
#include <string>

namespace end_editor {

    namespace {
        constexpr std::string_view indentation = "    ";

        // The trigger the line is read in, and the 1-based line of the text the line is on.
        struct Wrapped {
            std::string text;
            std::uint32_t line = 0;
        };

        bool isIfWithoutBraces(std::string_view text) {
            return text.substr(0, 3) == "if " && text.find('{') == std::string_view::npos;
        }

        Wrapped wrap(TriggerSection triggerSection, std::string_view text) {
            Wrapped wrapped;
            const auto append = [&](std::string_view content) {
                wrapped.line = std::uint32_t(std::count(wrapped.text.begin(), wrapped.text.end(), '\n')) + 1;
                wrapped.text += indentation;
                wrapped.text += content;
                if (triggerSection == TriggerSection::actions && isIfWithoutBraces(content)) {
                    wrapped.text += " {\n";
                    wrapped.text += indentation;
                    wrapped.text += "}";
                }
                wrapped.text += '\n';
            };
            wrapped.text = "trigger \"line\" {\n  events {\n";
            if (triggerSection == TriggerSection::events) {
                append(text);
            }
            wrapped.text += "  }\n";
            if (triggerSection == TriggerSection::conditions) {
                wrapped.text += "  conditions {\n";
                append(text);
                wrapped.text += "  }\n";
            }
            wrapped.text += "  actions {\n";
            if (triggerSection == TriggerSection::actions) {
                append(text);
            }
            wrapped.text += "  }\n}\n";
            return wrapped;
        }

        etg::Error lineError(etg::Error error, std::uint32_t line, std::string_view text) {
            if (error.sourceSpan.line == line && error.sourceSpan.column > indentation.size()) {
                error.sourceSpan.column -= std::uint32_t(indentation.size());
            } else {
                error.sourceSpan.column = std::uint32_t(text.size()) + 1;
                error.sourceSpan.length = 0;
            }
            error.sourceSpan.line = 1;
            return error;
        }

        etg::Error notOneLine(std::string_view text) {
            etg::Error error;
            error.errorKind = etg::ErrorKind::unexpectedToken;
            error.sourceSpan = etg::SourceSpan{1, 1, std::uint32_t(text.size())};
            error.message = "one line: a single event, condition or action";
            return error;
        }
    }

    LineParser::LineParser(const etg::FunctionTable& functionTable) : functionTable(functionTable) {}

    std::variant<TriggerLine, etg::Error> LineParser::parse(TriggerSection triggerSection,
                                                            std::string_view text) const {
        if (text.empty() || text.find('\n') != std::string_view::npos || text.find('\r') != std::string_view::npos) {
            return notOneLine(text);
        }
        const auto wrapped = wrap(triggerSection, text);
        const etg::Parser parser(this->functionTable);
        auto parsed = parser.parseTrigger(wrapped.text);
        if (auto* error = std::get_if<etg::Error>(&parsed)) {
            return lineError(std::move(*error), wrapped.line, text);
        }
        auto& trigger = std::get<etg::Spanned<etg::Trigger>>(parsed).node;
        switch (triggerSection) {
            case TriggerSection::events:
                if (trigger.events.size() != 1) {
                    return notOneLine(text);
                }
                if (auto* comment = std::get_if<etg::Spanned<etg::Comment>>(&trigger.events.front())) {
                    return TriggerLine{std::move(comment->node)};
                }
                return TriggerLine{std::move(std::get<etg::Spanned<etg::Event>>(trigger.events.front()).node)};
            case TriggerSection::conditions:
                if (trigger.conditions.size() != 1) {
                    return notOneLine(text);
                }
                if (auto* comment = std::get_if<etg::Spanned<etg::Comment>>(&trigger.conditions.front())) {
                    return TriggerLine{std::move(comment->node)};
                }
                return TriggerLine{std::move(std::get<etg::Spanned<etg::Condition>>(trigger.conditions.front()).node)};
            case TriggerSection::actions:
                break;
        }
        if (trigger.actions.size() != 1) {
            return notOneLine(text);
        }
        auto& action = trigger.actions.front().node;
        if (auto* comment = std::get_if<etg::Comment>(&action.node)) {
            return TriggerLine{std::move(*comment)};
        }
        if (const auto* ifThenElse = std::get_if<etg::IfThenElse>(&action.node);
            ifThenElse && (!ifThenElse->thenActions.empty() || !ifThenElse->elseActions.empty())) {
            return notOneLine(text);
        }
        return TriggerLine{std::move(action)};
    }
}
