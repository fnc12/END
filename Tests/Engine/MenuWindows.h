#pragma once

#include "Common/NameKeyGenerator.h"
#include "GameClient/GameWindowManager.h"

#include <string_view>

class GameWindow;

// The windows of a menu for one test: a window manager that draws nothing (the headless game's) and the name keys,
// put in TheWindowManager and TheNameKeyGenerator while the object lives (the transitions find their windows through
// them) and taken out again when it goes. The windows belong to the window manager.
class MenuWindows {
  public:
    MenuWindows();
    ~MenuWindows();

    MenuWindows(const MenuWindows&) = delete;
    MenuWindows& operator=(const MenuWindows&) = delete;

    // A hidden top window with that name ("MainMenu.wnd:WinFactionUS"), found by its name key as one from a .wnd;
    // std::runtime_error when the window manager makes none.
    GameWindow& createHiddenWindow(std::string_view name);

  private:
    NameKeyGenerator nameKeyGenerator;
    GameWindowManagerDummy gameWindowManager;
};
