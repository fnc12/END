// GeneralsX @feature fnc12 08/12/2026 What Esc acts on in a game and in the shell (Core/GameEngine/Include/GameClient/EscapeRouting.h):
// the owner's playtest of 08/12/2026, Esc on the Tab player list opened the pause menu instead of closing the list.
#include <catch2/catch_all.hpp>

#include "GameClient/EscapeRouting.h"

namespace {
    // The windows CommandTranslator passes, topmost first.
    std::vector<InGameOverlay> overlays(bool diplomacyVisible, bool generalsPowersVisible) {
        return {{EscapeTarget::Diplomacy, diplomacyVisible}, {EscapeTarget::GeneralsPowers, generalsPowersVisible}};
    }
}

TEST_CASE("Esc: nothing open over the game opens the pause menu") {
    const EscapeRouting escapeRouting;
    CHECK(escapeRouting.route(false, overlays(false, false)) == EscapeTarget::PauseMenu);
    CHECK(escapeRouting.route(false, {}) == EscapeTarget::PauseMenu);
}

TEST_CASE("Esc: the Tab player list is closed, the pause menu not opened") {
    const EscapeRouting escapeRouting;
    CHECK(escapeRouting.route(false, overlays(true, false)) == EscapeTarget::Diplomacy);
}

TEST_CASE("Esc: the General's Powers window is closed, the pause menu not opened") {
    const EscapeRouting escapeRouting;
    CHECK(escapeRouting.route(false, overlays(false, true)) == EscapeTarget::GeneralsPowers);
}

TEST_CASE("Esc: with two windows open the topmost is closed first, then the other, then the pause menu opens") {
    const EscapeRouting escapeRouting;
    CHECK(escapeRouting.route(false, overlays(true, true)) == EscapeTarget::Diplomacy);
    CHECK(escapeRouting.route(false, overlays(false, true)) == EscapeTarget::GeneralsPowers);
    CHECK(escapeRouting.route(false, overlays(false, false)) == EscapeTarget::PauseMenu);
}

TEST_CASE("Esc: an open pause menu is closed whatever is under it") {
    const EscapeRouting escapeRouting;
    CHECK(escapeRouting.route(true, overlays(false, false)) == EscapeTarget::PauseMenu);
    CHECK(escapeRouting.route(true, overlays(true, true)) == EscapeTarget::PauseMenu);
}

// GeneralsX @feature fnc12 09/12/2026 Esc in the shell presses the Back button of the screen on top: the owner's
// playtest of 09/12/2026, Esc on the main menu's MULTIPLAYER submenu did nothing.
namespace {
    ShellButton shown(const char *name) {
        return {name, true, true};
    }
    ShellButton hidden(const char *name) {
        return {name, false, true};
    }
}

TEST_CASE("Esc in the shell: the MULTIPLAYER submenu presses its BACK") {
    const EscapeRouting escapeRouting;
    // The main menu with MULTIPLAYER open: the other submenus are hidden, EXIT is not a Back button.
    const std::vector<ShellButton> mainMenu = {
        shown("MainMenu.wnd:ButtonExit"),
        hidden("MainMenu.wnd:ButtonSingleBack"),
        shown("MainMenu.wnd:ButtonNetwork"),
        shown("MainMenu.wnd:ButtonEndOnline"),
        shown("MainMenu.wnd:ButtonMultiBack"),
        hidden("MainMenu.wnd:ButtonLoadReplayBack"),
        hidden("MainMenu.wnd:ButtonDiffBack"),
    };
    CHECK(escapeRouting.shellBackButton(mainMenu) == std::optional<std::size_t>(4));
}

TEST_CASE("Esc in the shell: the main menu itself has nothing to press (Esc never quits the game)") {
    const EscapeRouting escapeRouting;
    const std::vector<ShellButton> mainMenu = {
        shown("MainMenu.wnd:ButtonSinglePlayer"),
        shown("MainMenu.wnd:ButtonMultiplayer"),
        shown("MainMenu.wnd:ButtonExit"),
        hidden("MainMenu.wnd:ButtonSingleBack"),
        hidden("MainMenu.wnd:ButtonMultiBack"),
    };
    CHECK_FALSE(escapeRouting.shellBackButton(mainMenu).has_value());
    CHECK_FALSE(escapeRouting.shellBackButton({}).has_value());
}

TEST_CASE("Esc in the shell: a disabled Back button is not pressed") {
    const EscapeRouting escapeRouting;
    CHECK_FALSE(escapeRouting.shellBackButton({{"LanLobbyMenu.wnd:ButtonBack", true, false}}).has_value());
}

TEST_CASE("Esc in the shell: a panel's Cancel over the screen wins over the screen's own Back") {
    const EscapeRouting escapeRouting;
    const std::vector<ShellButton> saveLoad = {
        shown("PopupSaveLoad.wnd:ButtonBack"),
        shown("PopupSaveLoad.wnd:ButtonLoadCancel"),
        hidden("PopupSaveLoad.wnd:ButtonDeleteCancel"),
    };
    CHECK(escapeRouting.shellBackButton(saveLoad) == std::optional<std::size_t>(1));
    CHECK(escapeRouting.shellBackButton({shown("SkirmishGameOptionsMenu.wnd:ButtonBack")}) == std::optional<std::size_t>(0));
    CHECK(escapeRouting.shellBackButton({shown("PopupHostGame.wnd:ButtonCancel")}) == std::optional<std::size_t>(0));
}

TEST_CASE("Esc in the shell: which window names are Back or Cancel buttons") {
    const EscapeRouting escapeRouting;
    CHECK(escapeRouting.isBackButtonName("OptionsMenu.wnd:ButtonBack"));
    CHECK(escapeRouting.isBackButtonName("MainMenu.wnd:ButtonMultiBack"));
    CHECK(escapeRouting.isBackButtonName("DifficultySelect.wnd:ButtonCancel"));
    CHECK(escapeRouting.isBackButtonName("PopupLadderSelect.wnd:ButtonPasswordCancel"));
    CHECK_FALSE(escapeRouting.isBackButtonName("MainMenu.wnd:ButtonExit"));
    CHECK_FALSE(escapeRouting.isBackButtonName("MainMenu.wnd:MainMenuBackground"));
    CHECK_FALSE(escapeRouting.isBackButtonName("ChallengeMenu.wnd:BackgroundWindow"));
    CHECK_FALSE(escapeRouting.isBackButtonName("Screen.wnd:Button"));
}
