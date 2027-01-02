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

// -shellClicks: menu buttons pressed one after another (GameClient/ShellClicks.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameClient/ShellClicks.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <iostream>
#include <string>

#include "Common/GameEngine.h"
#include "Common/GlobalData.h"
#include "Common/MessageStream.h"
#include "Common/NameKeyGenerator.h"
#include "GameClient/Display.h"
#include "GameClient/Gadget.h"
#include "GameClient/GadgetCheckBox.h"
#include "GameClient/GadgetComboBox.h"
#include "GameClient/GadgetListBox.h"
#include "GameClient/GadgetPushButton.h"
#include "GameClient/GadgetStaticText.h"
#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/Image.h"
#include "GameClient/InGameUI.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/Mouse.h"
#include "GameLogic/GameLogic.h"

ShellClicks::ShellClicks(const std::string& clicks) {
    if (!clicks.empty() && !this->parse(clicks)) {
        std::cerr << std::format("SHELL_CLICK error: -shellClicks '{}' is not \"<window>,<seconds>;...\"\n", clicks);
    }
}

bool ShellClicks::parse(std::string_view clicksText) {
    this->clicks.clear();
    while (!clicksText.empty()) {
        const size_t end = clicksText.find(';');
        const std::string_view entry = clicksText.substr(0, end);
        clicksText.remove_prefix(end == std::string_view::npos ? clicksText.size() : end + 1);
        if (entry.empty()) {
            continue;
        }
        const size_t comma = entry.rfind(',');
        const std::string_view step = entry.substr(0, comma);
        ShellClick shellClick;
        if (comma != std::string_view::npos) {
            const std::string seconds(entry.substr(comma + 1));
            char* parsedEnd = nullptr;
            shellClick.seconds = std::strtod(seconds.c_str(), &parsedEnd);
            if (parsedEnd == seconds.c_str() || shellClick.seconds < 0.0) {
                return false;
            }
        }
        const size_t equals = step.find('=');
        if (step == "@screenshot") {
            shellClick.action = ShellScreenshot{};
        } else if (step == "@display") {
            shellClick.action = ShellDisplayReport{};
        } else if (step == "@quit") {
            shellClick.action = ShellQuit{};
        } else if (step == "@game") {
            shellClick.action = ShellGameReport{};
        } else if (step.rfind("@click:", 0) == 0 && step.size() > 7) {
            shellClick.action = ShellMouseClick{std::string(step.substr(7))};
        } else if (step.rfind("@hover:", 0) == 0 && step.size() > 7) {
            shellClick.action = ShellMouseHover{std::string(step.substr(7))};
        } else if (step.rfind("@state:", 0) == 0 && step.size() > 7) {
            shellClick.action = ShellWindowReport{std::string(step.substr(7))};
        } else if (step.rfind("@key:", 0) == 0) {
            const std::string_view keyName = step.substr(5);
            const unsigned char key = this->keyCode(keyName);
            if (key == 0) {
                return false;
            }
            shellClick.action = ShellKeyPress{std::string(keyName), key};
        } else if (step.rfind("@mouse:", 0) == 0) {
            const std::string_view buttonName = step.substr(7);
            const MouseSideButton mouseSideButton = this->mouseSideButton(buttonName);
            if (mouseSideButton == MouseSideButton::None) {
                return false;
            }
            shellClick.action = ShellMouseSideButtonPress{std::string(buttonName), mouseSideButton};
        } else if (step.empty() || step.front() == '@') {
            return false;
        } else if (equals != std::string_view::npos) {
            if (equals == 0) {
                return false;
            }
            shellClick.action =
                ShellComboBoxSelection{std::string(step.substr(0, equals)), std::string(step.substr(equals + 1))};
        } else {
            shellClick.action = ShellButtonPress{std::string(step)};
        }
        this->clicks.push_back(std::move(shellClick));
    }
    return true;
}

