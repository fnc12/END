// GeneralsX @feature fnc12 07/12/2026 END online: the "Connecting..." step of the main menu's Online button.

#pragma once

#include "GameClient/OnlineConnectOutcome.h"
#include "Lib/BaseType.h"

class GameWindow;
class UnicodeString;

// Connects TheOnlineRelay (GameNetwork/OnlineRelay.h) to the configured server with the player's LAN
// name, showing a message box with Cancel meanwhile. The menu calls update() every frame: once the
// server welcomes the game the box closes and the menu opens the LAN lobby; when it fails the box says
// why (the server's own words when it refused) and the relay is closed.
class OnlineConnectDialog
{
public:
	void open(const UnicodeString &nickname);

	OnlineConnectOutcome update();

	Bool isOpen() const;

private:
	void closeBox();

	GameWindow *box = nullptr;
	Bool opened = FALSE;
};
