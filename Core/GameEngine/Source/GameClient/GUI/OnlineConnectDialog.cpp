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
#include "GameClient/DisplayStringManager.h"
#include "GameClient/EndMenuText.h"
#include "GameClient/Gadget.h"
#include "GameClient/GadgetPushButton.h"
#include "GameClient/GadgetStaticText.h"
#include "GameClient/GameText.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/HeaderTemplate.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/MessageBox.h"
#include "GameClient/MessageBoxFit.h"
#include "GameClient/OnlineSignInTexts.h"
#include "GameNetwork/OnlineRelay.h"
#include "PlatformBrowser.h"
#include "PlatformClipboard.h"

#include <algorithm>
#include <cstdio>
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

	// A window's place in its parent and its size.
	struct WindowRectangle
	{
		explicit WindowRectangle(GameWindow *window)
		{
			window->winGetPosition(&position.x, &position.y);
			window->winGetSize(&size.x, &size.y);
		}

		ICoord2D position;
		ICoord2D size;
	};

	// The size of `text` in `font`, wrapped at `wrapWidth` (0: only at its line breaks).
	ICoord2D measureText(GameFont *font, const UnicodeString &text, Int wrapWidth)
	{
		ICoord2D size = { 0, 0 };
		if (font == nullptr || TheDisplayStringManager == nullptr)
			return size;
		DisplayString *displayString = TheDisplayStringManager->newDisplayString();
		displayString->setFont(font);
		displayString->setWordWrap(wrapWidth);
		displayString->setText(text);
		displayString->getSize(&size.x, &size.y);
		TheDisplayStringManager->freeDisplayString(displayString);
		return size;
	}

	// The widest word of `text` in `font`: the rest wraps, a word (the browser link) cannot.
	Int widestWord(GameFont *font, const UnicodeString &text)
	{
		Int widest = 0;
		UnicodeString word;
		const WideChar *character = text.str();
		while (true)
		{
			const Bool atEnd = *character == 0;
			if (atEnd || *character == L' ' || *character == L'\n')
			{
				if (!word.isEmpty())
					widest = std::max(widest, measureText(font, word, 0).x);
				word.clear();
				if (atEnd)
					break;
			}
			else
				word.concat(*character);
			++character;
		}
		return widest;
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
	// Sized to the words, the buttons' labels included.
	fitBox();
	// Esc presses Cancel: the box's focused window gets the key first.
	GameWindow *focus = TheWindowManager->winGetFocus();
	if (focus != nullptr)
	{
		if (focus->winGetInputFunc() != signInBoxInput)
			boxInput = focus->winGetInputFunc();
		focus->winSetInputFunc(signInBoxInput);
	}
}

