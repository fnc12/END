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

## Signing in

The first time, Online Lobby opens the system browser on the server's sign-in page
(`https://lobby.endrts.com/login`, which goes on to `https://endrts.com/login`): sign in with Telegram there,
and the page sends you back to the game. The game remembers the sign-in (for 30 days after the last use) and
signs in by itself from then on. Your name in the online lobby is your Telegram name; it cannot be changed in the
lobby (the LAN name stays as it was for LAN games).

How it works (the server's `docs/sign-in.md` has the details): the game listens once on `127.0.0.1` at a port
the system picks and opens the page with a PKCE challenge and a random state; after Telegram, the page goes to
`http://127.0.0.1:<port>/callback` with a one-time code, which the game exchanges (with the PKCE verifier) for an
access token for the relay and a refresh token. The refresh token is in `EndOnlineSignIn.json` in the user data
folder (readable by you only on macOS and Linux); delete that file to sign out on this computer.

A test server (`deploy/end-server.development.json`) shows a name field on its sign-in page instead of a real
account. The headless online test (`-lanTest` with `-onlineServer`) still uses the test login with its LAN name,
which only a test server accepts.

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
- The relay messages: `Tests/Catch2/end_online_protocol_tests.cpp`; the sign-in's PKCE, addresses, loopback
  listener (real sockets on 127.0.0.1), token answers and refresh token file:
  `Tests/Catch2/end_online_sign_in_tests.cpp`.

Builds without online play: iOS and the browser build (the Online Lobby button says so).
