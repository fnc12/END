#include "end_links/map_link_start_command.h"

#include "end_links/map_link_parser.h"

#include <array>
#include <cstddef>

namespace end_links {

    namespace {

        // An argument a player's start may have, kept for a start by a link: its spelling and the variables that
        // mean the same (the first one set wins, as the game reads them: GameDataLocator, BIGFileSystem).
        struct KeptOption {
            std::string_view name;

            bool takesValue = false;

            std::array<std::string_view, 3> variables;
        };

        // The folders, then the settings a player puts into a shortcut: the display, the mod, the server, what the
        // start shows (the intro, the shell map) and the music.
        constexpr std::array<KeptOption, 16> keptOptions{{
            {"-userDataDir", true, {"GENERALSX_USER_DATA_DIR"}},
            {"-assetPath", true, {"CNC_GENERALS_ZH_PATH", "GENERALSX_ASSET_PATH", "CNC_ZH_INSTALLPATH"}},
            {"-generalsAssetPath", true, {"CNC_GENERALS_PATH", "GENERALSX_GENERALS_ASSET_PATH", "CNC_GENERALS_INSTALLPATH"}},
            {"-win", false, {}},
            {"-fullscreen", false, {}},
            {"-xres", true, {}},
            {"-yres", true, {}},
            {"-forcefullviewport", false, {}},
            {"-noFPSLimit", false, {}},
            {"-winCursors", false, {}},
            {"-mod", true, {}},
            {"-onlineServer", true, {}},
            {"-nologo", false, {}},
            {"-quickstart", false, {}},
            {"-noshellmap", false, {}},
            {"-nomusic", false, {}},
        }};

        char lowerCase(char character) {
            if (character >= 'A' && character <= 'Z') {
                return char(character - 'A' + 'a');
            }
            return character;
        }

        bool equalsIgnoringCase(std::string_view left, std::string_view right) {
            if (left.size() != right.size()) {
                return false;
            }
            for (std::size_t index = 0; index < left.size(); ++index) {
                if (lowerCase(left.at(index)) != lowerCase(right.at(index))) {
                    return false;
                }
            }
            return true;
        }

        // The index in keptOptions of the option an argument names, as the game's command line reads it: any case,
        // "--name" as "-name".
        std::optional<std::size_t> keptOptionIndex(std::string_view argument) {
            if (argument.size() > 2 && argument.at(0) == '-' && argument.at(1) == '-') {
                argument.remove_prefix(1);
            }
            for (std::size_t index = 0; index < keptOptions.size(); ++index) {
                if (equalsIgnoringCase(argument, keptOptions.at(index).name)) {
                    return index;
                }
            }
            return std::nullopt;
        }

    }

    std::vector<std::string_view> MapLinkStartCommand::environmentVariables() const {
        std::vector<std::string_view> names;
        for (const KeptOption& keptOption: keptOptions) {
            for (const std::string_view variable: keptOption.variables) {
                if (!variable.empty()) {
                    names.push_back(variable);
                }
            }
        }
        return names;
    }

    std::optional<std::vector<std::string>> MapLinkStartCommand::arguments(const GameStart& gameStart) const {
        const MapLinkParser mapLinkParser;
        std::vector<std::string> startArguments;
        std::array<bool, keptOptions.size()> givenOptions{};
        for (std::size_t index = 0; index < gameStart.arguments.size(); ++index) {
            const std::string& argument = gameStart.arguments.at(index);
            if (mapLinkParser.isGameLink(argument)) {
                continue;
            }
            const std::optional<std::size_t> optionIndex = keptOptionIndex(argument);
            if (!optionIndex.has_value()) {
                return std::nullopt;
            }
            const KeptOption& keptOption = keptOptions.at(*optionIndex);
            givenOptions.at(*optionIndex) = true;
            startArguments.emplace_back(keptOption.name);
            if (keptOption.takesValue) {
                if (index + 1 >= gameStart.arguments.size()) {
                    return std::nullopt;
                }
                ++index;
                startArguments.push_back(gameStart.arguments.at(index));
            }
        }
        // The launcher's variables first, as arguments; an argument of the start says the same and wins (the game
        // applies the arguments over the variables).
        std::vector<std::string> linkArguments;
        for (std::size_t optionIndex = 0; optionIndex < keptOptions.size(); ++optionIndex) {
            const KeptOption& keptOption = keptOptions.at(optionIndex);
            if (givenOptions.at(optionIndex)) {
                continue;
            }
            for (const std::string_view variable: keptOption.variables) {
                if (variable.empty()) {
                    continue;
                }
                const auto found = gameStart.environment.find(std::string(variable));
                if (found != gameStart.environment.end() && !found->second.empty()) {
                    linkArguments.emplace_back(keptOption.name);
                    linkArguments.push_back(found->second);
                    break;
                }
            }
        }
        linkArguments.insert(linkArguments.end(), startArguments.begin(), startArguments.end());
        return linkArguments;
    }

    std::string MapLinkStartCommand::windowsCommand(std::string_view executable, const std::vector<std::string>& arguments) const {
        // The program's path is read up to the next quote (no escapes), so it is always quoted.
        std::string command = "\"" + std::string(executable) + "\"";
        for (const std::string& argument: arguments) {
            command += ' ';
            command += this->windowsQuoted(argument);
        }
        command += " \"%1\"";
        return command;
    }

    std::string MapLinkStartCommand::windowsQuoted(std::string_view argument) const {
        if (!argument.empty() && argument.find_first_of(" \t\"") == std::string_view::npos) {
            return std::string(argument);
        }
        std::string quoted = "\"";
        std::size_t backslashes = 0;
        for (const char character: argument) {
            if (character == '\\') {
                ++backslashes;
                continue;
            }
            if (character == '"') {
                quoted.append(backslashes * 2 + 1, '\\');
            } else {
                quoted.append(backslashes, '\\');
            }
            backslashes = 0;
            quoted += character;
        }
        quoted.append(backslashes * 2, '\\');
        quoted += '"';
        return quoted;
    }

}
