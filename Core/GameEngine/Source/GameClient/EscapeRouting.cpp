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

// What Esc acts on in a game and in the shell (GameClient/EscapeRouting.h).

#include "GameClient/EscapeRouting.h"

EscapeTarget EscapeRouting::route(bool pauseMenuVisible, const std::vector<InGameOverlay>& inGameOverlays) const {
    if (pauseMenuVisible) {
        return EscapeTarget::PauseMenu;
    }
    return this->routeBack(false, inGameOverlays).value_or(EscapeTarget::PauseMenu);
}

std::optional<EscapeTarget> EscapeRouting::routeBack(bool pauseMenuVisible,
                                                     const std::vector<InGameOverlay>& inGameOverlays) const {
    if (pauseMenuVisible) {
        return std::nullopt;
    }
    for (const InGameOverlay& inGameOverlay: inGameOverlays) {
        if (inGameOverlay.visible) {
            return inGameOverlay.target;
        }
    }
    return std::nullopt;
}

std::optional<std::size_t> EscapeRouting::shellBackButton(const std::vector<ShellButton>& shellButtons) const {
    std::optional<std::size_t> screenButton;
    for (std::size_t index = 0; index < shellButtons.size(); ++index) {
        const ShellButton& shellButton = shellButtons.at(index);
        if (!shellButton.visible || !shellButton.enabled || !this->isBackButtonName(shellButton.name)) {
            continue;
        }
        const std::string_view name = this->buttonName(shellButton.name);
        if (name != "ButtonBack" && name != "ButtonCancel") {
            return index;
        }
        if (!screenButton) {
            screenButton = index;
        }
    }
    return screenButton;
}

bool EscapeRouting::isBackButtonName(std::string_view windowName) const {
    const std::string_view name = this->buttonName(windowName);
    constexpr std::string_view button = "Button";
    constexpr std::string_view back = "Back";
    constexpr std::string_view cancel = "Cancel";
    constexpr std::string_view close = "Close";
    if (name.size() <= button.size() || name.substr(0, button.size()) != button) {
        return false;
    }
    const auto endsWith = [name](std::string_view ending) {
        return name.size() >= ending.size() && name.substr(name.size() - ending.size()) == ending;
    };
    return endsWith(back) || endsWith(cancel) || endsWith(close);
}

std::optional<std::size_t> EscapeRouting::messageBoxButton(MessageBoxKey key,
                                                           const std::vector<ShellButton>& buttons) const {
    std::vector<std::size_t> shownButtons;
    for (std::size_t index = 0; index < buttons.size(); ++index) {
        const ShellButton& button = buttons.at(index);
        if (button.visible && button.enabled && this->isMessageBoxButtonName(button.name)) {
            shownButtons.push_back(index);
        }
    }
    if (shownButtons.empty()) {
        return std::nullopt;
    }
    if (shownButtons.size() == 1) {
        const std::size_t onlyButton = shownButtons.front();
        if (key == MessageBoxKey::Escape || this->buttonName(buttons.at(onlyButton).name) == "ButtonOk") {
            return onlyButton;
        }
        return std::nullopt;
    }
    if (key != MessageBoxKey::Escape) {
        return std::nullopt;
    }
    for (const std::string_view escapeButton: {std::string_view("ButtonCancel"), std::string_view("ButtonNo")}) {
        for (const std::size_t index: shownButtons) {
            if (this->buttonName(buttons.at(index).name) == escapeButton) {
                return index;
            }
        }
    }
    return std::nullopt;
}

bool EscapeRouting::isMessageBoxButtonName(std::string_view windowName) const {
    constexpr std::string_view messageBoxLayout = "MessageBox.wnd";
    const std::string_view layout = this->layoutName(windowName);
    if (layout.size() < messageBoxLayout.size() ||
        layout.substr(layout.size() - messageBoxLayout.size()) != messageBoxLayout) {
        return false;
    }
    const std::string_view name = this->buttonName(windowName);
    return name == "ButtonOk" || name == "ButtonYes" || name == "ButtonNo" || name == "ButtonCancel";
}

std::string_view EscapeRouting::buttonName(std::string_view windowName) const {
    const std::size_t colon = windowName.rfind(':');
    return colon == std::string_view::npos ? windowName : windowName.substr(colon + 1);
}

std::string_view EscapeRouting::layoutName(std::string_view windowName) const {
    const std::size_t colon = windowName.rfind(':');
    return colon == std::string_view::npos ? std::string_view() : windowName.substr(0, colon);
}
