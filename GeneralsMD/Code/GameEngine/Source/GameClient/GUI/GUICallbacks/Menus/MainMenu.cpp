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

// FILE: MainMenu.cpp /////////////////////////////////////////////////////////////////////////////
// Author: Colin Day, October 2001
// Description: Main menu window callbacks
///////////////////////////////////////////////////////////////////////////////////////////////////

// INCLUDES ///////////////////////////////////////////////////////////////////////////////////////
#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine
// GeneralsX @bugfix fnc12 11/12/2026 <chrono> before the engine headers that define min/max macros (GCC).
#include "GameClient/ResolutionConfirmation.h"

#if defined(SAGE_USE_GAMESPY)
#include "gamespy/ghttp/ghttp.h"
#endif

#include "Common/GameEngine.h"
#include "Common/GameState.h"
#include "Common/GlobalData.h"
#include "Common/NameKeyGenerator.h"
#include "Common/RandomValue.h"
#include "Common/OptionPreferences.h"
#include "Common/version.h"
#include "Common/GameLOD.h"
#include "GameClient/AnimateWindowManager.h"
#include "GameClient/ExtendedMessageBox.h"
#include "GameClient/MessageBox.h"
#include "GameClient/Display.h"
#include "GameClient/WindowLayout.h"
#include "GameClient/Gadget.h"
#include "GameClient/GameText.h"
#include "GameClient/HeaderTemplate.h"
#include "GameClient/MapUtil.h"
#include "GameClient/Shell.h"
#include "GameClient/ShellHooks.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/GadgetStaticText.h"
#include "GameClient/GadgetPushButton.h"
#include "GameClient/Mouse.h"
#include "GameClient/WindowVideoManager.h"
#include "GameClient/CampaignManager.h"
#include "GameClient/HotKey.h"
#include "GameClient/GameClient.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/ScriptEngine.h"
#if defined(SAGE_USE_GAMESPY)
#include "GameNetwork/GameSpyOverlay.h"
#endif
#include "GameClient/GameWindowTransitions.h"
#include "GameClient/OnlineConnectDialog.h"
#include "Common/MapLinkInbox.h"
#include "Common/SkirmishPreferences.h"
#include "GameClient/MapLinkDialog.h"
#include "GameNetwork/OnlineRelay.h"

#include <array>
#include "GameClient/ChallengeGenerals.h"

#if defined(SAGE_USE_GAMESPY)
#include "GameNetwork/GameSpy/PeerDefs.h"
#include "GameNetwork/GameSpy/PeerThread.h"
#include "GameNetwork/GameSpy/BuddyThread.h"
#endif

#include "GameNetwork/DownloadManager.h"
#if defined(SAGE_USE_GAMESPY)
#include "GameNetwork/GameSpy/MainMenuUtils.h"
#endif

#include "GameClient/InGameUI.h"

// GeneralsX @feature BenderAI 21/04/2026 In-game update checker for tagged release builds
#ifdef SAGE_UPDATE_CHECK
#include "Common/UpdateChecker.h"
#include "GameClient/GadgetPushButton.h"
#include <SDL3/SDL.h>
#endif

// GeneralsX @feature GeneralsOnline NGMP browser-based login
#ifdef SAGE_USE_NGMP
#include "GameNetwork/GeneralsOnline/OnlineServices_Manager.h"
#include "GameNetwork/GeneralsOnline/NGMP_Helpers.h"
#include "GameNetwork/GameSpyOverlay.h"
#endif

// PRIVATE DATA ///////////////////////////////////////////////////////////////////////////////////

enum {
    DROPDOWN_NONE = 0,
    DROPDOWN_SINGLE,
    DROPDOWN_MULTIPLAYER,
    DROPDOWN_MAIN,
    DROPDOWN_LOADREPLAY,
    DROPDOWN_DIFFICULTY,

    DROPDOWN_COUNT
};

static Bool raiseMessageBoxes = TRUE;
static Bool campaignSelected = FALSE;
#if defined(RTS_DEBUG) || defined RTS_PROFILE_LEGACY
static NameKeyType campaignID = NAMEKEY_INVALID;
static GameWindow* buttonCampaign = nullptr;
#ifdef TEST_COMPRESSION
static GameWindow* buttonCompressTest = nullptr;
void DoCompressTest();
#endif  // TEST_COMPRESSION
#endif

// window ids -------------------------------------------------------------------------------------
static NameKeyType mainMenuID = NAMEKEY_INVALID;
static NameKeyType skirmishID = NAMEKEY_INVALID;
// GeneralsX @feature fbraz3 18/09/2026 Enable Steam Custom Mission button
static NameKeyType buttonCustomMissionID = NAMEKEY_INVALID;
static NameKeyType onlineID = NAMEKEY_INVALID;
static NameKeyType networkID = NAMEKEY_INVALID;
static NameKeyType optionsID = NAMEKEY_INVALID;
// GeneralsX @feature fnc12 07/12/2026 END online: the Online button (the LAN lobby through the END relay server)
static NameKeyType endOnlineID = NAMEKEY_INVALID;
static GameWindow* buttonEndOnline = nullptr;
static OnlineConnectDialog onlineConnectDialog;
// GeneralsX @feature fnc12 09/12/2026 Map links from the web (Common/MapLinkInbox.h): the download box, then Skirmish.
static MapLinkDialog mapLinkDialog;
static NameKeyType exitID = NAMEKEY_INVALID;
static NameKeyType motdID = NAMEKEY_INVALID;
static NameKeyType worldBuilderID = NAMEKEY_INVALID;
static NameKeyType getUpdateID = NAMEKEY_INVALID;
static NameKeyType buttonTRAININGID = NAMEKEY_INVALID;
static NameKeyType buttonChallengeID = NAMEKEY_INVALID;
static NameKeyType buttonUSAID = NAMEKEY_INVALID;
static NameKeyType buttonGLAID = NAMEKEY_INVALID;
static NameKeyType buttonChinaID = NAMEKEY_INVALID;
static NameKeyType buttonUSARecentSaveID = NAMEKEY_INVALID;
static NameKeyType buttonUSALoadGameID = NAMEKEY_INVALID;
static NameKeyType buttonGLARecentSaveID = NAMEKEY_INVALID;
static NameKeyType buttonGLALoadGameID = NAMEKEY_INVALID;
static NameKeyType buttonChinaRecentSaveID = NAMEKEY_INVALID;
static NameKeyType buttonChinaLoadGameID = NAMEKEY_INVALID;
static NameKeyType buttonSinglePlayerID = NAMEKEY_INVALID;
static NameKeyType buttonMultiPlayerID = NAMEKEY_INVALID;
static NameKeyType buttonMultiBackID = NAMEKEY_INVALID;
static NameKeyType buttonSingleBackID = NAMEKEY_INVALID;
static NameKeyType buttonLoadReplayBackID = NAMEKEY_INVALID;
static NameKeyType buttonReplayID = NAMEKEY_INVALID;
static NameKeyType buttonLoadReplayID = NAMEKEY_INVALID;
static NameKeyType buttonLoadID = NAMEKEY_INVALID;
static NameKeyType buttonCreditsID = NAMEKEY_INVALID;
static NameKeyType buttonEasyID = NAMEKEY_INVALID;
static NameKeyType buttonMediumID = NAMEKEY_INVALID;
static NameKeyType buttonHardID = NAMEKEY_INVALID;
static NameKeyType buttonDiffBackID = NAMEKEY_INVALID;

// window pointers --------------------------------------------------------------------------------
static GameWindow* parentMainMenu = nullptr;
static GameWindow* buttonSinglePlayer = nullptr;
static GameWindow* buttonMultiPlayer = nullptr;
static GameWindow* buttonSkirmish = nullptr;
// GeneralsX @feature fbraz3 18/09/2026 Enable Steam Custom Mission button
static GameWindow* buttonCustomMission = nullptr;
static GameWindow* buttonOnline = nullptr;
static GameWindow* buttonNetwork = nullptr;
static GameWindow* buttonOptions = nullptr;
static GameWindow* buttonExit = nullptr;
static GameWindow* buttonMOTD = nullptr;
static GameWindow* buttonWorldBuilder = nullptr;
static GameWindow* mainMenuMovie = nullptr;
static GameWindow* getUpdate = nullptr;
#ifdef SAGE_UPDATE_CHECK
static GameWindow* updateNotifyButton =
    nullptr;  // GeneralsX @feature BenderAI 21/04/2026 Dynamically created update notification button
static AsciiString s_updateLatestTag;  // Tag of available update
#if defined(SAGE_USE_NGMP)
// GeneralsX @feature fbraz3 07/10/2026 Online flow update check gating and cancellation handling
static Bool s_waitingUpdateCheckBeforeOnline = FALSE;
static void cancelUpdateCheckBeforeOnline() {
    s_waitingUpdateCheckBeforeOnline = FALSE;
    ClearGSMessageBoxes();
}
#endif
#endif
static GameWindow* buttonTRAINING = nullptr;
static GameWindow* buttonChallenge = nullptr;
static GameWindow* buttonUSA = nullptr;
static GameWindow* buttonGLA = nullptr;
static GameWindow* buttonChina = nullptr;
static GameWindow* buttonUSARecentSave = nullptr;
static GameWindow* buttonUSALoadGame = nullptr;
static GameWindow* buttonGLARecentSave = nullptr;
static GameWindow* buttonGLALoadGame = nullptr;
static GameWindow* buttonChinaRecentSave = nullptr;
static GameWindow* buttonChinaLoadGame = nullptr;
static GameWindow* buttonReplay = nullptr;
static GameWindow* buttonLoadReplay = nullptr;
static GameWindow* buttonLoad = nullptr;
static GameWindow* buttonCredits = nullptr;
static GameWindow* buttonEasy = nullptr;
static GameWindow* buttonMedium = nullptr;
static GameWindow* buttonHard = nullptr;
static GameWindow* buttonDiffBack = nullptr;
// GeneralsX @refactor fnc12 07/12/2026 std::array instead of a C array.
static std::array<GameWindow*, DROPDOWN_COUNT> dropDownWindows;

static Bool buttonPushed = FALSE;
static Bool isShuttingDown = FALSE;
static Bool startGame = FALSE;
static Int initialGadgetDelay = 210;
// GeneralsX @bugfix BenderAI 31/03/2026 Keep fallback credit label tied to main menu lifecycle so it does not leak into gameplay.
static GameWindow* fallbackCreditLabel = nullptr;

enum { SHOW_NONE = 0, SHOW_TRAINING, SHOW_USA, SHOW_GLA, SHOW_CHINA, SHOW_SKIRMISH, SHOW_FRAMES_LIMIT = 20 };

// GeneralsX @refactor fnc12 09/12/2026 Style: a flag is a Bool (AGENTS.md).
static Bool showFade = FALSE;
static Int dropDown = DROPDOWN_NONE;
static Int pendingDropDown = DROPDOWN_NONE;
static AnimateWindowManager* localAnimateWindowManager = nullptr;
static Bool notShown = TRUE;
static Bool FirstTimeRunningTheGame = TRUE;

static Bool showLogo = FALSE;
static Int showFrames = 0;
static Int showSide = SHOW_NONE;
static Bool logoIsShown = FALSE;
static Bool justEntered = FALSE;
static Bool launchChallengeMenu = FALSE;

static Bool dontAllowTransitions = FALSE;

// GeneralsX @feature fnc12 21/11/2026 A screen opened from the Single Player menu (Custom Mission)
// can ask the main menu to come back with the Single Player menu open instead of the top menu.
static Bool returnToSinglePlayerMenu = FALSE;
static Bool openSinglePlayerMenuOnEnter = FALSE;
void MainMenuReturnToSinglePlayerMenu() {
    returnToSinglePlayerMenu = TRUE;
}

