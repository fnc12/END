// END's main menu buttons are in capitals like EA's next to them
// (Core/GameEngine/Include/GameClient/EndMenuText.h): the owner's playtest of 09/12/2026 found "Online Lobby" next to NETWORK.
#include <catch2/catch_all.hpp>

#include "GameClient/EndMenuText.h"

TEST_CASE("END menu text: the Online Lobby button is in capitals in English and Russian") {
    const EndMenuText endMenuText;
    CHECK(endMenuText.onlineLobby(false) == L"ONLINE LOBBY");
    CHECK(endMenuText.onlineLobby(true) ==
          std::wstring_view(L"\x041E\x041D\x041B\x0410\x0419\x041D \x041B\x041E\x0411\x0411\x0418"));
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
    CHECK(
        endMenuText.isRussianText(L"\x041B\x041E\x041A\x0410\x041B\x042C\x041D\x0410\x042F \x0421\x0415\x0422\x042C"));
    CHECK_FALSE(endMenuText.isRussianText(L"NETWORK"));
    CHECK_FALSE(endMenuText.isRussianText(L""));
}

// The lobby's title: the owner found EA's Russian "LAN Lobby" absurd, and online the
// lobby is END's ONLINE LOBBY, the main menu's button.
TEST_CASE("END menu text: the lobby's title online and on the LAN, in English and Russian") {
    const EndMenuText endMenuText;
    // GUI:LANLobby from EnglishZH.big and from 00RussianZH.big ("ПРИХОЖАЯ ЛОКАЛЬНОЙ СЕТИ").
    const std::wstring_view englishTitle = L"LAN LOBBY";
    const std::wstring_view russianTitle =
        L"\x041F\x0420\x0418\x0425\x041E\x0416\x0410\x042F \x041B\x041E\x041A\x0410\x041B\x042C\x041D\x041E\x0419 "
        L"\x0421\x0415\x0422\x0418";
    // Online: the main menu's button, "ONLINE LOBBY" / "ОНЛАЙН ЛОББИ".
    CHECK(endMenuText.lobbyTitle(true, englishTitle) == L"ONLINE LOBBY");
    CHECK(endMenuText.lobbyTitle(true, russianTitle) == endMenuText.onlineLobby(true));
    CHECK(endMenuText.lobbyTitle(true, russianTitle) ==
          std::wstring_view(L"\x041E\x041D\x041B\x0410\x0419\x041D \x041B\x041E\x0411\x0411\x0418"));
    // LAN: EA's English stays; Russian "ЛОББИ ЛОКАЛЬНОЙ СЕТИ".
    CHECK(endMenuText.lobbyTitle(false, englishTitle) == L"LAN LOBBY");
    CHECK(endMenuText.lobbyTitle(false, russianTitle) ==
          std::wstring_view(L"\x041B\x041E\x0411\x0411\x0418 \x041B\x041E\x041A\x0410\x041B\x042C\x041D\x041E\x0419 "
                            L"\x0421\x0415\x0422\x0418"));
    for (const bool online: {false, true}) {
        CHECK(endMenuText.isMenuCase(endMenuText.lobbyTitle(online, englishTitle)));
        CHECK(endMenuText.isMenuCase(endMenuText.lobbyTitle(online, russianTitle)));
        CHECK(endMenuText.lobbyTitle(online, russianTitle) != russianTitle);
    }
}

// The map dialog's tab of END's maps, written like EA's tabs next to it.
TEST_CASE("END menu text: the END Maps tab in English and Russian") {
    const EndMenuText endMenuText;
    CHECK(endMenuText.endMaps(false) == L"END Maps");
    // "Карты END".
    CHECK(endMenuText.endMaps(true) == std::wstring_view(L"\x041A\x0430\x0440\x0442\x044B END"));
    CHECK(endMenuText.isRussianText(endMenuText.endMaps(true)));
}

// The main menu's line about a newer END (GameClient/UpdateNoticeLine.h).
TEST_CASE("END menu text: the newer version line in English and Russian") {
    const EndMenuText endMenuText;
    CHECK(endMenuText.updateAvailable(L"0.1.5", false) == L"END 0.1.5 is available - download");
    // "Вышла END 0.1.5 - скачать".
    CHECK(endMenuText.updateAvailable(L"0.1.5", true) ==
          L"\x0412\x044B\x0448\x043B\x0430 END 0.1.5 - \x0441\x043A\x0430\x0447\x0430\x0442\x044C");
    CHECK(endMenuText.isRussianText(endMenuText.updateAvailable(L"0.1.5", true)));
    CHECK_FALSE(endMenuText.isRussianText(endMenuText.updateAvailable(L"0.1.5", false)));
    // Only a short hyphen, as everywhere in END's public text.
    CHECK(endMenuText.updateAvailable(L"0.1.5", false).find(L'\x2014') == std::wstring::npos);
    CHECK(endMenuText.updateAvailable(L"0.1.5", true).find(L'\x2014') == std::wstring::npos);
}

TEST_CASE("END menu text: the map dialog's Author label, like EA's Players: next to it") {
    const EndMenuText endMenuText;
    CHECK(endMenuText.mapAuthor(false) == L"Author:");
    // "Автор:".
    CHECK(endMenuText.mapAuthor(true) == L"\x0410\x0432\x0442\x043E\x0440:");
}

// After the name of a map of a newer END in the map lists (GameClient/MapUtil.h).
TEST_CASE("END menu text: a map of a newer END says so") {
    const EndMenuText endMenuText;
    CHECK(endMenuText.mapNeedsNewerEnd(false) == L"needs a newer END");
    // "нужна новая версия END".
    CHECK(endMenuText.mapNeedsNewerEnd(true) ==
          L"\x043D\x0443\x0436\x043D\x0430 \x043D\x043E\x0432\x0430\x044F \x0432\x0435\x0440\x0441\x0438\x044F END");
}

// The same when the map's file says which END it needs.
TEST_CASE("END menu text: a map of a newer END says which END it needs") {
    const EndMenuText endMenuText;
    CHECK(endMenuText.mapNeedsEnd(L"0.1.6", false) == L"needs END 0.1.6 or newer");
    // "нужна END 0.1.6 или новее".
    CHECK(endMenuText.mapNeedsEnd(L"0.1.6", true) ==
          L"\x043D\x0443\x0436\x043D\x0430 END 0.1.6 \x0438\x043B\x0438 \x043D\x043E\x0432\x0435\x0435");
}

TEST_CASE("EndMenuText", "[cameraHeight]") {
    const EndMenuText endMenuText;
    CHECK(endMenuText.cameraHeight(100, false) == L"Camera Height: 100%");
    CHECK(endMenuText.cameraHeight(250, false) == L"Camera Height: 250%");
    // "Высота камеры: 500%".
    CHECK(endMenuText.cameraHeight(500, true) ==
          L"\x0412\x044B\x0441\x043E\x0442\x0430 \x043A\x0430\x043C\x0435\x0440\x044B: 500%");
}
