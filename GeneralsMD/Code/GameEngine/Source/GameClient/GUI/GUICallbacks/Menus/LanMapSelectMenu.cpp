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

// FILE: LanMapSelectMenu.cpp ////////////////////////////////////////////////////////////////////////
// Author: Colin Day, October 2001
// Description: MapSelect menu window callbacks
///////////////////////////////////////////////////////////////////////////////////////////////////

// INCLUDES ///////////////////////////////////////////////////////////////////////////////////////
#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include <array>

#include "Common/GameEngine.h"
#include "Common/NameKeyGenerator.h"
#include "Common/MessageStream.h"
#include "Common/UserPreferences.h"
#include "GameClient/WindowLayout.h"
#include "GameClient/Gadget.h"
#include "GameClient/Shell.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/GadgetListBox.h"
#include "GameClient/GadgetRadioButton.h"
#include "GameNetwork/LANAPICallbacks.h"
#include "GameClient/MapUtil.h"
#include "GameNetwork/GUIUtil.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/MapListTabs.h"
#include "GameClient/MapSelectDialog.h"

// PRIVATE DATA ///////////////////////////////////////////////////////////////////////////////////
static NameKeyType buttonBack = NAMEKEY_INVALID;
static NameKeyType buttonOK = NAMEKEY_INVALID;
static NameKeyType listboxMap = NAMEKEY_INVALID;
static NameKeyType winMapPreviewID = NAMEKEY_INVALID;
static GameWindow* parent = nullptr;
static GameWindow* mapList = nullptr;
static GameWindow* winMapPreview = nullptr;
// GeneralsX @feature fnc12 14/12/2026 The modal dialog with its tabs (GameClient/MapSelectDialog.h), also END online's
// (its game setup is this LAN one); EA's two radio buttons are its Official Maps and Unofficial Maps tabs.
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

// PUBLIC FUNCTIONS ///////////////////////////////////////////////////////////////////////////////
void positionStartSpots(AsciiString mapName, GameWindow* buttonMapStartPositions[], GameWindow* mapWindow);

// GeneralsX @feature fnc12 14/12/2026 One tab's maps in the list (GameClient/MapListTabs.h).
static void populateLanMapList(MapListTab tab) {
    if (TheMapCache) {
        TheMapCache->updateCache();
    }
    populateMapListbox(mapList, tab, TRUE, TheLAN->GetMyGame()->getMap());
}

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

//-------------------------------------------------------------------------------------------------
/** Initialize the MapSelect menu */
//-------------------------------------------------------------------------------------------------
void LanMapSelectMenuInit(WindowLayout* layout, void* userData) {
    NameKeyType parentID = TheNameKeyGenerator->nameToKey("LanMapSelectMenu.wnd:LanMapSelectMenuParent");
    parent = TheWindowManager->winGetWindowFromId(nullptr, parentID);
    if (parent == nullptr) {
        return;
    }

    buttonBack = TheNameKeyGenerator->nameToKey("LanMapSelectMenu.wnd:ButtonBack");
    buttonOK = TheNameKeyGenerator->nameToKey("LanMapSelectMenu.wnd:ButtonOK");
    listboxMap = TheNameKeyGenerator->nameToKey("LanMapSelectMenu.wnd:ListboxMap");
    winMapPreviewID = TheNameKeyGenerator->nameToKey("LanMapSelectMenu.wnd:WinMapPreview");
    winMapPreview = TheWindowManager->winGetWindowFromId(parent, winMapPreviewID);

    AsciiString tmpString;
    for (Int i = 0; i < MAX_SLOTS; i++) {
        tmpString.format("LanMapSelectMenu.wnd:ButtonMapStartPosition%d", i);
        buttonMapStartPositionID.at(i) = TheNameKeyGenerator->nameToKey(tmpString);
        buttonMapStartPosition[i] = TheWindowManager->winGetWindowFromId(winMapPreview, buttonMapStartPositionID.at(i));
        DEBUG_ASSERTCRASH(buttonMapStartPosition[i], ("Could not find the ButtonMapStartPosition[%d]", i));
        buttonMapStartPosition[i]->winHide(TRUE);
        buttonMapStartPosition[i]->winEnable(FALSE);
    }

    // GeneralsX @feature fnc12 14/12/2026 A modal dialog over the dimmed screen (GameClient/MapSelectDialog.h): the
    // setup screen's widgets are no longer hidden under it (EA's were shown again by any game options update while it was
    // open), nothing behind it takes a click. It opens on the tab of the game's map, END Maps when the cache does not
    // know it.
    mapSelectDialog.open(*parent, "LanMapSelectMenu.wnd");
    const MapListTabs mapListTabs;
    const MapListTab tab =
        mapListTabs.openingTab(mapSelectDialog.lastChosenTab(),
                               TheMapCache ? TheMapCache->findMapTab(TheLAN->GetMyGame()->getMap()) : std::nullopt);
    mapSelectDialog.selectTab(tab);

    // get the listbox window
    NameKeyType mapListID = TheNameKeyGenerator->nameToKey("LanMapSelectMenu.wnd:ListboxMap");
    mapList = TheWindowManager->winGetWindowFromId(parent, mapListID);
    if (mapList) {
        populateLanMapList(tab);
    }
}