const Int CORNER = 10;
void AcceptResolution();
void DeclineResolution();
GameWindow* resAcceptMenu = nullptr;
extern DisplaySettings oldDispSettings, newDispSettings;
extern Bool dispChanged;
// GeneralsX @bugfix fnc12 11/12/2026 EA's 15 s countdown of the resolution dialog, on again
// (GameClient/ResolutionConfirmation.h): without an answer the old resolution comes back by itself.
static ResolutionConfirmation resolutionConfirmation(std::chrono::seconds(15));
static Int resolutionDialogSecondsShown = 0;

void diffReverseSide();
void HandleCanceledDownload(Bool resetDropDown) {
    buttonPushed = FALSE;
    if (resetDropDown) {
        dropDownWindows[DROPDOWN_MAIN]->winHide(FALSE);
        TheTransitionHandler->setGroup("MainMenuDefaultMenuLogoFade");
    }
}

//-------------------------------------------------------------------------------------------------
/** This is called when a shutdown is complete for this menu */
//-------------------------------------------------------------------------------------------------

static void showSelectiveButtons(Int show) {
    buttonUSARecentSave->winHide(!(show == SHOW_USA));
    buttonUSALoadGame->winHide(!(show == SHOW_USA));
    buttonGLARecentSave->winHide(!(show == SHOW_GLA));
    buttonGLALoadGame->winHide(!(show == SHOW_GLA));
    buttonChinaRecentSave->winHide(!(show == SHOW_CHINA));
    buttonChinaLoadGame->winHide(!(show == SHOW_CHINA));
}

static void quitCallback() {
    buttonPushed = TRUE;
    TheScriptEngine->signalUIInteract(TheShellHookNames[SHELL_SCRIPT_HOOK_MAIN_MENU_EXIT_SELECTED]);
    TheShell->pop();
    TheGameEngine->setQuitting(TRUE);

    //if (!TheGameLODManager->didMemPass())
    {
        //GIANT CRAPTACULAR HACK ALERT!!!!  On sytems with little memory, we skip all normal exit code
        //		//and let Windows clean up the mess.  This reduces exit times from minutes to seconds.
        //		//8-19-03. MW
        //		delete TheGameClient;
        //		_exit(EXIT_SUCCESS);

        //  THE CRAP IS NOW EVEN MORE TACULAR
        //  NOW WE PERSUADE THE MEMORYPOOLMANAGER TO RETURN STUPID FROM ITS FREE()
        //    if (TheMemoryPoolFactory) TheMemoryPoolFactory->prepareForMinSpecShutDown();
    }
    if (TheGameLogic->isInGame())
        TheGameLogic->exitGame();
}

void setupGameStart(AsciiString mapName, GameDifficulty diff) {
    TheCampaignManager->setGameDifficulty(diff);

    if (launchChallengeMenu) {
        if (TheChallengeGenerals)
            TheChallengeGenerals->setCurrentDifficulty(diff);

        campaignSelected = TRUE;
        TheShell->push("Menus/ChallengeMenu.wnd");
        TheTransitionHandler->reverse("MainMenuDifficultyMenuTraining");
    } else {
        startGame = TRUE;
        TheWritableGlobalData->m_pendingFile = mapName;
        TheShell->reverseAnimatewindow();
        TheTransitionHandler->setGroup("FadeWholeScreen");
    }
}

void prepareCampaignGame(GameDifficulty diff) {
    dontAllowTransitions = TRUE;
    OptionPreferences pref;
    pref.setCampaignDifficulty(diff);
    pref.write();
    TheScriptEngine->setGlobalDifficulty(diff);

    buttonPushed = FALSE;
    TheTransitionHandler->reverse("MainMenuDifficultyMenuBack");
    setupGameStart(TheCampaignManager->getCurrentMap(), diff);
}
static void doGameStart() {
    startGame = FALSE;

    if (TheGameLogic->isInGame())
        TheGameLogic->clearGameData();

    // send a message to the logic for a new game
    GameMessage* msg = TheMessageStream->appendMessage(GameMessage::MSG_NEW_GAME);
    msg->appendIntegerArgument(GAME_SINGLE_PLAYER);
    msg->appendIntegerArgument(TheCampaignManager->getGameDifficulty());
    msg->appendIntegerArgument(TheCampaignManager->getRankPoints());
    InitRandom(0);

    isShuttingDown = TRUE;
}

static void shutdownComplete(WindowLayout* layout) {
    isShuttingDown = FALSE;
    if (fallbackCreditLabel) {
        TheWindowManager->winDestroy(fallbackCreditLabel);
        fallbackCreditLabel = nullptr;
    }

    // hide the layout
    layout->hide(TRUE);

    // our shutdown is complete
    TheShell->shutdownComplete(layout);
}

/*
static void TimetToFileTime( time_t t, LPFILETIME pft )
{
	LONGLONG ll = Int32x32To64(t, 10000000) + 116444736000000000;
	pft->dwLowDateTime = (DWORD) ll;
	pft->dwHighDateTime = ll >>32;
}
*/

void initialHide() {
    GameWindow* win = nullptr;
    win = TheWindowManager->winGetWindowFromId(parentMainMenu,
                                               TheNameKeyGenerator->nameToKey("MainMenu.wnd:WinFactionGLA"));
    if (win)
        win->winHide(TRUE);
    win = TheWindowManager->winGetWindowFromId(parentMainMenu,
                                               TheNameKeyGenerator->nameToKey("MainMenu.wnd:WinFactionChina"));
    if (win)
        win->winHide(TRUE);
    win = TheWindowManager->winGetWindowFromId(parentMainMenu,
                                               TheNameKeyGenerator->nameToKey("MainMenu.wnd:WinFactionUS"));
    if (win)
        win->winHide(TRUE);
    win = TheWindowManager->winGetWindowFromId(parentMainMenu,
                                               TheNameKeyGenerator->nameToKey("MainMenu.wnd:WinGrowMarker"));
    if (win)
        win->winHide(TRUE);
    win = TheWindowManager->winGetWindowFromId(parentMainMenu,
                                               TheNameKeyGenerator->nameToKey("MainMenu.wnd:WinFactionTraining"));
    if (win)
        win->winHide(TRUE);
    win = TheWindowManager->winGetWindowFromId(parentMainMenu,
                                               TheNameKeyGenerator->nameToKey("MainMenu.wnd:WinFactionTrainingSmall"));
    if (win)
        win->winHide(TRUE);
    win = TheWindowManager->winGetWindowFromId(parentMainMenu,
                                               TheNameKeyGenerator->nameToKey("MainMenu.wnd:WinFactionTrainingMedium"));
    if (win)
        win->winHide(TRUE);

    win = TheWindowManager->winGetWindowFromId(parentMainMenu,
                                               TheNameKeyGenerator->nameToKey("MainMenu.wnd:WinFactionSkirmish"));
    if (win)
        win->winHide(TRUE);
    win = TheWindowManager->winGetWindowFromId(parentMainMenu,
                                               TheNameKeyGenerator->nameToKey("MainMenu.wnd:WinFactionSkirmishSmall"));
    if (win)
        win->winHide(TRUE);
    win = TheWindowManager->winGetWindowFromId(parentMainMenu,
                                               TheNameKeyGenerator->nameToKey("MainMenu.wnd:WinFactionSkirmishMedium"));
    if (win)
        win->winHide(TRUE);

    win = TheWindowManager->winGetWindowFromId(parentMainMenu,
                                               TheNameKeyGenerator->nameToKey("MainMenu.wnd:WinFactionUS"));
    if (win)
        win->winHide(TRUE);
    win = TheWindowManager->winGetWindowFromId(parentMainMenu,
                                               TheNameKeyGenerator->nameToKey("MainMenu.wnd:WinFactionUSSmall"));
    if (win)
        win->winHide(TRUE);
    win = TheWindowManager->winGetWindowFromId(parentMainMenu,
                                               TheNameKeyGenerator->nameToKey("MainMenu.wnd:WinFactionUSMedium"));
    if (win)
        win->winHide(TRUE);

    win = TheWindowManager->winGetWindowFromId(parentMainMenu,
                                               TheNameKeyGenerator->nameToKey("MainMenu.wnd:WinFactionGLA"));
    if (win)
        win->winHide(TRUE);
    win = TheWindowManager->winGetWindowFromId(parentMainMenu,
                                               TheNameKeyGenerator->nameToKey("MainMenu.wnd:WinFactionGLASmall"));
    if (win)
        win->winHide(TRUE);
    win = TheWindowManager->winGetWindowFromId(parentMainMenu,
                                               TheNameKeyGenerator->nameToKey("MainMenu.wnd:WinFactionGLAMedium"));
    if (win)
        win->winHide(TRUE);

    win = TheWindowManager->winGetWindowFromId(parentMainMenu,
                                               TheNameKeyGenerator->nameToKey("MainMenu.wnd:WinFactionChina"));
    if (win)
        win->winHide(TRUE);
    win = TheWindowManager->winGetWindowFromId(parentMainMenu,
                                               TheNameKeyGenerator->nameToKey("MainMenu.wnd:WinFactionChinaSmall"));
    if (win)
        win->winHide(TRUE);
    win = TheWindowManager->winGetWindowFromId(parentMainMenu,
                                               TheNameKeyGenerator->nameToKey("MainMenu.wnd:WinFactionChinaMedium"));
    if (win)
        win->winHide(TRUE);
}

// GeneralsX @tweak BenderAI 31/03/2026 Print fixed project watermark in optional main-menu LabelVersion widget.
static void initLabelVersion() {
    NameKeyType versionID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:LabelVersion");
    GameWindow* labelVersion = TheWindowManager->winGetWindowFromId(nullptr, versionID);
    UnicodeString creditText;
    if (TheVersion) {
        creditText = TheVersion->getUnicodeProjectWatermark();
    } else {
        creditText.translate("GeneralsX - Multiplatform C&C Generals");
    }

    if (labelVersion) {
        GadgetStaticTextSetText(labelVersion, creditText);
        return;
    }

    if (!fallbackCreditLabel && TheWindowManager && parentMainMenu) {
        if (TheDisplay) {
            WinInstanceData instData;
            TextData textData;
            instData.init();
            memset(&textData, 0, sizeof(textData));
            textData.centered = 0;

            instData.m_style = GWS_STATIC_TEXT | GWS_MOUSE_TRACK;
            instData.m_textLabelString = "GeneralsXCreditLabel";

            // GeneralsX @feature ClaudeCode 22/11/2026 Relative to the main menu parent, which spans the UI layout rect.
            const Int width = TheDisplay->getUILayoutWidth() - 16;
            const Int height = 28;
            const Int x = 8;
            const Int y = TheDisplay->getHeight() - height - 8;

            // GeneralsX @feature BenderAI 31/03/2026 Fallback credit label when MainMenu.wnd lacks LabelVersion.
            fallbackCreditLabel = TheWindowManager->gogoGadgetStaticText(parentMainMenu,
                                                                         WIN_STATUS_ENABLED,
                                                                         x,
                                                                         y,
                                                                         width,
                                                                         height,
                                                                         &instData,
                                                                         &textData,
                                                                         nullptr,
                                                                         FALSE);

            if (fallbackCreditLabel) {
                // GeneralsX @tweak BenderAI 31/03/2026 Keep fallback watermark subtle and aligned to bottom-left target placement.
                int baseSize = 12;
                float scaleY = TheDisplay ? ((float)TheDisplay->getHeight() / 600.0f) : 1.0f;
                int scaledSize = (scaleY > 1.0f) ? (int)(baseSize * scaleY * 0.70f) : baseSize;
                if (scaledSize < baseSize)
                    scaledSize = baseSize;
                fallbackCreditLabel->winSetFont(TheWindowManager->winFindFont("Arial", scaledSize, FALSE));
                fallbackCreditLabel->winSetEnabledTextColors(GameMakeColor(255, 220, 60, 255),
                                                             GameMakeColor(0, 0, 0, 0));
                GadgetStaticTextSetText(fallbackCreditLabel, creditText);
            }
        }
    }
}

