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

// GeneralsX @feature fnc12 10/12/2026 The "Where is Zero Hour?" dialog on macOS and Linux (SdlGameDataPrompt.h).

#include "SdlGameDataPrompt.h"

#include <SDL3/SDL.h>

#include <atomic>
#include <vector>
#include <cstdio>
#include <cstdlib>

namespace {
    constexpr int chooseButtonIdentifier = 1;
    constexpr int quitButtonIdentifier = 0;
    constexpr int storePageButtonIdentifier = 2;

    // The picker's answer; SDL may call back on another thread.
    struct FolderPickerAnswer {
        std::atomic<bool> answered{false};
        std::string folder;
    };

    void SDLCALL folderPicked(void* userdata, const char* const* filelist, int filter) {
        (void)filter;
        FolderPickerAnswer* answer = static_cast<FolderPickerAnswer*>(userdata);
        if (filelist == nullptr) {
            std::fprintf(stderr, "[END] The folder picker could not open: %s\n", SDL_GetError());
        } else if (filelist[0] != nullptr) {
            answer->folder = filelist[0];
        }
        answer->answered.store(true, std::memory_order_release);
    }
}

SdlGameDataPrompt::~SdlGameDataPrompt() {
    // The game starts video itself later; the count SDL keeps stays right.
    if (this->videoStarted) {
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }
}

std::optional<std::string> SdlGameDataPrompt::askForFolder(const GameDataQuestion& gameDataQuestion) {
    // macOS needs the application (NSApp) for its dialogs, Linux the event loop for the portal's answer.
    if (!this->videoStarted) {
        this->videoStarted = SDL_InitSubSystem(SDL_INIT_VIDEO);
        if (!this->videoStarted) {
            std::fprintf(stderr, "[END] SDL video for the Zero Hour dialog: %s\n", SDL_GetError());
        }
    }
    std::vector<SDL_MessageBoxButtonData> buttons;
    buttons.push_back(
        {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, chooseButtonIdentifier, gameDataQuestion.chooseButton.c_str()});
    if (!gameDataQuestion.storePageUrl.empty()) {
        buttons.push_back({0, storePageButtonIdentifier, gameDataQuestion.storePageButton.c_str()});
    }
    buttons.push_back(
        {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, quitButtonIdentifier, gameDataQuestion.quitButton.c_str()});
    SDL_MessageBoxData messageBox{};
    messageBox.flags = SDL_MESSAGEBOX_INFORMATION;
    messageBox.window = nullptr;
    messageBox.title = gameDataQuestion.title.c_str();
    messageBox.message = gameDataQuestion.message.c_str();
    messageBox.numbuttons = static_cast<int>(buttons.size());
    messageBox.buttons = buttons.data();
    int pressed = quitButtonIdentifier;
    for (;;) {
        if (!SDL_ShowMessageBox(&messageBox, &pressed)) {
            std::fprintf(stderr, "[END] The Zero Hour dialog could not open: %s\n", SDL_GetError());
            return std::nullopt;
        }
        if (pressed != storePageButtonIdentifier) {
            break;
        }
        if (!SDL_OpenURL(gameDataQuestion.storePageUrl.c_str())) {
            std::fprintf(stderr,
                         "[END] Could not open %s: %s\n",
                         gameDataQuestion.storePageUrl.c_str(),
                         SDL_GetError());
        }
    }
    // The window's close button gives -1: as Quit.
    if (pressed != chooseButtonIdentifier) {
        return std::nullopt;
    }
    return this->pickFolder(gameDataQuestion);
}

std::string SdlGameDataPrompt::pickFolder(const GameDataQuestion& gameDataQuestion) {
    FolderPickerAnswer answer;
    const SDL_PropertiesID properties = SDL_CreateProperties();
    SDL_SetStringProperty(properties, SDL_PROP_FILE_DIALOG_TITLE_STRING, gameDataQuestion.pickerTitle.c_str());
    if (!gameDataQuestion.startFolder.empty()) {
        SDL_SetStringProperty(properties, SDL_PROP_FILE_DIALOG_LOCATION_STRING, gameDataQuestion.startFolder.c_str());
    }
    SDL_SetBooleanProperty(properties, SDL_PROP_FILE_DIALOG_MANY_BOOLEAN, false);
    SDL_ShowFileDialogWithProperties(SDL_FILEDIALOG_OPENFOLDER, folderPicked, &answer, properties);
    SDL_DestroyProperties(properties);
    while (!answer.answered.load(std::memory_order_acquire)) {
        SDL_PumpEvents();
        SDL_Delay(10);
    }
    return answer.folder;
}

std::string SdlGameDataPrompt::systemLanguage() const {
    int count = 0;
    SDL_Locale** locales = SDL_GetPreferredLocales(&count);
    std::string language;
    if (locales != nullptr && count > 0 && locales[0] != nullptr && locales[0]->language != nullptr) {
        language = locales[0]->language;
    }
    SDL_free(locales);
    if (language.empty()) {
        for (const char* variable: {"LC_ALL", "LC_MESSAGES", "LANG"}) {
            const char* value = std::getenv(variable);
            if (value != nullptr && value[0] != '\0') {
                language = value;
                break;
            }
        }
    }
    return language;
}
