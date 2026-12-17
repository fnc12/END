// GeneralsX @bugfix fnc12 10/12/2026 The resolution of a game with none in Options.ini: the desktop's, not 800x600
// (Core/GameEngine/Include/Common/DefaultResolutionChoice.h).
#include <catch2/catch_all.hpp>

#include <vector>

#include "Common/DefaultResolutionChoice.h"

namespace {
    const DisplayResolution oldDefault{800, 600};
}

TEST_CASE("DefaultResolutionChoice: the desktop's resolution when the device lists it") {
    const std::vector<DisplayResolution> supported{{800, 600}, {1024, 768}, {1920, 1080}, {1920, 1440}, {2560, 1440}};
    CHECK(DefaultResolutionChoice().choose({2560, 1440}, supported, oldDefault) == DisplayResolution{2560, 1440});
    CHECK(DefaultResolutionChoice().choose({1920, 1080}, supported, oldDefault) == DisplayResolution{1920, 1080});
}

TEST_CASE("DefaultResolutionChoice: else the largest mode of the desktop's shape, not a larger 4:3 one") {
    const std::vector<DisplayResolution> supported{{800, 600}, {1600, 900}, {1920, 1080}, {1920, 1440}};
    CHECK(DefaultResolutionChoice().choose({2560, 1440}, supported, oldDefault) == DisplayResolution{1920, 1080});
    // 16:10.
    CHECK(DefaultResolutionChoice().choose({1920, 1200}, {{1600, 1200}, {1680, 1050}, {1280, 800}}, oldDefault) ==
          DisplayResolution{1680, 1050});
}

TEST_CASE("DefaultResolutionChoice: else the largest mode that fits the desktop") {
    // An ultrawide desktop: no 21:9 mode listed.
    CHECK(DefaultResolutionChoice().choose({3440, 1440}, {{1920, 1080}, {2560, 1440}, {3840, 2160}}, oldDefault) ==
          DisplayResolution{2560, 1440});
}

TEST_CASE("DefaultResolutionChoice: the old default only when nothing better is known") {
    CHECK(DefaultResolutionChoice().choose({0, 0}, {{1920, 1080}}, oldDefault) == oldDefault);
    CHECK(DefaultResolutionChoice().choose({1280, 720}, {{1920, 1080}}, oldDefault) == oldDefault);
    // No list: the desktop's, the device refuses it if it must (W3DDisplay then tries a safe mode).
    CHECK(DefaultResolutionChoice().choose({2560, 1440}, {}, oldDefault) == DisplayResolution{2560, 1440});
}

TEST_CASE("DefaultResolutionChoice: at start, an Options.ini resolution the device does not list gives way to the "
          "desktop's") {
    const std::vector<DisplayResolution> supported{{800, 600}, {1920, 1080}, {2560, 1440}};
    CHECK(
        DefaultResolutionChoice().chooseAtStart(ResolutionSource::OptionsFile, {1920, 1440}, {2560, 1440}, supported) ==
        DisplayResolution{2560, 1440});
    // A listed one is the player's choice.
    CHECK(
        DefaultResolutionChoice().chooseAtStart(ResolutionSource::OptionsFile, {1920, 1080}, {2560, 1440}, supported) ==
        DisplayResolution{1920, 1080});
    // No list to check against: kept.
    CHECK(DefaultResolutionChoice().chooseAtStart(ResolutionSource::OptionsFile, {1920, 1440}, {2560, 1440}, {}) ==
          DisplayResolution{1920, 1440});
}

TEST_CASE("DefaultResolutionChoice: at start, -xres/-yres are kept and GameData.ini's default is replaced") {
    const std::vector<DisplayResolution> supported{{800, 600}, {1920, 1080}, {2560, 1440}};
    CHECK(
        DefaultResolutionChoice().chooseAtStart(ResolutionSource::CommandLine, {5120, 1440}, {2560, 1440}, supported) ==
        DisplayResolution{5120, 1440});
    CHECK(DefaultResolutionChoice().chooseAtStart(ResolutionSource::GameData, oldDefault, {2560, 1440}, supported) ==
          DisplayResolution{2560, 1440});
    CHECK(DefaultResolutionChoice().chooseAtStart(ResolutionSource::GameData, oldDefault, {0, 0}, supported) ==
          oldDefault);
}
