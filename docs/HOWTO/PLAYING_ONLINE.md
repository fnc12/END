# Playing online (END relay server)

END plays online through its own relay server: **Multiplayer → Online Lobby** («Онлайн лобби» in Russian) connects to the server and opens
the usual LAN lobby, but the lobby and the game run over the internet. Everybody who connects with the
same build of the game is in the same lobby; there is nothing to forward on the router.

How it works: the game's LAN traffic (lobby on UDP port 8086, game on 8088) goes through one secure
WebSocket to the server, which gives the game an address on a virtual LAN (10.x.y.z) and passes the
packets between the players. Maps (`.endmap`) are sent to players who lack them as on a LAN.

## Server address

In this order:

1. `-onlineServer <url>` on the command line, e.g. `-onlineServer ws://192.168.1.10:8790/relay` for a test
   server on your network;
2. `EndOnlineServer = <url>` in `Options.ini` (in the user data folder);
3. otherwise `wss://lobby.endrts.com/relay`.

The player's name is the LAN name (set in the LAN lobby). Until sign-in with Apple, Google or Telegram
exists, the server accepts any name that is not taken in the lobby (a test login).

## Running a test server

The server is a separate, private project (`fnc12/end-server`); its README has the build, the configuration
and the deployment (systemd, Caddy or nginx for TLS). A local test server:

```bash
end-server --config deploy/end-server.development.json     # ws://<this machine>:8790/relay
```

## Tests

- `scripts/qa/online/run-online-test-linux.sh <game> <maps>`: headless games through a local relay server,
  each in its own container (they share no network but the server), with optional latency, jitter, stalls
  and a stranger spraying malformed packets; checks equal logic CRCs. Details in the script's header.
- Mixed platforms: one headless player each with `run-online-player-macos.sh` (macOS) and
  `run-online-player-windows.ps1` (Windows; in the Parallels VM with the CI's build and the Mac's game data
  through `\\Mac\Home`), against one relay that every machine reaches; compare their `LAN_TEST crc` lines.
- The relay messages: `Tests/Catch2/end_online_protocol_tests.cpp`.

Builds without online play: iOS and the browser build (the Online Lobby button says so).
