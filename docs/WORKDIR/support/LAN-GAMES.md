# LAN games: how they work, how they are tested, what an online lobby will need

Status 07/12/2026. The network code is EA's (`Core/GameEngine/Source/GameNetwork/`) with GeneralsX's
cross-platform fixes; this page records what was checked for END's maps (the `.endmap` of "Straight to Hormuz", until 07/12/2026 "Strait of Hormuz")
and the facts a future online lobby or relay will build on.

## The two layers

| Layer | Code | Port | Transport |
|---|---|---|---|
| Lobby (game list, join, options, accept, start) | `LANAPI` (`LANAPI.cpp`, `LANAPIhandlers.cpp`, `LANAPICallbacks.cpp`) | UDP 8086 | broadcast to every adapter's subnet broadcast address for discovery (`MSG_REQUEST_LOCATIONS`, `MSG_GAME_ANNOUNCE`, `MSG_LOBBY_ANNOUNCE`), straight to each player's address once in a game |
| Game (commands, frames, CRCs, the map file) | `Network`, `ConnectionManager`, `Transport` | UDP 8088 (`NETWORK_BASE_PORT_NUMBER`) | unicast; most commands go through the host (the "packet router", slot 0), a few go straight to every peer (`CommandRequiresDirectSend`: load complete, start timeout, the map file, its announce and progress, disconnect votes, frame resend requests) |

- Players are identified by their **IPv4 address** (the lobby takes the sender of each packet as the player; a game
  slot holds an address and the port 8088). Two players behind one public address, or a packet that reaches the host
  from another address than the one the player announced, break this.
- **Which address a player plays on**: the LAN lobby takes the address chosen in Options ("LAN IP"), else the
  first address of `IPEnumeration` (`LanLobbyMenuInit`), and the Options menu saves that first address as the
  choice the first time it opens. Since 07/12/2026 the first address is the one of the default route
  (`GameNetwork/LanAdapterOrder.h`); before, it was the numerically lowest, i.e. a VirtualBox/Parallels/VMware/Docker
  adapter whenever the machine had one (the owner's gaming PC has `IPAddress = 192.168.56.1`, VirtualBox's, saved in
  its Options.ini). An address saved before stays chosen: such a player picks the LAN's address in Options. On
  Windows the lobby socket is bound to that address; on macOS and Linux to all addresses (`INADDR_ANY`).
- **The system asks first.** macOS shows "Allow ... to find devices on local networks?" the first time the lobby
  sends; without Allow nothing is found. Windows Defender Firewall asks the same for a new game folder (the PC's
  Wi-Fi is a "Public" network, where an unanswered prompt means blocked); the stock Steam games have rules, END's
  folder has none until the player allows it.
- **Direct join**: "Network" > Direct Connect asks a host at an address for its game (`MSG_REQUEST_GAME_INFO`); any
  LAN host answers it, so a game can be joined without broadcasts (tested: the 4-player CI game joins this way).
- **Map transfer**: a joiner without the map gets it from the host over the game connection before loading
  (`DoAnyMapTransfers`); an `.endmap` is one file (mask `0x81`), at most 16 MB, checked before it is written
  (`EndMapReader`, and its identity must equal the announced `MC`/`MS`). Hormuz is 1.9 MB; on the LAN here it took a few seconds.

## For a future online lobby or relay

- Everything above runs over two UDP ports and trusts source addresses. Through NAT the host must be reachable
  on 8088 by every player and every player by the host and by every other player (the direct sends). A relay
  that gives each player a stable, unique address and port (or a virtual address in a tunnel) and forwards both
  ports would let the game code stay as it is; replacing the lobby layer (8086) by the online lobby leaves the
  game layer (8088) as the part that has to cross NAT.
- The lobby's start message (`MSG_GAME_START`) is sent once, unreliably; with a start countdown
  (`MultiplayerSettings` StartCountdownTimer, 5 s in the stock data) the timer messages repeat it. A lossy link
  needs the countdown.
- The map transfer is a burst of a 2 MB file through the reliable layer of the game connection; over a relay
  with less bandwidth it takes longer (the host gives up after two minutes).

## Tests

- **Headless LAN games** (`-lanTest`, `Core/GameEngine/Include/Common/LanTest.h`): each game instance runs the
  lobby (host: create the game, pick the map, fill computer slots, wait for the humans, press Start; join: find
  the game by broadcast or `-lanTestJoinIP`, accept), then the game on the real network code, and prints its logic
  CRC every n frames (`LAN_TEST crc frame=... crc=...`), whether the network saw a CRC mismatch, whether the map
  was transferred and the map identity it read. `-lanTestBot` makes the local player build units and attack-move
  through the message stream, so human commands cross the network too. It also prints its memory
  (`LAN_TEST memory when=lobby|loaded|end slim=yes|no resident_mb=... peak_mb=...`).
