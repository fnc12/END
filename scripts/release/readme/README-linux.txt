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
Without Steam on this PC, run ./get-zero-hour-data.sh: it asks for your Steam
user name and downloads your copy with Valve's steamcmd tool into
~/GeneralsX/GeneralsZH (sudo apt install steamcmd).

2. INSTALL
    tar -xzf END-{VERSION}-linux-x86_64.tar.gz
    cd END-{VERSION}
    ./install.sh
It installs END for your user only. The first time, Flatpak downloads the
runtime END needs from Flathub.

3. START
From your applications menu ("END"), or:
    flatpak run studio.fnc.END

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
A message says so. Get the data (step 1), or name the game folder, the one
with INIZH.big:
    flatpak run --filesystem="/path/to/Zero Hour":ro --env=CNC_GENERALS_ZH_PATH="/path/to/Zero Hour" studio.fnc.END

YOUR FILES
Saves, replays, options and your own maps:
~/.var/app/studio.fnc.END/data/GeneralsX/GeneralsZH

UNINSTALL
    flatpak --user uninstall studio.fnc.END

VERSION
The main menu shows the version in its corner. Saves and replays record it.
Please name it when you report a problem.

Source code and help: https://github.com/fnc12/END
License: GPL v3 (LICENSE.txt). Command & Conquer is a trademark of
Electronic Arts. END is not made or endorsed by EA.
