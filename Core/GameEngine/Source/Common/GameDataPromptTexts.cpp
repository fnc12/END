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

// GeneralsX @feature fnc12 10/12/2026 The words of the "Where is Zero Hour?" dialog (Common/GameDataPromptTexts.h).
// The Russian words are \u escapes: MSVC reads the source in the system's code page.

#include "Common/GameDataPromptTexts.h"

#include <cctype>

GameDataPromptTexts::GameDataPromptTexts(bool useRussian) : russian(useRussian) {}

bool GameDataPromptTexts::isRussianLanguage(std::string_view systemLanguage) {
    return systemLanguage.size() >= 2 && std::tolower(static_cast<unsigned char>(systemLanguage.at(0))) == 'r' &&
           std::tolower(static_cast<unsigned char>(systemLanguage.at(1))) == 'u' &&
           (systemLanguage.size() == 2 || !std::isalpha(static_cast<unsigned char>(systemLanguage.at(2))));
}

GameDataQuestion GameDataPromptTexts::whereQuestion(std::string_view startFolder) const {
    // The store's address is a button, not text: a message box wraps a long address in the middle of a word.
    GameDataQuestion gameDataQuestion = this->question(
        this->pick(
            L"END plays with your own copy of Command & Conquer Generals Zero Hour and could not find it on this "
            L"computer.\n\nYou can buy it on Steam.\n\nAlready have it? Click \u201CChoose folder\u2026\u201D and pick "
            L"the Zero Hour folder (the one with INIZH.big) or the folder it is in.",
            L"END \u0438\u0433\u0440\u0430\u0435\u0442 \u0441 \u0432\u0430\u0448\u0435\u0439 "
            L"\u0441\u043E\u0431\u0441\u0442\u0432\u0435\u043D\u043D\u043E\u0439 \u043A\u043E\u043F\u0438\u0435\u0439 "
            L"Command & Conquer Generals Zero Hour \u0438 \u043D\u0435 \u043D\u0430\u0448\u0451\u043B \u0435\u0451 "
            L"\u043D\u0430 \u044D\u0442\u043E\u043C "
            L"\u043A\u043E\u043C\u043F\u044C\u044E\u0442\u0435\u0440\u0435.\n\n\u0415\u0451 "
            L"\u043C\u043E\u0436\u043D\u043E \u043A\u0443\u043F\u0438\u0442\u044C \u0432 "
            L"Steam.\n\n\u0418\u0433\u0440\u0430 \u0443\u0436\u0435 \u0435\u0441\u0442\u044C? "
            L"\u041D\u0430\u0436\u043C\u0438\u0442\u0435 \u00AB\u0412\u044B\u0431\u0440\u0430\u0442\u044C "
            L"\u043F\u0430\u043F\u043A\u0443\u2026\u00BB \u0438 \u0443\u043A\u0430\u0436\u0438\u0442\u0435 "
            L"\u043F\u0430\u043F\u043A\u0443 Zero Hour (\u0432 \u043D\u0435\u0439 \u043B\u0435\u0436\u0438\u0442 "
            L"INIZH.big) \u0438\u043B\u0438 \u043F\u0430\u043F\u043A\u0443, \u0432 "
            L"\u043A\u043E\u0442\u043E\u0440\u043E\u0439 \u043E\u043D\u0430 \u043B\u0435\u0436\u0438\u0442."),
        startFolder);
    gameDataQuestion.storePageButton = this->pick(
        L"Open Steam page",
        L"\u041E\u0442\u043A\u0440\u044B\u0442\u044C \u0441\u0442\u0440\u0430\u043D\u0438\u0446\u0443 \u0432 Steam");
    gameDataQuestion.storePageUrl = std::string(steamStorePage);
    return gameDataQuestion;
}

GameDataQuestion GameDataPromptTexts::missingQuestion(std::string_view rememberedPath,
                                                      std::string_view startFolder) const {
    return this->question(
        this->pick(L"Can't find the Zero Hour files in ",
                   L"\u041D\u0435 \u0443\u0434\u0430\u0451\u0442\u0441\u044F \u043D\u0430\u0439\u0442\u0438 "
                   L"\u0444\u0430\u0439\u043B\u044B Zero Hour \u0432 ") +
            std::string(rememberedPath) +
            this->pick(L". Show where they are.",
                       L". \u041F\u043E\u043A\u0430\u0436\u0438\u0442\u0435, \u0433\u0434\u0435 \u043E\u043D\u0438."),
        startFolder);
}

