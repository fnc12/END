// GeneralsX @bugfix fnc12 09/12/2026 END's main menu buttons are in capitals like EA's next to them
// (Core/GameEngine/Include/GameClient/EndMenuText.h): the owner's playtest of 09/12/2026 found "Online Lobby" next to NETWORK.
#include <catch2/catch_all.hpp>

#include "GameClient/EndMenuText.h"

TEST_CASE("END menu text: the Online Lobby button is in capitals in English and Russian") {
    const EndMenuText endMenuText;
    CHECK(endMenuText.onlineLobby(false) == L"ONLINE LOBBY");
    CHECK(endMenuText.onlineLobby(true) == std::wstring_view(L"\x041E\x041D\x041B\x0410\x0419\x041D \x041B\x041E\x0411\x0411\x0418"));
    CHECK(endMenuText.isMenuCase(endMenuText.onlineLobby(false)));
    CHECK(endMenuText.isMenuCase(endMenuText.onlineLobby(true)));
}

TEST_CASE("END menu text: mixed case is not menu case") {
    const EndMenuText endMenuText;
    CHECK(endMenuText.isMenuCase(L"NETWORK"));
    CHECK(endMenuText.isMenuCase(L"BACK"));
    CHECK_FALSE(endMenuText.isMenuCase(L"Online Lobby"));
    CHECK_FALSE(endMenuText.isMenuCase(L"\x041E\x043D\x043B\x0430\x0439\x043D \x043B\x043E\x0431\x0431\x0438"));
}

TEST_CASE("END menu text: EA's text in Russian makes END's buttons Russian") {
    const EndMenuText endMenuText;
    // GUI:Network from 00RussianZH.big: "ЛОКАЛЬНАЯ СЕТЬ".
    CHECK(endMenuText.isRussianText(L"\x041B\x041E\x041A\x0410\x041B\x042C\x041D\x0410\x042F \x0421\x0415\x0422\x042C"));
    CHECK_FALSE(endMenuText.isRussianText(L"NETWORK"));
    CHECK_FALSE(endMenuText.isRussianText(L""));
}
