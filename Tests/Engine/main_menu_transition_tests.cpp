// The main menu's emblem transitions (GameClient/GameWindowTransitions.h) played forward and back frame by frame, as
// TransitionGroup plays them: forward frames 1 to the transition's length, back from the length less one to 0. SOLO
// PLAY grows the emblem of the button under the mouse (MAINMENUMEDIUMSCALEUP: WinFactionUS -> WinFactionUSMedium)
// and shrinks it back when the mouse leaves; a reverse that does nothing leaves the grown emblem on the screen or,
// in the middle of the grow (both windows hidden), no emblem at all.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowTransitions.h"

#include "MenuWindows.h"

namespace {
    // Forward from frame 1 to the transition's length (or the given last frame), as TransitionGroup::update does.
    void playForward(Transition& transition, Int lastFrame) {
        for (Int frame = 1; frame <= lastFrame; ++frame) {
            transition.update(frame);
        }
    }

    // TransitionGroup::reverse, then its updates back from the length less one to 0.
    void playBack(Transition& transition) {
        transition.reverse();
        for (Int frame = transition.getFrameLength() - 1; frame >= 0; --frame) {
            transition.update(frame);
        }
    }
}

TEST_CASE("MainMenuMediumScaleUpTransition", "[reverse]") {
    MenuWindows menuWindows;
    GameWindow& emblemWindow = menuWindows.createHiddenWindow("MainMenu.wnd:WinFactionUS");
    GameWindow& mediumWindow = menuWindows.createHiddenWindow("MainMenu.wnd:WinFactionUSMedium");
    emblemWindow.winHide(FALSE);
    MainMenuMediumScaleUpTransition transition;
    transition.init(&emblemWindow);

    SECTION("the emblem has grown: it shrinks back") {
        playForward(transition, transition.getFrameLength());
        REQUIRE(emblemWindow.winIsHidden());
        REQUIRE_FALSE(mediumWindow.winIsHidden());

        playBack(transition);

        CHECK(transition.isFinished());
        CHECK_FALSE(emblemWindow.winIsHidden());
        CHECK(mediumWindow.winIsHidden());
    }
    SECTION("the emblem has grown at once (skip, as GameWindowTransitionsHandler::reverse does): it shrinks back") {
        transition.skip();
        REQUIRE(emblemWindow.winIsHidden());

        playBack(transition);

        CHECK(transition.isFinished());
        CHECK_FALSE(emblemWindow.winIsHidden());
        CHECK(mediumWindow.winIsHidden());
    }
    SECTION("the mouse leaves in the middle of the grow: the small emblem comes back") {
        playForward(transition, 1);
        REQUIRE(emblemWindow.winIsHidden());
        REQUIRE(mediumWindow.winIsHidden());

        playBack(transition);

        CHECK(transition.isFinished());
        CHECK_FALSE(emblemWindow.winIsHidden());
        CHECK(mediumWindow.winIsHidden());
    }
    SECTION("no window: finished at once") {
        MainMenuMediumScaleUpTransition transitionWithoutWindow;
        transitionWithoutWindow.init(nullptr);

        transitionWithoutWindow.reverse();

        CHECK(transitionWithoutWindow.isFinished());
    }
}

TEST_CASE("MainMenuSmallScaleDownTransition", "[reverse]") {
    MenuWindows menuWindows;
    GameWindow& emblemWindow = menuWindows.createHiddenWindow("MainMenu.wnd:WinFactionUS");
    GameWindow& smallWindow = menuWindows.createHiddenWindow("MainMenu.wnd:WinFactionUSSmall");
    emblemWindow.winHide(FALSE);
    MainMenuSmallScaleDownTransition transition;
    transition.init(&emblemWindow);

    SECTION("the emblem has shrunk: it grows back") {
        playForward(transition, transition.getFrameLength());
        REQUIRE(emblemWindow.winIsHidden());
        REQUIRE_FALSE(smallWindow.winIsHidden());

        playBack(transition);

        CHECK(transition.isFinished());
        CHECK_FALSE(emblemWindow.winIsHidden());
        CHECK(smallWindow.winIsHidden());
    }
    SECTION("reversed in the middle: the emblem comes back") {
        playForward(transition, 1);
        REQUIRE(emblemWindow.winIsHidden());

        playBack(transition);

        CHECK(transition.isFinished());
        CHECK_FALSE(emblemWindow.winIsHidden());
        CHECK(smallWindow.winIsHidden());
    }
    SECTION("no window: finished at once") {
        MainMenuSmallScaleDownTransition transitionWithoutWindow;
        transitionWithoutWindow.init(nullptr);

        transitionWithoutWindow.reverse();

        CHECK(transitionWithoutWindow.isFinished());
    }
}

TEST_CASE("MainMenuScaleUpTransition", "[reverse]") {
    MenuWindows menuWindows;
    GameWindow& emblemWindow = menuWindows.createHiddenWindow("MainMenu.wnd:WinFactionUS");
    GameWindow& growMarkerWindow = menuWindows.createHiddenWindow("MainMenu.wnd:WinGrowMarker");
    emblemWindow.winHide(FALSE);
    MainMenuScaleUpTransition transition;
    transition.init(&emblemWindow);

    SECTION("the emblem has grown to the marker: the marker goes away again") {
        playForward(transition, transition.getFrameLength());
        REQUIRE(emblemWindow.winIsHidden());
        REQUIRE_FALSE(growMarkerWindow.winIsHidden());

        playBack(transition);

        CHECK(transition.isFinished());
        CHECK(growMarkerWindow.winIsHidden());
    }
    SECTION("no window: finished at once") {
        MainMenuScaleUpTransition transitionWithoutWindow;
        transitionWithoutWindow.init(nullptr);

        transitionWithoutWindow.reverse();

        CHECK(transitionWithoutWindow.isFinished());
    }
}