void ShellClicks::update() {
    if (this->next >= this->clicks.size() || TheWindowManager == nullptr || TheNameKeyGenerator == nullptr) {
        return;
    }
    const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
    if (!this->started) {
        this->started = true;
        this->lastTime = now;
    }
    const ShellClick& shellClick = this->clicks.at(this->next);
    if (std::chrono::duration<double>(now - this->lastTime).count() < shellClick.seconds) {
        return;
    }
    ++this->next;
    this->lastTime = now;
    std::visit(
        [this](const auto& action) {
            this->perform(action);
        },
        shellClick.action);
    std::fflush(stderr);
}

void ShellClicks::perform(const ShellButtonPress& shellButtonPress) {
    const NameKeyType windowId = TheNameKeyGenerator->nameToKey(shellButtonPress.windowName.c_str());
    GameWindow* window = TheWindowManager->winGetWindowFromId(nullptr, windowId);
    const bool found = window != nullptr && !window->winIsHidden() && window->winGetInstanceData() != nullptr;
    std::fprintf(stderr, "SHELL_CLICK window=%s found=%s\n", shellButtonPress.windowName.c_str(), found ? "yes" : "no");
    if (!found) {
        return;
    }
    TheWindowManager->winSendSystemMsg(window->winGetInstanceData()->getOwner(),
                                       GBM_SELECTED,
                                       (WindowMsgData)window,
                                       windowId);
}

void ShellClicks::perform(const ShellComboBoxSelection& shellComboBoxSelection) {
    const NameKeyType windowId = TheNameKeyGenerator->nameToKey(shellComboBoxSelection.windowName.c_str());
    GameWindow* window = TheWindowManager->winGetWindowFromId(nullptr, windowId);
    bool found = false;
    if (window != nullptr && !window->winIsHidden() && window->winGetEnabled() &&
        BitIsSet(window->winGetStyle(), GWS_SCROLL_LISTBOX)) {
        const Int entries = GadgetListBoxGetNumEntries(window);
        const Int columns = GadgetListBoxGetNumColumns(window);
        for (Int row = 0; row < entries && !found; ++row) {
            for (Int column = 0; column < columns && !found; ++column) {
                AsciiString entryText;
                entryText.translate(GadgetListBoxGetText(window, row, column));
                found = shellComboBoxSelection.entryText == entryText.str();
            }
            if (found) {
                GadgetListBoxSetSelected(window, row);
            }
        }
    } else if (window != nullptr && !window->winIsHidden() && window->winGetEnabled()) {
        Int selectedIndex = -1;
        GadgetComboBoxGetSelectedPos(window, &selectedIndex);
        const Int length = GadgetComboBoxGetLength(window);
        for (Int index = 0; index < length && !found; ++index) {
            GadgetComboBoxSetSelectedPos(window, index, TRUE);
            AsciiString entryText;
            entryText.translate(GadgetComboBoxGetText(window));
            found = shellComboBoxSelection.entryText == entryText.str();
        }
        if (!found) {
            GadgetComboBoxSetSelectedPos(window, selectedIndex, TRUE);
        }
    }
    std::fprintf(stderr,
                 "SHELL_CLICK window=%s entry='%s' found=%s\n",
                 shellComboBoxSelection.windowName.c_str(),
                 shellComboBoxSelection.entryText.c_str(),
                 found ? "yes" : "no");
}

void ShellClicks::perform(const ShellScreenshot&) {
    if (TheDisplay == nullptr) {
        return;
    }
    TheDisplay->takeScreenShot(SCREENSHOT_PNG);
    std::fprintf(stderr, "SHELL_SCREENSHOT\n");
}