//-------------------------------------------------------------------------------------------------
/** MapSelect menu shutdown method */
//-------------------------------------------------------------------------------------------------
void LanMapSelectMenuShutdown(WindowLayout* layout, void* userData) {

    // hide menu
    layout->hide(TRUE);

    NullifyControls();

    // our shutdown is complete
    TheShell->shutdownComplete(layout);
}

//-------------------------------------------------------------------------------------------------
/** MapSelect menu update method */
//-------------------------------------------------------------------------------------------------
void LanMapSelectMenuUpdate(WindowLayout* layout, void* userData) {}

//-------------------------------------------------------------------------------------------------
/** Map select menu input callback */
//-------------------------------------------------------------------------------------------------
WindowMsgHandledType
LanMapSelectMenuInput(GameWindow* window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2) {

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
LanMapSelectMenuSystem(GameWindow* window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2) {
    GameWindow* mapWindow = nullptr;
    if (listboxMap != NAMEKEY_INVALID) {
        mapWindow = TheWindowManager->winGetWindowFromId(parent, listboxMap);
    }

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
        case GBM_SELECTED: {
            GameWindow* control = (GameWindow*)mData1;
            Int controlID = control->winGetWindowId();

            if (const std::optional<MapListTab> tab = mapSelectDialog.tabOfButton(controlID)) {
                populateLanMapList(*tab);
                mapSelectDialog.focusMapList();
                mapSelectDialog.rememberChosenTab(*tab);
                // The choice between EA's two tabs is still written to the LAN preferences, as EA did.
                if (*tab != MapListTab::EndMaps) {
                    LANPreferences pref;
                    pref["UseSystemMapDir"] = *tab == MapListTab::OfficialMaps ? "yes" : "no";
                    pref.write();
                }
            } else if (controlID == buttonBack) {

                if (mapSelectLayout) {
                    mapSelectLayout->destroyWindows();
                    deleteInstance(mapSelectLayout);
                    mapSelectLayout = nullptr;
                }

                // set the controls to nullptr since they've been destroyed.
                NullifyControls();
                PostToLanGameOptions(MAP_BACK);
            } else if (controlID == buttonOK) {
                Int selected = -1;
                UnicodeString map;

                // get the selected index
                if (mapWindow != nullptr) {
                    GadgetListBoxGetSelected(mapWindow, &selected);
                }

                if (selected != -1) {
                    // get text of the map to load
                    map = GadgetListBoxGetText(mapWindow, selected, 0);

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
                    TheLAN->GetMyGame()->setMap(asciiMap);
                    // GeneralsX @bugfix felipebraz 06/11/2026 Use findMap to handle mixed/normalized path separators on macOS/Linux (Issue #372).
                    const MapMetaData* md = TheMapCache ? TheMapCache->findMap(asciiMap) : nullptr;
                    if (md != nullptr) {
                        TheLAN->GetMyGame()->getSlot(0)->setMapAvailability(true);
                        TheLAN->GetMyGame()->setMapCRC(md->m_CRC);
                        TheLAN->GetMyGame()->setMapSize(md->m_filesize);

                        TheLAN->GetMyGame()->resetStartSpots();
                        TheLAN->GetMyGame()->adjustSlotsForMap();  // BGC- adjust the slots for the new map.
                    }

                    if (mapSelectLayout) {
                        mapSelectLayout->destroyWindows();
                        deleteInstance(mapSelectLayout);
                        mapSelectLayout = nullptr;
                    }

                    // set the controls to nullptr since they've been destroyed.
                    NullifyControls();

                    PostToLanGameOptions(SEND_GAME_OPTS);
                }
            }

            break;
        }

        case GLM_SELECTED: {

            GameWindow* control = (GameWindow*)mData1;
            Int controlID = control->winGetWindowId();
            if (controlID == listboxMap) {
                int rowSelected = mData2;
                if (rowSelected < 0) {
                    positionStartSpots(AsciiString::TheEmptyString, buttonMapStartPosition, winMapPreview);
                    mapSelectDialog.showMapInfo(nullptr);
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

        default:
            return MSG_IGNORED;
    }

    return MSG_HANDLED;
}
