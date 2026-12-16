// GeneralsX @feature fnc12 14/12/2026 The map dialog's places (Core/GameEngine/Include/GameClient/MapSelectDialogLayout.h):
// nearly the whole screen with margins, every part inside the panel, no part over another, the preview square, room
// for more tabs and a search field in the tabs' row.
#include <catch2/catch_all.hpp>

#include "GameClient/MapSelectDialogLayout.h"

#include <vector>

namespace {

    bool inside(const WindowRectangle& part, const WindowRectangle& panel) {
        return part.x >= panel.x && part.y >= panel.y && part.x + part.width <= panel.x + panel.width &&
               part.y + part.height <= panel.y + panel.height;
    }

    bool overlap(const WindowRectangle& left, const WindowRectangle& right) {
        return left.x < right.x + right.width && right.x < left.x + left.width && left.y < right.y + right.height &&
               right.y < left.y + left.height;
    }

}

TEST_CASE("Map select dialog layout: big, inside the screen, parts apart") {
    const MapSelectDialogLayout layout;
    const int sizes[][2] =
        {{800, 600}, {1024, 768}, {1280, 1024}, {1920, 1080}, {2560, 1440}, {3440, 1440}, {3840, 2160}};
    for (const auto& size: sizes) {
        const int width = size[0];
        const int height = size[1];
        CAPTURE(width, height);
        const MapSelectDialogPlaces places = layout.placesFor(width, height);
        const WindowRectangle screen = {0, 0, width, height};
        CHECK(inside(places.panel, screen));
        // Roughly the whole screen with margins.
        CHECK(places.panel.width >= width * 0.85);
        CHECK(places.panel.height >= height * 0.85);
        CHECK(places.panel.x > 0);
        CHECK(places.panel.y > 0);

        std::vector<WindowRectangle> parts =
            {places.title, places.mapList, places.preview, places.mapInfo, places.acceptButton, places.cancelButton};
        parts.insert(parts.end(), places.tabs.begin(), places.tabs.end());
        for (size_t index = 0; index < parts.size(); ++index) {
            CAPTURE(index);
            CHECK(parts.at(index).width > 0);
            CHECK(parts.at(index).height > 0);
            CHECK(inside(parts.at(index), places.panel));
            for (size_t other = index + 1; other < parts.size(); ++other) {
                CAPTURE(other);
                CHECK_FALSE(overlap(parts.at(index), parts.at(other)));
            }
        }

        CHECK(places.preview.width == places.preview.height);
        // The map's text under the preview, as wide as the preview's column, at least 110 of EA's 600 pixels high.
        CHECK(places.mapInfo.y > places.preview.y + places.preview.height);
        CHECK(places.mapInfo.x <= places.preview.x);
        CHECK(places.mapInfo.x + places.mapInfo.width >= places.preview.x + places.preview.width);
        CHECK(places.mapInfo.height >= height * 110 / 600);
        CHECK(places.mapInfo.y + places.mapInfo.height < places.acceptButton.y);
        // The list takes most of the panel's width and its full height under the tabs.
        CHECK(places.mapList.width >= places.panel.width / 2);
        CHECK(places.mapList.y + places.mapList.height == places.cancelButton.y + places.cancelButton.height);
        // The tabs are in one row, left to right, and leave at least a quarter of the row for more tabs and a search field.
        for (size_t index = 1; index < places.tabs.size(); ++index) {
            CHECK(places.tabs.at(index).y == places.tabs.at(0).y);
            CHECK(places.tabs.at(index).x > places.tabs.at(index - 1).x);
        }
        const WindowRectangle& lastTab = places.tabs.back();
        CHECK(places.panel.x + places.panel.width - (lastTab.x + lastTab.width) >= places.panel.width / 4);
        // Accept above Cancel, at the bottom right as in EA's dialog.
        CHECK(places.acceptButton.y < places.cancelButton.y);
        CHECK(places.acceptButton.x == places.cancelButton.x);
    }
}

TEST_CASE("Map select dialog layout: heights follow the screen like EA's 800 x 600 layouts") {
    const MapSelectDialogLayout layout;
    const MapSelectDialogPlaces small = layout.placesFor(800, 600);
    const MapSelectDialogPlaces large = layout.placesFor(2560, 1440);
    CHECK(small.tabs.at(0).height == 24);
    CHECK(large.tabs.at(0).height == 58);
    CHECK(small.acceptButton.height == 30);
    CHECK(large.acceptButton.height == 72);
}