void ShellClicks::perform(const ShellDisplayReport&) {
    if (TheDisplay == nullptr) {
        return;
    }
    const unsigned int presentedFrames = TheDisplay->getPresentedFrameCount();
    const unsigned int failedPresents = TheDisplay->getFailedPresentCount();
    AsciiString message;
    const NameKeyType messageId = TheNameKeyGenerator->nameToKey("MessageBox.wnd:StaticTextMessage");
    GameWindow* messageWindow = TheWindowManager->winGetWindowFromId(nullptr, messageId);
    if (messageWindow != nullptr && !messageWindow->winIsHidden()) {
        message.translate(GadgetStaticTextGetText(messageWindow));
    }
    std::string oneLineMessage = message.str();
    for (char& character: oneLineMessage) {
        if (character == '\n' || character == '\r') {
            character = ' ';
        }
    }
    std::fprintf(stderr,
                 "SHELL_DISPLAY width=%u height=%u windowed=%d presented=%u failed=%u message='%s'\n",
                 TheDisplay->getWidth(),
                 TheDisplay->getHeight(),
                 TheDisplay->getWindowed() ? 1 : 0,
                 presentedFrames - this->reportedPresentedFrames,
                 failedPresents - this->reportedFailedPresents,
                 oneLineMessage.c_str());
    this->reportedPresentedFrames = presentedFrames;
    this->reportedFailedPresents = failedPresents;
}

void ShellClicks::perform(const ShellQuit&) {
    std::fprintf(stderr, "SHELL_QUIT\n");
    if (TheGameEngine != nullptr) {
        TheGameEngine->setQuitting(TRUE);
    }
}

std::optional<ICoord2D> ShellClicks::windowCenter(const std::string& windowName) const {
    const NameKeyType windowId = TheNameKeyGenerator->nameToKey(windowName.c_str());
    GameWindow* window = TheWindowManager->winGetWindowFromId(nullptr, windowId);
    if (window == nullptr || window->winIsHidden() || TheMessageStream == nullptr) {
        return std::nullopt;
    }
    ICoord2D position = {0, 0};
    ICoord2D size = {0, 0};
    window->winGetScreenPosition(&position.x, &position.y);
    window->winGetSize(&size.x, &size.y);
    position.x += size.x / 2;
    position.y += size.y / 2;
    return position;
}

void ShellClicks::perform(const ShellMouseClick& shellMouseClick) {
    const std::optional<ICoord2D> center = this->windowCenter(shellMouseClick.windowName);
    ICoord2D position = center.value_or(ICoord2D{0, 0});
    if (center.has_value()) {
        const UnsignedInt time = timeGetTime();
        GameMessage* move = TheMessageStream->appendMessage(GameMessage::MSG_RAW_MOUSE_POSITION);
        move->appendPixelArgument(position);
        move->appendIntegerArgument(0);
        for (const GameMessage::Type type:
             {GameMessage::MSG_RAW_MOUSE_LEFT_BUTTON_DOWN, GameMessage::MSG_RAW_MOUSE_LEFT_BUTTON_UP}) {
            GameMessage* button = TheMessageStream->appendMessage(type);
            button->appendPixelArgument(position);
            button->appendIntegerArgument(0);
            button->appendIntegerArgument(time);
        }
    }
    std::fprintf(stderr,
                 "SHELL_CLICK mouse window=%s x=%d y=%d found=%s\n",
                 shellMouseClick.windowName.c_str(),
                 position.x,
                 position.y,
                 center.has_value() ? "yes" : "no");
}

void ShellClicks::perform(const ShellMouseHover& shellMouseHover) {
    const std::optional<ICoord2D> center = this->windowCenter(shellMouseHover.windowName);
    ICoord2D position = center.value_or(ICoord2D{0, 0});
    // The mouse device's own position: it sends it every frame (Mouse::createStreamMessages), so one message of ours
    // would be overwritten in the next frame. Nothing moves it again on a machine nobody uses.
    const bool found = center.has_value() && TheMouse != nullptr;
    if (found) {
        TheMouse->setPosition(position.x, position.y);
    }
    std::fprintf(stderr,
                 "SHELL_HOVER window=%s x=%d y=%d found=%s\n",
                 shellMouseHover.windowName.c_str(),
                 position.x,
                 position.y,
                 found ? "yes" : "no");
}

