#include "trigger_command_parser.h"

#include "line_parser.h"
#include "path_parser.h"

#include "end_triggers/parser.h"

#include <array>
#include <cstddef>
#include <optional>
#include <string>

namespace end_editor {

    namespace {
        using Parsed = std::variant<TriggerEdit, commands::Error>;

        // The arguments a command reads: the first ones as they are, the last one the rest of the
        // line (tabs included).
        class TriggerArguments {
          public:
            TriggerArguments(const commands::CommandArguments& arguments, std::size_t wanted) {
                while (this->count < wanted && this->count < this->parts.size() && this->count < arguments.size()) {
                    if (this->count + 1 == wanted) {
                        this->parts.at(this->count) = arguments.rest(this->count);
                    } else {
                        this->parts.at(this->count) = std::string(arguments[this->count]);
                    }
                    ++this->count;
                }
            }

            std::size_t size() const {
                return this->count;
            }

            std::string_view at(std::size_t index) const {
                if (index >= this->count) {
                    return {};
                }
                return this->parts.at(index);
            }

          private:
            std::array<std::string, 5> parts;
            std::size_t count = 0;
        };

        commands::Error refusal(std::string_view code, std::string note) {
            commands::Error error;
            error.code = std::string(code);
            error.note = std::move(note);
            return error;
        }

        commands::Error missing(std::string_view name) {
            return refusal("error:missing_argument", std::string(name) + ": missing argument");
        }

        commands::Error textRefusal(std::string_view what, const etg::Error& error) {
            auto refused = refusal("error:bad_argument", std::string(what) + ": " + error.describe());
            refused.sourceSpan = error.sourceSpan;
            refused.sourceMessage = error.message;
            return refused;
        }

        std::optional<bool> parseFlag(std::string_view text) {
            if (text == "1" || text == "true") {
                return true;
            }
            if (text == "0" || text == "false") {
                return false;
            }
            return std::nullopt;
        }

        std::optional<std::size_t> parseIndex(std::string_view text) {
            if (text.empty() || text.size() > 9) {
                return std::nullopt;
            }
            std::size_t value = 0;
            for (const char character: text) {
                if (character < '0' || character > '9') {
                    return std::nullopt;
                }
                value = value * 10 + std::size_t(character - '0');
            }
            return value;
        }

