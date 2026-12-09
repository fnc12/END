// GeneralsX @feature fnc12 07/12/2026 END online: the "Connecting..." step of the main menu's Online button
// (GameClient/OnlineConnectDialog.h).
// GeneralsX @feature fnc12 09/12/2026 The sign-in windows (GameClient/OnlineSignInWindows.h): the owner rejected the
// browser opening by itself behind Online Lobby (his test of 09/12/2026).

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/OnlineConnectDialog.h"

#include "Common/GlobalData.h"
#include "Common/NameKeyGenerator.h"
#include "Common/Registry.h"
#include "GameClient/Display.h"
#include "GameClient/EndMenuText.h"
#include "GameClient/Gadget.h"
#include "GameClient/GadgetPushButton.h"
#include "GameClient/GameText.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/MessageBox.h"
#include "GameClient/OnlineSignInTexts.h"
#include "GameNetwork/OnlineRelay.h"
#include "PlatformBrowser.h"
#include "PlatformClipboard.h"

#include <algorithm>
#include <vector>

#if END_ONLINE_RELAY
// The engine's min and max macros break <chrono> (see OnlineRelay.h).
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#include "end_online/sign_in_flow.h"
#include "end_online/sign_out.h"
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

namespace
{
	// What the player pressed; the message box's buttons call plain functions, the box closes itself after them.
	enum class PlayerAction
	{
		none,
		cancel,
		yes,
		no,
	};

	PlayerAction playerAction = PlayerAction::none;
	Bool boxClosedItself = FALSE;
	// Esc in a sign-in window (the box's input function sees it first: it has the keyboard focus).
	Bool escapePressed = FALSE;
	GameWinInputFunc boxInput = nullptr;

	void pressYes()
	{
		playerAction = PlayerAction::yes;
		boxClosedItself = TRUE;
	}

	void pressNo()
	{
		playerAction = PlayerAction::no;
		boxClosedItself = TRUE;
	}

	void pressCancel()
	{
		playerAction = PlayerAction::cancel;
		boxClosedItself = TRUE;
	}

	WindowMsgHandledType signInBoxInput(GameWindow *window, UnsignedInt message, WindowMsgData firstData, WindowMsgData secondData)
	{
		if (message == GWM_CHAR && firstData == KEY_ESC)
		{
			if (BitIsSet(secondData, KEY_STATE_UP))
				escapePressed = TRUE;
			return MSG_HANDLED;
		}
		return boxInput != nullptr ? boxInput(window, message, firstData, secondData) : MSG_IGNORED;
	}

	OnlineSignInTexts signInTexts()
	{
		return OnlineSignInTexts(OnlineConnectDialog::russianTexts());
	}

	UnicodeString signInText(OnlineSignInTextKey key)
	{
		return UnicodeString(signInTexts().text(key));
	}

	// The refresh token file in the user data folder (end_online::SignInStore).
	constexpr const char *signInFileName = "EndOnlineSignIn.json";

	std::string signInStorePath()
	{
		std::string storePath = TheGlobalData->getPath_UserData().str();
		storePath += signInFileName;
		return storePath;
	}

#if END_ONLINE_RELAY
	end_online::SignInFlow signInFlow;
	end_online::SignOut signOutRequest;
#endif
}

void OnlineConnectDialog::open()
{
	playerAction = PlayerAction::none;
	boxClosedItself = FALSE;
	escapePressed = FALSE;
	opened = TRUE;
	if (!TheOnlineRelay.available())
	{
		MessageBoxOk(TheGameText->fetch("GUI:EndOnlineLobby"), signInText(OnlineSignInTextKey::NotAvailable), nullptr);
		opened = FALSE;
		return;
	}
#if END_ONLINE_RELAY
	stage = Stage::signingIn;
	shownRevision = -1;
	progressText = signInText(OnlineSignInTextKey::SigningInBody);
	signInWindows.showProgress();
	signInFlow.start(TheOnlineRelay.serverUrl(), signInStorePath());
	followSignIn();
	showWindow();
#endif
}