// GeneralsX @feature fnc12 07/12/2026 END online: our Online button takes the place of the dead Generals Online
// one (it points at a server we do not run), which stays in the layout, hidden; its code is unchanged. The
// new button copies the old one's look and place, and takes its place in the menu's transitions (they
// would show the old one again).
static GameWindow* createEndOnlineButton(GameWindow& buttonOnline, NameKeyType endOnlineID) {
    GameWindow* parent = buttonOnline.winGetParent();
    if (parent == nullptr || TheWindowManager == nullptr)
        return nullptr;

    ICoord2D position;
    ICoord2D size;
    buttonOnline.winGetPosition(&position.x, &position.y);
    buttonOnline.winGetSize(&size.x, &size.y);

    WinInstanceData instanceData;
    instanceData.init();
    if (WinInstanceData* onlineInstance = buttonOnline.winGetInstanceData()) {
        instanceData = *onlineInstance;
        instanceData.m_text = nullptr;
        instanceData.m_tooltip = nullptr;
        instanceData.m_videoBuffer = nullptr;
    }
    instanceData.m_id = endOnlineID;
    instanceData.m_decoratedNameString = "MainMenu.wnd:ButtonEndOnline";
    instanceData.m_tooltipString.clear();

    GameWindow* button = TheWindowManager->gogoGadgetPushButton(parent,
                                                                buttonOnline.winGetStatus() & ~WIN_STATUS_HIDDEN,
                                                                position.x,
                                                                position.y,
                                                                size.x,
                                                                size.y,
                                                                &instanceData,
                                                                nullptr,
                                                                FALSE);
    if (button == nullptr)
        return nullptr;
    if (buttonOnline.winGetFont())
        button->winSetFont(buttonOnline.winGetFont());
    GadgetButtonSetText(button, TheGameText->fetch("GUI:EndOnlineLobby"));
    if (TheTransitionHandler)
        TheTransitionHandler->replaceWindowInGroups("MainMenu.wnd:ButtonOnline", "MainMenu.wnd:ButtonEndOnline");
    return button;
}

// GeneralsX @bugfix fnc12 09/12/2026 The END online button must look like EA's buttons next to it (the owner's
// playtest of 09/12/2026). Prints END_ONLINE_BUTTON look=same, or the parts that differ from sibling (NETWORK):
// font, text and outline colours per state, the images and colours of every draw data entry, the image status.
static void checkEndOnlineButtonLook(GameWindow& button, GameWindow& sibling) {
    WinInstanceData& buttonData = *button.winGetInstanceData();
    WinInstanceData& siblingData = *sibling.winGetInstanceData();
    AsciiString differences;
    const auto compare = [&differences](Bool same, const char* part) {
        if (!same)
            differences.concat(part);
    };
    compare(button.winGetFont() == sibling.winGetFont(), " font");
    compare(buttonData.m_headerTemplateName == siblingData.m_headerTemplateName, " headerTemplate");
    compare(BitIsSet(button.winGetStatus(), WIN_STATUS_IMAGE) == BitIsSet(sibling.winGetStatus(), WIN_STATUS_IMAGE),
            " imageStatus");
    const auto sameText = [](const TextDrawData& left, const TextDrawData& right) {
        return left.color == right.color && left.borderColor == right.borderColor;
    };
    compare(sameText(buttonData.m_enabledText, siblingData.m_enabledText), " enabledText");
    compare(sameText(buttonData.m_disabledText, siblingData.m_disabledText), " disabledText");
    compare(sameText(buttonData.m_hiliteText, siblingData.m_hiliteText), " hiliteText");
    const auto sameDrawData = [](const WinDrawData* left, const WinDrawData* right) {
        for (Int index = 0; index < MAX_DRAW_DATA; ++index) {
            if (left[index].image != right[index].image || left[index].color != right[index].color ||
                left[index].borderColor != right[index].borderColor)
                return FALSE;
        }
        return TRUE;
    };
    compare(sameDrawData(buttonData.m_enabledDrawData, siblingData.m_enabledDrawData), " enabledDrawData");
    compare(sameDrawData(buttonData.m_disabledDrawData, siblingData.m_disabledDrawData), " disabledDrawData");
    compare(sameDrawData(buttonData.m_hiliteDrawData, siblingData.m_hiliteDrawData), " hiliteDrawData");
    DEBUG_LOG(("END_ONLINE_BUTTON look=%s%s", differences.isEmpty() ? "same" : "differs:", differences.str()));
    fprintf(stderr, "END_ONLINE_BUTTON look=%s%s\n", differences.isEmpty() ? "same" : "differs:", differences.str());
}

//-------------------------------------------------------------------------------------------------
/** Initialize the main menu */
//-------------------------------------------------------------------------------------------------
void MainMenuInit(WindowLayout* layout, void* userData) {
    TheWritableGlobalData->m_breakTheMovie = FALSE;

    TheShell->showShellMap(TRUE);
    TheMouse->setVisibility(TRUE);
    //winVidManager = NEW WindowVideoManager;
    buttonPushed = FALSE;
    isShuttingDown = FALSE;
    startGame = FALSE;
    dropDown = DROPDOWN_NONE;
    pendingDropDown = DROPDOWN_NONE;
    Int i = 0;
    for (; i < DROPDOWN_COUNT; ++i)
        dropDownWindows[i] = nullptr;

    // get ids for our windows
    mainMenuID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:MainMenuParent");
    skirmishID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonSkirmish");
    // GeneralsX @feature fbraz3 18/09/2026 Enable Steam Custom Mission button
    buttonCustomMissionID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonCustomMission");
    onlineID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonOnline");
    networkID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonNetwork");
    optionsID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonOptions");
    endOnlineID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonEndOnline");
    exitID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonExit");
    motdID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonMOTD");
    worldBuilderID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonWorldBuilder");
    getUpdateID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonGetUpdate");
    //	buttonTRAININGID = TheNameKeyGenerator->nameToKey( "MainMenu.wnd:ButtonTRAINING" );
    buttonChallengeID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonChallenge");
    buttonUSAID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonUSA");
    buttonGLAID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonGLA");
    buttonChinaID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonChina");
    buttonUSARecentSaveID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonUSARecentSave");
    buttonUSALoadGameID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonUSALoadGame");
    buttonGLARecentSaveID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonGLARecentSave");
    buttonGLALoadGameID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonGLALoadGame");
    buttonChinaRecentSaveID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonChinaRecentSave");
    buttonChinaLoadGameID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonChinaLoadGame");
    buttonSinglePlayerID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonSinglePlayer");
    buttonMultiPlayerID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonMultiplayer");
    buttonMultiBackID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonMultiBack");
    buttonSingleBackID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonSingleBack");
    buttonLoadReplayBackID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonLoadReplayBack");
    buttonReplayID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonReplay");
    buttonLoadReplayID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonLoadReplay");
    buttonLoadID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonLoadGame");
    buttonCreditsID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonCredits");

    buttonEasyID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonEasy");
    buttonMediumID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonMedium");
    buttonHardID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonHard");
    buttonDiffBackID = TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonDiffBack");

    // get pointers to the window buttons
    parentMainMenu = TheWindowManager->winGetWindowFromId(nullptr, mainMenuID);
    //buttonCampaign = TheWindowManager->winGetWindowFromId( parentMainMenu, campaignID );
    buttonSinglePlayer = TheWindowManager->winGetWindowFromId(parentMainMenu, buttonSinglePlayerID);
    buttonMultiPlayer = TheWindowManager->winGetWindowFromId(parentMainMenu, buttonMultiPlayerID);
    buttonSkirmish = TheWindowManager->winGetWindowFromId(parentMainMenu, skirmishID);
    // GeneralsX @feature fbraz3 18/09/2026 Enable Steam Custom Mission button
    buttonCustomMission = TheWindowManager->winGetWindowFromId(parentMainMenu, buttonCustomMissionID);
    buttonOnline = TheWindowManager->winGetWindowFromId(parentMainMenu, onlineID);
#if !defined(SAGE_USE_GAMESPY) && !defined(SAGE_USE_NGMP)
    if (buttonOnline)
        buttonOnline->winEnable(FALSE);
#endif
    buttonNetwork = TheWindowManager->winGetWindowFromId(parentMainMenu, networkID);
    // GeneralsX @feature fnc12 07/12/2026 END online (createEndOnlineButton). Back in the main menu, the relay is closed.
    if (buttonOnline) {
        buttonEndOnline = TheWindowManager->winGetWindowFromId(parentMainMenu, endOnlineID);
        if (!buttonEndOnline)
            buttonEndOnline = createEndOnlineButton(*buttonOnline, endOnlineID);
        buttonOnline->winHide(TRUE);
        if (buttonEndOnline && buttonNetwork)
            checkEndOnlineButtonLook(*buttonEndOnline, *buttonNetwork);
    }
    if (TheOnlineRelay.isActive())
        TheOnlineRelay.disconnect();
    buttonOptions = TheWindowManager->winGetWindowFromId(parentMainMenu, optionsID);
    buttonExit = TheWindowManager->winGetWindowFromId(parentMainMenu, exitID);
#if defined(__EMSCRIPTEN__)
    if (buttonExit)
        buttonExit->winHide(TRUE);
#endif
    buttonMOTD = TheWindowManager->winGetWindowFromId(parentMainMenu, motdID);
    buttonWorldBuilder = TheWindowManager->winGetWindowFromId(parentMainMenu, worldBuilderID);
    buttonReplay = TheWindowManager->winGetWindowFromId(parentMainMenu, buttonReplayID);
    buttonLoadReplay = TheWindowManager->winGetWindowFromId(parentMainMenu, buttonLoadReplayID);
    buttonLoad = TheWindowManager->winGetWindowFromId(parentMainMenu, buttonLoadID);
    buttonCredits = TheWindowManager->winGetWindowFromId(parentMainMenu, buttonCreditsID);
    // GeneralsX @feature fnc12 10/12/2026 No GENERALSX button here any more: GeneralsX's settings open from OPTIONS
    // (OptionsMenu.cpp, the owner's decision of 10/12/2026), and the menu keeps EA's own buttons and size.

    buttonEasy = TheWindowManager->winGetWindowFromId(parentMainMenu, buttonEasyID);
    buttonMedium = TheWindowManager->winGetWindowFromId(parentMainMenu, buttonMediumID);
    buttonHard = TheWindowManager->winGetWindowFromId(parentMainMenu, buttonHardID);
    buttonDiffBack = TheWindowManager->winGetWindowFromId(parentMainMenu, buttonDiffBackID);

    getUpdate = TheWindowManager->winGetWindowFromId(parentMainMenu, getUpdateID);
    //	buttonTRAINING = TheWindowManager->winGetWindowFromId( parentMainMenu, buttonTRAININGID );
    buttonChallenge = TheWindowManager->winGetWindowFromId(parentMainMenu, buttonChallengeID);
    buttonUSA = TheWindowManager->winGetWindowFromId(parentMainMenu, buttonUSAID);
    buttonGLA = TheWindowManager->winGetWindowFromId(parentMainMenu, buttonGLAID);
    buttonChina = TheWindowManager->winGetWindowFromId(parentMainMenu, buttonChinaID);
    buttonUSARecentSave = TheWindowManager->winGetWindowFromId(parentMainMenu, buttonUSARecentSaveID);
    buttonUSALoadGame = TheWindowManager->winGetWindowFromId(parentMainMenu, buttonUSALoadGameID);
    buttonGLARecentSave = TheWindowManager->winGetWindowFromId(parentMainMenu, buttonGLARecentSaveID);
    buttonGLALoadGame = TheWindowManager->winGetWindowFromId(parentMainMenu, buttonGLALoadGameID);
    buttonChinaRecentSave = TheWindowManager->winGetWindowFromId(parentMainMenu, buttonChinaRecentSaveID);
    buttonChinaLoadGame = TheWindowManager->winGetWindowFromId(parentMainMenu, buttonChinaLoadGameID);

    dropDownWindows[DROPDOWN_SINGLE] =
        TheWindowManager->winGetWindowFromId(parentMainMenu, TheNameKeyGenerator->nameToKey("MainMenu.wnd:MapBorder"));
    dropDownWindows[DROPDOWN_MULTIPLAYER] =
        TheWindowManager->winGetWindowFromId(parentMainMenu, TheNameKeyGenerator->nameToKey("MainMenu.wnd:MapBorder1"));
    dropDownWindows[DROPDOWN_MAIN] =
        TheWindowManager->winGetWindowFromId(parentMainMenu, TheNameKeyGenerator->nameToKey("MainMenu.wnd:MapBorder2"));
    dropDownWindows[DROPDOWN_LOADREPLAY] =
        TheWindowManager->winGetWindowFromId(parentMainMenu, TheNameKeyGenerator->nameToKey("MainMenu.wnd:MapBorder3"));
    dropDownWindows[DROPDOWN_DIFFICULTY] =
        TheWindowManager->winGetWindowFromId(parentMainMenu, TheNameKeyGenerator->nameToKey("MainMenu.wnd:MapBorder4"));
    for (i = 1; i < DROPDOWN_COUNT; ++i)
        dropDownWindows[i]->winHide(TRUE);

    initialHide();

    showSelectiveButtons(SHOW_NONE);
    // Set up the version number
#if defined(RTS_DEBUG) || defined RTS_PROFILE_LEGACY
    WinInstanceData instData;
#ifdef TEST_COMPRESSION
    instData.init();
    BitSet(instData.m_style, GWS_PUSH_BUTTON | GWS_MOUSE_TRACK);
    instData.m_textLabelString = "Debug: Compress/Decompress Maps";
    instData.setTooltipText(L"Only Used in Debug and Internal!");
    buttonCompressTest = TheWindowManager->gogoGadgetPushButton(parentMainMenu,
                                                                WIN_STATUS_ENABLED | WIN_STATUS_IMAGE,
                                                                25,
                                                                175,
                                                                400,
                                                                400,
                                                                &instData,
                                                                nullptr,
                                                                TRUE);
#endif  // TEST_COMPRESSION

    instData.init();
    BitSet(instData.m_style, GWS_PUSH_BUTTON | GWS_MOUSE_TRACK);
    instData.m_textLabelString = "Debug: Load Map";

    instData.setTooltipText(L"Only Used in Debug and Internal!");
    buttonCampaign =
        TheWindowManager
            ->gogoGadgetPushButton(parentMainMenu, WIN_STATUS_ENABLED, 25, 54, 180, 26, &instData, nullptr, TRUE);
#endif

    initLabelVersion();

    //TheShell->registerWithAnimateManager(buttonCampaign, WIN_ANIMATION_SLIDE_LEFT, TRUE, 800);
    //TheShell->registerWithAnimateManager(buttonSkirmish, WIN_ANIMATION_SLIDE_LEFT, TRUE, 600);
    //	TheShell->registerWithAnimateManager(buttonSinglePlayer, WIN_ANIMATION_SLIDE_LEFT, TRUE, 400);
    //	TheShell->registerWithAnimateManager(buttonMultiPlayer, WIN_ANIMATION_SLIDE_LEFT, TRUE, 200);
    //	TheShell->registerWithAnimateManager(buttonOptions, WIN_ANIMATION_SLIDE_LEFT, TRUE, 1);
    //	TheShell->registerWithAnimateManager(buttonExit, WIN_ANIMATION_SLIDE_RIGHT, TRUE, 1);
    //
    layout->hide(FALSE);

    /*
	if (!checkedForUpdate)
	{
		DWORD state = 0;
		Bool isConnected = InternetGetConnectedState(&state, 0);
		if (isConnected && !(state & INTERNET_CONNECTION_MODEM_BUSY))
		{
			// wohoo - we're connected!  fire off a check for updates
			checkedForUpdate = TRUE;
			DEBUG_LOG(("Looking for a patch for productID=%d, versionStr=%s, distribution=%d",
				gameProductID, gameVersionUniqueIDStr, gameDistributionID));
			ptCheckForPatch( gameProductID, gameVersionUniqueIDStr, gameDistributionID, patchAvailableCallback, PTFalse, nullptr );
			//ptCheckForPatch( productID, versionUniqueIDStr, distributionID, mapPackAvailableCallback, PTFalse, nullptr );
		}
	}
	if (getUpdate != nullptr)
	{
		getUpdate->winHide( TRUE );
		//getUpdate->winEnable( FALSE );
	}
	/**/

    // GeneralsX @feature BenderAI 21/04/2026 Start background GitHub release check for tagged builds
#ifdef SAGE_UPDATE_CHECK
    UpdateChecker::start();
#endif

#if defined(SAGE_USE_GAMESPY)
    if (TheGameSpyPeerMessageQueue && !TheGameSpyPeerMessageQueue->isConnected()) {
        DEBUG_LOG(("Tearing down GameSpy from MainMenuInit()"));
#ifndef SAGE_USE_NGMP
        TearDownGameSpy();
#endif
    }
#endif
    if (TheMapCache)
        TheMapCache->updateCache();

    /*
	if (MOTDBuffer && buttonMOTD)
	{
		buttonMOTD->winHide(FALSE);
	}
	*/

    TheShell->loadScheme("MainMenu");
    raiseMessageBoxes = TRUE;

    //	if(!localAnimateWindowManager)
    //		localAnimateWindowManager = NEW AnimateWindowManager;

    //pendingDropDown =DROPDOWN_MAIN;

    GameWindow* rule =
        TheWindowManager->winGetWindowFromId(parentMainMenu,
                                             TheNameKeyGenerator->nameToKey("MainMenu.wnd:MainMenuRuler"));
    if (rule)
        rule->winHide(TRUE);
    campaignSelected = FALSE;
    //	dropDownWindows[DROPDOWN_MAIN]->winHide(FALSE);
    // GeneralsX @feature fnc12 10/12/2026 A map link started the game (Common/MapLinkStartFlow.h): the menu stays hidden
    // under the link's box and Skirmish screen, as if the player had moved the mouse already, so Back from Skirmish shows
    // it the usual way.
    if (TheMapLinkInbox.startFlow().hidesMainMenu()) {
        FirstTimeRunningTheGame = FALSE;
        notShown = FALSE;
        TheTransitionHandler->reverse("FadeWholeScreen");
    } else if (FirstTimeRunningTheGame) {
        TheMouse->setVisibility(FALSE);

        TheTransitionHandler->reverse("FadeWholeScreen");
        FirstTimeRunningTheGame = FALSE;
    } else {
        showFade = TRUE;
        justEntered = TRUE;
        initialGadgetDelay = 2;
        if (rule)
            rule->winHide(FALSE);
    }
    // GeneralsX @feature fnc12 21/11/2026 Consume the request once, whatever path the menu takes
    openSinglePlayerMenuOnEnter = returnToSinglePlayerMenu;
    returnToSinglePlayerMenu = FALSE;
    TheMapLinkInbox.startFlow().mainMenuShown();

    layout->bringForward();
    // set keyboard focus to main parent
    TheWindowManager->winSetFocus(parentMainMenu);
}

