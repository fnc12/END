#include "command_argument_codec.h"

#include <optional>
#include <utility>
#include <vector>

namespace end_editor::commands {

    namespace {
        // One argument's escapes decoded into `value`; the refusal when one is not known.
        std::optional<Error> decodeArgument(std::string_view text, std::string& value) {
            value.reserve(text.size());
            for (std::size_t at = 0; at < text.size(); ++at) {
                const char character = text.at(at);
                if (character != '\\') {
                    value += character;
                    continue;
                }
                if (at + 1 == text.size()) {
                    return Error{"error:bad_argument",
                                 "An argument ends with a lone \\: write a backslash as \\\\",
                                 std::nullopt,
                                 {}};
                }
                const char escaped = text.at(++at);
                if (escaped == 'n') {
                    value += '\n';
                } else if (escaped == 't') {
                    value += '\t';
                } else if (escaped == '\\') {
                    value += '\\';
                } else {
                    return Error{"error:bad_argument",
                                 std::string("\\") + escaped +
                                     " is not an escape: in an argument \\n is a line break, \\t a tab and \\\\ "
                                     "a backslash",
                                 std::nullopt,
                                 {}};
                }
            }
            return std::nullopt;
        }
    }

    std::string CommandArgumentCodec::encode(std::string_view text) const {
        std::string encoded;
        encoded.reserve(text.size());
        for (std::size_t at = 0; at < text.size(); ++at) {
            const char character = text.at(at);
            if (character == '\\') {
                encoded += "\\\\";
            } else if (character == '\t') {
                encoded += "\\t";
            } else if (character == '\n') {
                encoded += "\\n";
            } else if (character == '\r') {
                // "\r\n" and a lone "\r" are one line break.
                encoded += "\\n";
                if (at + 1 < text.size() && text.at(at + 1) == '\n') {
                    ++at;
                }
            } else {
                encoded += character;
            }
        }
        return encoded;
    }

    std::variant<CommandArguments, Error> CommandArgumentCodec::decode(std::string_view text) const {
        std::vector<std::string> values;
        std::size_t start = 0;
        while (true) {
            const auto tab = text.find('\t', start);
            const auto end = tab == std::string_view::npos ? text.size() : tab;
            std::string value;
            if (auto error = decodeArgument(text.substr(start, end - start), value)) {
                return std::move(*error);
            }
            values.push_back(std::move(value));
            if (tab == std::string_view::npos) {
                break;
            }
            start = tab + 1;
        }
        return CommandArguments(std::move(values));
    }
}
