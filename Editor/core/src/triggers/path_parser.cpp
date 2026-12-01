#include "path_parser.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <utility>

namespace end_editor {

    namespace {
        constexpr std::array<std::pair<ArgumentStepKind, std::string_view>, 8> argumentStepNames{
            std::pair{ArgumentStepKind::argument, std::string_view("argument")},
            std::pair{ArgumentStepKind::key, std::string_view("key")},
            std::pair{ArgumentStepKind::variable, std::string_view("variable")},
            std::pair{ArgumentStepKind::value, std::string_view("value")},
            std::pair{ArgumentStepKind::condition, std::string_view("condition")},
            std::pair{ArgumentStepKind::left, std::string_view("left")},
            std::pair{ArgumentStepKind::right, std::string_view("right")},
            std::pair{ArgumentStepKind::operand, std::string_view("operand")},
        };

        bool takesIndex(ArgumentStepKind argumentStepKind) {
            return argumentStepKind == ArgumentStepKind::argument || argumentStepKind == ArgumentStepKind::key;
        }

        // The parts between slashes, one at a time.
        class PathWords {
          public:
            explicit PathWords(std::string_view text) : text(text) {}

            bool done() const {
                return this->position > this->text.size();
            }

            std::string_view next() {
                const auto slash = this->text.find('/', this->position);
                const auto end = slash == std::string_view::npos ? this->text.size() : slash;
                const auto word = this->text.substr(this->position, end - this->position);
                this->position = end + 1;
                return word;
            }

          private:
            std::string_view text;
            std::size_t position = 0;
        };

        std::optional<std::size_t> parseIndex(std::string_view word) {
            std::size_t value = 0;
            const auto end = word.data() + word.size();
            const auto [last, error] = std::from_chars(word.data(), end, value);
            if (word.empty() || error != std::errc() || last != end || value > 100000) {
                return std::nullopt;
            }
            return value;
        }

        // Reads "<section>/<n>[/then|else/<n>...]" and stops at the first word that is neither.
        std::optional<LinePath> readLinePath(PathWords& pathWords, std::string_view& pending) {
            pending = {};
            if (pathWords.done()) {
                return std::nullopt;
            }
            const auto section = triggerSectionFromName(pathWords.next());
            if (!section || pathWords.done()) {
                return std::nullopt;
            }
            const auto index = parseIndex(pathWords.next());
            if (!index) {
                return std::nullopt;
            }
            LinePath linePath;
            linePath.triggerSection = *section;
            linePath.index = *index;
            while (!pathWords.done()) {
                const auto word = pathWords.next();
                if (word.empty()) {
                    return std::nullopt;
                }
                if (word != "then" && word != "else") {
                    pending = word;
                    break;
                }
                if (*section != TriggerSection::actions || pathWords.done()) {
                    return std::nullopt;
                }
                const auto stepIndex = parseIndex(pathWords.next());
                if (!stepIndex) {
                    return std::nullopt;
                }
                linePath.blockSteps.push_back(
                    BlockStep{word == "then" ? IfBranch::thenActions : IfBranch::elseActions, *stepIndex});
            }
            return linePath;
        }
    }

    std::string LinePath::describe() const {
        std::string text(triggerSectionName(this->triggerSection));
        text += '/';
        text += std::to_string(this->index);
        for (const auto& blockStep: this->blockSteps) {
            text += blockStep.ifBranch == IfBranch::thenActions ? "/then/" : "/else/";
            text += std::to_string(blockStep.index);
        }
        return text;
    }

    std::size_t LinePath::lineIndex() const {
        if (this->blockSteps.empty()) {
            return this->index;
        }
        return this->blockSteps.back().index;
    }

    std::string ArgumentPath::describe() const {
        auto text = this->linePath.describe();
        for (const auto& argumentStep: this->argumentSteps) {
            for (const auto& [argumentStepKind, name]: argumentStepNames) {
                if (argumentStepKind == argumentStep.argumentStepKind) {
                    text += '/';
                    text += name;
                }
            }
            if (takesIndex(argumentStep.argumentStepKind)) {
                text += '/';
                text += std::to_string(argumentStep.index);
            }
        }
        return text;
    }

    std::optional<LinePath> PathParser::parseLinePath(std::string_view text) const {
        PathWords pathWords(text);
        std::string_view pending;
        auto linePath = readLinePath(pathWords, pending);
        if (!linePath || !pending.empty() || !pathWords.done()) {
            return std::nullopt;
        }
        return linePath;
    }

    std::optional<ArgumentPath> PathParser::parseArgumentPath(std::string_view text) const {
        PathWords pathWords(text);
        std::string_view pending;
        auto linePath = readLinePath(pathWords, pending);
        if (!linePath || pending.empty()) {
            return std::nullopt;
        }
        ArgumentPath argumentPath;
        argumentPath.linePath = std::move(*linePath);
        auto word = pending;
        while (true) {
            const auto found =
                std::find_if(argumentStepNames.begin(), argumentStepNames.end(), [word](const auto& entry) {
                    return entry.second == word;
                });
            if (found == argumentStepNames.end()) {
                return std::nullopt;
            }
            ArgumentStep argumentStep;
            argumentStep.argumentStepKind = found->first;
            if (takesIndex(argumentStep.argumentStepKind)) {
                if (pathWords.done()) {
                    return std::nullopt;
                }
                const auto index = parseIndex(pathWords.next());
                if (!index) {
                    return std::nullopt;
                }
                argumentStep.index = *index;
            }
            argumentPath.argumentSteps.push_back(argumentStep);
            if (argumentPath.argumentSteps.size() > 200) {
                return std::nullopt;
            }
            if (pathWords.done()) {
                break;
            }
            word = pathWords.next();
        }
        return argumentPath;
    }
}