//-------------------------------------------------------------------------------------------------
/** Main menu shutdown method */
//-------------------------------------------------------------------------------------------------
void MainMenuShutdown(WindowLayout* layout, void* userData) {
    if (!startGame)
        isShuttingDown = TRUE;
    if (fallbackCreditLabel) {
        TheWindowManager->winDestroy(fallbackCreditLabel);
        fallbackCreditLabel = nullptr;
    }

#ifdef SAGE_UPDATE_CHECK
    // GeneralsX @bugfix BenderAI 21/04/2026 Destroy the update notification button on
    // shutdown so the pointer cannot dangle if the main menu is reopened in the same session.
    if (updateNotifyButton) {
        TheWindowManager->winDestroy(updateNotifyButton);
        updateNotifyButton = nullptr;
    }
#if defined(SAGE_USE_NGMP)
    if (s_waitingUpdateCheckBeforeOnline) {
        s_waitingUpdateCheckBeforeOnline = FALSE;
        ClearGSMessageBoxes();
    }
#endif
#endif

#if defined(SAGE_USE_GAMESPY)
    CancelPatchCheckCallback();
#endif

    // if we are shutting down for an immediate pop, skip the animations
    Bool popImmediate = *(Bool*)userData;

    //	if(winVidManager)
    //		delete winVidManager;
    //	winVidManager = nullptr;

    if (popImmediate) {
        //		if(localAnimateWindowManager)
        //		{
        //			delete localAnimateWindowManager;
        //			localAnimateWindowManager = nullptr;
        //		}
        shutdownComplete(layout);
        return;
    }

    if (!startGame)
        TheShell->reverseAnimatewindow();
    //TheShell->reverseAnimatewindow();
    //	if(localAnimateWindowManager && dropDown != DROPDOWN_NONE)
    //		localAnimateWindowManager->reverseAnimateWindow();
}

#if !defined(SAGE_USE_GAMESPY) && !defined(SAGE_USE_NGMP)
Bool DontShowMainMenu = FALSE;
#else
extern Bool DontShowMainMenu;
#endif

////////////////////////////////////////////////////////////////////////////
//Allows the user to confirm the change, goes back to the previous mode
//if the time to change expires.
////////////////////////////////////////////////////////////////////////////

//-------------------------------------------------------------------------------------------------
// Accept Resolution callback method
//-------------------------------------------------------------------------------------------------
void AcceptResolution() {
    //Keep new settings and bail with setting the display changed flag
    //set to off
    resolutionConfirmation.stop();
    resAcceptMenu = nullptr;
    oldDispSettings = newDispSettings;
    dispChanged = FALSE;
}

//-------------------------------------------------------------------------------------------------
// Decline Resolution callback method
//-------------------------------------------------------------------------------------------------
void DeclineResolution() {
    //Revert back to old resolution and reset all necessary
    //parts of the shell
    resolutionConfirmation.stop();
    resAcceptMenu = nullptr;

    if (TheDisplay->setDisplayMode(oldDispSettings.xRes,
                                   oldDispSettings.yRes,
                                   oldDispSettings.bitDepth,
                                   oldDispSettings.windowed)) {
        dispChanged = FALSE;
        newDispSettings = oldDispSettings;

        TheWritableGlobalData->m_xResolution = newDispSettings.xRes;
        TheWritableGlobalData->m_yResolution = newDispSettings.yRes;

        TheHeaderTemplateManager->onResolutionChanged();
        TheMouse->onResolutionChanged();

        AsciiString prefString;
        prefString.format("%d %d", newDispSettings.xRes, newDispSettings.yRes);

        OptionPreferences optionPref;
        optionPref["Resolution"] = prefString;
        optionPref.write();

        TheShell->recreateWindowLayouts();

        TheInGameUI->recreateControlBar();
    }
}

// GeneralsX @bugfix fnc12 11/12/2026 The dialog's words: the new resolution and the seconds left before the old one
// comes back.
static UnicodeString resolutionDialogText(Int secondsLeft) {
    UnicodeString text = TheGameText->fetch("GUI:Resolution");
    UnicodeString line;
    line.format(L": %dx%d\n", newDispSettings.xRes, newDispSettings.yRes);
    text.concat(line);
    line.format(L"Back to %dx%d in %d seconds", oldDispSettings.xRes, oldDispSettings.yRes, secondsLeft);
    text.concat(line);
    return text;
}

// GeneralsX @bugfix fnc12 11/12/2026 The countdown, once per shell update after the layouts' updates
// (Shell::setAfterLayoutsUpdate: the revert rebuilds the layouts). No answer in time is Cancel: the old resolution.
static void ResolutionDialogUpdate() {
    if (!resolutionConfirmation.running())
        return;
    const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
    if (resolutionConfirmation.expired(now)) {
        GameWindow* resolutionDialog = resAcceptMenu;
        fprintf(stderr,
                "[END] Display: no answer in time, back to %dx%d\n",
                oldDispSettings.xRes,
                oldDispSettings.yRes);
        DeclineResolution();
        if (resolutionDialog != nullptr)
            TheWindowManager->winDestroy(resolutionDialog);
        return;
    }
    const Int secondsLeft = resolutionConfirmation.secondsLeft(now);
    if (secondsLeft == resolutionDialogSecondsShown || resAcceptMenu == nullptr)
        return;
    resolutionDialogSecondsShown = secondsLeft;
    static const NameKeyType messageId = TheNameKeyGenerator->nameToKey("MessageBox.wnd:StaticTextMessage");
    GameWindow* message = TheWindowManager->winGetWindowFromId(resAcceptMenu, messageId);
    if (message != nullptr)
        GadgetStaticTextSetText(message, resolutionDialogText(secondsLeft));
}

