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

Signing in is a step of its own, in windows of its own:

1. **Online Lobby** with a stored sign-in goes straight to the lobby. Without one, a window asks how to sign in:
   one button for each way the server offers (**SIGN IN WITH TELEGRAM**, **SIGN IN WITH APPLE**, **SIGN IN WITH
   GOOGLE**; the game asks the server, `/auth/providers`) and **CANCEL**. With more than one, the buttons stand one
   under another.
2. **SIGN IN WITH TELEGRAM** opens a second window with two ways:
   - **OPEN TELEGRAM**: the Telegram app opens the chat with the END bot (`tg://resolve?domain=endrts_bot&start=...`;
     without the app, `https://t.me/endrts_bot?start=...`, Telegram Web or the page that offers the app). Press
     Start there; the bot answers "You are signed in to END" (in Russian for a Russian Telegram). The game shows
     "Waiting for confirmation in Telegram..." meanwhile and opens the lobby as soon as the bot confirms.
   - **COPY LINK**: the browser link (`https://lobby.endrts.com/login?n=...`, shown in the window) goes onto the
     clipboard, for when the default browser does not take the hand-off: paste it into any browser and sign in
     with Telegram's widget there.
3. **SIGN IN WITH APPLE** or **SIGN IN WITH GOOGLE** opens a window of its own with the link
   (`https://lobby.endrts.com/login?n=...`) and two ways:
   - **OPEN BROWSER**: the system browser opens the link; the server sends it on to Apple's or Google's sign-in page.
     After you sign in there, the page says "You are signed in to END as <name>. Go back to the game." The game
     shows "Waiting for you to sign in in the browser..." meanwhile (with COPY LINK still there) and opens the lobby
     by itself.
   - **COPY LINK**: the link goes onto the clipboard: paste it into any browser, also on another computer or a phone.
4. In the online lobby, **SIGN OUT** (next to your name) forgets the sign-in on this computer and ends that session
   on the server; the next Online Lobby asks again. The online lobby is titled ONLINE LOBBY and has no DIRECT
   CONNECT (that joins an address on your own network). Names are shown whole up to 20 letters.

CANCEL or Esc closes any of these windows and ends the sign-in. The game remembers the sign-in for 30 days after
the last use. Your name in the online lobby is your Telegram, Apple or Google name (Apple tells it only at the
first sign-in; the account keeps it); it cannot be changed in the lobby (the LAN name
stays as it was for LAN games).

How it works (the server's `docs/sign-in.md` has the details): one login with one PKCE verifier. The game asks the
server for a bot login (`/auth/telegram/start`, with the PKCE challenge, a random state and its loopback address on
`127.0.0.1`); the server gives a nonce, the bot's start parameter. The Telegram way: the bot's webhook marks the
nonce confirmed and the game, polling `/auth/telegram/poll` every 2 seconds with the verifier, gets the tokens. The
browser way: the short link is the same login with Telegram's widget, which ends on
`http://127.0.0.1:<port>/callback` with a one-time code the game exchanges with the verifier. Apple and Google: the
game asks for a login (`/auth/apple/start` or `/auth/google/start`, with the PKCE challenge, no loopback), the
browser goes through the server to the provider and back to the server, which checks the provider's answer itself,
and the game polls `/auth/poll` with the verifier. Every way the game
gets an access token for the relay and a refresh token, kept in `EndOnlineSignIn.json` in the user data folder
(readable by you only on macOS and Linux). The windows: `GameClient/OnlineSignInWindows.h`; the flow:
`end_online::SignInFlow`.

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
  `Tests/Catch2/end_online_sign_in_tests.cpp`; the bot sign-in's links, server answers and poll timing:
  `Tests/Catch2/end_online_bot_sign_in_tests.cpp`; the sign-in windows, Esc in each, and their English and
  Russian words: `Tests/Catch2/online_sign_in_windows_tests.cpp`.
- Against a test server with a test bot token, the server's `tools/relay_probe.py telegramstart <relay> <token
  file> <nonce>` posts the update Telegram would send when the player presses Start (the nonce is in the link
  COPY LINK puts on the clipboard).

Builds without online play: iOS and the browser build (the Online Lobby button says so).
