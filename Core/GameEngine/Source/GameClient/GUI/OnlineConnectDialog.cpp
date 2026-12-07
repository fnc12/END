// GeneralsX @feature fnc12 07/12/2026 END online: the "Connecting..." step of the main menu's Online button
// (GameClient/OnlineConnectDialog.h).

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/OnlineConnectDialog.h"

#include "GameClient/GameText.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/MessageBox.h"
#include "GameNetwork/OnlineRelay.h"

namespace
{
	// The message box's Cancel button calls a plain function.
	Bool cancelRequested = FALSE;

	void requestCancel()
	{
		cancelRequested = TRUE;
	}
}

void OnlineConnectDialog::open(const UnicodeString &nickname)
{
	cancelRequested = FALSE;
	opened = TRUE;
	if (!TheOnlineRelay.available())
	{
		MessageBoxOk(TheGameText->fetch("GUI:EndOnlineLobby"), UnicodeString(L"This build of the game cannot play online."), nullptr);
		opened = FALSE;
		return;
	}
	const std::string url = TheOnlineRelay.serverUrl();
	TheOnlineRelay.connect(url, nickname);
	UnicodeString text(L"Connecting to ");
	text.concat(TheOnlineRelay.toUnicode(url));
	text.concat(L"...");
	box = MessageBoxCancel(TheGameText->fetch("GUI:EndOnlineLobby"), text, requestCancel);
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
		TheOnlineRelay.disconnect();
		return OnlineConnectOutcome::cancelled;
	}
	TheOnlineRelay.update();
	if (TheOnlineRelay.isReady())
	{
		closeBox();
		opened = FALSE;
		return OnlineConnectOutcome::connected;
	}
	if (TheOnlineRelay.hasFailed())
	{
		closeBox();
		opened = FALSE;
		UnicodeString text(L"Could not join the online lobby.\n\n");
		text.concat(TheOnlineRelay.failureMessage());
		TheOnlineRelay.disconnect();
		MessageBoxOk(TheGameText->fetch("GUI:EndOnlineLobby"), text, nullptr);
		return OnlineConnectOutcome::failed;
	}
	return OnlineConnectOutcome::waiting;
}

Bool OnlineConnectDialog::isOpen() const
{
	return opened;
}

void OnlineConnectDialog::closeBox()
{
	if (box != nullptr)
	{
		TheWindowManager->winDestroy(box);
		box = nullptr;
	}
}
