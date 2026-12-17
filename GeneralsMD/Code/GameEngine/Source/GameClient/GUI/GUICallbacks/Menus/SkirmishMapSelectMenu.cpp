/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

// FILE: SkirmishMapSelectMenu.cpp ////////////////////////////////////////////////////////////////////////
// Author: Chris Brue, August 2002
// Description: MapSelect menu window callbacks
///////////////////////////////////////////////////////////////////////////////////////////////////

// INCLUDES ///////////////////////////////////////////////////////////////////////////////////////
#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include <array>

#include "Common/GameEngine.h"
#include "Common/MessageStream.h"
#include "Common/UserPreferences.h"
#include "GameClient/WindowLayout.h"
#include "GameClient/Gadget.h"
#include "GameClient/GameText.h"
#include "GameClient/Mouse.h"
#include "GameClient/Shell.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/GadgetListBox.h"
#include "GameClient/GadgetRadioButton.h"
#include "GameClient/GadgetStaticText.h"
#include "GameNetwork/LANAPICallbacks.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/MapListTabs.h"
#include "GameClient/MapSelectDialog.h"
#include "GameClient/MapUtil.h"

// PRIVATE DATA ///////////////////////////////////////////////////////////////////////////////////
static NameKeyType buttonBack = NAMEKEY_INVALID;
static NameKeyType buttonOK = NAMEKEY_INVALID;
static NameKeyType listboxMap = NAMEKEY_INVALID;
static GameWindow* parent = nullptr;
static GameWindow* mapList = nullptr;

// GeneralsX @feature fnc12 14/12/2026 The modal dialog with its tabs (GameClient/MapSelectDialog.h); EA's two radio
// buttons are its Official Maps and Unofficial Maps tabs.
static MapSelectDialog mapSelectDialog;

static GameWindow* buttonMapStartPosition[MAX_SLOTS] = {0};
// GeneralsX @refactor fnc12 16/12/2026 std::array, not a C array (AGENTS.md).
static std::array<NameKeyType, MAX_SLOTS> buttonMapStartPositionID = {NAMEKEY_INVALID,
                                                                      NAMEKEY_INVALID,
                                                                      NAMEKEY_INVALID,
                                                                      NAMEKEY_INVALID,
                                                                      NAMEKEY_INVALID,
                                                                      NAMEKEY_INVALID,
                                                                      NAMEKEY_INVALID,
                                                                      NAMEKEY_INVALID};

static GameWindow* winMapPreview = nullptr;
static NameKeyType winMapPreviewID = NAMEKEY_INVALID;

static void NullifyControls() {
    mapSelectDialog.close();
    parent = nullptr;
    mapList = nullptr;
    if (winMapPreview) {
        winMapPreview->winSetUserData(nullptr);
        winMapPreview = nullptr;
    }
    for (Int i = 0; i < MAX_SLOTS; ++i) {
        buttonMapStartPosition[i] = nullptr;
    }
}

extern WindowLayout* skirmishMapSelectLayout;

// Tooltips -------------------------------------------------------------------------------

static void mapListTooltipFunc(GameWindow* window, WinInstanceData* instData, UnsignedInt mouse) {
    Int x, y, row, col;
    x = LOLONGTOSHORT(mouse);
    y = HILONGTOSHORT(mouse);

    GadgetListBoxGetEntryBasedOnXY(window, x, y, row, col);

    if (row == -1 || col == -1) {
        TheMouse->setCursorTooltip(UnicodeString::TheEmptyString);
        return;
    }

    Int imageItemData = (Int)(intptr_t)GadgetListBoxGetItemData(window, row, 1);
    UnicodeString tooltip;
    switch (imageItemData) {
        case 0:
            tooltip = TheGameText->fetch("TOOLTIP:MapNoSuccess");
            break;
        case 1:
            tooltip = TheGameText->fetch("TOOLTIP:MapEasySuccess");
            break;
        case 2:
            tooltip = TheGameText->fetch("TOOLTIP:MapMediumSuccess");
            break;
        case 3:
            tooltip = TheGameText->fetch("TOOLTIP:MapHardSuccess");
            break;
        case 4:
            tooltip = TheGameText->fetch("TOOLTIP:MapMaxBrutalSuccess");
            break;
    }

    TheMouse->setCursorTooltip(tooltip);
}

