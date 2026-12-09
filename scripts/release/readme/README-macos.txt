END - Empires Never Die
{VERSION_TEXT} for macOS (Apple Silicon)

END is a free, open-source engine and mod for Command & Conquer Generals Zero Hour.
It does not include the game: you play with your own copy of Zero Hour.

WHAT YOU NEED
- A Mac with Apple Silicon (M1 or newer), {MACOS_MINIMUM} or newer.
- Command & Conquer Generals Zero Hour from your own Steam account (app 2732960).

1. GET THE GAME DATA (once)
END looks for Zero Hour by itself in:
- ~/GeneralsX/GeneralsZH
- Steam for Windows inside CrossOver or Whisky (any Steam library there)
- ~/Library/Application Support/Steam
If you have none of these, double-click "Get Zero Hour data.command". It asks
for your Steam user name and downloads your copy with Valve's steamcmd tool
into ~/GeneralsX/GeneralsZH. It needs steamcmd: brew install --cask steamcmd
(see https://brew.sh for Homebrew).

2. INSTALL END
Drag END.app to your Applications folder.

3. FIRST START
END is not signed with an Apple Developer ID, so macOS blocks the first start.
- Double-click END.app. macOS says it cannot check it. Click Done.
- Open System Settings > Privacy & Security, scroll down, click "Open Anyway"
  next to END, and confirm.
Or, in Terminal, remove the download quarantine once:
    xattr -dr com.apple.quarantine /Applications/END.app
After that END starts like any app.

PLAY THE NEW MAP
In the main menu choose Skirmish (or Network for a LAN game). In the map list,
under the official maps, pick "Straight to Hormuz". It ships with END.

PLAY ONLINE (ONLINE LOBBY)
In the main menu choose Multiplayer, then ONLINE LOBBY. END connects to its
own server (lobby.endrts.com). The first time, it asks you to sign in:
1. Click SIGN IN WITH TELEGRAM.
2. Click OPEN TELEGRAM and press Start in the chat with the END bot
   (@endrts_bot), or click COPY LINK and open the link in your browser.
3. The game opens the online lobby as soon as Telegram confirms.
Your name in the lobby is your Telegram name. END remembers the sign-in on
this computer; SIGN OUT next to your name in the lobby forgets it.
LAN games (Multiplayer, NETWORK) need no sign-in.

IF END CANNOT FIND THE GAME
A message says so. Get the data (step 1), or start END from Terminal with
the game folder, the one with INIZH.big:
    CNC_GENERALS_ZH_PATH="/path/to/Zero Hour" /Applications/END.app/Contents/MacOS/run.sh

YOUR FILES
Saves, replays, options and your own maps:
~/Library/Application Support/GeneralsX/GeneralsZH

VERSION
The main menu shows the version in its corner. Saves and replays record it.
Please name it when you report a problem.

Source code and help: https://github.com/fnc12/END
License: GPL v3. Command & Conquer is a trademark of Electronic Arts.
END is not made or endorsed by EA.