//-------------------------------------------------------------------------------------------------
// Accept/Decline Resolution dialog method
//-------------------------------------------------------------------------------------------------
void DoResolutionDialog() {
    //Bring up a dialog to accept the resolution chosen in the options menu
    const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
    resolutionConfirmation.start(now);
    resolutionDialogSecondsShown = resolutionConfirmation.secondsLeft(now);
    TheShell->setAfterLayoutsUpdate(ResolutionDialogUpdate);

    resAcceptMenu = TheWindowManager->gogoMessageBox(CORNER,
                                                     CORNER,
                                                     -1,
                                                     -1,
                                                     MSG_BOX_OK | MSG_BOX_CANCEL,
                                                     TheGameText->fetch("GUI:Resolution"),
                                                     resolutionDialogText(resolutionDialogSecondsShown),
                                                     nullptr,
                                                     nullptr,
                                                     AcceptResolution,
                                                     DeclineResolution);
}

//-------------------------------------------------------------------------------------------------
/** Main menu update method */
//-------------------------------------------------------------------------------------------------
void DownloadMenuUpdate(WindowLayout* layout, void* userData);
void MainMenuUpdate(WindowLayout* layout, void* userData) {
    if (TheGameLogic->isInGame() && !TheGameLogic->isInShellGame()) {
        return;
    }
    if (DontShowMainMenu && justEntered)
        justEntered = FALSE;

    // GeneralsX @feature fnc12 07/12/2026 END online: once the relay welcomes us, the LAN lobby opens over it.
    if (onlineConnectDialog.isOpen() && onlineConnectDialog.update() == OnlineConnectOutcome::connected) {
        dontAllowTransitions = TRUE;
        buttonPushed = TRUE;
        dropDownWindows[DROPDOWN_MULTIPLAYER]->winHide(FALSE);
        TheTransitionHandler->reverse("MainMenuMultiPlayerMenuTransitionToNext");
        TheShell->push("Menus/LanLobbyMenu.wnd");
        TheScriptEngine->signalUIInteract(TheShellHookNames[SHELL_SCRIPT_HOOK_MAIN_MENU_NETWORK_SELECTED]);
    }

#if defined(SAGE_USE_NGMP)
    if (NGMP_OnlineServicesManager::getInstance().isLoggedIn()) {
        if (buttonPushed) {
            buttonPushed = FALSE;
            dontAllowTransitions = FALSE;
            std::string username = NGMP_OnlineServicesManager::getInstance().getUsername();
            int64_t userId = NGMP_OnlineServicesManager::getInstance().getUserId();
            if (TheGameSpyInfo) {
                TheGameSpyInfo->setLocalName(AsciiString(username.c_str()));
                TheGameSpyInfo->setLocalProfileID(static_cast<Int>(userId));
            }
            TheShell->push("Menus/WOLWelcomeMenu.wnd");
        }
    } else if (!NGMP_OnlineServicesManager::getInstance().isWaitingBrowserLogin()) {
        // GeneralsX @bugfix fbraz3 12/09/2026 Restore main menu UI if browser login was cancelled or failed
        if (buttonPushed && dropDown == DROPDOWN_NONE) {
            // GeneralsX @refactor fnc12 08/12/2026 Style: no one-letter names (AGENTS.md).
            for (Int dropDownIndex = 0; dropDownIndex < DROPDOWN_COUNT; ++dropDownIndex) {
                if (dropDownWindows[dropDownIndex]) {
                    dropDownWindows[dropDownIndex]->winHide(dropDownIndex != DROPDOWN_MAIN);
                }
            }
            TheTransitionHandler->remove("MainMenuMultiPlayerMenuTransitionToNext");
            HandleCanceledDownload(TRUE);
            dontAllowTransitions = FALSE;
            if (parentMainMenu) {
                TheWindowManager->winSetFocus(parentMainMenu);
            }
        }
    }
#endif

    // GeneralsX @feature BenderAI 21/04/2026 Poll background update check; create dynamic button when update found
#ifdef SAGE_UPDATE_CHECK
    if (updateNotifyButton == nullptr) {
        const char* latestTag = nullptr;
        if (UpdateChecker::poll(&latestTag) && latestTag != nullptr && TheDisplay && parentMainMenu) {
            s_updateLatestTag = latestTag;

            const Int btnW = 260;
            const Int btnH = 26;
            const Int margin = 8;
            // GeneralsX @feature ClaudeCode 22/11/2026 Relative to the main menu parent, which spans the UI layout rect.
            const Int x = TheDisplay->getUILayoutWidth() - btnW - margin;
            const Int y = TheDisplay->getHeight() - btnH - margin;

            WinInstanceData instData;
            instData.init();
            BitSet(instData.m_style, GWS_PUSH_BUTTON | GWS_MOUSE_TRACK);

            UnicodeString btnText;
            btnText.format(L"Update available: %hs - click to download", latestTag);
            instData.setTooltipText(btnText);

            AsciiString labelKey = "GeneralsXUpdateNotify";
            instData.m_textLabelString = labelKey;

            updateNotifyButton = TheWindowManager->gogoGadgetPushButton(parentMainMenu,
                                                                        WIN_STATUS_ENABLED,
                                                                        x,
                                                                        y,
                                                                        btnW,
                                                                        btnH,
                                                                        &instData,
                                                                        nullptr,
                                                                        TRUE);

            if (updateNotifyButton) {
                int baseSize = 10;
                float scaleY = TheDisplay ? ((float)TheDisplay->getHeight() / 600.0f) : 1.0f;
                int scaledSize = (scaleY > 1.0f) ? (int)(baseSize * scaleY * 0.70f) : baseSize;
                if (scaledSize < baseSize)
                    scaledSize = baseSize;
                GameFont* font = TheWindowManager->winFindFont("Arial", scaledSize, FALSE);
                if (font)
                    updateNotifyButton->winSetFont(font);

                UnicodeString displayText;
                displayText.format(L"Update available: %hs", latestTag);
                GadgetButtonSetText(updateNotifyButton, displayText);
            }
        }
    }

#if defined(SAGE_USE_NGMP)
    // GeneralsX @feature fbraz3 07/10/2026 Poll pending update check before transitioning to Online
    if (s_waitingUpdateCheckBeforeOnline) {
        if (UpdateChecker::isDone()) {
            s_waitingUpdateCheckBeforeOnline = FALSE;
            ClearGSMessageBoxes();

            if (UpdateChecker::hasUpdate()) {
                UnicodeString msg(L"A newer version of GeneralsX is available. You must update before playing online.");
                const char* tag = UpdateChecker::getLatestTag();
                if (tag && tag[0] != '\0') {
                    // GeneralsX @refactor fnc12 10/12/2026 Style: std::array instead of a C array (AGENTS.md).
                    std::array<char, 256> buffer;
                    snprintf(buffer.data(),
                             buffer.size(),
                             "A newer version of GeneralsX (%s) is available. You must update before playing online.",
                             tag);
                    msg = NGMP::UTF8ToUnicode(buffer.data());
                }
                GSMessageBoxOk(UnicodeString(L"Update Required"), msg, []() {
                    const char* url = UpdateChecker::getReleasesUrl();
                    if (url) {
                        NGMP::OpenURL(url);
                    }
                });
            } else {
                dontAllowTransitions = TRUE;
                buttonPushed = TRUE;
                dropDownWindows[DROPDOWN_MULTIPLAYER]->winHide(FALSE);
                TheTransitionHandler->reverse("MainMenuMultiPlayerMenuTransitionToNext");
                NGMP_OnlineServicesManager::getInstance().init();
                if (!NGMP_OnlineServicesManager::getInstance().isLoggedIn()) {
                    NGMP_OnlineServicesManager::getInstance().beginLogin();
                }
                dropDown = DROPDOWN_NONE;
            }
        }
    }
#endif
#endif

    if (TheDownloadManager && !TheDownloadManager->isDone()) {
        TheDownloadManager->update();
        DownloadMenuUpdate(layout, userData);
    }

    if (justEntered) {
        if (initialGadgetDelay == 1) {
            // GeneralsX @feature fnc12 21/11/2026 Back from Custom Mission: show the Single Player menu
            // the same way the Single Player button does, plus the logo the top menu would fade in.
            if (openSinglePlayerMenuOnEnter && dropDownWindows[DROPDOWN_SINGLE]) {
                GameWindow* logo =
                    TheWindowManager->winGetWindowFromId(parentMainMenu,
                                                         TheNameKeyGenerator->nameToKey("MainMenu.wnd:Logo"));
                if (logo)
                    logo->winHide(FALSE);
                dropDownWindows[DROPDOWN_SINGLE]->winHide(FALSE);
                TheTransitionHandler->setGroup("MainMenuSinglePlayerMenu");
                dontAllowTransitions = TRUE;
            } else
                TheTransitionHandler->setGroup("MainMenuDefaultMenuLogoFade");
            openSinglePlayerMenuOnEnter = FALSE;
            TheWindowManager->winSetFocus(parentMainMenu);
            initialGadgetDelay = 2;
            justEntered = FALSE;
        } else
            initialGadgetDelay--;
    }

    if (dontAllowTransitions && TheTransitionHandler->isFinished())
        dontAllowTransitions = FALSE;

    // GeneralsX @feature fnc12 09/12/2026 Map links from the web: a waiting link opens once the menu stands still (no
    // transition, no other dialog); its map, current, opens on the Skirmish screen. ?mode=online opens Skirmish too
    // for now (the online lobby's map comes later).
    // GeneralsX @feature fnc12 10/12/2026 A link that started the game opens at once, the menu hidden: no transition of
    // it to wait for (Common/MapLinkStartFlow.h).
    MapLinkStartFlow& mapLinkStartFlow = TheMapLinkInbox.startFlow();
    const Bool coldMapLink = mapLinkStartFlow.hidesMainMenu();
    const Bool menuStandsStill = !justEntered && !dontAllowTransitions && !campaignSelected && !buttonPushed &&
                                 TheTransitionHandler->isFinished();
    if (!mapLinkDialog.isOpen() && !onlineConnectDialog.isOpen() && (coldMapLink || menuStandsStill)) {
        const std::optional<end_links::MapLink> mapLink = TheMapLinkInbox.take();
        if (mapLink.has_value())
            mapLinkDialog.open(*mapLink);
    }
    if (mapLinkDialog.isOpen()) {
        const AsciiString mapKey = mapLinkDialog.update();
        const MapMetaData* mapMetaData = mapKey.isEmpty() ? nullptr : TheMapCache->findMap(mapKey);
        if (mapMetaData != nullptr && !dontAllowTransitions) {
            SkirmishPreferences skirmishPreferences;
            skirmishPreferences["Map"] = mapKey;
            skirmishPreferences["UseSystemMapDir"] = mapMetaData->m_isOfficial ? "yes" : "no";
            // UserPreferences::write: SkirmishPreferences::write takes the map from a skirmish game that is not set up yet.
            skirmishPreferences.UserPreferences::write();
            dontAllowTransitions = TRUE;
            TheShell->push("Menus/SkirmishGameOptionsMenu.wnd");
            if (coldMapLink) {
                // The menu never showed: nothing to fade out. Back from Skirmish brings it the usual way.
                TheMouse->setVisibility(TRUE);
                mapLinkStartFlow.linkFinished();
            } else {
                dropDownWindows[DROPDOWN_MAIN]->winHide(FALSE);
                TheTransitionHandler->reverse("MainMenuDefaultMenu");
            }
        } else if (mapMetaData == nullptr && coldMapLink && !mapLinkDialog.isOpen()) {
            // The link's map could not be had (cancelled, failed, not in the map list): the menu shows.
            mapLinkStartFlow.linkFinished();
            TheMouse->setVisibility(TRUE);
            dropDownWindows[DROPDOWN_MAIN]->winHide(FALSE);
            TheTransitionHandler->setGroup("MainMenuDefaultMenuLogoFade");
        }
    }

    if (showLogo && dontAllowTransitions == FALSE) {
        //		if(showFrames == SHOW_FRAMES_LIMIT)
        //		{
        //			TheTransitionHandler->remove("MainMenuSinglePlayerMenu");
        switch (showSide) {
            case SHOW_TRAINING:
                TheTransitionHandler->setGroup("MainMenuFactionTraining");
                break;
            case SHOW_CHINA:
                TheTransitionHandler->setGroup("MainMenuFactionChina");
                break;
            case SHOW_GLA:
                TheTransitionHandler->setGroup("MainMenuFactionGLA");
                break;
            case SHOW_USA:
                TheTransitionHandler->setGroup("MainMenuFactionUS");
                break;
            case SHOW_SKIRMISH:
                TheTransitionHandler->setGroup("MainMenuFactionSkirmish");
                break;
        }
        showLogo = FALSE;
        //			showFrames = 0;
        //			logoIsShown = TRUE;
        //		}
        //		else
        //			showFrames++;
    }

    //	if(showFade)
    //	{
    //		showFade = FALSE;
    //		TheTransitionHandler->reverse("FadeWholeScreen");
    //	}
    ////
    //	if (notShown)
    //	{
    //		if(initialGadgetDelay == 1)
    //		{
    //			dropDownWindows[DROPDOWN_MAIN]->winHide(FALSE);
    //			TheTransitionHandler->setGroup("MainMenuFade", TRUE);
    //			TheTransitionHandler->setGroup("MainMenuDefaultMenu");
    //			TheMouse->setVisibility(TRUE);
    //			initialGadgetDelay = 2;
    //			notShown = FALSE;
    //		}
    //		else
    //			initialGadgetDelay--;
    //	}

#if defined(SAGE_USE_GAMESPY) || defined(SAGE_USE_NGMP)
    if (raiseMessageBoxes) {
        RaiseGSMessageBox();
        raiseMessageBoxes = FALSE;
    }
#endif

#if defined(SAGE_USE_GAMESPY)
    HTTPThinkWrapper();
    GameSpyUpdateOverlays();
#elif defined(SAGE_USE_NGMP)
    GameSpyUpdateOverlays();
#endif
    //	if(localAnimateWindowManager)
    //		localAnimateWindowManager->update();
    //	if(localAnimateWindowManager && pendingDropDown != DROPDOWN_NONE && localAnimateWindowManager->isFinished())
    //	{
    //		localAnimateWindowManager->reset();
    //		if(dropDown != DROPDOWN_NONE)
    //			dropDownWindows[dropDown]->winHide(TRUE);
    //		dropDown = pendingDropDown;
    //		dropDownWindows[dropDown]->winHide(FALSE);
    //		localAnimateWindowManager->registerGameWindow(dropDownWindows[dropDown],WIN_ANIMATION_SLIDE_TOP_FAST,TRUE,1,1);
    //		//buttonPushed = FALSE;
    //		pendingDropDown = DROPDOWN_NONE;
    //	}
    //	else if(localAnimateWindowManager && dropDown == DROPDOWN_NONE && pendingDropDown == DROPDOWN_NONE && localAnimateWindowManager->isReversed() && localAnimateWindowManager->isFinished())
    //	{
    //		localAnimateWindowManager->reset();
    //		for(Int i = 1; i < DROPDOWN_COUNT; ++i)
    //			dropDownWindows[i]->winHide(TRUE);
    //	}

    if (startGame && TheShell->isAnimFinished() && TheTransitionHandler->isFinished()) {
        doGameStart();
    }

    // We'll only be successful if we've requested to
    if (isShuttingDown && TheShell->isAnimFinished() && TheTransitionHandler->isFinished()) {
        shutdownComplete(layout);
    }

    // We'll only be successful if we've requested to
    //	if(TheShell->isAnimReversed() && TheShell->isAnimFinished())
    //		shutdownComplete( layout );

    //	if(winVidManager)
    //		winVidManager->update();
}

