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

// GeneralsX @feature fnc12 14/12/2026 The modal map dialog (GameClient/MapSelectDialog.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameClient/MapSelectDialog.h"

#include "Common/NameKeyGenerator.h"
#include "Common/OptionPreferences.h"
#include "GameClient/Display.h"
#include "GameClient/Gadget.h"
#include "GameClient/GadgetRadioButton.h"
#include "GameClient/GameText.h"
#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/MapListTabs.h"
#include "GameClient/MapSelectDialogLayout.h"

namespace {
    // Black at 50% over the screen behind the dialog (the owner's design).
    constexpr UnsignedByte dimAlpha = 128;
}

void MapSelectDialog::open(GameWindow& dialogWindow, std::string_view layoutName) {
    this->dialogWindow = &dialogWindow;
    this->layoutName = std::string(layoutName);
    this->title = this->child("");
    this->border = this->child("WinGadgetBorder");
    this->mapList = this->child("ListboxMap");
    this->preview = this->child("WinMapPreview");
    this->acceptButton = this->child("ButtonOK");
    this->cancelButton = this->child("ButtonBack");
    GameWindow* officialMapsTab = this->child("RadioButtonSystemMaps");
    GameWindow* unofficialMapsTab = this->child("RadioButtonUserMaps");
    GameWindow* endMapsTab = officialMapsTab != nullptr ? this->createEndMapsTab(*officialMapsTab) : nullptr;
    const MapListTabs mapListTabs;
    const std::array<MapListTab, 3> order = mapListTabs.order();
    for (size_t index = 0; index < order.size(); ++index) {
        switch (order.at(index)) {
            case MapListTab::EndMaps:
                this->tabButtons.at(index) = endMapsTab;
                break;
            case MapListTab::OfficialMaps:
                this->tabButtons.at(index) = officialMapsTab;
                break;
            case MapListTab::UnofficialMaps:
                this->tabButtons.at(index) = unofficialMapsTab;
                break;
        }
    }

    // EA's parent is a see-through window that never takes the focus; the dialog draws the dim and its panel.
    dialogWindow.winClearStatus(WIN_STATUS_SEE_THRU | WIN_STATUS_NO_FOCUS);
    dialogWindow.winSetDrawFunc(MapSelectDialog::draw);
    this->layOut();
    TheWindowManager->winSetModal(&dialogWindow);
    this->focusMapList();
}

void MapSelectDialog::close() {
    *this = MapSelectDialog();
}

std::optional<MapListTab> MapSelectDialog::tabOfButton(int windowId) const {
    const MapListTabs mapListTabs;
    const std::array<MapListTab, 3> order = mapListTabs.order();
    for (size_t index = 0; index < order.size(); ++index) {
        GameWindow* button = this->tabButtons.at(index);
        if (button != nullptr && button->winGetWindowId() == windowId)
            return order.at(index);
    }
    return std::nullopt;
}

void MapSelectDialog::selectTab(MapListTab tab) {
    if (GameWindow* button = this->tabButton(tab))
        GadgetRadioSetSelection(button, FALSE);
}

std::optional<MapListTab> MapSelectDialog::lastChosenTab() const {
    const OptionPreferences preferences;
    return preferences.getMapDialogTab();
}

void MapSelectDialog::rememberChosenTab(MapListTab tab) const {
    OptionPreferences preferences;
    preferences.setMapDialogTab(tab);
    preferences.write();
}

GameWindow* MapSelectDialog::buttonForKey(unsigned char key) const {
    if (key == KEY_ESC)
        return this->cancelButton;
    if (key == KEY_ENTER || key == KEY_KPENTER)
        return this->acceptButton;
    return nullptr;
}

void MapSelectDialog::focusMapList() const {
    if (this->mapList != nullptr)
        TheWindowManager->winSetFocus(this->mapList);
    else if (this->dialogWindow != nullptr)
        TheWindowManager->winSetFocus(this->dialogWindow);
}

GameWindow* MapSelectDialog::endMapsTab() const {
    return this->tabButton(MapListTab::EndMaps);
}

GameWindow* MapSelectDialog::child(std::string_view name) const {
    std::string decoratedName = this->layoutName;
    decoratedName.append(":").append(name);
    return TheWindowManager->winGetWindowFromId(this->dialogWindow,
                                                TheNameKeyGenerator->nameToKey(decoratedName.c_str()));
}