void ShellClicks::perform(const ShellKeyPress& shellKeyPress) {
    // Headless the keyboard has no key table: the hot key translator would read past it.
    if (TheMessageStream == nullptr || TheGlobalData == nullptr || TheGlobalData->m_headless) {
        std::fprintf(stderr, "SHELL_KEY key=%s skipped=headless\n", shellKeyPress.keyName.c_str());
        return;
    }
    GameMessage* down = TheMessageStream->appendMessage(GameMessage::MSG_RAW_KEY_DOWN);
    down->appendIntegerArgument(shellKeyPress.key);
    down->appendIntegerArgument(KEY_STATE_DOWN);
    GameMessage* up = TheMessageStream->appendMessage(GameMessage::MSG_RAW_KEY_UP);
    up->appendIntegerArgument(shellKeyPress.key);
    up->appendIntegerArgument(KEY_STATE_UP);
    std::fprintf(stderr, "SHELL_KEY key=%s\n", shellKeyPress.keyName.c_str());
}

void ShellClicks::perform(const ShellWindowReport& shellWindowReport) {
    const NameKeyType windowId = TheNameKeyGenerator->nameToKey(shellWindowReport.windowName.c_str());
    GameWindow* window = TheWindowManager->winGetWindowFromId(nullptr, windowId);
    if (window == nullptr) {
        std::fprintf(stderr, "SHELL_STATE window=%s found=no\n", shellWindowReport.windowName.c_str());
        return;
    }
    ICoord2D position = {0, 0};
    ICoord2D size = {0, 0};
    window->winGetScreenPosition(&position.x, &position.y);
    window->winGetSize(&size.x, &size.y);
    AsciiString details;
    const UnsignedInt style = window->winGetStyle();
    if (BitIsSet(style, GWS_SCROLL_LISTBOX)) {
        const Int entries = GadgetListBoxGetNumEntries(window);
        const Int columns = GadgetListBoxGetNumColumns(window);
        Int selected = -1;
        GadgetListBoxGetSelected(window, &selected);
        AsciiString selectedText;
        AsciiString texts;
        for (Int row = 0; row < entries; ++row) {
            AsciiString rowText;
            rowText.translate(GadgetListBoxGetText(window, row, columns - 1));
            if (row > 0) {
                texts.concat("|");
            }
            texts.concat(rowText);
            if (row == selected) {
                selectedText = rowText;
            }
        }
        details.format(" entries=%d selected='%s' items='%s'", entries, selectedText.str(), texts.str());
    } else if (BitIsSet(style, GWS_COMBO_BOX)) {
        const ComboBoxData* comboBoxData = static_cast<const ComboBoxData*>(window->winGetUserData());
        const bool open =
            comboBoxData != nullptr && comboBoxData->listBox != nullptr && !comboBoxData->listBox->winIsHidden();
        AsciiString text;
        text.translate(GadgetComboBoxGetText(window));
        // The entries of its list and the size of its drop down arrow, for the checks of the right click and of the
        // arrows' width (scripts/qa/menus/run-lobby-right-click-checks-macos.sh).
        AsciiString texts;
        const Int length = GadgetComboBoxGetLength(window);
        for (Int index = 0; index < length && comboBoxData != nullptr && comboBoxData->listBox != nullptr; ++index) {
            AsciiString entryText;
            entryText.translate(GadgetListBoxGetText(comboBoxData->listBox, index, 0));
            if (index > 0) {
                texts.concat("|");
            }
            texts.concat(entryText);
        }
        ICoord2D dropDownSize = {0, 0};
        if (comboBoxData != nullptr && comboBoxData->dropDownButton != nullptr) {
            comboBoxData->dropDownButton->winGetSize(&dropDownSize.x, &dropDownSize.y);
        }
        details.format(" text='%s' open=%d items='%s' dropDown=%dx%d",
                       text.str(),
                       open ? 1 : 0,
                       texts.str(),
                       dropDownSize.x,
                       dropDownSize.y);
    } else if (BitIsSet(style, GWS_RADIO_BUTTON)) {
        AsciiString text;
        text.translate(window->winGetText());
        details.format(" text='%s' selected=%d",
                       text.str(),
                       BitIsSet(window->winGetInstanceData()->getState(), WIN_STATE_SELECTED) ? 1 : 0);
    } else if (BitIsSet(style, GWS_CHECK_BOX)) {
        details.format(" checked=%d", GadgetCheckBoxIsChecked(window) ? 1 : 0);
    } else if (BitIsSet(style, GWS_STATIC_TEXT)) {
        AsciiString text;
        text.translate(GadgetStaticTextGetText(window));
        details.format(" text='%s'", text.str());
    } else if (BitIsSet(style, GWS_PUSH_BUTTON)) {
        AsciiString text;
        text.translate(window->winGetText());
        // image=: the button's enabled image ("-" for none), the unit a build queue
        // button shows (the check of the stacked build queue, scripts/qa/menus/run-build-queue-checks-macos.sh).
        const Image* image = GadgetButtonGetEnabledImage(window);
        details.format(" text='%s' image=%s", text.str(), image != nullptr ? image->getName().str() : "-");
    }
    std::fprintf(stderr,
                 "SHELL_STATE window=%s found=yes hidden=%d enabled=%d modal=%d x=%d y=%d width=%d height=%d%s\n",
                 shellWindowReport.windowName.c_str(),
                 window->winIsHidden() ? 1 : 0,
                 window->winGetEnabled() ? 1 : 0,
                 TheWindowManager->winGetModalTop() == window ? 1 : 0,
                 position.x,
                 position.y,
                 size.x,
                 size.y,
                 details.str());
}

