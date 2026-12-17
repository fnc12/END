// GeneralsX @bugfix fnc12 11/12/2026 The resolutions the Options menu offers: on Windows (a fullscreen game switches the
// monitor's mode) only modes the device has, never a clamped width the monitor cannot show
// (Core/GameEngine/Include/Common/DisplayModeFilter.h).
#include <catch2/catch_all.hpp>

#include <vector>

#include "Common/DisplayModeFilter.h"

namespace {
    DisplayMode mode(int width, int height, int bitDepth = 32) {
        return DisplayMode{DisplayResolution{width, height}, bitDepth};
    }

    // What a 2560x1440 monitor lists on Windows (NVIDIA), in the device's order.
    const std::vector<DisplayMode> windowsModes{mode(640, 480),
                                                mode(800, 600),
                                                mode(1024, 768),
                                                mode(1280, 1024),
                                                mode(1366, 768),
                                                mode(1600, 1200),
                                                mode(1920, 1080),
                                                mode(1920, 1440),
                                                mode(2560, 1080),
                                                mode(2560, 1440),
                                                mode(3440, 1440)};
}

TEST_CASE("DisplayModeFilter: a fullscreen Windows game is offered only modes the monitor has") {
    const std::vector<DisplayMode> offered = DisplayModeFilter().filter(windowsModes, 0, false);
    CHECK(offered == std::vector<DisplayMode>{mode(800, 600),
                                              mode(1024, 768),
                                              mode(1366, 768),
                                              mode(1600, 1200),
                                              mode(1920, 1080),
                                              mode(1920, 1440),
                                              mode(2560, 1440)});
}

TEST_CASE("DisplayModeFilter: a pillarboxed game clamps the shape into 4:3..16:9") {
    const std::vector<DisplayMode> offered = DisplayModeFilter().filter(windowsModes, 1440, true);
    CHECK(offered == std::vector<DisplayMode>{mode(800, 600),
                                              mode(1024, 768),
                                              mode(1365, 1024),
                                              mode(1366, 768),
                                              mode(1600, 1200),
                                              mode(1920, 1080),
                                              mode(1920, 1440),
                                              mode(2560, 1440)});
}

TEST_CASE("DisplayModeFilter: modes taller than the display, of 16 bits, and repeats are left out") {
    const std::vector<DisplayMode> deviceModes{mode(1920, 1080),
                                               mode(1920, 1080, 16),
                                               mode(1920, 1080),
                                               mode(2560, 1440),
                                               mode(3840, 2160)};
    CHECK(DisplayModeFilter().filter(deviceModes, 1440, true) ==
          std::vector<DisplayMode>{mode(1920, 1080), mode(2560, 1440)});
    CHECK(DisplayModeFilter().filter(deviceModes, 0, false) ==
          std::vector<DisplayMode>{mode(1920, 1080), mode(2560, 1440), mode(3840, 2160)});
}
