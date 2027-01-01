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

// The text of END's own main menu buttons (GameClient/EndMenuText.h).

#include "GameClient/EndMenuText.h"

std::wstring_view EndMenuText::onlineLobby(bool russian) const {
    // The owner's wording ("Online Lobby", "Онлайн лобби") in capitals like EA's buttons next to it.
    return russian ? std::wstring_view(L"\x041E\x041D\x041B\x0410\x0419\x041D \x041B\x041E\x0411\x0411\x0418")
                   : std::wstring_view(L"ONLINE LOBBY");
}

std::wstring_view EndMenuText::lobbyTitle(bool online, std::wstring_view eaTitle) const {
    const bool russian = this->isRussianText(eaTitle);
    if (online) {
        return this->onlineLobby(russian);
    }
    // "LOBBY OF THE LOCAL NETWORK" in Russian.
    // Style: if/else, not a ternary over several lines (AGENTS.md).
    if (russian) {
        return L"\x041B\x041E\x0411\x0411\x0418 \x041B\x041E\x041A\x0410\x041B\x042C\x041D\x041E\x0419 "
               L"\x0421\x0415\x0422\x0418";
    }
    return eaTitle;
}

std::wstring_view EndMenuText::generalsXOptions(bool russian) const {
    // "НАСТРОЙКИ GENERALSX" in Russian (EA's Options menu is "НАСТРОЙКИ").
    if (russian) {
        return L"\x041D\x0410\x0421\x0422\x0420\x041E\x0419\x041A\x0418 GENERALSX";
    }
    return L"GENERALSX OPTIONS";
}

std::wstring_view EndMenuText::generalsXCredit(bool russian) const {
    // From the git history: the menu and the macOS panning by Felipe Braz (fbraz3), the ultrawide options by dorinand,
    // the replay archive checkbox by END. In Russian: "Из GeneralsX, форка Фелипе Браза (fbraz3) и участников
    // (ультраширокие экраны: dorinand), плюс дополнения END".
    if (russian) {
        return L"\x0418\x0437 GeneralsX, \x0444\x043E\x0440\x043A\x0430 \x0424\x0435\x043B\x0438\x043F\x0435 "
               L"\x0411\x0440\x0430\x0437\x0430 (fbraz3) \x0438 "
               L"\x0443\x0447\x0430\x0441\x0442\x043D\x0438\x043A\x043E\x0432 "
               L"(\x0443\x043B\x044C\x0442\x0440\x0430\x0448\x0438\x0440\x043E\x043A\x0438\x0435 "
               L"\x044D\x043A\x0440\x0430\x043D\x044B: dorinand), \x043F\x043B\x044E\x0441 "
               L"\x0434\x043E\x043F\x043E\x043B\x043D\x0435\x043D\x0438\x044F END";
    }
    return L"From GeneralsX, a fork by Felipe Braz (fbraz3) and contributors (ultrawide: dorinand), plus END additions";
}

std::wstring_view EndMenuText::endMaps(bool russian) const {
    // "Карты END" in Russian.
    return russian ? std::wstring_view(L"\x041A\x0430\x0440\x0442\x044B END") : std::wstring_view(L"END Maps");
}

std::wstring_view EndMenuText::mapAuthor(bool russian) const {
    // "Автор:" in Russian.
    if (russian) {
        return L"\x0410\x0432\x0442\x043E\x0440:";
    }
    return L"Author:";
}

std::wstring_view EndMenuText::mapNeedsNewerEnd(bool russian) const {
    // "нужна новая версия END" in Russian.
    if (russian) {
        return L"\x043D\x0443\x0436\x043D\x0430 \x043D\x043E\x0432\x0430\x044F \x0432\x0435\x0440\x0441\x0438\x044F "
               L"END";
    }
    return L"needs a newer END";
}

std::wstring EndMenuText::mapNeedsEnd(std::wstring_view version, bool russian) const {
    // "нужна END 0.1.6 или новее" in Russian.
    std::wstring text(russian ? L"\x043D\x0443\x0436\x043D\x0430 END " : L"needs END ");
    text.append(version);
    text.append(russian ? L" \x0438\x043B\x0438 \x043D\x043E\x0432\x0435\x0435" : L" or newer");
    return text;
}

std::wstring EndMenuText::cameraHeight(int percent, bool russian) const {
    // "Высота камеры: 250%" in Russian.
    std::wstring text(russian ? L"\x0412\x044B\x0441\x043E\x0442\x0430 \x043A\x0430\x043C\x0435\x0440\x044B: "
                              : L"Camera Height: ");
    text.append(std::to_wstring(percent));
    text.append(L"%");
    return text;
}

bool EndMenuText::isMenuCase(std::wstring_view text) const {
    for (const wchar_t character: text) {
        const bool latinLower = character >= L'a' && character <= L'z';
        const bool cyrillicLower =
            (character >= 0x0430 && character <= 0x044F) || (character >= 0x0450 && character <= 0x045F);
        if (latinLower || cyrillicLower) {
            return false;
        }
    }
    return true;
}

std::wstring EndMenuText::updateAvailable(std::wstring_view version, bool russian) const {
    std::wstring text;
    if (russian) {
        // "Вышла END <version> - скачать".
        text = L"\x0412\x044B\x0448\x043B\x0430 END ";
        text += version;
        text += L" - \x0441\x043A\x0430\x0447\x0430\x0442\x044C";
        return text;
    }
    text = L"END ";
    text += version;
    text += L" is available - download";
    return text;
}

bool EndMenuText::isRussianText(std::wstring_view text) const {
    for (const wchar_t character: text) {
        if (character >= 0x0400 && character <= 0x04FF) {
            return true;
        }
    }
    return false;
}