// PUBLIC FUNCTIONS ///////////////////////////////////////////////////////////////////////////////
void positionStartSpots(AsciiString mapName, GameWindow* buttonMapStartPositions[], GameWindow* mapWindow);
void skirmishPositionStartSpots();
void skirmishUpdateSlotList();
void updateSkirmishGameOptions();

// GeneralsX @feature fnc12 14/12/2026 One tab's maps in the list (GameClient/MapListTabs.h). Unofficial Maps lists the
// user's solo maps too, then the multiplayer ones, as EA's User Maps did.
static void populateSkirmishMapList(MapListTab tab) {
    if (TheMapCache) {
        TheMapCache->updateCache();
    }
    // GeneralsX @refactor fnc12 15/12/2026 The list MapCatalog::skirmishList builds, which -listMaps prints.
    populateSkirmishMapListbox(mapList, tab, TheSkirmishGameInfo->getMap());
}

//-------------------------------------------------------------------------------------------------
/** Initialize the MapSelect menu */
//-------------------------------------------------------------------------------------------------
void SkirmishMapSelectMenuInit(WindowLayout* layout, void* userData) {

    // GeneralsX @bugfix fnc12 14/12/2026 The layout's name of the parent; EA's code had "Skrimish", found no parent and
    // gave the dialog no keyboard focus, so Esc only reached it after a click in its list.
    NameKeyType parentID = TheNameKeyGenerator->nameToKey("SkirmishMapSelectMenu.wnd:SkirmishMapSelectMenuParent");
    parent = TheWindowManager->winGetWindowFromId(nullptr, parentID);
    if (parent == nullptr) {
        return;
    }

    winMapPreviewID = TheNameKeyGenerator->nameToKey("SkirmishMapSelectMenu.wnd:WinMapPreview");
    winMapPreview = TheWindowManager->winGetWindowFromId(parent, winMapPreviewID);

    buttonBack = TheNameKeyGenerator->nameToKey("SkirmishMapSelectMenu.wnd:ButtonBack");
    buttonOK = TheNameKeyGenerator->nameToKey("SkirmishMapSelectMenu.wnd:ButtonOK");
    listboxMap = TheNameKeyGenerator->nameToKey("SkirmishMapSelectMenu.wnd:ListboxMap");

    AsciiString tmpString;
    for (Int i = 0; i < MAX_SLOTS; i++) {
        tmpString.format("SkirmishMapSelectMenu.wnd:ButtonMapStartPosition%d", i);
        buttonMapStartPositionID.at(i) = TheNameKeyGenerator->nameToKey(tmpString);
        buttonMapStartPosition[i] = TheWindowManager->winGetWindowFromId(winMapPreview, buttonMapStartPositionID.at(i));
        DEBUG_ASSERTCRASH(buttonMapStartPosition[i], ("Could not find the ButtonMapStartPosition[%d]", i));
        buttonMapStartPosition[i]->winHide(TRUE);
        buttonMapStartPosition[i]->winEnable(FALSE);
    }

    // GeneralsX @feature fnc12 14/12/2026 A modal dialog over the dimmed screen (GameClient/MapSelectDialog.h): the
    // screen's widgets are no longer hidden under it, nothing behind it takes a click. It opens on the tab of the map the
    // game has now, END Maps when the cache does not know it.
    mapSelectDialog.open(*parent, "SkirmishMapSelectMenu.wnd");
    const MapListTabs mapListTabs;
    const MapListTab tab =
        mapListTabs.openingTab(mapSelectDialog.lastChosenTab(),
                               TheMapCache ? TheMapCache->findMapTab(TheSkirmishGameInfo->getMap()) : std::nullopt);
    mapSelectDialog.selectTab(tab);

    // get the listbox window
    NameKeyType mapListID = TheNameKeyGenerator->nameToKey("SkirmishMapSelectMenu.wnd:ListboxMap");
    mapList = TheWindowManager->winGetWindowFromId(parent, mapListID);
    if (mapList) {
        populateSkirmishMapList(tab);
        mapList->winSetTooltipFunc(mapListTooltipFunc);
    }
}

//-------------------------------------------------------------------------------------------------
/** MapSelect menu shutdown method */
//-------------------------------------------------------------------------------------------------
void SkirmishMapSelectMenuShutdown(WindowLayout* layout, void* userData) {

    // hide menu
    layout->hide(TRUE);

    NullifyControls();

    // our shutdown is complete
    TheShell->shutdownComplete(layout);
}