void OnlineConnectDialog::fitBox()
{
	// EA's message box (the one of "Please select a file") keeps its look: the black panel, the title bar, EA's buttons.
	// It is sized to its words (GameClient/MessageBoxFit.h) instead of stretched over the screen.
	GameWindow *parent = TheWindowManager->winGetWindowFromId(box, TheNameKeyGenerator->nameToKey("MessageBox.wnd:MessageBoxParent"));
	GameWindow *title = TheWindowManager->winGetWindowFromId(box, TheNameKeyGenerator->nameToKey("MessageBox.wnd:StaticTextTitle"));
	GameWindow *message = TheWindowManager->winGetWindowFromId(box, TheNameKeyGenerator->nameToKey("MessageBox.wnd:StaticTextMessage"));
	if (parent == nullptr || title == nullptr || message == nullptr || TheDisplay == nullptr)
		return;
	// The words in the size of EA's own online login (GameSpyLoginQuick.wnd: Arial 12, the header template "Button"):
	// the message box's Arial 10 is made for a line or two.
	GameFont *messageFont = TheHeaderTemplateManager->getFontFromTemplate("Button");
	if (messageFont != nullptr)
		message->winSetFont(messageFont);

	const WindowRectangle parentRectangle(parent);
	const WindowRectangle titleRectangle(title);
	const WindowRectangle messageRectangle(message);
	MessageBoxFitInput input;
	input.screenWidth = Int(TheDisplay->getWidth());
	input.screenHeight = Int(TheDisplay->getHeight());
	input.boxWidth = parentRectangle.size.x;
	input.titleLeft = titleRectangle.position.x;
	input.margin = messageRectangle.position.x;
	input.titleBarHeight = messageRectangle.position.y - input.margin;
	input.titleTextWidth = measureText(title->winGetFont(), GadgetStaticTextGetText(title), 0).x;
	const UnicodeString messageText = GadgetStaticTextGetText(message);
	input.messageTextWidth = widestWord(message->winGetFont(), messageText);
	// Under the lowest button (EA's YES sits a row above NO and CANCEL).
	input.bottomMargin = parentRectangle.size.y;
	std::vector<GameWindow *> shownButtons;
	GameWindow *titleBar = nullptr;
	for (GameWindow *child = parent->winGetChild(); child != nullptr; child = child->winGetNext())
	{
		if (BitIsSet(child->winGetStyle(), GWS_PUSH_BUTTON))
		{
			if (!child->winIsHidden())
				shownButtons.push_back(child);
			const WindowRectangle buttonRectangle(child);
			input.buttonWidth = buttonRectangle.size.x;
			input.buttonHeight = buttonRectangle.size.y;
			input.bottomMargin = std::min(input.bottomMargin, parentRectangle.size.y - buttonRectangle.position.y - buttonRectangle.size.y);
		}
		else if (child != title && child != message)
		{
			// The bar under the title (a window of its own in MessageBox.wnd, drawn with a border).
			titleBar = child;
			input.titleBarHeight = WindowRectangle(child).size.y;
		}
	}
	std::sort(shownButtons.begin(), shownButtons.end(), [](GameWindow *left, GameWindow *right) {
		return WindowRectangle(left).position.x < WindowRectangle(right).position.x;
	});
	for (GameWindow *button : shownButtons)
		input.buttonTextWidths.push_back(measureText(button->winGetFont(), button->winGetText(), 0).x);

	const MessageBoxFit fit;
	const Int wrapWidth = fit.messageWidth(input) - MessageBoxFit::staticTextWrapInset;
	const MessageBoxLayout layout = fit.layout(input, measureText(message->winGetFont(), messageText, wrapWidth).y);
	// A line for the checks that look at the windows (the VM's screenshots).
	fprintf(stderr, "ONLINE_SIGN_IN_BOX screen=%dx%d ea_box=%dx%d title_bar=%d margin=%d bottom=%d button=%dx%d title_text=%d message_text=%d box=%d,%d,%dx%d message=%d,%d,%dx%d buttons=",
		input.screenWidth, input.screenHeight, parentRectangle.size.x, parentRectangle.size.y, input.titleBarHeight, input.margin, input.bottomMargin,
		input.buttonWidth, input.buttonHeight, input.titleTextWidth, input.messageTextWidth, layout.box.x, layout.box.y, layout.box.width,
		layout.box.height, layout.message.x, layout.message.y, layout.message.width, layout.message.height);
	for (size_t index = 0; index < layout.buttons.size(); ++index)
		fprintf(stderr, "%s%d:%d,%d,%dx%d", index == 0 ? "" : ";", input.buttonTextWidths.at(index), layout.buttons.at(index).x,
			layout.buttons.at(index).y, layout.buttons.at(index).width, layout.buttons.at(index).height);
	fprintf(stderr, "\n");
	parent->winSetPosition(layout.box.x, layout.box.y);
	parent->winSetSize(layout.box.width, layout.box.height);
	title->winSetSize(layout.titleWidth, titleRectangle.size.y);
	if (titleBar != nullptr)
		titleBar->winSetSize(layout.box.width, WindowRectangle(titleBar).size.y);
	message->winSetPosition(layout.message.x, layout.message.y);
	message->winSetSize(layout.message.width, layout.message.height);
	for (size_t index = 0; index < shownButtons.size(); ++index)
	{
		const MessageBoxRectangle &place = layout.buttons.at(index);
		shownButtons.at(index)->winSetPosition(place.x, place.y);
		shownButtons.at(index)->winSetSize(place.width, place.height);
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