OnlineConnectOutcome OnlineConnectDialog::update()
{
	if (!opened)
		return OnlineConnectOutcome::cancelled;
	if (boxClosedItself)
	{
		box = nullptr;
		boxClosedItself = FALSE;
		shownRevision = -1;
	}
	handleAction();
	if (signInWindows.cancelled())
	{
		finishCancelled();
		return OnlineConnectOutcome::cancelled;
	}
#if END_ONLINE_RELAY
	if (stage == Stage::signingIn)
	{
		signInFlow.update();
		const end_online::SignInState state = signInFlow.state();
		if (state == end_online::SignInState::failed)
		{
			fail(signInText(OnlineSignInTextKey::CouldNotSignIn), TheOnlineRelay.toUnicode(signInFlow.failureText()));
			signInFlow.cancel();
			return OnlineConnectOutcome::failed;
		}
		if (state != end_online::SignInState::signedIn)
		{
			followSignIn();
			showWindow();
			return OnlineConnectOutcome::waiting;
		}
		const std::string url = TheOnlineRelay.serverUrl();
		TheOnlineRelay.connectSignedIn(url, signInFlow.accessToken(), signInFlow.displayName());
		signInFlow.cancel();
		stage = Stage::connecting;
		UnicodeString text(signInText(OnlineSignInTextKey::SignedInAs));
		text.concat(TheOnlineRelay.accountName());
		text.concat(L".\n\n");
		text.concat(signInText(OnlineSignInTextKey::ConnectingTo));
		text.concat(TheOnlineRelay.toUnicode(url));
		text.concat(L"...");
		showProgress(text);
	}
#endif
	showWindow();
	TheOnlineRelay.update();
	if (TheOnlineRelay.isReady())
	{
		closeBox();
		signInWindows.close();
		opened = FALSE;
		return OnlineConnectOutcome::connected;
	}
	if (TheOnlineRelay.hasFailed())
	{
		fail(signInText(OnlineSignInTextKey::CouldNotJoin), TheOnlineRelay.failureMessage());
		TheOnlineRelay.disconnect();
		return OnlineConnectOutcome::failed;
	}
	return OnlineConnectOutcome::waiting;
}

Bool OnlineConnectDialog::isOpen() const
{
	return opened;
}

Bool OnlineConnectDialog::russianTexts()
{
	// As GUI:EndOnlineLobby: the registry's language, or EA's own menu text in Russian (00RussianZH.big over an
	// English install, where the registry language stays "english").
	if (GetRegistryLanguage().compareNoCase("russian") == 0)
		return TRUE;
	return EndMenuText().isRussianText(TheGameText->fetch("GUI:Network").str());
}

void OnlineConnectDialog::signOut()
{
#if END_ONLINE_RELAY
	signInFlow.cancel();
	signOutRequest.signOut(TheOnlineRelay.serverUrl(), signInStorePath());
#endif
}

void OnlineConnectDialog::followSignIn()
{
#if END_ONLINE_RELAY
	switch (signInFlow.state())
	{
		case end_online::SignInState::choosingProvider:
			if (signInWindows.window() == OnlineSignInWindow::Progress)
				signInWindows.showProviders({ OnlineSignInProvider::Telegram });
			break;
		case end_online::SignInState::waitingForConfirmation:
			if (signInWindows.window() == OnlineSignInWindow::Progress)
				signInWindows.showTelegramWays();
			break;
		default:
			break;
	}
#endif
}

void OnlineConnectDialog::handleAction()
{
	if (escapePressed)
	{
		escapePressed = FALSE;
		// Esc acts on the topmost sign-in window, as Esc over a game does (GameClient/EscapeRouting.h); every one of
		// them is cancelled by its Cancel button.
		switch (signInWindows.escapeTarget())
		{
			case EscapeTarget::OnlineSignInProgress:
			case EscapeTarget::OnlineSignInProviders:
			case EscapeTarget::OnlineTelegramWays:
			case EscapeTarget::OnlineTelegramWaiting:
				playerAction = PlayerAction::cancel;
				break;
			default:
				break;
		}
	}
	const PlayerAction action = playerAction;
	playerAction = PlayerAction::none;
	switch (action)
	{
		case PlayerAction::none:
			return;
		case PlayerAction::cancel:
			signInWindows.cancel();
			return;
		case PlayerAction::yes:
			break;
		case PlayerAction::no:
			break;
	}
#if END_ONLINE_RELAY
	switch (signInWindows.window())
	{
		case OnlineSignInWindow::Providers:
			if (action == PlayerAction::yes)
			{
				signInWindows.chooseProvider(OnlineSignInProvider::Telegram);
				progressText = signInText(OnlineSignInTextKey::SigningInBody);
				signInFlow.startTelegram();
			}
			break;
		case OnlineSignInWindow::TelegramWays:
			if (action == PlayerAction::yes)
			{
				// The installed app first; without one, Telegram's web page (Telegram Web, or it offers the app).
				Bool openedTelegram = Platform::OpenAppURL(signInFlow.telegramAppLink().c_str());
				if (!openedTelegram)
					openedTelegram = Platform::OpenBrowserURL(signInFlow.telegramWebLink().c_str());
				signInWindows.openTelegram(openedTelegram);
			}
			else if (action == PlayerAction::no)
			{
				const std::string link = signInFlow.browserLink();
				signInWindows.copyLink(!link.empty() && Platform::SetClipboardText(link.c_str()));
			}
			break;
		default:
			break;
	}
#endif
}

