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

// GeneralsX @feature fnc12 10/12/2026 The "Where is Zero Hour?" dialog on Windows (WindowsGameDataPrompt.h). The texts
// are UTF-8 (the game's narrow strings, app.manifest's UTF-8 code page); the dialogs take UTF-16.

#include "WindowsGameDataPrompt.h"

#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shobjidl.h>

#include <cstdio>
#include <vector>

namespace {
    constexpr int chooseButtonIdentifier = 100;
    constexpr int quitButtonIdentifier = 101;
    constexpr int storePageButtonIdentifier = 102;

    // "Open Steam page" opens the page and keeps the dialog open (S_FALSE); referenceData: the page's address.
    HRESULT CALLBACK
    taskDialogCallback(HWND window, UINT notification, WPARAM wParam, LPARAM lParam, LONG_PTR referenceData) {
        (void)window;
        (void)lParam;
        if (notification == TDN_BUTTON_CLICKED && static_cast<int>(wParam) == storePageButtonIdentifier) {
            ShellExecuteW(nullptr,
                          L"open",
                          reinterpret_cast<const wchar_t*>(referenceData),
                          nullptr,
                          nullptr,
                          SW_SHOWNORMAL);
            return S_FALSE;
        }
        return S_OK;
    }

    std::wstring wideText(const std::string& text) {
        if (text.empty()) {
            return std::wstring();
        }
        const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
        std::wstring result(static_cast<size_t>(size), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size);
        return result;
    }

    std::string utf8Text(const wchar_t* text) {
        const int size = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
        if (size <= 1) {
            return std::string();
        }
        std::string result(static_cast<size_t>(size), '\0');
        WideCharToMultiByte(CP_UTF8, 0, text, -1, result.data(), size, nullptr, nullptr);
        result.resize(static_cast<size_t>(size - 1));
        return result;
    }
}

std::optional<std::string> WindowsGameDataPrompt::askForFolder(const GameDataQuestion& gameDataQuestion) {
    const std::wstring title = wideText(gameDataQuestion.title);
    const std::wstring message = wideText(gameDataQuestion.message);
    const std::wstring chooseButton = wideText(gameDataQuestion.chooseButton);
    const std::wstring quitButton = wideText(gameDataQuestion.quitButton);
    const std::wstring storePageButton = wideText(gameDataQuestion.storePageButton);
    const std::wstring storePageUrl = wideText(gameDataQuestion.storePageUrl);
    std::vector<TASKDIALOG_BUTTON> buttons;
    buttons.push_back({chooseButtonIdentifier, chooseButton.c_str()});
    if (!storePageUrl.empty()) {
        buttons.push_back({storePageButtonIdentifier, storePageButton.c_str()});
    }
    buttons.push_back({quitButtonIdentifier, quitButton.c_str()});
    TASKDIALOGCONFIG config{};
    config.cbSize = sizeof(config);
    // Esc and the close button cancel: as Quit.
    config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION;
    config.pszWindowTitle = title.c_str();
    config.pszMainIcon = TD_INFORMATION_ICON;
    config.pszMainInstruction = title.c_str();
    config.pszContent = message.c_str();
    config.cButtons = static_cast<UINT>(buttons.size());
    config.pButtons = buttons.data();
    config.pfCallback = taskDialogCallback;
    config.lpCallbackData = reinterpret_cast<LONG_PTR>(storePageUrl.c_str());
    config.nDefaultButton = chooseButtonIdentifier;
    int pressed = quitButtonIdentifier;
    const HRESULT result = TaskDialogIndirect(&config, &pressed, nullptr, nullptr);
    if (FAILED(result)) {
        std::fprintf(stderr,
                     "[END] The Zero Hour dialog could not open (0x%08lx)\n",
                     static_cast<unsigned long>(result));
        return std::nullopt;
    }
    if (pressed != chooseButtonIdentifier) {
        return std::nullopt;
    }
    return this->pickFolder(gameDataQuestion);
}

std::string WindowsGameDataPrompt::pickFolder(const GameDataQuestion& gameDataQuestion) const {
    const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    std::string folder;
    IFileOpenDialog* dialog = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog)))) {
        DWORD options = 0;
        dialog->GetOptions(&options);
        dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
        dialog->SetTitle(wideText(gameDataQuestion.pickerTitle).c_str());
        if (!gameDataQuestion.startFolder.empty()) {
            IShellItem* startItem = nullptr;
            if (SUCCEEDED(SHCreateItemFromParsingName(wideText(gameDataQuestion.startFolder).c_str(),
                                                      nullptr,
                                                      IID_PPV_ARGS(&startItem)))) {
                dialog->SetFolder(startItem);
                startItem->Release();
            }
        }
        IShellItem* picked = nullptr;
        if (SUCCEEDED(dialog->Show(nullptr)) && SUCCEEDED(dialog->GetResult(&picked))) {
            PWSTR path = nullptr;
            if (SUCCEEDED(picked->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
                folder = utf8Text(path);
                CoTaskMemFree(path);
            }
            picked->Release();
        }
        dialog->Release();
    } else {
        std::fprintf(stderr, "[END] The folder picker could not open\n");
    }
    if (SUCCEEDED(initialized)) {
        CoUninitialize();
    }
    return folder;
}

std::string WindowsGameDataPrompt::systemLanguage() const {
    wchar_t name[LOCALE_NAME_MAX_LENGTH] = {};
    if (LCIDToLocaleName(MAKELCID(GetUserDefaultUILanguage(), SORT_DEFAULT), name, LOCALE_NAME_MAX_LENGTH, 0) == 0) {
        return std::string();
    }
    return utf8Text(name);
}