void ShellClicks::perform(const ShellGameReport&) {
    const bool inGame = TheGameLogic != nullptr && TheGameLogic->isInGame() && !TheGameLogic->isInShellGame();
    const bool inputEnabled = TheInGameUI != nullptr && TheInGameUI->getInputEnabled();
    const unsigned int frame = TheGameLogic != nullptr ? TheGameLogic->getFrame() : 0;
    std::fprintf(stderr,
                 "SHELL_GAME inGame=%d map='%s' inputEnabled=%d frame=%u\n",
                 inGame ? 1 : 0,
                 TheGlobalData != nullptr ? TheGlobalData->m_mapName.str() : "",
                 inputEnabled ? 1 : 0,
                 frame);
}

void ShellClicks::perform(const ShellMouseSideButtonPress& shellMouseSideButtonPress) {
    const bool sent =
        TheMouse != nullptr && TheMouse->simulateSideButtonClick(shellMouseSideButtonPress.mouseSideButton);
    std::fprintf(stderr,
                 "SHELL_MOUSE button=%s sent=%s\n",
                 shellMouseSideButtonPress.buttonName.c_str(),
                 sent ? "yes" : "no");
}

MouseSideButton ShellClicks::mouseSideButton(std::string_view buttonName) const {
    if (buttonName == "back") {
        return MouseSideButton::Back;
    }
    if (buttonName == "forward") {
        return MouseSideButton::Forward;
    }
    return MouseSideButton::None;
}

unsigned char ShellClicks::keyCode(std::string_view keyName) const {
    if (keyName == "escape") {
        return KEY_ESC;
    }
    if (keyName == "enter") {
        return KEY_ENTER;
    }
    // A letter, "a" to "z" (an inventory slot's Z X C): the keyboard's key of it.
    constexpr std::array<unsigned char, 26> letterKeys{
        KEY_A, KEY_B, KEY_C, KEY_D, KEY_E, KEY_F, KEY_G, KEY_H, KEY_I, KEY_J, KEY_K, KEY_L, KEY_M,
        KEY_N, KEY_O, KEY_P, KEY_Q, KEY_R, KEY_S, KEY_T, KEY_U, KEY_V, KEY_W, KEY_X, KEY_Y, KEY_Z,
    };
    if (keyName.size() == 1 && keyName.front() >= 'a' && keyName.front() <= 'z') {
        return letterKeys.at(static_cast<size_t>(keyName.front() - 'a'));
    }
    return 0;
}