//-------------------------------------------------------------------------------------------------
/** Main menu input callback */
//-------------------------------------------------------------------------------------------------
WindowMsgHandledType MainMenuInput(GameWindow* window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2) {
    if (!notShown)
        return MSG_IGNORED;

    switch (msg) {
        // --------------------------------------------------------------------------------------------
        case GWM_MOUSE_POS: {
            // TheSuperHackers @tweak 26/02/2026 Show mouse and menu immediately when shellmap is disabled.
            Bool doShow = !TheGlobalData->m_shellMapOn;

            if (!doShow) {
                ICoord2D mouse;
                mouse.x = mData1 & 0xFFFF;
                mouse.y = mData1 >> 16;

                static Int mousePosX = mouse.x;
                static Int mousePosY = mouse.y;

                doShow = abs(mouse.x - mousePosX) > 20 || abs(mouse.y - mousePosY) > 20;
            }

            if (doShow) {
                initialGadgetDelay = 1;
                dropDownWindows[DROPDOWN_MAIN]->winHide(FALSE);
                TheTransitionHandler->setGroup("MainMenuFade", TRUE);
                TheTransitionHandler->setGroup("MainMenuDefaultMenu");
                TheMouse->setVisibility(TRUE);
                notShown = FALSE;
                return MSG_HANDLED;
            }

            break;
        }

        // --------------------------------------------------------------------------------------------
        case GWM_CHAR: {
            initialGadgetDelay = 1;
            dropDownWindows[DROPDOWN_MAIN]->winHide(FALSE);
            TheTransitionHandler->setGroup("MainMenuFade", TRUE);
            TheTransitionHandler->setGroup("MainMenuDefaultMenu");
            TheMouse->setVisibility(TRUE);
            notShown = FALSE;
            return MSG_HANDLED;
        }
    }

    return MSG_IGNORED;
}

