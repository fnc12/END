/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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

// GeneralsX @feature fnc12 09/12/2026 Map links from the web: the download box's words (GameClient/MapLinkTexts.h). The
// Russian texts are \x escapes, so the file stays ASCII for every compiler.

#include "GameClient/MapLinkTexts.h"

MapLinkTexts::MapLinkTexts(bool useRussian) : russian(useRussian) {}

const wchar_t* MapLinkTexts::pick(const wchar_t* english, const wchar_t* russian) const {
    return this->russian ? russian : english;
}

std::wstring MapLinkTexts::title() const {
    // Short: EA's message box has a narrow title line (a longer one wrapped into the box, the VM check of 09/12/2026).
    return this->pick(L"MAP LINK", L"\x041A\x0410\x0420\x0422\x0410");
}

std::wstring MapLinkTexts::checking() const {
    return this->pick(L"Checking the map on endrts.com...",
                      L"\x041F\x0440\x043E\x0432\x0435\x0440\x044F\x0435\x043C \x043A\x0430\x0440\x0442\x0443 "
                      L"\x043D\x0430 endrts.com...");
}

std::wstring MapLinkTexts::megabytes(std::uint64_t bytes) const {
    // One decimal, as the site shows sizes (MB of 2^20 bytes).
    const std::uint64_t tenths = (bytes * 10 + 524288) / 1048576;
    return std::to_wstring(tenths / 10) + L"." + std::to_wstring(tenths % 10);
}

std::wstring
MapLinkTexts::downloading(std::wstring_view mapTitle, std::uint64_t receivedBytes, std::uint64_t totalBytes) const {
    std::wstring text = this->pick(L"Downloading ", L"\x0421\x043A\x0430\x0447\x0438\x0432\x0430\x0435\x043C ");
    text.append(mapTitle);
    if (totalBytes == 0) {
        return text + L"...";
    }
    const std::uint64_t shown = receivedBytes < totalBytes ? receivedBytes : totalBytes;
    text += L": " + std::to_wstring(shown * 100 / totalBytes) + L"% (" + this->megabytes(shown);
    text += this->pick(L" of ", L" \x0438\x0437 ");
    text += this->megabytes(totalBytes) + this->pick(L" MB", L" \x041C\x0411") + L")";
    return text;
}

std::wstring MapLinkTexts::failed(MapLinkFailure mapLinkFailure) const {
    std::wstring text =
        this->pick(L"The map could not be opened: ",
                   L"\x041A\x0430\x0440\x0442\x0443 \x043D\x0435 \x0443\x0434\x0430\x043B\x043E\x0441\x044C "
                   L"\x043E\x0442\x043A\x0440\x044B\x0442\x044C: ");
    switch (mapLinkFailure) {
        case MapLinkFailure::notFound:
            return text + this->pick(L"endrts.com has no such map.",
                                     L"\x043D\x0430 endrts.com \x043D\x0435\x0442 \x0442\x0430\x043A\x043E\x0439 "
                                     L"\x043A\x0430\x0440\x0442\x044B.");
        case MapLinkFailure::network:
            return text +
                   this->pick(L"endrts.com did not answer. Check the internet connection and open the link again.",
                              L"endrts.com \x043D\x0435 \x043E\x0442\x0432\x0435\x0442\x0438\x043B. "
                              L"\x041F\x0440\x043E\x0432\x0435\x0440\x044C\x0442\x0435 "
                              L"\x0438\x043D\x0442\x0435\x0440\x043D\x0435\x0442 \x0438 "
                              L"\x043E\x0442\x043A\x0440\x043E\x0439\x0442\x0435 \x0441\x0441\x044B\x043B\x043A\x0443 "
                              L"\x0441\x043D\x043E\x0432\x0430.");
        case MapLinkFailure::damaged:
            return text + this->pick(L"the downloaded file is damaged. Open the link again later.",
                                     L"\x0441\x043A\x0430\x0447\x0430\x043D\x043D\x044B\x0439 \x0444\x0430\x0439\x043B "
                                     L"\x043F\x043E\x0432\x0440\x0435\x0436\x0434\x0451\x043D. "
                                     L"\x041E\x0442\x043A\x0440\x043E\x0439\x0442\x0435 "
                                     L"\x0441\x0441\x044B\x043B\x043A\x0443 \x043F\x043E\x0437\x0436\x0435.");
        case MapLinkFailure::notSaved:
            return text + this->pick(L"it could not be saved into your Maps folder.",
                                     L"\x0435\x0451 \x043D\x0435 \x0443\x0434\x0430\x043B\x043E\x0441\x044C "
                                     L"\x0441\x043E\x0445\x0440\x0430\x043D\x0438\x0442\x044C \x0432 "
                                     L"\x043F\x0430\x043F\x043A\x0443 Maps.");
        case MapLinkFailure::notListed:
            return text +
                   this->pick(
                       L"the game does not list it after installing.",
                       L"\x0438\x0433\x0440\x0430 \x043D\x0435 \x0432\x0438\x0434\x0438\x0442 \x0435\x0451 "
                       L"\x043F\x043E\x0441\x043B\x0435 \x0443\x0441\x0442\x0430\x043D\x043E\x0432\x043A\x0438.");
    }
    return text;
}

std::wstring MapLinkTexts::battleNote(std::string_view owner, std::string_view map) const {
    // Owner and map are MapNameRules names: ASCII.
    std::wstring text =
        this->pick(L"Map link ", L"\x0421\x0441\x044B\x043B\x043A\x0430 \x043D\x0430 \x043A\x0430\x0440\x0442\x0443 ");
    text.append(owner.begin(), owner.end());
    text += L"/";
    text.append(map.begin(), map.end());
    return text +
           this->pick(
               L" received. Open it again after the battle.",
               L" \x043F\x043E\x043B\x0443\x0447\x0435\x043D\x0430. \x041E\x0442\x043A\x0440\x043E\x0439\x0442\x0435 "
               L"\x0435\x0451 \x0441\x043D\x043E\x0432\x0430 \x043F\x043E\x0441\x043B\x0435 \x0431\x043E\x044F.");
}

std::wstring MapLinkTexts::cancelButton() const {
    return this->pick(L"CANCEL", L"\x041E\x0422\x041C\x0415\x041D\x0410");
}
