#include "trigger_error_line_parser.h"

#include "end_map/utf8_text.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <limits>
#include <set>

namespace end_editor {

    namespace {
        TriggerErrorLineResult refuse(std::string reason) {
            return TriggerErrorLineRefusal{std::move(reason)};
        }

        constexpr std::array<std::string_view, 8> neededFields =
            {"frame", "trigger", "path", "line", "column", "length", "kind", "message"};

        constexpr std::array<etg::RuntimeErrorKind, 7> runtimeErrorKinds = {etg::RuntimeErrorKind::overflow,
                                                                            etg::RuntimeErrorKind::divisionByZero,
                                                                            etg::RuntimeErrorKind::outOfRange,
                                                                            etg::RuntimeErrorKind::noSuchEntry,
                                                                            etg::RuntimeErrorKind::instructionBudget,
                                                                            etg::RuntimeErrorKind::eventDepth,
                                                                            etg::RuntimeErrorKind::tooManyWaits};
    }

    TriggerErrorLineResult TriggerErrorLineParser::parse(std::string_view line) const {
        if (line.ends_with('\r')) {
            line.remove_suffix(1);
        }
        constexpr std::string_view prefix = "TRIGGER_ERROR ";
        if (!line.starts_with(prefix)) {
            return refuse("not a TRIGGER_ERROR line");
        }
        std::string_view rest = line.substr(prefix.size());
        PlayTriggerError playTriggerError;
        std::set<std::string_view> seenFields;
        while (!rest.empty()) {
            if (rest.front() == ' ') {
                rest.remove_prefix(1);
                continue;
            }
            const auto equals = rest.find('=');
            const auto space = rest.find(' ');
            if (equals == std::string_view::npos || equals == 0 ||
                (space != std::string_view::npos && space < equals)) {
                return refuse("a field without a name and '='");
            }
            const std::string_view field = rest.substr(0, equals);
            rest.remove_prefix(equals + 1);
            std::optional<std::string> text;
            std::string_view bare;
            if (rest.starts_with('"')) {
                text = this->quotedText(rest);
                if (!text) {
                    return refuse("the text of " + std::string(field) + " is not closed or has a bad escape");
                }
                if (!end_map::isValidUtf8WithoutZero(*text)) {
                    return refuse("the text of " + std::string(field) + " is not UTF-8");
                }
                if (!rest.empty() && rest.front() != ' ') {
                    return refuse("no space after the text of " + std::string(field));
                }
            } else {
                bare = rest.substr(0, rest.find(' '));
                rest.remove_prefix(bare.size());
            }
            const auto needed = std::find(neededFields.begin(), neededFields.end(), field);
            if (needed == neededFields.end()) {
                continue;  // a field of a later game
            }
            if (!seenFields.insert(*needed).second) {
                return refuse("the field " + std::string(field) + " twice");
            }
            if (field == "trigger" || field == "message") {
                if (!text) {
                    return refuse("the field " + std::string(field) + " is not a quoted text");
                }
                if (field == "trigger") {
                    playTriggerError.triggerName = std::move(*text);
                } else {
                    playTriggerError.message = std::move(*text);
                }
                continue;
            }
            if (text) {
                return refuse("the field " + std::string(field) + " is quoted");
            }
            if (field == "path") {
                playTriggerError.linePath = std::string(bare);
                continue;
            }
            if (field == "kind") {
                const auto runtimeErrorKind = this->runtimeErrorKind(bare);
                if (!runtimeErrorKind) {
                    return refuse("no error kind " + std::string(bare));
                }
                playTriggerError.runtimeErrorKind = *runtimeErrorKind;
                continue;
            }
            const auto value = this->number(bare);
            if (!value) {
                return refuse("the field " + std::string(field) + " is not a number");
            }
            if (field == "frame") {
                playTriggerError.frame = *value;
                continue;
            }
            if (*value > std::uint32_t(std::numeric_limits<int>::max())) {
                return refuse("the field " + std::string(field) + " is too large");
            }
            if (field == "line") {
                playTriggerError.line = int(*value);
            } else if (field == "column") {
                playTriggerError.column = int(*value);
            } else {
                playTriggerError.length = int(*value);
            }
        }
        for (const std::string_view field: neededFields) {
            if (!seenFields.contains(field)) {
                return refuse("no field " + std::string(field));
            }
        }
        return playTriggerError;
    }

    std::optional<std::string> TriggerErrorLineParser::quotedText(std::string_view& rest) const {
        std::string text;
        for (std::size_t index = 1; index < rest.size(); ++index) {
            const char character = rest.at(index);
            if (character == '"') {
                rest.remove_prefix(index + 1);
                return text;
            }
            if (character == '\\') {
                if (index + 1 >= rest.size()) {
                    return std::nullopt;
                }
                const char escaped = rest.at(index + 1);
                if (escaped != '"' && escaped != '\\') {
                    return std::nullopt;
                }
                text += escaped;
                ++index;
                continue;
            }
            text += character;
        }
        return std::nullopt;
    }

    std::optional<std::uint32_t> TriggerErrorLineParser::number(std::string_view text) const {
        std::uint32_t value = 0;
        const char* const end = text.data() + text.size();
        const auto [at, error] = std::from_chars(text.data(), end, value);
        if (text.empty() || error != std::errc() || at != end) {
            return std::nullopt;
        }
        return value;
    }

    std::optional<etg::RuntimeErrorKind> TriggerErrorLineParser::runtimeErrorKind(std::string_view name) const {
        for (const etg::RuntimeErrorKind runtimeErrorKind: runtimeErrorKinds) {
            if (etg::runtimeErrorKindName(runtimeErrorKind) == name) {
                return runtimeErrorKind;
            }
        }
        return std::nullopt;
    }
}
