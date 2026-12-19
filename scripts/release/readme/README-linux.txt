END - Empires Never Die
{VERSION_TEXT} for Linux (x86_64)

END is a free, open-source engine and mod for Command & Conquer Generals Zero Hour.
It does not include the game: you play with your own copy of Zero Hour.

WHAT YOU NEED
- A 64-bit Linux with Flatpak and a Vulkan driver (Mesa or NVIDIA).
  END comes as a Flatpak, so it runs on any distribution.
- Command & Conquer Generals Zero Hour from your own Steam account (app 2732960).

1. GET THE GAME DATA (once)
END looks for Zero Hour by itself in every Steam library of ~/.steam/steam,
~/.local/share/Steam, the Steam Flatpak and the Steam snap (install the game
there with Steam Play / Proton turned on), on other drives under /mnt and
/media, and in ~/GeneralsX/GeneralsZH.
If it finds none, END asks "Where is Zero Hour?" when it starts (see below).

2. INSTALL
    tar -xzf END-{VERSION}-linux-x86_64.tar.gz
    cd END-{VERSION}
    ./install.sh
It installs END and the END Editor (to make maps) for your user only. The
first time, Flatpak downloads the runtimes they need from Flathub.

3. START
From your applications menu ("END", "END Editor"), or:
    flatpak run studio.fnc.END
    flatpak run studio.fnc.END.Editor
The editor finds the END installed with it (its Play button and END's own
maps).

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
END asks "Where is Zero Hour?" when it starts: click "Choose folder..." and
pick the Zero Hour folder (the one with INIZH.big) or the folder it is in.
The Flatpak may then read that folder (your desktop's file chooser grants
it), and END remembers it in ~/.var/app/studio.fnc.END/config/END/Settings.ini
(kept when END is uninstalled, unless you uninstall with --delete-data).
If you move or rename the game's folder later, END says it can't find the
Zero Hour files there: show it the new folder.

YOUR FILES
Saves, replays, options and your own maps:
~/.var/app/studio.fnc.END/data/GeneralsX/GeneralsZH

UNINSTALL
    flatpak --user uninstall studio.fnc.END studio.fnc.END.Editor

VERSION
The main menu shows the version in its corner. Saves and replays record it.
Please name it when you report a problem.

Source code and help: https://github.com/fnc12/END
License: GPL v3 (LICENSE.txt). Command & Conquer is a trademark of
Electronic Arts. END is not made or endorsed by EA.
