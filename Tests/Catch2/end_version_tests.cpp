// GeneralsX @feature fnc12 08/12/2026 The text that names an END build (Common/EndVersionText.h) and the version
// file the release packages and the game share (end-version.txt).

#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <regex>
#include <string>

#include "Common/EndVersionText.h"

TEST_CASE("EndVersionText names the version and the commit", "[end_version]") {
    const EndVersionText endVersionText;
    REQUIRE(endVersionText.text("0.1.0", "1a2b3c4", false) == "END 0.1.0 (1a2b3c4)");
    REQUIRE(endVersionText.text("0.1.0", "1a2b3c4", true) == "END 0.1.0 (~1a2b3c4)");
    REQUIRE(endVersionText.text("0.1.0", "", false) == "END 0.1.0");
    REQUIRE(endVersionText.text("", "1a2b3c4", false) == "END 0.0.0 (1a2b3c4)");
}

TEST_CASE("end-version.txt holds MAJOR.MINOR.PATCH", "[end_version]") {
    std::ifstream stream(END_VERSION_FILE);
    REQUIRE(stream);
    std::string version;
    std::getline(stream, version);
    REQUIRE(std::regex_match(version, std::regex("[0-9]+\\.[0-9]+\\.[0-9]+")));
}
