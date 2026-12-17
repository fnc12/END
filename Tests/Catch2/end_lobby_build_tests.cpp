// END @feature fnc12 17/12/2026 The LAN lobby keeps END builds apart (Core/GameEngine/Include/GameNetwork/EndLobbyBuild.h):
// the identity as the relay names its rooms, the join request's fields (an older END leaves garbage there), the host's
// announced EV, and the game options reader that knows the key.

#include "GameNetwork/EndLobbyBuild.h"
#include "GameNetwork/GameOptionsReader.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstring>

TEST_CASE("EndLobbyBuild: the identity is the relay room's, from the commit and the INI CRC") {
    const EndLobbyBuild endLobbyBuild("41dbf1ef9cc7d0c4b1e2aa", 0xDDF31B10);
    CHECK(endLobbyBuild.identity() == "END-41dbf1ef9cc7-DDF31B10");
    CHECK(EndLobbyBuild("abc", 0x1).identity() == "END-abc-00000001");
    CHECK(EndLobbyBuild(std::string_view("END-test-other")).identity() == "END-test-other");
    // Never longer than the join request's field can hold with its zero.
    CHECK(EndLobbyBuild(std::string_view(std::string(100, 'x'))).identity().size() == EndLobbyBuild::joinFieldSize - 1);
}

TEST_CASE("EndLobbyBuild: a join request is this build's only with the magic and this identity, terminated") {
    const EndLobbyBuild endLobbyBuild("41dbf1ef9cc7", 0xDDF31B10);
    std::uint32_t magic = 0;
    std::array<char, EndLobbyBuild::joinFieldSize> field{};
    field.fill('?');
    endLobbyBuild.writeJoinFields(magic, field.data(), field.size());
    CHECK(magic == EndLobbyBuild::joinMagic);
    CHECK(std::string(field.data()) == "END-41dbf1ef9cc7-DDF31B10");
    CHECK(field.back() == '\0');
    CHECK(endLobbyBuild.isSameBuild(magic, field.data(), field.size()));

    // Another build: another commit, another INI CRC.
    CHECK_FALSE(EndLobbyBuild("7ba20ad8cf8f", 0xDDF31B10).isSameBuild(magic, field.data(), field.size()));
    CHECK_FALSE(EndLobbyBuild("41dbf1ef9cc7", 0x12345678).isSameBuild(magic, field.data(), field.size()));

    // An older END (0.1.5): its message is not cleared, so after EA's fields anything (here: stack garbage).
    std::array<char, EndLobbyBuild::joinFieldSize> garbage{};
    garbage.fill('\x7F');
    CHECK_FALSE(endLobbyBuild.isSameBuild(0xCCCCCCCC, garbage.data(), garbage.size()));
    CHECK_FALSE(endLobbyBuild.isSameBuild(EndLobbyBuild::joinMagic, garbage.data(), garbage.size()));  // no zero
    CHECK_FALSE(endLobbyBuild.isSameBuild(0, field.data(), field.size()));  // the identity without the magic
    CHECK_FALSE(endLobbyBuild.isSameBuild(EndLobbyBuild::joinMagic, nullptr, 0));
    std::array<char, EndLobbyBuild::joinFieldSize> empty{};
    CHECK_FALSE(endLobbyBuild.isSameBuild(EndLobbyBuild::joinMagic, empty.data(), empty.size()));
}

TEST_CASE("EndLobbyBuild: a host's announced build (EV); none is an older END") {
    const EndLobbyBuild endLobbyBuild("41dbf1ef9cc7", 0xDDF31B10);
    CHECK(endLobbyBuild.isSameBuild(std::string_view("END-41dbf1ef9cc7-DDF31B10")));
    CHECK_FALSE(endLobbyBuild.isSameBuild(std::string_view("END-7ba20ad8cf8f-DDF31B10")));
    CHECK_FALSE(endLobbyBuild.isSameBuild(std::string_view("")));
}

TEST_CASE("EndLobbyBuild: EV is a key the game options reader knows") {
    const GameOptionsReader gameOptionsReader;
    CHECK(gameOptionsReader.isKnownKey("EV"));
}
