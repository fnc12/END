#include "end_triggers_fixtures.h"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>

namespace end_triggers_tests {

    std::string hormuzTension() {
        const std::filesystem::path path =
            std::filesystem::path(END_EDITOR_REPOSITORY_DIR) / "scripts" / "qa" / "maps" / "hormuz" / "hormuz.etg";
        std::ifstream file(path, std::ios::binary);
        if (!file) {
            FAIL("cannot read " + path.string());
        }
        return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    }
}