        std::vector<std::string> splitLines(std::string_view text) {
            std::vector<std::string> lines;
            if (text.empty()) {
                return lines;
            }
            std::size_t start = 0;
            while (start <= text.size()) {
                const auto end = text.find('\n', start);
                auto line = text.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start);
                if (!line.empty() && line.back() == '\r') {
                    line.remove_suffix(1);
                }
                lines.emplace_back(line);
                if (end == std::string_view::npos) {
                    break;
                }
                start = end + 1;
            }
            return lines;
        }
    }

    TriggerCommandParser::TriggerCommandParser(const etg::FunctionTable& functionTable) :
        functionTable(functionTable) {}

    std::variant<TriggerEdit, commands::Error>
    TriggerCommandParser::parse(std::string_view name, const commands::CommandArguments& arguments) const {
        const PathParser pathParser;
        const etg::Parser parser(this->functionTable);
        const LineParser lineParser(this->functionTable);
        const auto argumentsOf = [&](std::size_t wanted) {
            return TriggerArguments(arguments, wanted);
        };
        const auto linePath = [&](std::string_view text) {
            return pathParser.parseLinePath(text);
        };
        const auto badPath = [&](std::string_view text) {
            return refusal("error:bad_argument",
                           std::string(name) + ": not a line path: \"" + std::string(text) +
                               "\" (events/0, conditions/1, actions/2/then/0)");
        };
        const auto expression =
            [&](std::string_view text,
                std::string_view what) -> std::variant<etg::Spanned<etg::Expression>, commands::Error> {
            auto parsed = parser.parseExpression(text);
            if (auto* error = std::get_if<etg::Error>(&parsed)) {
                return textRefusal(what, *error);
            }
            return std::get<etg::Spanned<etg::Expression>>(std::move(parsed));
        };
        const auto variableReference =
            [&](std::string_view text) -> std::variant<etg::Spanned<etg::VariableReference>, commands::Error> {
            auto parsed = parser.parseExpression(text);
            if (auto* error = std::get_if<etg::Error>(&parsed)) {
                return textRefusal(name, *error);
            }
            auto& spanned = std::get<etg::Spanned<etg::Expression>>(parsed);
            auto* reference = std::get_if<etg::VariableReference>(&spanned.node.node);
            if (!reference) {
                return refusal("error:bad_argument",
                               std::string(name) + ": not a predefined variable: \"" + std::string(text) + "\"");
            }
            return etg::Spanned<etg::VariableReference>{spanned.sourceSpan, std::move(*reference)};
        };
        const auto valueType = [&](std::string_view text) {
            return etg::valueTypeFromName(text);
        };

        if (name == "triggers.category.add") {
            const auto parts = argumentsOf(1);
            if (parts.at(0).empty()) {
                return missing(name);
            }
            return AddTriggerCategory{std::string(parts.at(0))};
        }
        if (name == "triggers.category.rename") {
            const auto parts = argumentsOf(2);
            if (parts.at(0).empty() || parts.at(1).empty()) {
                return missing(name);
            }
            return RenameTriggerCategory{std::string(parts.at(0)), std::string(parts.at(1))};
        }
        if (name == "triggers.category.delete") {
            const auto parts = argumentsOf(1);
            if (parts.at(0).empty()) {
                return missing(name);
            }
            return DeleteTriggerCategory{std::string(parts.at(0))};
        }
        if (name == "triggers.add") {
            const auto parts = argumentsOf(2);
            if (parts.size() < 2 || parts.at(1).empty()) {
                return missing(name);
            }
            return AddTrigger{std::string(parts.at(0)), std::string(parts.at(1))};
        }
        if (name == "triggers.rename") {
            const auto parts = argumentsOf(2);
            if (parts.at(0).empty() || parts.at(1).empty()) {
                return missing(name);
            }
            return RenameTrigger{std::string(parts.at(0)), std::string(parts.at(1))};
        }
        if (name == "triggers.delete") {
            const auto parts = argumentsOf(1);
            if (parts.at(0).empty()) {
                return missing(name);
            }
            return DeleteTrigger{std::string(parts.at(0))};
        }
        if (name == "triggers.move") {
            const auto parts = argumentsOf(3);
            if (parts.size() < 3 || parts.at(0).empty()) {
                return missing(name);
            }
            const auto index = parseIndex(parts.at(2));
            if (!index) {
                return refusal("error:bad_argument", std::string(name) + ": the index is a whole number");
            }
            return MoveTrigger{std::string(parts.at(0)), std::string(parts.at(1)), *index};
        }
        if (name == "triggers.flags") {
            const auto parts = argumentsOf(3);
            if (parts.size() < 3 || parts.at(0).empty()) {
                return missing(name);
            }
            const auto enabled = parseFlag(parts.at(1));
            const auto initiallyOn = parseFlag(parts.at(2));
            if (!enabled || !initiallyOn) {
                return refusal("error:bad_argument", std::string(name) + ": the flags are 0 or 1");
            }
            return SetTriggerFlags{std::string(parts.at(0)), *enabled, *initiallyOn};
        }
        if (name == "triggers.comment") {
            const auto parts = argumentsOf(2);
            if (parts.at(0).empty()) {
                return missing(name);
            }
            return SetTriggerComment{std::string(parts.at(0)), splitLines(parts.at(1))};
        }
        if (name == "triggers.set_text") {
            const auto parts = argumentsOf(2);
            if (parts.size() < 2 || parts.at(0).empty()) {
                return missing(name);
            }
            auto parsed = parser.parseTrigger(parts.at(1));
            if (auto* error = std::get_if<etg::Error>(&parsed)) {
                return textRefusal("The text", *error);
            }
            return SetTriggerText{std::string(parts.at(0)),
                                  std::move(std::get<etg::Spanned<etg::Trigger>>(parsed).node)};
        }
        if (name == "triggers.run_order") {
            const auto parts = argumentsOf(2);
            if (parts.size() < 2 || parts.at(0).empty()) {
                return missing(name);
            }
            const auto position = parseIndex(parts.at(1));
            if (!position) {
                return refusal("error:bad_argument",
                               std::string(name) + ": the position is a whole number (0 runs first)");
            }
            return SetTriggerRunOrder{std::string(parts.at(0)), *position};
        }
        if (name == "triggers.set_all_text") {
            const auto text = arguments.rest(0);
            if (text.empty()) {
                return missing(name);
            }
            auto parsed = parser.parseTriggerMap(text);
            if (auto* error = std::get_if<etg::Error>(&parsed)) {
                return textRefusal("The text", *error);
            }
            return SetTriggerSetText{std::move(std::get<etg::Spanned<etg::TriggerMap>>(parsed).node)};
        }
        if (name == "triggers.line.add" || name == "triggers.line.set") {
            const auto parts = argumentsOf(3);
            if (parts.size() < 3 || parts.at(0).empty()) {
                return missing(name);
            }
            auto path = linePath(parts.at(1));
            if (!path) {
                return badPath(parts.at(1));
            }
            auto line = lineParser.parse(path->triggerSection, parts.at(2));
            if (auto* error = std::get_if<etg::Error>(&line)) {
                return textRefusal("The line", *error);
            }
            if (name == "triggers.line.add") {
                return AddTriggerLine{std::string(parts.at(0)),
                                      std::move(*path),
                                      std::get<TriggerLine>(std::move(line))};
            }
            return SetTriggerLine{std::string(parts.at(0)), std::move(*path), std::get<TriggerLine>(std::move(line))};
        }
        if (name == "triggers.line.move") {
            const auto parts = argumentsOf(3);
            if (parts.size() < 3 || parts.at(0).empty()) {
                return missing(name);
            }
            auto fromPath = linePath(parts.at(1));
            if (!fromPath) {
                return badPath(parts.at(1));
            }
            auto toPath = linePath(parts.at(2));
            if (!toPath) {
                return badPath(parts.at(2));
            }
            return MoveTriggerLine{std::string(parts.at(0)), std::move(*fromPath), std::move(*toPath)};
        }
        if (name == "triggers.line.delete") {
            const auto parts = argumentsOf(2);
            if (parts.size() < 2 || parts.at(0).empty()) {
                return missing(name);
            }
            auto path = linePath(parts.at(1));
            if (!path) {
                return badPath(parts.at(1));
            }
            return DeleteTriggerLine{std::string(parts.at(0)), std::move(*path)};
        }
        if (name == "triggers.line.enable") {
            const auto parts = argumentsOf(3);
            if (parts.size() < 3 || parts.at(0).empty()) {
                return missing(name);
            }
            auto path = linePath(parts.at(1));
            if (!path) {
                return badPath(parts.at(1));
            }
            const auto enabled = parseFlag(parts.at(2));
            if (!enabled) {
                return refusal("error:bad_argument", std::string(name) + ": on is 0 or 1");
            }
            return EnableTriggerLine{std::string(parts.at(0)), std::move(*path), *enabled};
        }
        if (name == "triggers.arg.set") {
            const auto parts = argumentsOf(3);
            if (parts.size() < 3 || parts.at(0).empty()) {
                return missing(name);
            }
            auto path = pathParser.parseArgumentPath(parts.at(1));
            if (!path) {
                return refusal("error:bad_argument",
                               std::string(name) + ": not an argument path: \"" + std::string(parts.at(1)) +
                                   "\" (actions/0/argument/1, conditions/0/condition/left)");
            }
            auto value = expression(parts.at(2), "The argument");
            if (auto* error = std::get_if<commands::Error>(&value)) {
                return std::move(*error);
            }
            return SetTriggerArgument{std::string(parts.at(0)),
                                      std::move(*path),
                                      std::get<etg::Spanned<etg::Expression>>(std::move(value))};
        }
        if (name == "triggers.variable.add" || name == "triggers.variable.set") {
            const bool add = name == "triggers.variable.add";
            const auto parts = argumentsOf(add ? 3 : 4);
            const std::size_t typeAt = add ? 1 : 2;
            if (parts.size() < (add ? 3u : 4u) || parts.at(0).empty() || (!add && parts.at(1).empty())) {
                return missing(name);
            }
            const auto type = valueType(parts.at(typeAt));
            if (!type) {
                return refusal("error:bad_argument",
                               std::string(name) + ": not a type: \"" + std::string(parts.at(typeAt)) + "\"");
            }
            auto initial = expression(parts.at(typeAt + 1), "The initial value");
            if (auto* error = std::get_if<commands::Error>(&initial)) {
                return std::move(*error);
            }
            auto initialExpression = std::get<etg::Spanned<etg::Expression>>(std::move(initial));
            if (add) {
                return AddTriggerVariable{std::string(parts.at(0)), *type, std::move(initialExpression)};
            }
            return SetTriggerVariable{std::string(parts.at(0)),
                                      std::string(parts.at(1)),
                                      *type,
                                      std::move(initialExpression)};
        }
        if (name == "triggers.variable.delete") {
            const auto parts = argumentsOf(1);
            if (parts.at(0).empty()) {
                return missing(name);
            }
            return DeleteTriggerVariable{std::string(parts.at(0))};
        }
        if (name == "triggers.initial.set" || name == "triggers.initial.clear") {
            const bool set = name == "triggers.initial.set";
            const auto parts = argumentsOf(set ? 2 : 1);
            if (parts.at(0).empty() || (set && parts.at(1).empty())) {
                return missing(name);
            }
            auto reference = variableReference(parts.at(0));
            if (auto* error = std::get_if<commands::Error>(&reference)) {
                return std::move(*error);
            }
            auto spannedReference = std::get<etg::Spanned<etg::VariableReference>>(std::move(reference));
            if (!set) {
                return ClearPredefinedInitial{std::move(spannedReference)};
            }
            auto value = expression(parts.at(1), "The value");
            if (auto* error = std::get_if<commands::Error>(&value)) {
                return std::move(*error);
            }
            return SetPredefinedInitial{std::move(spannedReference),
                                        std::get<etg::Spanned<etg::Expression>>(std::move(value))};
        }
        return refusal("error:unknown_command", "");
    }
}