void OnlineConnectDialog::showWindow()
{
	if (signInWindows.revision() == shownRevision && box != nullptr)
		return;
	shownRevision = signInWindows.revision();
	const OnlineSignInTexts texts = signInTexts();
	switch (signInWindows.window())
	{
		case OnlineSignInWindow::None:
			closeBox();
			break;
		case OnlineSignInWindow::Progress:
			showBox(TheGameText->fetch("GUI:EndOnlineLobby"), progressText, MSG_BOX_CANCEL, UnicodeString(), UnicodeString());
			break;
		case OnlineSignInWindow::Providers:
			// One button per provider: Telegram now (Yes); Apple and Google later.
			showBox(UnicodeString(texts.text(OnlineSignInTextKey::SignInTitle)), UnicodeString(texts.text(OnlineSignInTextKey::ProvidersBody)),
				MSG_BOX_YES | MSG_BOX_CANCEL, UnicodeString(texts.text(OnlineSignInTextKey::SignInWithTelegramButton)), UnicodeString());
			break;
		case OnlineSignInWindow::TelegramWays:
		{
#if END_ONLINE_RELAY
			const std::string link = signInFlow.browserLink();
			UnicodeString text;
			if (link.empty())
				text = texts.text(OnlineSignInTextKey::NoBrowserLinkNote);
			else
			{
				if (signInWindows.linkCopied())
					text = texts.text(OnlineSignInTextKey::LinkCopiedNote);
				else if (signInWindows.copyFailed())
					text = texts.text(OnlineSignInTextKey::CopyFailedNote);
				else if (signInWindows.telegramNotOpened())
					text = texts.text(OnlineSignInTextKey::TelegramNotOpenedNote);
				else
					text = texts.text(OnlineSignInTextKey::TelegramWaysBody);
				text.concat(TheOnlineRelay.toUnicode(link));
			}
			showBox(UnicodeString(texts.text(OnlineSignInTextKey::TelegramTitle)), text,
				link.empty() ? MSG_BOX_YES | MSG_BOX_CANCEL : MSG_BOX_YES | MSG_BOX_NO | MSG_BOX_CANCEL,
				UnicodeString(texts.text(OnlineSignInTextKey::OpenTelegramButton)), UnicodeString(texts.text(OnlineSignInTextKey::CopyLinkButton)));
#endif
			break;
		}
		case OnlineSignInWindow::TelegramWaiting:
			showBox(UnicodeString(texts.text(OnlineSignInTextKey::TelegramTitle)), UnicodeString(texts.text(OnlineSignInTextKey::WaitingBody)),
				MSG_BOX_CANCEL, UnicodeString(), UnicodeString());
			break;
	}
}

void OnlineConnectDialog::showProgress(const UnicodeString &text)
{
	progressText = text;
	signInWindows.showProgress();
	showWindow();
}

void OnlineConnectDialog::showBox(const UnicodeString &title, const UnicodeString &text, UnsignedShort buttonFlags,
	const UnicodeString &yesLabel, const UnicodeString &noLabel)
{
	closeBox();
	box = TheWindowManager->gogoMessageBox(-1, -1, -1, -1, buttonFlags, title, text,
		BitIsSet(buttonFlags, MSG_BOX_YES) ? pressYes : nullptr,
		BitIsSet(buttonFlags, MSG_BOX_NO) ? pressNo : nullptr,
		nullptr, pressCancel);
	if (box == nullptr)
		return;
	widenBox();
	// The buttons say what they do, in capitals like EA's.
	const OnlineSignInTexts texts = signInTexts();
	const struct
	{
		const char *name;
		UnicodeString label;
	} buttons[] = {
		{ "MessageBox.wnd:ButtonYes", yesLabel },
		{ "MessageBox.wnd:ButtonNo", noLabel },
		{ "MessageBox.wnd:ButtonCancel", UnicodeString(texts.text(OnlineSignInTextKey::CancelButton)) },
	};
	for (const auto &button : buttons)
	{
		GameWindow *buttonWindow = TheWindowManager->winGetWindowFromId(box, TheNameKeyGenerator->nameToKey(button.name));
		if (buttonWindow != nullptr && !button.label.isEmpty())
			GadgetButtonSetText(buttonWindow, button.label);
	}
	// Esc presses Cancel: the box's focused window gets the key first.
	GameWindow *focus = TheWindowManager->winGetFocus();
	if (focus != nullptr)
	{
		if (focus->winGetInputFunc() != signInBoxInput)
			boxInput = focus->winGetInputFunc();
		focus->winSetInputFunc(signInBoxInput);
	}
}

