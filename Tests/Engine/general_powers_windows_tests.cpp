/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 fnc12
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// GeneralPowersWindows (GameClient/GeneralPowersWindows.h): the control bar's general's button and rank bar on a map
// with the general's powers and on one without them (its rule general_powers = off). One test case per function, a
// section per branch; the windows are real windows of the headless game's window manager.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "GameClient/GameWindow.h"
#include "GameClient/GeneralPowersWindows.h"

#include "MenuWindows.h"

namespace {
    // The three windows as the control bar's .wnd makes them: shown and enabled.
    struct ControlBarWindows {
        MenuWindows menuWindows;
        GameWindow& generalButtonWindow = shownWindow("ControlBar.wnd:ButtonGeneral");
        GameWindow& experienceBarWindow = shownWindow("ControlBar.wnd:GeneralsExp");
        GameWindow& experienceBarFrameWindow = shownWindow("ControlBar.wnd:ExpBarForeground");

        GameWindow& shownWindow(std::string_view name) {
            GameWindow& window = this->menuWindows.createHiddenWindow(name);
            window.winHide(false);
            window.winEnable(true);
            return window;
        }

        GeneralPowersWindows generalPowersWindows() {
            return GeneralPowersWindows(&this->generalButtonWindow,
                                        &this->experienceBarWindow,
                                        &this->experienceBarFrameWindow);
        }

        void hideAll() {
            this->generalButtonWindow.winHide(true);
            this->experienceBarWindow.winHide(true);
            this->experienceBarFrameWindow.winHide(true);
        }
    };
}  // namespace

TEST_CASE("GeneralPowersWindows", "[showForPlayer]") {
    ControlBarWindows controlBarWindows;

    SECTION("the general's powers on: the button shown and enabled, the rank bar shown") {
        controlBarWindows.hideAll();
        controlBarWindows.generalButtonWindow.winEnable(false);

        controlBarWindows.generalPowersWindows().showForPlayer(false);

        CHECK_FALSE(controlBarWindows.generalButtonWindow.winIsHidden());
        CHECK(controlBarWindows.generalButtonWindow.winGetEnabled());
        CHECK_FALSE(controlBarWindows.experienceBarWindow.winIsHidden());
        CHECK_FALSE(controlBarWindows.experienceBarFrameWindow.winIsHidden());
    }
    SECTION("the general's powers off: the button and the rank bar hidden") {
        controlBarWindows.generalPowersWindows().showForPlayer(true);

        CHECK(controlBarWindows.generalButtonWindow.winIsHidden());
        CHECK(controlBarWindows.experienceBarWindow.winIsHidden());
        CHECK(controlBarWindows.experienceBarFrameWindow.winIsHidden());
    }
    SECTION("no windows (a .wnd without them): nothing happens") {
        GeneralPowersWindows generalPowersWindows(nullptr, nullptr, nullptr);

        generalPowersWindows.showForPlayer(false);
        generalPowersWindows.showForPlayer(true);
    }
}

TEST_CASE("GeneralPowersWindows", "[showForObserver]") {
    ControlBarWindows controlBarWindows;

    SECTION("the general's powers on: the button shown but disabled, the rank bar shown") {
        controlBarWindows.hideAll();

        controlBarWindows.generalPowersWindows().showForObserver(false);

        CHECK_FALSE(controlBarWindows.generalButtonWindow.winIsHidden());
        CHECK_FALSE(controlBarWindows.generalButtonWindow.winGetEnabled());
        CHECK_FALSE(controlBarWindows.experienceBarWindow.winIsHidden());
        CHECK_FALSE(controlBarWindows.experienceBarFrameWindow.winIsHidden());
    }
    SECTION("the general's powers off: the button and the rank bar hidden") {
        controlBarWindows.generalPowersWindows().showForObserver(true);

        CHECK(controlBarWindows.generalButtonWindow.winIsHidden());
        CHECK(controlBarWindows.experienceBarWindow.winIsHidden());
        CHECK(controlBarWindows.experienceBarFrameWindow.winIsHidden());
    }
    SECTION("no windows (a .wnd without them): nothing happens") {
        GeneralPowersWindows generalPowersWindows(nullptr, nullptr, nullptr);

        generalPowersWindows.showForObserver(false);
        generalPowersWindows.showForObserver(true);
    }
}