GameWindow* MapSelectDialog::createEndMapsTab(GameWindow& officialMapsTab) {
    // A copy of EA's Official Maps radio button: its look, font, group and screen.
    std::string decoratedName = this->layoutName;
    decoratedName.append(":RadioButtonEndMaps");
    WinInstanceData instanceData;
    instanceData.init();
    if (WinInstanceData* officialInstance = officialMapsTab.winGetInstanceData()) {
        instanceData = *officialInstance;
        instanceData.m_text = nullptr;
        instanceData.m_tooltip = nullptr;
        instanceData.m_videoBuffer = nullptr;
    }
    instanceData.m_id = TheNameKeyGenerator->nameToKey(decoratedName.c_str());
    instanceData.m_decoratedNameString = decoratedName.c_str();
    instanceData.m_tooltipString.clear();
    instanceData.m_textLabelString.clear();
    BitClear(instanceData.m_state, WIN_STATE_SELECTED);
    RadioButtonData radioButtonData = {0, 0};
    if (const RadioButtonData* officialRadioData =
            static_cast<const RadioButtonData*>(officialMapsTab.winGetUserData()))
        radioButtonData = *officialRadioData;
    ICoord2D position = {0, 0};
    ICoord2D size = {0, 0};
    officialMapsTab.winGetPosition(&position.x, &position.y);
    officialMapsTab.winGetSize(&size.x, &size.y);
    GameWindow* tab = TheWindowManager->gogoGadgetRadioButton(this->dialogWindow,
                                                              officialMapsTab.winGetStatus() & ~WIN_STATUS_HIDDEN,
                                                              position.x,
                                                              position.y,
                                                              size.x,
                                                              size.y,
                                                              &instanceData,
                                                              &radioButtonData,
                                                              officialMapsTab.winGetFont(),
                                                              FALSE);
    if (tab == nullptr)
        return nullptr;
    if (officialMapsTab.winGetFont() != nullptr)
        tab->winSetFont(officialMapsTab.winGetFont());
    GadgetRadioSetText(tab, TheGameText->fetch("GUI:EndMaps"));
    return tab;
}

void MapSelectDialog::layOut() {
    const MapSelectDialogLayout layout;
    const Int screenWidth = TheDisplay->getWidth();
    const Int screenHeight = TheDisplay->getHeight();
    const MapSelectDialogPlaces places = layout.placesFor(screenWidth, screenHeight);
    this->dialogWindow->winSetPosition(0, 0);
    this->dialogWindow->winSetSize(screenWidth, screenHeight);
    const auto place = [](GameWindow* window, const WindowRectangle& rectangle) {
        if (window == nullptr)
            return;
        window->winSetPosition(rectangle.x, rectangle.y);
        window->winSetSize(rectangle.width, rectangle.height);
    };
    // The panel is drawn by the dialog itself; EA's border covered only the list's part of the old dialog.
    if (this->border != nullptr)
        this->border->winHide(TRUE);
    place(this->title, places.title);
    for (size_t index = 0; index < this->tabButtons.size(); ++index)
        place(this->tabButtons.at(index), places.tabs.at(index));
    place(this->mapList, places.mapList);
    place(this->preview, places.preview);
    place(this->acceptButton, places.acceptButton);
    place(this->cancelButton, places.cancelButton);
}

GameWindow* MapSelectDialog::tabButton(MapListTab tab) const {
    const MapListTabs mapListTabs;
    const std::array<MapListTab, 3> order = mapListTabs.order();
    for (size_t index = 0; index < order.size(); ++index) {
        if (order.at(index) == tab)
            return this->tabButtons.at(index);
    }
    return nullptr;
}

void MapSelectDialog::draw(GameWindow*, WinInstanceData*) {
    if (TheDisplay == nullptr)
        return;
    const Int screenWidth = TheDisplay->getWidth();
    const Int screenHeight = TheDisplay->getHeight();
    const MapSelectDialogLayout layout;
    const WindowRectangle panel = layout.placesFor(screenWidth, screenHeight).panel;
    TheDisplay->drawFillRect(0, 0, screenWidth, screenHeight, GameMakeColor(0, 0, 0, dimAlpha));
    // Opaque (the screen behind must not show through the list), in the dark blue of EA's menus, with EA's blue border
    // (the old dialog's WinGadgetBorder).
    TheDisplay->drawFillRect(panel.x, panel.y, panel.width, panel.height, GameMakeColor(6, 8, 22, 255));
    const Real lineWidth = std::max<Real>(1.0f, screenHeight / 600.0f);
    TheDisplay->drawOpenRect(panel.x, panel.y, panel.width, panel.height, lineWidth, GameMakeColor(47, 55, 168, 255));
}
