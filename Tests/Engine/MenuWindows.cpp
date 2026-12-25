#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include "MenuWindows.h"

#include "GameClient/GameWindow.h"

#include <stdexcept>
#include <string>

MenuWindows::MenuWindows() {
    this->nameKeyGenerator.init();
    TheNameKeyGenerator = &this->nameKeyGenerator;
    TheWindowManager = &this->gameWindowManager;
}

MenuWindows::~MenuWindows() {
    this->gameWindowManager.winDestroyAll();
    TheWindowManager = nullptr;
    TheNameKeyGenerator = nullptr;
}

GameWindow& MenuWindows::createHiddenWindow(std::string_view name) {
    const std::string windowName(name);
    GameWindow* window = this->gameWindowManager.allocateNewWindow();
    if (window == nullptr) {
        throw std::runtime_error("the window manager made no window for " + windowName);
    }
    this->gameWindowManager.linkWindow(window);
    window->winSetWindowId(this->nameKeyGenerator.nameToKey(windowName.c_str()));
    window->winGetInstanceData()->m_decoratedNameString = windowName.c_str();
    window->winHide(TRUE);
    return *window;
}