//-------------------------------------------------------------------------------------------------
/** MapSelect menu update method */
//-------------------------------------------------------------------------------------------------
void SkirmishMapSelectMenuUpdate(WindowLayout* layout, void* userData) {}

//-------------------------------------------------------------------------------------------------
/** Map select menu input callback */
//-------------------------------------------------------------------------------------------------
WindowMsgHandledType
SkirmishMapSelectMenuInput(GameWindow* window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2) {

    switch (msg) {

        // --------------------------------------------------------------------------------------------
        case GWM_CHAR: {
            UnsignedByte key = mData1;
            UnsignedByte state = mData2;

            switch (key) {

                // ----------------------------------------------------------------------------------------
                // GeneralsX @feature fnc12 14/12/2026 Esc presses Cancel and Enter presses Accept (GameClient/MapSelectDialog.h).
                case KEY_ESC:
                case KEY_ENTER:
                case KEY_KPENTER: {

                    //
                    // send a simulated selected event to the parent window of the button
                    //
                    GameWindow* button = mapSelectDialog.buttonForKey(key);
                    if (button != nullptr && BitIsSet(state, KEY_STATE_UP)) {
                        TheWindowManager->winSendSystemMsg(window,
                                                           GBM_SELECTED,
                                                           (WindowMsgData)button,
                                                           button->winGetWindowId());
                    }

                    // don't let key fall through anywhere else
                    return MSG_HANDLED;
                }
            }
        }
    }

    return MSG_IGNORED;
}

