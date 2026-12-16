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

// GeneralsX @feature fnc12 14/12/2026 The map dialogs of the skirmish and the LAN (and END online) game setup, EA's
// SkirmishMapSelectMenu.wnd and LanMapSelectMenu.wnd, made a modal dialog (the owner's bug report and design of
// 14/12/2026). EA's dialog was a part of the setup screen: no background of its own, the screen's widgets under it hidden,
// the rest of the screen still clickable; changing an AI player's difficulty while it was open showed the hidden widgets
// again, and its list and buttons stayed over them. Now:
// - its parent window covers the whole screen and is modal: the screen behind is dimmed with black at 50% and a click
//   outside the dialog reaches nothing (GameWindowManager gives the mouse only to the modal window's children);
// - a panel nearly as big as the screen (GameClient/MapSelectDialogLayout.h), with the tabs END MAPS (new, END's own
//   maps), Official Maps and Unofficial Maps (EA's radio buttons) in a row at the top (GameClient/MapListTabs.h); it
//   opens on the tab the player chose last, kept in Options.ini (lastChosenTab, rememberChosenTab);
// - Esc presses Cancel and Enter presses Accept (buttonForKey), wherever the keyboard focus is in the dialog;
// - (16/12/2026) under the preview the selected map's name, players, author and description (showMapInfo,
//   GameClient/MapInfoText.h), in a list box like the map list that scrolls a long description.
// The menus keep their own callbacks; they call open() from their init and close() when the windows go.

#pragma once

#include <array>
#include <optional>
#include <string>
#include <string_view>

#include "GameClient/GameWindow.h"
#include "GameClient/MapListTab.h"

class MapMetaData;

class MapSelectDialog {
  public:
    // Makes the layout's parent window ("SkirmishMapSelectMenu.wnd" and its parent) the modal dialog over the screen,
    // puts its parts where MapSelectDialogLayout says, adds the END MAPS tab and gives the map list the keyboard focus.
    void open(GameWindow& dialogWindow, std::string_view layoutName);

    // Forgets the windows (they are destroyed with the layout; the window manager takes a destroyed window off the
    // modal stack).
    void close();

    // The tab whose radio button this window id is.
    std::optional<MapListTab> tabOfButton(int windowId) const;

    // Shows that tab selected (without a message to the menu).
    void selectTab(MapListTab tab);
    // The tab the player chose last, from the user's settings (Options.ini's MapDialogTab), and writing a choice there:
    // the dialog opens on it next time, also after the game is restarted.
    std::optional<MapListTab> lastChosenTab() const;
    void rememberChosenTab(MapListTab tab) const;

    // The button a key presses: Esc Cancel, Enter Accept; nothing for other keys.
    GameWindow* buttonForKey(unsigned char key) const;

    // The keyboard focus to the map list, so the arrows move in it and Enter and Esc reach the dialog.
    void focusMapList() const;

    GameWindow* endMapsTab() const;

    // The map's text under the preview; nothing for no map (none selected, or the cache does not know it).
    void showMapInfo(const MapMetaData* mapMetaData) const;

  private:
    GameWindow* child(std::string_view name) const;

    GameWindow* createEndMapsTab(GameWindow& officialMapsTab);

    // A list box with the map list's look (its font, colors and scroll bar) that only scrolls: a click selects
    // nothing in it.
    GameWindow* createMapInfo(GameWindow& mapListWindow);

    // The images and colors of a window and its children (a list box's scroll buttons and slider) given to a window
    // made the same way.
    void copyLook(GameWindow& from, GameWindow& to) const;

    void layOut();

    GameWindow* tabButton(MapListTab tab) const;

    // The dialog window's drawing: the dimmed screen and the panel; its children draw over it.
    static void draw(GameWindow* window, WinInstanceData* instanceData);

    // The map text's input: the mouse wheel scrolls it, clicks do nothing.
    static WindowMsgHandledType
    mapInfoInput(GameWindow* window, UnsignedInt message, WindowMsgData firstData, WindowMsgData secondData);

    GameWindow* dialogWindow = nullptr;
    std::string layoutName;
    GameWindow* title = nullptr;
    GameWindow* border = nullptr;
    GameWindow* mapList = nullptr;
    GameWindow* preview = nullptr;
    GameWindow* mapInfo = nullptr;
    GameWindow* acceptButton = nullptr;
    GameWindow* cancelButton = nullptr;
    // In MapListTabs::order().
    std::array<GameWindow*, 3> tabButtons = {};
};
