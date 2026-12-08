// GeneralsX @feature fnc12 07/12/2026 END online: the "Connecting..." step of the main menu's Online button
// (GameClient/OnlineConnectDialog.h).

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/OnlineConnectDialog.h"

#include "Common/GlobalData.h"
#include "GameClient/GameText.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/MessageBox.h"
#include "GameNetwork/OnlineRelay.h"
#include "PlatformBrowser.h"

#if END_ONLINE_RELAY
// The engine's min and max macros break <chrono> (see OnlineRelay.h).
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#include "end_online/sign_in_flow.h"
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

namespace
{
	// The message box's Cancel button calls a plain function.
	Bool cancelRequested = FALSE;

	void requestCancel()
	{
		cancelRequested = TRUE;
	}

#if END_ONLINE_RELAY
	// The refresh token file in the user data folder (end_online::SignInStore).
	constexpr const char *signInFileName = "EndOnlineSignIn.json";

	end_online::SignInFlow signInFlow;
#endif
}

void OnlineConnectDialog::open()
{
	cancelRequested = FALSE;
	opened = TRUE;
	if (!TheOnlineRelay.available())
	{
		MessageBoxOk(TheGameText->fetch("GUI:EndOnlineLobby"), UnicodeString(L"This build of the game cannot play online."), nullptr);
		opened = FALSE;
		return;
	}
#if END_ONLINE_RELAY
	stage = Stage::signingIn;
	shownSignInState = -1;
	std::string storePath = TheGlobalData->getPath_UserData().str();
	storePath += signInFileName;
	signInFlow.start(TheOnlineRelay.serverUrl(), storePath, [](const std::string &url) { return Platform::OpenBrowserURL(url.c_str()); });
	showSignInStep();
#endif
}

OnlineConnectOutcome OnlineConnectDialog::update()
{
	if (!opened)
		return OnlineConnectOutcome::cancelled;
	if (cancelRequested)
	{
		// The message box closed itself.
		box = nullptr;
		opened = FALSE;
#if END_ONLINE_RELAY
		signInFlow.cancel();
#endif
		TheOnlineRelay.disconnect();
		return OnlineConnectOutcome::cancelled;
	}
#if END_ONLINE_RELAY
	if (stage == Stage::signingIn)
	{
		signInFlow.update();
		const end_online::SignInState state = signInFlow.state();
		if (state == end_online::SignInState::failed)
		{
			fail(UnicodeString(L"Could not sign in.\n\n"), TheOnlineRelay.toUnicode(signInFlow.failureText()));
			signInFlow.cancel();
			return OnlineConnectOutcome::failed;
		}
		if (state != end_online::SignInState::signedIn)
		{
			showSignInStep();
			return OnlineConnectOutcome::waiting;
		}
		const std::string url = TheOnlineRelay.serverUrl();
		TheOnlineRelay.connectSignedIn(url, signInFlow.accessToken(), signInFlow.displayName());
		signInFlow.cancel();
		stage = Stage::connecting;
		UnicodeString text(L"Signed in as ");
		text.concat(TheOnlineRelay.accountName());
		text.concat(L".\n\nConnecting to ");
		text.concat(TheOnlineRelay.toUnicode(url));
		text.concat(L"...");
		showBox(text);
	}
#endif
	TheOnlineRelay.update();
	if (TheOnlineRelay.isReady())
	{
		closeBox();
		opened = FALSE;
		return OnlineConnectOutcome::connected;
	}
	if (TheOnlineRelay.hasFailed())
	{
		fail(UnicodeString(L"Could not join the online lobby.\n\n"), TheOnlineRelay.failureMessage());
		TheOnlineRelay.disconnect();
		return OnlineConnectOutcome::failed;
	}
	return OnlineConnectOutcome::waiting;
}

Bool OnlineConnectDialog::isOpen() const
{
	return opened;
}

void OnlineConnectDialog::showSignInStep()
{
#if END_ONLINE_RELAY
	const Int state = static_cast<Int>(signInFlow.state());
	if (state == shownSignInState)
		return;
	shownSignInState = state;
	if (signInFlow.state() == end_online::SignInState::waitingForBrowser)
	{
		UnicodeString text(L"Sign in with Telegram in your browser, then come back here.");
		if (!signInFlow.browserOpened())
		{
			text.concat(L"\n\nThe browser did not open. Open this address in it:\n");
			text.concat(TheOnlineRelay.toUnicode(signInFlow.loginUrl()));
		}
		showBox(text);
	}
	else
	{
		showBox(UnicodeString(L"Signing in..."));
	}
#endif
}

void OnlineConnectDialog::showBox(const UnicodeString &text)
{
	closeBox();
	box = MessageBoxCancel(TheGameText->fetch("GUI:EndOnlineLobby"), text, requestCancel);
}

void OnlineConnectDialog::fail(const UnicodeString &heading, const UnicodeString &reason)
{
	closeBox();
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