void OnlineConnectDialog::widenBox()
{
	// EA's message box is made for a line or two and YES/NO; the sign-in has the browser link and longer buttons.
	// The box grows around its centre and its parts with it, as gogoMessageBox does for a size of its own; then the
	// shown buttons share the bottom row.
	constexpr Real widthScale = 1.5f;
	constexpr Real heightScale = 1.3f;
	GameWindow *parent = TheWindowManager->winGetWindowFromId(box, TheNameKeyGenerator->nameToKey("MessageBox.wnd:MessageBoxParent"));
	if (parent == nullptr)
		return;
	ICoord2D size;
	ICoord2D position;
	parent->winGetSize(&size.x, &size.y);
	parent->winGetPosition(&position.x, &position.y);
	// At least 70% of the screen (Zero Hour's data sets have message boxes of different widths), at most 90%.
	Int width = Int(size.x * widthScale);
	if (TheDisplay != nullptr)
	{
		const Int screenWidth = Int(TheDisplay->getWidth());
		if (width < screenWidth * 7 / 10)
			width = screenWidth * 7 / 10;
		if (width > screenWidth * 9 / 10)
			width = screenWidth * 9 / 10;
	}
	const Real boxScale = Real(width) / Real(size.x);
	const Int height = Int(size.y * heightScale);
	parent->winSetSize(width, height);
	parent->winSetPosition(position.x - (width - size.x) / 2, position.y - (height - size.y) / 2);
	std::vector<GameWindow *> shownButtons;
	Int loneButtonWidth = 0;
	for (GameWindow *child = parent->winGetChild(); child != nullptr; child = child->winGetNext())
	{
		ICoord2D childSize;
		ICoord2D childPosition;
		child->winGetSize(&childSize.x, &childSize.y);
		child->winGetPosition(&childPosition.x, &childPosition.y);
		const Bool button = BitIsSet(child->winGetStyle(), GWS_PUSH_BUTTON);
		child->winSetPosition(Int(childPosition.x * boxScale), Int(childPosition.y * heightScale));
		if (!button)
		{
			child->winSetSize(Int(childSize.x * boxScale), Int(childSize.y * heightScale));
			continue;
		}
		if (!child->winIsHidden())
		{
			shownButtons.push_back(child);
			loneButtonWidth = childSize.x;
		}
	}
	if (shownButtons.empty())
		return;
	std::sort(shownButtons.begin(), shownButtons.end(), [](GameWindow *left, GameWindow *right) {
		ICoord2D leftPosition;
		ICoord2D rightPosition;
		left->winGetPosition(&leftPosition.x, &leftPosition.y);
		right->winGetPosition(&rightPosition.x, &rightPosition.y);
		return leftPosition.x < rightPosition.x;
	});
	// The row spans the box but for a margin, so the longer labels fit on one line. Cancel, always the rightmost,
	// keeps its own width (a little more); the others share the rest. A lone Cancel stays on the right.
	const Int buttonsLeft = width / 16;
	const Int buttonsRight = width - width / 16;
	const Int count = Int(shownButtons.size());
	const Int gap = (buttonsRight - buttonsLeft) / 40;
	const Int cancelWidth = loneButtonWidth * 5 / 4;
	const Int otherWidth = count == 1 ? 0 : (buttonsRight - buttonsLeft - cancelWidth - gap * (count - 1)) / (count - 1);
	Int left = count == 1 ? buttonsRight - loneButtonWidth : buttonsLeft;
	for (Int index = 0; index < count; ++index)
	{
		GameWindow *button = shownButtons.at(index);
		const Int buttonWidth = count == 1 ? loneButtonWidth : (index == count - 1 ? cancelWidth : otherWidth);
		ICoord2D buttonSize;
		ICoord2D buttonPosition;
		button->winGetSize(&buttonSize.x, &buttonSize.y);
		button->winGetPosition(&buttonPosition.x, &buttonPosition.y);
		button->winSetSize(buttonWidth, buttonSize.y);
		button->winSetPosition(left, buttonPosition.y);
		left += buttonWidth + gap;
	}
}

void OnlineConnectDialog::fail(const UnicodeString &heading, const UnicodeString &reason)
{
	closeBox();
	signInWindows.close();
	opened = FALSE;
	UnicodeString text(heading);
	text.concat(reason);
	MessageBoxOk(TheGameText->fetch("GUI:EndOnlineLobby"), text, nullptr);
}

void OnlineConnectDialog::closeBox()
{
	if (box != nullptr)
	{
		TheWindowManager->winDestroy(box);
		box = nullptr;
	}
}

void OnlineConnectDialog::finishCancelled()
{
	closeBox();
	opened = FALSE;
#if END_ONLINE_RELAY
	signInFlow.cancel();
#endif
	TheOnlineRelay.disconnect();
}