//-------------------------------------------------------------------------------------------------
/** MapSelect menu window system callback */
//-------------------------------------------------------------------------------------------------
WindowMsgHandledType
SkirmishMapSelectMenuSystem(GameWindow* window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2) {

    switch (msg) {

        // --------------------------------------------------------------------------------------------
        case GWM_CREATE: {
            break;
        }

        //---------------------------------------------------------------------------------------------
        case GWM_DESTROY: {
            NullifyControls();
            break;
        }

        // --------------------------------------------------------------------------------------------
        case GWM_INPUT_FOCUS: {

            // if we're givin the opportunity to take the keyboard focus we must say we want it
            if (mData1 == TRUE) {
                *(Bool*)mData2 = TRUE;
            }

            return MSG_HANDLED;
        }

        //---------------------------------------------------------------------------------------------
        case GLM_DOUBLE_CLICKED: {
            GameWindow* control = (GameWindow*)mData1;
            Int controlID = control->winGetWindowId();
            if (controlID == listboxMap) {
                const Int rowSelected = mData2;

                if (rowSelected >= 0) {
                    GadgetListBoxSetSelected(control, rowSelected);
                    GameWindow* button = TheWindowManager->winGetWindowFromId(window, buttonOK);

                    TheWindowManager->winSendSystemMsg(window, GBM_SELECTED, (WindowMsgData)button, buttonOK);
                }
            }
            break;
        }
            //---------------------------------------------------------------------------------------------
        case GLM_SELECTED: {
            GameWindow* mapWindow = TheWindowManager->winGetWindowFromId(parent, listboxMap);

            GameWindow* control = (GameWindow*)mData1;
            Int controlID = control->winGetWindowId();
            if (controlID == listboxMap) {
                int rowSelected = mData2;
                if (rowSelected < 0) {
                    positionStartSpots(AsciiString::TheEmptyString, buttonMapStartPosition, winMapPreview);
                    mapSelectDialog.showMapInfo(nullptr);
                    //winMapPreview->winClearStatus(WIN_STATUS_IMAGE);
                    break;
                }
                winMapPreview->winSetStatus(WIN_STATUS_IMAGE);
                UnicodeString map;
                // get text of the map to load
                map = GadgetListBoxGetText(mapWindow, rowSelected, 0);

                // set the map name in the global data map name
                AsciiString asciiMap;
                const char* mapFname = (const char*)GadgetListBoxGetItemData(mapWindow, rowSelected);
                DEBUG_ASSERTCRASH(mapFname, ("No map item data"));
                if (mapFname) {
                    asciiMap = mapFname;
                } else {
                    asciiMap.translate(map);
                }
                asciiMap.toLower();
                Image* image = getMapPreviewImage(asciiMap);
                const MapMetaData* mapMetaData = TheMapCache->findMap(asciiMap);
                winMapPreview->winSetUserData((void*)mapMetaData);
                // GeneralsX @feature fnc12 16/12/2026 The map's name, players, author and description under the preview.
                mapSelectDialog.showMapInfo(mapMetaData);
                if (image) {
                    winMapPreview->winSetEnabledImage(0, image);
                } else {
                    winMapPreview->winClearStatus(WIN_STATUS_IMAGE);
                }
                positionStartSpots(asciiMap, buttonMapStartPosition, winMapPreview);
            }
            break;
        }

        //---------------------------------------------------------------------------------------------
        case GBM_SELECTED: {
            // this isn't fixed yet
            GameWindow* control = (GameWindow*)mData1;
            Int controlID = control->winGetWindowId();

            if (const std::optional<MapListTab> tab = mapSelectDialog.tabOfButton(controlID)) {
                populateSkirmishMapList(*tab);
                mapSelectDialog.focusMapList();
                mapSelectDialog.rememberChosenTab(*tab);
            } else if (controlID == buttonBack) {
                if (skirmishMapSelectLayout) {
                    skirmishMapSelectLayout->destroyWindows();
                    deleteInstance(skirmishMapSelectLayout);
                    skirmishMapSelectLayout = nullptr;
                }

                skirmishPositionStartSpots();
                //TheShell->pop();
                //do you need this ??
                //PostToLanGameOptions( MAP_BACK );
            } else if (controlID == buttonOK) {

                Int selected = -1;
                UnicodeString map;
                GameWindow* mapWindow = TheWindowManager->winGetWindowFromId(parent, listboxMap);

                // get the selected index
                GadgetListBoxGetSelected(mapWindow, &selected);

                if (selected != -1) {
                    //buttonPushed = true;
                    // set the map name in the global data map name
                    AsciiString asciiMap;
                    const char* mapFname = (const char*)GadgetListBoxGetItemData(mapWindow, selected);
                    DEBUG_ASSERTCRASH(mapFname, ("No map item data"));
                    if (mapFname) {
                        asciiMap = mapFname;
                    } else {
                        asciiMap.translate(map);
                    }
                    // END @feature fnc12 17/12/2026 A map of a newer END is listed, not playable: OK keeps the dialog open.
                    if (TheMapCache != nullptr && TheMapCache->findMapOfNewerEnd(asciiMap) != nullptr) {
                        break;
                    }
                    TheSkirmishGameInfo->setMap(asciiMap);

                    const MapMetaData* md = TheMapCache->findMap(asciiMap);
                    if (!md) {
                        TheSkirmishGameInfo->setMapCRC(0);
                        TheSkirmishGameInfo->setMapSize(0);
                    } else {
                        TheSkirmishGameInfo->setMapCRC(md->m_CRC);
                        TheSkirmishGameInfo->setMapSize(md->m_filesize);
                    }

                    // reset the start positions
                    for (Int i = 0; i < MAX_SLOTS; ++i) {
                        TheSkirmishGameInfo->getSlot(i)->setStartPos(-1);
                    }
                    GameWindow* win;
                    win = TheWindowManager->winGetWindowFromId(
                        parent,
                        TheNameKeyGenerator->nameToKey("SkirmishGameOptionsMenu.wnd:TextEntryMapDisplay"));
                    if (win) {
                        if (md) {
                            GadgetStaticTextSetText(win, md->m_displayName);
                        }
                    }
                    //if (mapFname)
                    //setupGameStart(mapFname);

                    // GeneralsX @feature fnc12 14/12/2026 The screen shows or hides its widgets for the new map (a solo map has no
                    // teams); the dialog no longer hides them.
                    updateSkirmishGameOptions();
                    skirmishPositionStartSpots();
                    skirmishUpdateSlotList();

                    if (skirmishMapSelectLayout) {
                        skirmishMapSelectLayout->destroyWindows();
                        deleteInstance(skirmishMapSelectLayout);
                        skirmishMapSelectLayout = nullptr;
                    }
                    //TheShell->pop();
                }
            }

            break;
        }

        default:
            return MSG_IGNORED;
    }

    return MSG_HANDLED;
}
