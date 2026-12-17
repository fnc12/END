// GeneralsX @feature fnc12 10/12/2026 The Options menu's GENERALSX OPTIONS button
// (Core/GameEngine/Include/GameClient/OptionsMenuGeneralsXButton.h): the owner's decision of 10/12/2026, GeneralsX's
// settings open from OPTIONS, not from a button of their own in the main menu.
#include <catch2/catch_all.hpp>

#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "GameClient/EndMenuText.h"
#include "GameClient/EscapeRouting.h"
#include "GameClient/OptionsMenuGeneralsXButton.h"

namespace {
    // A window of OptionsMenu.wnd as the engine places it: each corner of its 800x600 rectangle scaled to the screen
    // and rounded, then made relative to its parent.
    struct ScaledLayout {
        double horizontalScale;
        double verticalScale;

        int pixelX(int units) const {
            return static_cast<int>(units * this->horizontalScale + 0.5);
        }

        int pixelY(int units) const {
            return static_cast<int>(units * this->verticalScale + 0.5);
        }

        WindowRectangle place(int left, int top, int right, int bottom, int parentLeft, int parentTop) const {
            WindowRectangle rectangle;
            rectangle.x = this->pixelX(left) - this->pixelX(parentLeft);
            rectangle.y = this->pixelY(top) - this->pixelY(parentTop);
            rectangle.width = this->pixelX(right) - this->pixelX(left);
            rectangle.height = this->pixelY(bottom) - this->pixelY(top);
            return rectangle;
        }

        // OptionsMenuParentOld, (135, 19)-(650, 586).
        WindowRectangle parent() const {
            return this->place(135, 19, 650, 586, 0, 0);
        }

        // ButtonBack in it, (476, 528)-(635, 560).
        WindowRectangle backButton() const {
            return this->place(476, 528, 635, 560, 135, 19);
        }
    };
}

TEST_CASE("GENERALSX OPTIONS button: at 800x600 it fills the title row right of OPTIONS") {
    const OptionsMenuGeneralsXButton optionsMenuGeneralsXButton;
    const ScaledLayout layout{1.0, 1.0};
    const WindowRectangle button = optionsMenuGeneralsXButton.rectangle(layout.parent(), layout.backButton());
    // (420, 21)-(635, 53) on the screen.
    CHECK(button.x == 420 - 135);
    CHECK(button.y == 21 - 19);
    CHECK(button.width == 215);
    CHECK(button.height == 32);
    // Right of the title OPTIONS (152-416) and above the line under it (y 55).
    CHECK(button.x + 135 > 416);
    CHECK(button.y + 19 + button.height < 55);
}

TEST_CASE("GENERALSX OPTIONS button: scaled with the menu and right-aligned with BACK at any resolution") {
    const OptionsMenuGeneralsXButton optionsMenuGeneralsXButton;
    // 1024x768, 1920x1080 (EA stretches the 800x600 layout), 2560x1440, 1366x768 and a small 640x480.
    const std::vector<ScaledLayout> layouts = {
        {1.28, 1.28},
        {2.4, 1.8},
        {3.2, 2.4},
        {1.7075, 1.28},
        {0.8, 0.8},
    };
    for (const ScaledLayout& layout: layouts) {
        CAPTURE(layout.horizontalScale, layout.verticalScale);
        const WindowRectangle back = layout.backButton();
        const WindowRectangle button = optionsMenuGeneralsXButton.rectangle(layout.parent(), back);
        // Where the engine would place (420, 21)-(635, 53), give or take a pixel of rounding.
        const WindowRectangle expected = layout.place(420, 21, 635, 53, 135, 19);
        CHECK(std::abs(button.x - expected.x) <= 1);
        CHECK(std::abs(button.y - expected.y) <= 1);
        CHECK(button.x + button.width == back.x + back.width);
        CHECK(button.height == back.height);
        // Inside the title row: right of OPTIONS, above the line.
        CHECK(button.x + layout.pixelX(135) > layout.pixelX(416));
        CHECK(button.y + layout.pixelY(19) + button.height <= layout.pixelY(55));
    }
}

TEST_CASE("GENERALSX OPTIONS button: Esc on the Options menu presses BACK, never this button") {
    const EscapeRouting escapeRouting;
    const OptionsMenuGeneralsXButton optionsMenuGeneralsXButton;
    const std::string buttonName(optionsMenuGeneralsXButton.windowName());
    CHECK_FALSE(escapeRouting.isBackButtonName(buttonName));
    // The Options menu as ShellEscape collects it: the new button comes after EA's.
    const std::vector<ShellButton> optionsMenu = {
        {"OptionsMenu.wnd:ButtonBack", true, true},
        {"OptionsMenu.wnd:ButtonAccept", true, true},
        {"OptionsMenu.wnd:ButtonDefaults", true, true},
        {"OptionsMenu.wnd:ButtonFirewallRefresh", true, true},
        {buttonName, true, true},
    };
    CHECK(escapeRouting.shellBackButton(optionsMenu) == std::optional<std::size_t>(0));
}

TEST_CASE("GeneralsX settings window: Esc presses its CANCEL (ButtonClose), not the Options menu's BACK under it") {
    const EscapeRouting escapeRouting;
    CHECK(escapeRouting.isBackButtonName("GeneralsXMenu.wnd:ButtonClose"));
    CHECK(escapeRouting.isBackButtonName("PopupPlayerInfo.wnd:ButtonClose"));
    const std::vector<ShellButton> generalsXMenu = {
        {"GeneralsXMenu.wnd:ButtonDefaults", true, true},
        {"GeneralsXMenu.wnd:ButtonAccept", true, true},
        {"GeneralsXMenu.wnd:ButtonClose", true, true},
    };
    CHECK(escapeRouting.shellBackButton(generalsXMenu) == std::optional<std::size_t>(2));
}

TEST_CASE("GeneralsX settings: the button, the title and the credit line in English and Russian") {
    const EndMenuText endMenuText;
    CHECK(endMenuText.generalsXOptions(false) == L"GENERALSX OPTIONS");
    // "НАСТРОЙКИ GENERALSX", in capitals like EA's Russian buttons.
    CHECK(endMenuText.generalsXOptions(true) ==
          std::wstring_view(L"\x041D\x0410\x0421\x0422\x0420\x041E\x0419\x041A\x0418 GENERALSX"));
    for (const bool russian: {false, true}) {
        CAPTURE(russian);
        CHECK(endMenuText.isMenuCase(endMenuText.generalsXOptions(russian)));
        CHECK(endMenuText.isRussianText(endMenuText.generalsXOptions(russian)) == russian);
        CHECK(endMenuText.isRussianText(endMenuText.generalsXCredit(russian)) == russian);
        // Who made it, by their GitHub names, in both languages; short enough for one line.
        const std::wstring_view credit = endMenuText.generalsXCredit(russian);
        CHECK(credit.find(L"GeneralsX") != std::wstring_view::npos);
        CHECK(credit.find(L"fbraz3") != std::wstring_view::npos);
        CHECK(credit.find(L"dorinand") != std::wstring_view::npos);
        CHECK(credit.find(L"END") != std::wstring_view::npos);
        CHECK(credit.size() <= 110);
        // No long dash in public text.
        CHECK(credit.find(L'\x2014') == std::wstring_view::npos);
    }
    CHECK(endMenuText.generalsXCredit(false) ==
          L"From GeneralsX, a fork by Felipe Braz (fbraz3) and contributors (ultrawide: dorinand), plus END additions");
}