void PrintOffsetsFromControlBarParent();
//-------------------------------------------------------------------------------------------------
/** Main menu window system callback */
//-------------------------------------------------------------------------------------------------
WindowMsgHandledType MainMenuSystem(GameWindow* window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2) {
    static Bool triedToInitWOLAPI = FALSE;
    static Bool canInitWOLAPI = FALSE;

    switch (msg) {

        //---------------------------------------------------------------------------------------------
        case GWM_CREATE: {
#if defined(SAGE_USE_GAMESPY)
            ghttpStartup();
#endif
            break;
        }

        //---------------------------------------------------------------------------------------------
        case GWM_DESTROY: {
#if defined(SAGE_USE_GAMESPY)
            ghttpCleanup();
            DEBUG_LOG(("Tearing down GameSpy from MainMenuSystem(GWM_DESTROY)"));
#ifndef SAGE_USE_NGMP
            TearDownGameSpy();
#endif
            StopAsyncDNSCheck();  // kill off the async DNS check thread in case it is still running
#endif
            break;
        }

        // --------------------------------------------------------------------------------------------
        case GWM_INPUT_FOCUS: {

            // if we're givin the opportunity to take the keyboard focus we must say we want it
            if (mData1 == TRUE)
                *(Bool*)mData2 = TRUE;

            break;
        }
        //---------------------------------------------------------------------------------------------
        case GBM_MOUSE_ENTERING: {
            GameWindow* control = (GameWindow*)mData1;
            Int controlID = control->winGetWindowId();
            if (controlID == onlineID) {
                TheScriptEngine->signalUIInteract(TheShellHookNames[SHELL_SCRIPT_HOOK_MAIN_MENU_ONLINE_HIGHLIGHTED]);
            } else if (controlID == networkID) {
                TheScriptEngine->signalUIInteract(TheShellHookNames[SHELL_SCRIPT_HOOK_MAIN_MENU_NETWORK_HIGHLIGHTED]);
            } else if (controlID == optionsID) {
                TheScriptEngine->signalUIInteract(TheShellHookNames[SHELL_SCRIPT_HOOK_MAIN_MENU_OPTIONS_HIGHLIGHTED]);
            } else if (controlID == exitID) {
                TheScriptEngine->signalUIInteract(TheShellHookNames[SHELL_SCRIPT_HOOK_MAIN_MENU_EXIT_HIGHLIGHTED]);
            } else if (controlID == buttonChallengeID) {
                if (dontAllowTransitions && !campaignSelected) {
                    showLogo = TRUE;
                    showSide = SHOW_TRAINING;
                }

                if (campaignSelected || dontAllowTransitions)
                    break;

                TheTransitionHandler->setGroup("MainMenuFactionTraining");
            }
            /*			else if(controlID == buttonTRAININGID)
			{
				if(dontAllowTransitions && !campaignSelected)
				{
					showLogo = TRUE;
					showSide = SHOW_TRAINING;
				}

				if(campaignSelected || dontAllowTransitions)
					break;
				//TheTransitionHandler->remove("MainMenuSinglePlayerMenu");

				TheTransitionHandler->setGroup("MainMenuFactionTraining");

				//showSelectiveButtons(SHOW_NONE);
			}
*/
            else if (controlID == skirmishID) {
                if (dontAllowTransitions && !campaignSelected) {
                    showLogo = TRUE;
                    showSide = SHOW_SKIRMISH;
                }

                if (campaignSelected || dontAllowTransitions)
                    break;
                //TheTransitionHandler->remove("MainMenuSinglePlayerMenu");

                TheTransitionHandler->setGroup("MainMenuFactionSkirmish");
                //showSelectiveButtons(SHOW_NONE);
            }

            else if (controlID == buttonUSAID) {
                if (dontAllowTransitions && !campaignSelected) {
                    showLogo = TRUE;
                    showSide = SHOW_USA;
                }

                if (campaignSelected || dontAllowTransitions)
                    break;
                //TheTransitionHandler->remove("MainMenuSinglePlayerMenu");

                TheTransitionHandler->setGroup("MainMenuFactionUS");
                //				showLogo = TRUE;
                //				showFrames = 0;
                //				showSide = SHOW_USA;

            } else if (controlID == buttonGLAID) {
                if (dontAllowTransitions && !campaignSelected) {
                    showLogo = TRUE;
                    showSide = SHOW_GLA;
                }

                if (campaignSelected || dontAllowTransitions)
                    break;
                //TheTransitionHandler->remove("MainMenuSinglePlayerMenu");
                TheTransitionHandler->setGroup("MainMenuFactionGLA");
                //				showLogo = TRUE;
                //				showFrames = 0;
                //				showSide = SHOW_GLA;
            } else if (controlID == buttonChinaID) {
                if (dontAllowTransitions && !campaignSelected) {
                    showLogo = TRUE;
                    showSide = SHOW_CHINA;
                }
                if (campaignSelected || dontAllowTransitions)
                    break;
                //TheTransitionHandler->remove("MainMenuSinglePlayerMenu");
                TheTransitionHandler->setGroup("MainMenuFactionChina");
                //				showLogo = TRUE;
                //				showFrames = 0;
                //				showSide = SHOW_CHINA;
            }

            break;
        }
        //---------------------------------------------------------------------------------------------
        case GBM_MOUSE_LEAVING: {
            GameWindow* control = (GameWindow*)mData1;
            Int controlID = control->winGetWindowId();

            if (controlID == onlineID) {
                TheScriptEngine->signalUIInteract(TheShellHookNames[SHELL_SCRIPT_HOOK_MAIN_MENU_ONLINE_UNHIGHLIGHTED]);
            } else if (controlID == networkID) {
                TheScriptEngine->signalUIInteract(TheShellHookNames[SHELL_SCRIPT_HOOK_MAIN_MENU_NETWORK_UNHIGHLIGHTED]);
            } else if (controlID == optionsID) {
                TheScriptEngine->signalUIInteract(TheShellHookNames[SHELL_SCRIPT_HOOK_MAIN_MENU_OPTIONS_UNHIGHLIGHTED]);
            } else if (controlID == exitID) {
                TheScriptEngine->signalUIInteract(TheShellHookNames[SHELL_SCRIPT_HOOK_MAIN_MENU_EXIT_UNHIGHLIGHTED]);
            } else if (controlID == buttonChallengeID) {
                if (dontAllowTransitions && !campaignSelected && showLogo) {
                    showLogo = FALSE;
                    showSide = SHOW_NONE;
                }

                if (campaignSelected || dontAllowTransitions)
                    break;

                // we'll just use the training logo anim for now
                TheTransitionHandler->reverse("MainMenuFactionTraining");
            }
            /*			else if(controlID == buttonTRAININGID)
			{
				if(dontAllowTransitions && !campaignSelected && showLogo)
				{
					showLogo = FALSE;
					showSide = SHOW_NONE;
				}

				if(campaignSelected || dontAllowTransitions)
					break;
				TheTransitionHandler->reverse("MainMenuFactionTraining");

				//showSelectiveButtons(SHOW_NONE);
			}
*/
            else if (controlID == skirmishID) {
                if (dontAllowTransitions && !campaignSelected && showLogo) {
                    showLogo = FALSE;
                    showSide = SHOW_NONE;
                }
                if (campaignSelected || dontAllowTransitions)
                    break;
                TheTransitionHandler->reverse("MainMenuFactionSkirmish");
                //showSelectiveButtons(SHOW_NONE);
            } else if (controlID == buttonUSAID) {
                if (dontAllowTransitions && !campaignSelected && showLogo) {
                    showLogo = FALSE;
                    showSide = SHOW_NONE;
                }
                if (campaignSelected || dontAllowTransitions)
                    break;
                TheTransitionHandler->reverse("MainMenuFactionUS");

                //showSelectiveButtons(SHOW_NONE);
            } else if (controlID == buttonGLAID) {
                if (dontAllowTransitions && !campaignSelected && showLogo) {
                    showLogo = FALSE;
                    showSide = SHOW_NONE;
                }
                if (campaignSelected || dontAllowTransitions)
                    break;
                TheTransitionHandler->reverse("MainMenuFactionGLA");
                //showSelectiveButtons(SHOW_NONE);
            } else if (controlID == buttonChinaID) {
                if (dontAllowTransitions && !campaignSelected && showLogo) {
                    showLogo = FALSE;
                    showSide = SHOW_NONE;
                }
                if (campaignSelected || dontAllowTransitions)
                    break;
                TheTransitionHandler->reverse("MainMenuFactionChina");
                //showSelectiveButtons(SHOW_NONE);
            }
            break;
        }
        //---------------------------------------------------------------------------------------------
        case GBM_SELECTED: {

            GameWindow* control = (GameWindow*)mData1;
            Int controlID = control->winGetWindowId();

            if (buttonPushed)
                break;
#if defined(RTS_DEBUG) || defined RTS_PROFILE_LEGACY
            if (control == buttonCampaign) {
                buttonPushed = TRUE;
                TheShell->push("Menus/MapSelectMenu.wnd");
                // As soon as we have a campaign, add it in here!;
            }
#ifdef TEST_COMPRESSION
            else if (control == buttonCompressTest) {
                DoCompressTest();
            }
#endif  // TEST_COMPRESSION
            else
#endif

                // don't allow mouse click slop that occurs during transitions to unset this flag
                if (TheTransitionHandler->isFinished() && controlID != buttonEasyID && controlID != buttonMediumID &&
                    controlID != buttonHardID) {
                    // this toggle must only be reset if one of these buttons have not been pressed
                    // ...the difficulty selection behavior must have a chance to act upon this toggle
                    launchChallengeMenu = FALSE;
                }

            if (controlID == buttonSinglePlayerID) {
                if (dontAllowTransitions)
                    break;
                dontAllowTransitions = TRUE;
                //buttonPushed = TRUE;
                buttonPushed = FALSE;
                dropDownWindows[DROPDOWN_SINGLE]->winHide(FALSE);
                TheTransitionHandler->remove("MainMenuDefaultMenu");
                TheTransitionHandler->reverse("MainMenuDefaultMenuBack");
                TheTransitionHandler->setGroup("MainMenuSinglePlayerMenu");
            } else if (controlID == buttonSingleBackID) {
                if (campaignSelected || dontAllowTransitions)
                    break;
                buttonPushed = FALSE;
                dropDownWindows[DROPDOWN_MAIN]->winHide(FALSE);
                TheTransitionHandler->remove("MainMenuSinglePlayerMenu");
                TheTransitionHandler->reverse("MainMenuSinglePlayerMenuBack");
                TheTransitionHandler->setGroup("MainMenuDefaultMenu");
                dontAllowTransitions = TRUE;
            } else if (controlID == buttonMultiBackID) {
                if (dontAllowTransitions)
                    break;
                dontAllowTransitions = TRUE;
                buttonPushed = FALSE;
                dropDownWindows[DROPDOWN_MAIN]->winHide(FALSE);
                TheTransitionHandler->remove("MainMenuMultiPlayerMenu");
                TheTransitionHandler->reverse("MainMenuMultiPlayerMenuReverse");
                TheTransitionHandler->setGroup("MainMenuDefaultMenu");
            } else if (controlID == buttonLoadReplayBackID) {
                if (dontAllowTransitions)
                    break;
                dontAllowTransitions = TRUE;
                buttonPushed = FALSE;
                dropDownWindows[DROPDOWN_MAIN]->winHide(FALSE);
                TheTransitionHandler->remove("MainMenuLoadReplayMenu");
                TheTransitionHandler->reverse("MainMenuLoadReplayMenuBack");
                TheTransitionHandler->setGroup("MainMenuDefaultMenu");
            }

            else if (control == buttonCredits) {
                if (dontAllowTransitions)
                    break;
                dontAllowTransitions = TRUE;
                buttonPushed = TRUE;
                TheShell->push("Menus/CreditsMenu.wnd");
                dropDownWindows[DROPDOWN_MAIN]->winHide(FALSE);
                TheTransitionHandler->reverse("MainMenuDefaultMenu");
            } else if (controlID == buttonMultiPlayerID) {
                if (dontAllowTransitions)
                    break;
                dontAllowTransitions = TRUE;
                //buttonPushed = TRUE;
                buttonPushed = FALSE;
                dropDownWindows[DROPDOWN_MULTIPLAYER]->winHide(FALSE);
                TheTransitionHandler->remove("MainMenuDefaultMenu");
                TheTransitionHandler->reverse("MainMenuDefaultMenuBack");
                TheTransitionHandler->setGroup("MainMenuMultiPlayerMenu");
            } else if (controlID == buttonLoadReplayID) {
                if (dontAllowTransitions)
                    break;
                dontAllowTransitions = TRUE;
                //buttonPushed = TRUE;
                buttonPushed = FALSE;
                dropDownWindows[DROPDOWN_LOADREPLAY]->winHide(FALSE);
                TheTransitionHandler->remove("MainMenuDefaultMenu");
                TheTransitionHandler->reverse("MainMenuDefaultMenuBack");
                TheTransitionHandler->setGroup("MainMenuLoadReplayMenu");
            } else if (controlID == buttonLoadID) {
                if (dontAllowTransitions)
                    break;
                dontAllowTransitions = TRUE;
                //				SaveLoadLayoutType layoutType = SLLT_LOAD_ONLY;
                //        WindowLayout *saveLoadMenuLayout = TheShell->getSaveLoadMenuLayout();
                //				DEBUG_ASSERTCRASH( saveLoadMenuLayout, ("Unable to get save load menu layout.") );
                //				saveLoadMenuLayout->runInit( &layoutType );
                //				saveLoadMenuLayout->hide( FALSE );
                //				saveLoadMenuLayout->bringForward();
                buttonPushed = TRUE;
                dropDownWindows[DROPDOWN_LOADREPLAY]->winHide(FALSE);
                TheTransitionHandler->reverse("MainMenuLoadReplayMenuBackTransition");
                TheShell->push("Menus/SaveLoad.wnd");

            } else if (controlID == buttonReplayID) {
                if (dontAllowTransitions)
                    break;
                dontAllowTransitions = TRUE;
                buttonPushed = TRUE;
                dropDownWindows[DROPDOWN_LOADREPLAY]->winHide(FALSE);
                TheTransitionHandler->reverse("MainMenuLoadReplayMenuBackTransition");
                TheShell->push("Menus/ReplayMenu.wnd");
            } else if (controlID == skirmishID) {
                if (campaignSelected || dontAllowTransitions)
                    break;
                buttonPushed = TRUE;
                campaignSelected = TRUE;
                dropDownWindows[DROPDOWN_SINGLE]->winHide(FALSE);
                TheTransitionHandler->remove("MainMenuFactionSkirmish");

                TheTransitionHandler->reverse("MainMenuSinglePlayerMenuBackSkirmish");
#ifdef _CAMPEA_DEMO
                TheCampaignManager->setCampaign("MD_CAMPEA_DEMO");
                /*
				TheTransitionHandler->setGroup("MainMenuDifficultyMenuUS");
				logoIsShown = FALSE;
				showLogo = FALSE;
				showSide = SHOW_USA;
*/
                prepareCampaignGame(DIFFICULTY_NORMAL);
                break;
#endif
                TheShell->push("Menus/SkirmishGameOptionsMenu.wnd");
                TheScriptEngine->signalUIInteract(TheShellHookNames[SHELL_SCRIPT_HOOK_MAIN_MENU_SKIRMISH_SELECTED]);
            }
            // GeneralsX @feature fbraz3 18/09/2026 Enable Steam Custom Mission button
            else if (controlID == buttonCustomMissionID) {
                if (campaignSelected || dontAllowTransitions)
                    break;
                buttonPushed = TRUE;
                campaignSelected = TRUE;
                if (dropDownWindows[DROPDOWN_SINGLE])
                    dropDownWindows[DROPDOWN_SINGLE]->winHide(FALSE);
                TheTransitionHandler->remove("MainMenuFactionSkirmish");

                if (TheTransitionHandler && TheTransitionHandler->hasGroup("MainMenuSinglePlayerMenuBackCustomMission"))
                    TheTransitionHandler->reverse("MainMenuSinglePlayerMenuBackCustomMission");
                else if (TheTransitionHandler)
                    TheTransitionHandler->reverse("MainMenuSinglePlayerMenuBackSkirmish");

                TheShell->push("Menus/MapSelectMenu.wnd");
            } else if (controlID == onlineID) {
                if (dontAllowTransitions)
                    break;

#if defined(SAGE_USE_NGMP) && defined(SAGE_UPDATE_CHECK)
                // GeneralsX @feature fbraz3 07/10/2026 Require latest game version and gate Online button until update check finishes
                if (!NGMP::IsDevelopment()) {
                    if (UpdateChecker::hasUpdate()) {
                        UnicodeString msg(
                            L"A newer version of GeneralsX is available. You must update before playing online.");
                        const char* tag = UpdateChecker::getLatestTag();
                        if (tag && tag[0] != '\0') {
                            char buf[256];
                            snprintf(buf,
                                     sizeof(buf),
                                     "A newer version of GeneralsX (%s) is available. You must update before playing "
                                     "online.",
                                     tag);
                            msg = NGMP::UTF8ToUnicode(buf);
                        }
                        ClearGSMessageBoxes();
                        GSMessageBoxOk(UnicodeString(L"Update Required"), msg, []() {
                            const char* url = UpdateChecker::getReleasesUrl();
                            if (url) {
                                NGMP::OpenURL(url);
                            }
                        });
                        break;
                    } else if (!UpdateChecker::isDone()) {
                        s_waitingUpdateCheckBeforeOnline = TRUE;
                        ClearGSMessageBoxes();
                        GSMessageBoxCancel(TheGameText->fetch("GUI:CheckingForPatches"),
                                           TheGameText->fetch("GUI:CheckingForPatches"),
                                           cancelUpdateCheckBeforeOnline);
                        break;
                    }
                }
#endif

                dontAllowTransitions = TRUE;
                buttonPushed = TRUE;
                dropDownWindows[DROPDOWN_MULTIPLAYER]->winHide(FALSE);
                TheTransitionHandler->reverse("MainMenuMultiPlayerMenuTransitionToNext");

#if defined(SAGE_USE_NGMP)
                // GeneralsX @feature GeneralsOnline - Silent refresh token login with browser fallback
                NGMP_OnlineServicesManager::getInstance().init();
                if (!NGMP_OnlineServicesManager::getInstance().isLoggedIn()) {
                    NGMP_OnlineServicesManager::getInstance().beginLogin();
                }
#elif defined(SAGE_USE_GAMESPY)
                StartPatchCheck();
#endif
                //				localAnimateWindowManager->reverseAnimateWindow();
                dropDown = DROPDOWN_NONE;

            }
            // GeneralsX @feature fnc12 07/12/2026 END online: sign in and connect to the relay first
            // (OnlineConnectDialog), then MainMenuUpdate opens the LAN lobby as the Network button does.
            else if (controlID == endOnlineID) {
                if (dontAllowTransitions || onlineConnectDialog.isOpen())
                    break;
                onlineConnectDialog.open();
            } else if (controlID == networkID) {
                if (dontAllowTransitions)
                    break;
                dontAllowTransitions = TRUE;
                buttonPushed = TRUE;
                dropDownWindows[DROPDOWN_MULTIPLAYER]->winHide(FALSE);
                TheTransitionHandler->reverse("MainMenuMultiPlayerMenuTransitionToNext");
                TheShell->push("Menus/LanLobbyMenu.wnd");

                TheScriptEngine->signalUIInteract(TheShellHookNames[SHELL_SCRIPT_HOOK_MAIN_MENU_NETWORK_SELECTED]);
            } else if (controlID == optionsID) {
                if (dontAllowTransitions)
                    break;
                dontAllowTransitions = TRUE;
                //buttonPushed = TRUE;
                TheScriptEngine->signalUIInteract(TheShellHookNames[SHELL_SCRIPT_HOOK_MAIN_MENU_OPTIONS_SELECTED]);

                // load the options menu
                WindowLayout* optLayout = TheShell->getOptionsLayout(TRUE);
                DEBUG_ASSERTCRASH(optLayout != nullptr, ("unable to get options menu layout"));
                optLayout->runInit();
                optLayout->hide(FALSE);
                optLayout->bringForward();
            } else if (controlID == worldBuilderID) {
#if defined RTS_DEBUG
                if (_spawnl(_P_NOWAIT, "WorldBuilderD.exe", "WorldBuilderD.exe", nullptr) < 0)
                    MessageBoxOk(TheGameText->fetch("GUI:WorldBuilder"),
                                 TheGameText->fetch("GUI:WorldBuilderLoadFailed"),
                                 nullptr);
#else
                if (_spawnl(_P_NOWAIT, "WorldBuilder.exe", "WorldBuilder.exe", nullptr) < 0)
                    MessageBoxOk(TheGameText->fetch("GUI:WorldBuilder"),
                                 TheGameText->fetch("GUI:WorldBuilderLoadFailed"),
                                 nullptr);
#endif
            } else if (controlID == getUpdateID) {
#ifdef SAGE_UPDATE_CHECK
                // GeneralsX @feature BenderAI 21/04/2026 Open GitHub releases page instead of legacy GameSpy patch download
                SDL_OpenURL("https://github.com/fbraz3/GeneralsX/releases");
#elif defined(SAGE_USE_GAMESPY)
                StartDownloadingPatches();
#endif
            }
#ifdef SAGE_UPDATE_CHECK
            else if (updateNotifyButton != nullptr && control == updateNotifyButton) {
                // GeneralsX @feature BenderAI 21/04/2026 Dynamic update button click -> open releases page
                SDL_OpenURL("https://github.com/fbraz3/GeneralsX/releases");
            }
#endif
            else if (controlID == exitID) {
                // If we ever want to add a dialog before we exit out of the game, uncomment this line and kill the quitCallback() line below.
                //#if defined(RTS_DEBUG)
                if (TheGlobalData->m_windowed) {
                    quitCallback();
                    //#else
                } else {
                    QuitMessageBoxYesNo(TheGameText->fetch("GUI:QuitPopupTitle"),
                                        TheGameText->fetch("GUI:QuitPopupMessage"),
                                        quitCallback,
                                        nullptr);
                }
                //#endif

            } else if (controlID == buttonChallengeID) {
                if (campaignSelected || dontAllowTransitions)
                    break;

                // set up for the difficulty select into challenge menu
                TheTransitionHandler->setGroup("MainMenuFactionTraining");
                GameWindow* win = TheWindowManager->winGetWindowFromId(
                    parentMainMenu,
                    TheNameKeyGenerator->nameToKey("MainMenu.wnd:WinFactionTraining"));
                if (win)
                    win->winHide(TRUE);
                TheTransitionHandler->reverse("MainMenuSinglePlayerMenuBackTraining");
                TheTransitionHandler->setGroup("MainMenuDifficultyMenuTraining");
                campaignSelected = TRUE;
                showLogo = FALSE;
                showSide = SHOW_TRAINING;
                launchChallengeMenu = TRUE;
            }

            // This button has been removed for the mission disk -June 2003
            /*			else if(controlID == buttonTRAININGID)
			{
				if(campaignSelected || dontAllowTransitions)
					break;
				TheCampaignManager->setCampaign( "TRAINING" );
				TheTransitionHandler->setGroup("MainMenuFactionTraining");
				TheTransitionHandler->remove("MainMenuFactionTraining", TRUE);
				GameWindow *win = TheWindowManager->winGetWindowFromId(parentMainMenu, TheNameKeyGenerator->nameToKey("MainMenu.wnd:WinFactionTraining"));
				if(win)
					win->winHide(TRUE);
				TheTransitionHandler->reverse("MainMenuSinglePlayerMenuBackTraining");
				TheTransitionHandler->setGroup("MainMenuDifficultyMenuTraining");
				campaignSelected = TRUE;
				showLogo = FALSE;
				showSide = SHOW_TRAINING;

//				setupGameStart(TheCampaignManager->getCurrentMap());
			}
*/
            else if (controlID == buttonUSAID) {
                if (campaignSelected || dontAllowTransitions)
                    break;
                TheCampaignManager->setCampaign("USA");
#ifdef _CAMPEA_DEMO
                TheCampaignManager->setCampaign("MD_USA_1_DEMO");
#endif
                TheTransitionHandler->setGroup("MainMenuFactionUS");
                TheTransitionHandler->remove("MainMenuFactionUS", TRUE);
                GameWindow* win =
                    TheWindowManager->winGetWindowFromId(parentMainMenu,
                                                         TheNameKeyGenerator->nameToKey("MainMenu.wnd:WinFactionUS"));
                if (win)
                    win->winHide(TRUE);
                TheTransitionHandler->reverse("MainMenuSinglePlayerMenuBackUS");
                TheTransitionHandler->setGroup("MainMenuDifficultyMenuUS");
                campaignSelected = TRUE;
                logoIsShown = FALSE;
                showLogo = FALSE;
                showSide = SHOW_USA;
                //				launchChallengeMenu = FALSE;
                //				WindowLayout *layout = nullptr;
                //				layout = TheWindowManager->winCreateLayout( "Menus/DifficultySelect.wnd" );
                //				layout->runInit();
                //				layout->hide( FALSE );
                //				layout->bringForward();

                //				setupGameStart(TheCampaignManager->getCurrentMap());
            } else if (controlID == buttonGLAID) {
                if (campaignSelected || dontAllowTransitions)
                    break;
                TheCampaignManager->setCampaign("GLA");
#ifdef _CAMPEA_DEMO
                TheCampaignManager->setCampaign("MD_USA_2_DEMO");
#endif
                TheTransitionHandler->setGroup("MainMenuFactionGLA");
                TheTransitionHandler->remove("MainMenuFactionGLA", TRUE);
                GameWindow* win =
                    TheWindowManager->winGetWindowFromId(parentMainMenu,
                                                         TheNameKeyGenerator->nameToKey("MainMenu.wnd:WinFactionGLA"));
                if (win)
                    win->winHide(TRUE);
                TheTransitionHandler->reverse("MainMenuSinglePlayerMenuBackGLA");
                TheTransitionHandler->setGroup("MainMenuDifficultyMenuGLA");
                campaignSelected = TRUE;
                logoIsShown = FALSE;
                showLogo = FALSE;
                showSide = SHOW_GLA;
                //				launchChallengeMenu = FALSE;
                //				WindowLayout *layout = nullptr;
                //				layout = TheWindowManager->winCreateLayout( "Menus/DifficultySelect.wnd" );
                //				layout->runInit();
                //				layout->hide( FALSE );
                //				layout->bringForward();

                //				setupGameStart(TheCampaignManager->getCurrentMap());
            } else if (controlID == buttonChinaID) {
                if (campaignSelected || dontAllowTransitions)
                    break;
                TheCampaignManager->setCampaign("China");
#ifdef _CAMPEA_DEMO
                TheCampaignManager->setCampaign("MD_GLA_3_DEMO");
#endif
                TheTransitionHandler->setGroup("MainMenuFactionChina");
                TheTransitionHandler->remove("MainMenuFactionChina", TRUE);
                GameWindow* win = TheWindowManager->winGetWindowFromId(
                    parentMainMenu,
                    TheNameKeyGenerator->nameToKey("MainMenu.wnd:WinFactionChina"));
                if (win)
                    win->winHide(TRUE);
                TheTransitionHandler->reverse("MainMenuSinglePlayerMenuBackChina");
                TheTransitionHandler->setGroup("MainMenuDifficultyMenuChina");
                campaignSelected = TRUE;
                logoIsShown = FALSE;
                showLogo = FALSE;
                showSide = SHOW_CHINA;
                //				launchChallengeMenu = FALSE;
                //				WindowLayout *layout = nullptr;
                //				layout = TheWindowManager->winCreateLayout( "Menus/DifficultySelect.wnd" );
                //				layout->runInit();
                //				layout->hide( FALSE );
                //				layout->bringForward();

                //				setupGameStart(TheCampaignManager->getCurrentMap());
            } else if (controlID == buttonEasyID) {
                if (dontAllowTransitions)
                    break;

                prepareCampaignGame(DIFFICULTY_EASY);
            } else if (controlID == buttonMediumID) {
                if (dontAllowTransitions)
                    break;

                prepareCampaignGame(DIFFICULTY_NORMAL);
            } else if (controlID == buttonHardID) {
                if (dontAllowTransitions)
                    break;

                prepareCampaignGame(DIFFICULTY_HARD);
            } else if (controlID == buttonDiffBackID) {
                if (dontAllowTransitions)
                    break;
                dontAllowTransitions = TRUE;
                TheCampaignManager->setCampaign(AsciiString::TheEmptyString);
                diffReverseSide();
                campaignSelected = FALSE;
            }

            break;
        }

        //---------------------------------------------------------------------------------------------
        default:
            return MSG_IGNORED;
    }

    return MSG_HANDLED;
}

void diffReverseSide() {
    switch (showSide) {
        case SHOW_TRAINING:
            TheTransitionHandler->reverse("MainMenuDifficultyMenuTrainingBack");
            TheTransitionHandler->setGroup("MainMenuSinglePlayerTrainingMenuFromDiff");
            break;
        case SHOW_USA:
            TheTransitionHandler->reverse("MainMenuDifficultyMenuUSBack");
            TheTransitionHandler->setGroup("MainMenuSinglePlayerUSAMenuFromDiff");
            break;
        case SHOW_GLA:
            TheTransitionHandler->reverse("MainMenuDifficultyMenuGLABack");
            TheTransitionHandler->setGroup("MainMenuSinglePlayerGLAMenuFromDiff");
            break;
        case SHOW_CHINA:
            TheTransitionHandler->reverse("MainMenuDifficultyMenuChinaBack");
            TheTransitionHandler->setGroup("MainMenuSinglePlayerChinaMenuFromDiff");

            break;
    }
}