GameDataQuestion GameDataPromptTexts::invalidFolderQuestion(std::string_view pickedPath,
                                                            const std::vector<std::string>& missingFiles,
                                                            std::string_view startFolder) const {
    std::string missing;
    for (const std::string& file: missingFiles) {
        missing += (missing.empty() ? "" : ", ") + file;
    }
    return this->question(
        this->pick(L"There are no Zero Hour files in ", L"\u0412 \u043F\u0430\u043F\u043A\u0435 ") +
            std::string(pickedPath) +
            this->pick(L". Missing: ",
                       L" \u043D\u0435\u0442 \u0444\u0430\u0439\u043B\u043E\u0432 Zero Hour. \u041D\u0435 "
                       L"\u0445\u0432\u0430\u0442\u0430\u0435\u0442: ") +
            missing +
            this->pick(L".\n\nChoose the Zero Hour folder (the one with INIZH.big) or the folder it is in.",
                       L".\n\n\u0412\u044B\u0431\u0435\u0440\u0438\u0442\u0435 \u043F\u0430\u043F\u043A\u0443 Zero "
                       L"Hour (\u0432 \u043D\u0435\u0439 \u043B\u0435\u0436\u0438\u0442 INIZH.big) \u0438\u043B\u0438 "
                       L"\u043F\u0430\u043F\u043A\u0443, \u0432 \u043A\u043E\u0442\u043E\u0440\u043E\u0439 "
                       L"\u043E\u043D\u0430 \u043B\u0435\u0436\u0438\u0442."),
        startFolder);
}

GameDataQuestion GameDataPromptTexts::question(std::string message, std::string_view startFolder) const {
    GameDataQuestion gameDataQuestion;
    gameDataQuestion.title = this->pick(L"Where is Zero Hour?", L"\u0413\u0434\u0435 Zero Hour?");
    gameDataQuestion.message = std::move(message);
    gameDataQuestion.chooseButton =
        this->pick(L"Choose folder\u2026",
                   L"\u0412\u044B\u0431\u0440\u0430\u0442\u044C \u043F\u0430\u043F\u043A\u0443\u2026");
    gameDataQuestion.quitButton = this->pick(L"Quit", L"\u0412\u044B\u0439\u0442\u0438");
    gameDataQuestion.pickerTitle =
        this->pick(L"Choose the Zero Hour folder", L"\u041F\u0430\u043F\u043A\u0430 Zero Hour");
    gameDataQuestion.startFolder = std::string(startFolder);
    return gameDataQuestion;
}

std::string GameDataPromptTexts::pick(std::wstring_view english, std::wstring_view russian) const {
    return this->utf8(this->russian ? russian : english);
}

std::string GameDataPromptTexts::utf8(std::wstring_view text) const {
    std::string result;
    for (size_t index = 0; index < text.size(); ++index) {
        char32_t codePoint = static_cast<char32_t>(text.at(index));
        // Windows' wchar_t is UTF-16: a pair of surrogates is one character.
        if (codePoint >= 0xD800 && codePoint <= 0xDBFF && index + 1 < text.size()) {
            const char32_t low = static_cast<char32_t>(text.at(index + 1));
            if (low >= 0xDC00 && low <= 0xDFFF) {
                codePoint = 0x10000 + ((codePoint - 0xD800) << 10) + (low - 0xDC00);
                ++index;
            }
        }
        if (codePoint < 0x80) {
            result.push_back(static_cast<char>(codePoint));
        } else if (codePoint < 0x800) {
            result.push_back(static_cast<char>(0xC0 | (codePoint >> 6)));
            result.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
        } else if (codePoint < 0x10000) {
            result.push_back(static_cast<char>(0xE0 | (codePoint >> 12)));
            result.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
            result.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
        } else {
            result.push_back(static_cast<char>(0xF0 | (codePoint >> 18)));
            result.push_back(static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F)));
            result.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
            result.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
        }
    }
    return result;
}
