// What Esc acts on in a game and in the shell (Core/GameEngine/Include/GameClient/EscapeRouting.h):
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

// Esc in the shell presses the Back button of the screen on top: the owner's
// playtest of 09/12/2026, Esc on the main menu's MULTIPLAYER submenu did nothing.
namespace {
    ShellButton shown(const char* name) {
        return {name, true, true};
    }
    ShellButton hidden(const char* name) {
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
    CHECK(escapeRouting.shellBackButton({shown("SkirmishGameOptionsMenu.wnd:ButtonBack")}) ==
          std::optional<std::size_t>(0));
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

// A message box answers Esc and Enter: the owner's report of 10/12/2026, the MAP
// LINK box ("The map could not be opened: ...") has a single OK and Esc and Enter did nothing.
namespace {
    // EA's MessageBox.wnd as gogoMessageBox leaves it: the buttons it was not asked for stay hidden.
    std::vector<ShellButton> messageBox(bool ok, bool yes, bool no, bool cancel) {
        return {
            {"MessageBox.wnd:ButtonOk", ok, true},
            {"MessageBox.wnd:ButtonYes", yes, true},
            {"MessageBox.wnd:ButtonNo", no, true},
            {"MessageBox.wnd:ButtonCancel", cancel, true},
        };
    }
}

TEST_CASE("Message box: Esc and Enter press the single OK (the MAP LINK box)") {
    const EscapeRouting escapeRouting;
    const std::vector<ShellButton> okBox = messageBox(true, false, false, false);
    CHECK(escapeRouting.messageBoxButton(MessageBoxKey::Escape, okBox) == std::optional<std::size_t>(0));
    CHECK(escapeRouting.messageBoxButton(MessageBoxKey::Enter, okBox) == std::optional<std::size_t>(0));
}

TEST_CASE("Message box: the other message box layouts answer too") {
    const EscapeRouting escapeRouting;
    const std::vector<ShellButton> quitBox = {{"QuitMessageBox.wnd:ButtonOk", true, true}};
    CHECK(escapeRouting.messageBoxButton(MessageBoxKey::Enter, quitBox) == std::optional<std::size_t>(0));
    const std::vector<ShellButton> extendedBox = {
        {"ExtendedMessageBox.wnd:ButtonOk", false, true},
        {"ExtendedMessageBox.wnd:ButtonCancel", true, true},
        {"ExtendedMessageBox.wnd:ButtonYes", true, true},
    };
    CHECK(escapeRouting.messageBoxButton(MessageBoxKey::Escape, extendedBox) == std::optional<std::size_t>(1));
}

TEST_CASE("Message box: a single CANCEL (the map download, \"Signing in...\") is pressed by Esc, not by Enter") {
    const EscapeRouting escapeRouting;
    const std::vector<ShellButton> cancelBox = messageBox(false, false, false, true);
    CHECK(escapeRouting.messageBoxButton(MessageBoxKey::Escape, cancelBox) == std::optional<std::size_t>(3));
    CHECK_FALSE(escapeRouting.messageBoxButton(MessageBoxKey::Enter, cancelBox).has_value());
}

TEST_CASE("Message box: with several buttons Esc presses CANCEL, else NO, and Enter presses nothing") {
    const EscapeRouting escapeRouting;
    const std::vector<ShellButton> okCancel = messageBox(true, false, false, true);
    CHECK(escapeRouting.messageBoxButton(MessageBoxKey::Escape, okCancel) == std::optional<std::size_t>(3));
    CHECK_FALSE(escapeRouting.messageBoxButton(MessageBoxKey::Enter, okCancel).has_value());
    const std::vector<ShellButton> yesNo = messageBox(false, true, true, false);
    CHECK(escapeRouting.messageBoxButton(MessageBoxKey::Escape, yesNo) == std::optional<std::size_t>(2));
    CHECK_FALSE(escapeRouting.messageBoxButton(MessageBoxKey::Enter, yesNo).has_value());
    const std::vector<ShellButton> yesNoCancel = messageBox(false, true, true, true);
    CHECK(escapeRouting.messageBoxButton(MessageBoxKey::Escape, yesNoCancel) == std::optional<std::size_t>(3));
}

TEST_CASE("Message box: a disabled button, other windows' buttons and an empty box are left alone") {
    const EscapeRouting escapeRouting;
    CHECK_FALSE(
        escapeRouting.messageBoxButton(MessageBoxKey::Escape, {{"MessageBox.wnd:ButtonOk", true, false}}).has_value());
    CHECK_FALSE(
        escapeRouting.messageBoxButton(MessageBoxKey::Enter, messageBox(false, false, false, false)).has_value());
    CHECK_FALSE(
        escapeRouting.messageBoxButton(MessageBoxKey::Enter, {{"PopupHostGame.wnd:ButtonOk", true, true}}).has_value());
    CHECK_FALSE(
        escapeRouting.messageBoxButton(MessageBoxKey::Escape, {{"DifficultySelect.wnd:ButtonCancel", true, true}})
            .has_value());
}

TEST_CASE("Message box: which window names are message box buttons") {
    const EscapeRouting escapeRouting;
    CHECK(escapeRouting.isMessageBoxButtonName("MessageBox.wnd:ButtonOk"));
    CHECK(escapeRouting.isMessageBoxButtonName("QuitMessageBox.wnd:ButtonYes"));
    CHECK(escapeRouting.isMessageBoxButtonName("ExtendedMessageBox.wnd:ButtonCancel"));
    CHECK_FALSE(escapeRouting.isMessageBoxButtonName("MessageBox.wnd:StaticTextMessage"));
    CHECK_FALSE(escapeRouting.isMessageBoxButtonName("MessageBox.wnd:MessageBoxParent"));
    CHECK_FALSE(escapeRouting.isMessageBoxButtonName("OptionsMenu.wnd:ButtonOk"));
    CHECK_FALSE(escapeRouting.isMessageBoxButtonName("ButtonOk"));
}

// The Back side button of the mouse in a match closes the window over the game Esc closes first (the owner's request
// of 30/12/2026: Back on the General's promotion window), but it never opens or closes the pause menu.
TEST_CASE("EscapeRouting", "[routeBack]") {
    const EscapeRouting escapeRouting;
    SECTION("nothing open over the game: nothing, Back opens no pause menu") {
        CHECK_FALSE(escapeRouting.routeBack(false, overlays(false, false)).has_value());
        CHECK_FALSE(escapeRouting.routeBack(false, {}).has_value());
    }
    SECTION("the General's Powers window is closed") {
        CHECK(escapeRouting.routeBack(false, overlays(false, true)) == std::optional(EscapeTarget::GeneralsPowers));
    }
    SECTION("the Tab player list is closed") {
        CHECK(escapeRouting.routeBack(false, overlays(true, false)) == std::optional(EscapeTarget::Diplomacy));
    }
    SECTION("with both open the topmost is closed first, as Esc does") {
        CHECK(escapeRouting.routeBack(false, overlays(true, true)) == std::optional(EscapeTarget::Diplomacy));
    }
    SECTION("an open pause menu: nothing, neither the menu nor a window under it is closed") {
        CHECK_FALSE(escapeRouting.routeBack(true, overlays(false, false)).has_value());
        CHECK_FALSE(escapeRouting.routeBack(true, overlays(true, true)).has_value());
    }
}
