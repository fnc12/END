#pragma once

// What the tests write into a command and read from a saved map, the way a client does: every
// argument is escaped (a Windows path's backslashes, a trigger text's line breaks), and a save
// is an END map whose map_chunks are the EA .map bytes.
#include "command_argument_codec.h"

#include "end_map/end_map_reader.h"

#include <catch2/catch_test_macros.hpp>

#include <concepts>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <variant>

namespace end_editor_tests {

    // One argument of a command, escaped (\n, \t, \\).
    inline std::string argument(std::string_view text) {
        return end_editor::commands::CommandArgumentCodec().encode(text);
    }

    // A path (only a path: a std::string goes to the one above).
    template<class Path>
        requires std::same_as<Path, std::filesystem::path>
    std::string argument(const Path& path) {
        return argument(std::string_view(path.string()));
    }

    // What an END map file holds.
    inline end_map::MapContent endMapContent(const std::filesystem::path& path) {
        std::ifstream file(path, std::ios::binary);
        const std::string bytes{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
        auto read = end_map::EndMapReader().read(bytes);
        REQUIRE(std::holds_alternative<end_map::MapContent>(read));
        return std::get<end_map::MapContent>(std::move(read));
    }

    // The EA .map bytes inside an END map file (its map_chunks).
    inline std::string endMapChunks(const std::filesystem::path& path) {
        const auto content = endMapContent(path);
        return {content.mapChunks.bytes.begin(), content.mapChunks.bytes.end()};
    }
}
