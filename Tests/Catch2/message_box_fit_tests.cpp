// GeneralsX @bugfix fnc12 09/12/2026 The sign-in windows are EA's message box sized to its words
// (Core/GameEngine/Include/GameClient/MessageBoxFit.h): the owner's review found them big black rectangles with little
// text in them (the box had been stretched to 70% of the screen).
#include <catch2/catch_all.hpp>

#include "GameClient/MessageBoxFit.h"

#include <vector>

namespace {
    // EA's MessageBox.wnd (300 x 328 of 800 x 600) as the game makes it for a 1024 x 640 window, measured in the game.
    MessageBoxFitInput eaBoxAt1024x640(int titleTextWidth, int messageTextWidth, std::vector<int> buttonTextWidths) {
        MessageBoxFitInput input;
        input.screenWidth = 1024;
        input.screenHeight = 640;
        input.boxWidth = 384;
        input.titleLeft = 3;
        input.titleBarHeight = 53;
        input.margin = 19;
        input.bottomMargin = 29;
        input.buttonWidth = 115;
        input.buttonHeight = 26;
        input.titleTextWidth = titleTextWidth;
        input.messageTextWidth = messageTextWidth;
        input.buttonTextWidths = buttonTextWidths;
        return input;
    }

    void checkInsideTheBox(const MessageBoxLayout& layout, const MessageBoxFitInput& input) {
        CHECK(layout.box.x >= 0);
        CHECK(layout.box.y >= 0);
        CHECK(layout.box.x + layout.box.width <= input.screenWidth);
        CHECK(layout.box.y + layout.box.height <= input.screenHeight);
        CHECK(layout.message.x + layout.message.width <= layout.box.width);
        CHECK(layout.message.y >= input.titleBarHeight);
        int previousRight = 0;
        for (const MessageBoxRectangle& button: layout.buttons) {
            CHECK(button.x >= previousRight);
            CHECK(button.x + button.width <= layout.box.width);
            CHECK(button.y >= layout.message.y + layout.message.height);
            CHECK(button.y + button.height <= layout.box.height);
            previousRight = button.x + button.width;
        }
    }
}

TEST_CASE("message box fit: short words keep EA's box width and lose its empty space") {
    // "SIGN IN", "Sign in to play online.", SIGN IN WITH TELEGRAM and CANCEL.
    const MessageBoxFitInput input = eaBoxAt1024x640(90, 150, {190, 70});
    const MessageBoxFit fit;
    const MessageBoxLayout layout = fit.layout(input, 16);
    // As wide as its buttons need, not 70% of the screen; never narrower than EA's.
    CHECK(layout.box.width >= input.boxWidth);
    CHECK(layout.box.width < input.screenWidth * 7 / 10);
    // One line of text: far less tall than EA's 350 pixels.
    CHECK(layout.box.height ==
          input.titleBarHeight + input.margin + 16 + input.margin + input.buttonHeight + input.bottomMargin);
    CHECK(layout.box.height < 200);
    REQUIRE(layout.buttons.size() == 2);
    // The label fits with room on its sides; CANCEL keeps EA's width.
    CHECK(layout.buttons.at(0).width >= 190 + input.buttonHeight);
    CHECK(layout.buttons.at(1).width == input.buttonWidth);
    checkInsideTheBox(layout, input);
}

TEST_CASE("message box fit: the browser link's line sets the width and stays on one line") {
    // "http://192.168.64.1:8791/login?n=qghFgP26iEFzhOI-rAwt5CfTRYuosNHN" in Arial 12 at 1024 x 640.
    const MessageBoxFitInput input = eaBoxAt1024x640(260, 430, {150, 130, 80});
    const MessageBoxFit fit;
    const int messageWidth = fit.messageWidth(input);
    CHECK(messageWidth - MessageBoxFit::staticTextWrapInset >= input.messageTextWidth);
    const MessageBoxLayout layout = fit.layout(input, 80);
    CHECK(layout.message.width == messageWidth);
    CHECK(layout.box.width == messageWidth + 2 * input.margin);
    CHECK(layout.box.width < input.screenWidth * 6 / 10);
    REQUIRE(layout.buttons.size() == 3);
    // The row in the middle of the box.
    const int rowLeft = layout.buttons.front().x;
    const int rowRight = layout.buttons.back().x + layout.buttons.back().width;
    CHECK(rowLeft - (layout.box.width - rowRight) <= 1);
    CHECK(rowLeft - (layout.box.width - rowRight) >= -1);
    checkInsideTheBox(layout, input);
}

TEST_CASE("message box fit: a lone CANCEL in the middle") {
    const MessageBoxFitInput input = eaBoxAt1024x640(260, 280, {80});
    const MessageBoxLayout layout = MessageBoxFit().layout(input, 50);
    REQUIRE(layout.buttons.size() == 1);
    CHECK(layout.buttons.at(0).width == input.buttonWidth);
    CHECK(layout.buttons.at(0).x == (layout.box.width - input.buttonWidth) / 2);
    checkInsideTheBox(layout, input);
}

TEST_CASE("message box fit: words wider than the screen keep the box on it") {
    const MessageBoxFitInput input = eaBoxAt1024x640(260, 2000, {600, 600, 80});
    const MessageBoxFit fit;
    CHECK(fit.boxWidth(input) == input.screenWidth * 9 / 10);
    const MessageBoxLayout layout = fit.layout(input, 120);
    REQUIRE(layout.buttons.size() == 3);
    checkInsideTheBox(layout, input);
}

// GeneralsX @feature fnc12 12/12/2026 The providers' window: SIGN IN WITH TELEGRAM, APPLE, GOOGLE and CANCEL one under another.
TEST_CASE("message box fit: stacked buttons, all as wide as the widest, one under another inside the box") {
    MessageBoxFitInput input = eaBoxAt1024x640(90, 150, {190, 170, 175, 70});
    input.stackButtons = true;
    const MessageBoxFit fit;
    const MessageBoxLayout layout = fit.layout(input, 16);
    REQUIRE(layout.buttons.size() == 4);
    CHECK(layout.box.width >= input.boxWidth);
    CHECK(layout.box.y + layout.box.height <= input.screenHeight);
    int previousBottom = layout.message.y + layout.message.height;
    for (const MessageBoxRectangle& button: layout.buttons) {
        CHECK(button.width == layout.buttons.front().width);
        CHECK(button.width >= 190 + input.buttonHeight);
        CHECK(button.x == (layout.box.width - button.width) / 2);
        CHECK(button.y >= previousBottom);
        CHECK(button.y + button.height <= layout.box.height - input.bottomMargin);
        previousBottom = button.y + button.height;
    }
    // Taller than the row of the same buttons by three buttons and their gaps.
    MessageBoxFitInput row = input;
    row.stackButtons = false;
    CHECK(layout.box.height == fit.layout(row, 16).box.height + 3 * input.buttonHeight + 3 * (input.margin / 2));
}
