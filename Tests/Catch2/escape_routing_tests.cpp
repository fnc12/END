// GeneralsX @feature fnc12 08/12/2026 What Esc acts on in a game (Core/GameEngine/Include/GameClient/EscapeRouting.h):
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