- **Slim headless games** (13/12/2026, `GlobalData::isHeadlessSlim`): `-headless` skips the data only drawing uses
  (the terrain's tile pixels), keeps 8 frames of deep CRC history instead of 64, and `-headlessFullData` loads
  everything as a windowed game does. A slim game simulates exactly as a full one: the tests below put full-data
  players next to slim ones and require equal CRCs.
- `scripts/qa/network/run-lan-tests-linux.sh` (CI, Linux job of the cross-platform workflow): Docker containers on
  one bridge network, one per player; the Hormuz map with 2 humans + 2 computers (broadcast lobby; the joiner
  loads the full data), 4 humans (direct join; the third loads the full data), 2 humans + an observer + a computer.
- Across machines: start one instance per machine with `-lanTestLocalIP <the LAN address>`; compare the
  `LAN_TEST crc` lines.
- **The bot host** (`-lanTestSignIn`, same header): a headless host in the real online lobby that people play
  against. It signs in with the refresh token in `<user data>/EndOnlineSignIn.json` (the game's own sign-in file,
  rotated on every use; one user data folder per bot process), hosts as "[BOT] 1v1 Hard AI", fills a computer
  slot, watches as an observer, waits for the humans (`-lanTestTimeout 0`: for ever) and plays until one side has won
  (`-lanTestFrames 0`, `LAN_TEST game_over ...`) or no human player is left (all left, surrendered or were
  dropped: `LAN_TEST game_end reason=no_humans ...`, 13/12/2026). `-lanTestSignIn telegram|apple|google` signs in once without a
  window: it prints the login's links and polls until somebody confirms. The bot must be the same build as the
  players (the relay's rooms are per build). `scripts/qa/online/run-bot-host-test-macos.sh` checks it against a local
  development END server (the human surrenders; the human vanishes; the 2v2 and FFA rooms; no stored token; the
  human leaves an FFA or 1v1 game early and the bot must end it within seconds).
- **The bot pool's rooms** (`-botRoom <1v1|2v2|ffa>-<easy|medium|hard>`, 13/12/2026, `Common/BotRoomConfiguration.h`):
  one option for a whole room. The bot is a **dedicated host** (`GameInfo::hasDedicatedHost`, "DH=Y" in the game
  options): it is still a network peer that runs the lockstep simulation as an observer in slot 0, but no list of
  players shows it: the game options' slot rows, the lobby's game info, the diplomacy window and the score screen
  leave it out, and a map gets one slot more for it (it takes no start position, so FFA has the person and three
  computers on the 4-player Hormuz map). The lobby lists the room by its title made of the slots,
  "[BOT] vs Hard AI · 1v1 · Straight to Hormuz" (`LANGameInfo::getListedName`, `Common/BotRoomName.h`); the host's
  own player name, which the LAN protocol keeps to 20 characters, is "[BOT] 1v1 Hard AI". The person joins the first
  open slot (slot 1, before the computers); in 2v2 the host puts the person on team 1 with a computer ally and the
  two other computers on team 2 (`-lanTestSlots "Observer;::1;Random:0:1;Random:0:2;Random:0:2"`: an empty field is
  left to the player). The pool on the VPS keeps one open room of each kind: `docs/HOWTO/END-BOT-POOL.md`.

## Results of 07/12/2026

| Game | Where | Frames | Result |
|---|---|---|---|
| 2 humans + 2 hard computers | Linux, Docker | 12000 | in sync (40 CRCs), the computer built ships and took shipyards |
| 4 humans with orders (`-lanTestBot`) | Linux, Docker | 6000 | in sync, three joiners got the map |
| CI set (2+2 broadcast, 4 by address, observer) | Linux, Docker | 3000 / 1500 / 1500 | 30 of 30 checks |
| macOS host + Linux joiner | real LAN | 3000 | map transferred, 30 CRCs equal |
| Windows host + macOS + Linux joiners + a computer | real LAN | 3000 | maps transferred, 30 CRCs equal on the three |
| macOS host + Windows + Linux joiners + a hard computer | real LAN | 12000 | maps transferred, 40 CRCs equal on the three, ships built |
| windowed macOS host (gui-sandbox VM, real lobby menus) + macOS joiner | VM network | 3000 | 30 CRCs equal; screenshots of the lobby and the game |

Before the fix of `ConnectionManager::getFileTransferProgress` no game with a macOS or Linux host and a joiner
without the map started: the host gave the transfer up after two minutes and the joiner stalled at frame 30.
In the Parallels Windows VM the windowed game draws no terrain texture (also on Tournament Desert) and on Hormuz
it then stops at load with an integer division by zero (`WorldHeightMap::getUVForTileIndex`,
`TEXTURE_WIDTH/m_terrainTexHeight` with a height of 0 after `TerrainTextureClass::update` refused the texture);
headless it does not happen; a windowed game on a real Windows GPU was not tried here.
