// GeneralsX @feature fnc12 07/12/2026 END online: the "Connecting..." step of the main menu's Online button.
// GeneralsX @feature fnc12 09/12/2026 Signing in is the player's own step in windows of its own (OnlineSignInWindows).

#pragma once

#include "Common/UnicodeString.h"
#include "GameClient/OnlineConnectOutcome.h"
#include "GameClient/OnlineSignInWindows.h"
#include "Lib/BaseType.h"

class GameWindow;

// Online Lobby: signed in already (a stored refresh token the server still takes) goes straight to the lobby;
// otherwise the sign-in windows (GameClient/OnlineSignInWindows.h): SIGN IN WITH TELEGRAM, then OPEN TELEGRAM (the bot's
// chat in the app) or COPY LINK (the browser), then waiting for the confirmation. Signed in, TheOnlineRelay
// (GameNetwork/OnlineRelay.h) connects with the account's access token. The menu calls update() every frame: once the
// server welcomes the game the window closes and the menu opens the LAN lobby (with the account's name); when it fails
// a message says why and the relay is closed. CANCEL or Esc ends it from any window.
class OnlineConnectDialog {
  public:
    void open();

    OnlineConnectOutcome update();

    Bool isOpen() const;

    // The online lobby's SIGN OUT: the stored sign-in is forgotten and the server ends that session.
    static void signOut();

    // The sign-in's words in Russian (OnlineSignInTexts): the game's language, as for GUI:EndOnlineLobby.
    static Bool russianTexts();

  private:
    enum class Stage {
        signingIn,
        connecting,
    };

    // The sign-in's progress into the windows.
    void followSignIn();

    // The player's button (or Esc) of the last frame.
    void handleAction();

    // Redraws the window when what it shows changed.
    void showWindow();

    void showProgress(const UnicodeString& text);

    // `buttonFlags`: MSG_BOX_YES, MSG_BOX_NO, MSG_BOX_CANCEL; labels for Yes and No (empty: not shown).
    // GeneralsX @feature fnc12 12/12/2026 `okLabel`: a third choice on EA's OK button (empty: none); `stacked`: the
    // buttons one under another (the providers).
    void showBox(const UnicodeString& title,
                 const UnicodeString& text,
                 UnsignedShort buttonFlags,
                 const UnicodeString& yesLabel,
                 const UnicodeString& noLabel,
                 const UnicodeString& okLabel = UnicodeString(),
                 Bool stacked = FALSE);

    // EA's message box sized to its words, the browser link and the longer buttons (GameClient/MessageBoxFit.h).
    void fitBox();

    void fail(const UnicodeString& heading, const UnicodeString& reason);

    void closeBox();

    void finishCancelled();

    GameWindow* box = nullptr;
    Bool opened = FALSE;
    Stage stage = Stage::signingIn;
    OnlineSignInWindows signInWindows;
    Int shownRevision = -1;
    UnicodeString progressText;
    Bool stackButtons = FALSE;
};
