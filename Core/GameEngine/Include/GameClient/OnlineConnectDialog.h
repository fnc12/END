// GeneralsX @feature fnc12 07/12/2026 END online: the "Connecting..." step of the main menu's Online button.

#pragma once

#include "GameClient/OnlineConnectOutcome.h"
#include "Lib/BaseType.h"

class GameWindow;
class UnicodeString;

// Signs the player in (end_online::SignInFlow: the stored sign-in, or Telegram in the system browser),
// then connects TheOnlineRelay (GameNetwork/OnlineRelay.h) to the configured server with the account's
// access token, showing a message box with Cancel meanwhile. The menu calls update() every frame: once
// the server welcomes the game the box closes and the menu opens the LAN lobby (with the account's
// name); when it fails the box says why (the server's own words when it refused) and the relay is closed.
class OnlineConnectDialog
{
public:
	void open();

	OnlineConnectOutcome update();

	Bool isOpen() const;

private:
	enum class Stage
	{
		signingIn,
		connecting,
	};

	// The box for the sign-in's current step (redrawn only when the step changes).
	void showSignInStep();

	void showBox(const UnicodeString &text);

	void fail(const UnicodeString &heading, const UnicodeString &reason);

	void closeBox();

	GameWindow *box = nullptr;
	Bool opened = FALSE;
	Stage stage = Stage::signingIn;
	Int shownSignInState = -1;
};
