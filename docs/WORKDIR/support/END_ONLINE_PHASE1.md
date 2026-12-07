# END online, phase 1: the LAN lobby and game through our relay server

Date: 07/12/2026. Owner's decision: our own server and protocol; the stock LAN lobby and LAN game carried
through it (option B of the lobby study). The server is a private repository (`fnc12/end-server`); this
repository has only the game's side. How to play and test: `docs/HOWTO/PLAYING_ONLINE.md`.

## How it is built

- **Server** (private): C++20, libhv (one event loop), SQLite through sqlite_orm. One WebSocket per player at
  `/relay`; the first message is a hello with the build's key and the sign-in. Rooms are keyed by the build
  (`END-<12 digits of the commit>-<INI checksum>`), so builds that would desync never meet. Room *n* is the
  virtual LAN `10.(n/256).(n%256).0/24`; the server writes every datagram's source address itself. Limits per
  connection (datagrams, bytes, broadcasts, unread backlog), per address, hello and idle timeouts, a message
  size cap inside libhv (patched: it had none). Sign-in is pluggable (`Authenticator`); only a development login
  exists, refused by a production configuration. A test-only impairment (delay, jitter, TCP-like stalls) is
  built in. systemd unit, Caddy and nginx examples, `/status`, local admin endpoints (kick, ban).
- **Game**: `Core/Libraries/Source/EndOnline` (the messages; `RelayConnection`, a non-blocking libcurl
  WebSocket without a thread of its own) and `GameNetwork/OnlineRelay`: while active, `UDP` (lobby 8086 and
  game 8088) sends and receives through the relay and the LAN interface functions report the virtual address.
  The main menu's Online button replaces the dead Generals Online one (hidden, code kept). `-onlineServer`,
  `EndOnlineServer` in Options.ini, default `wss://lobby.endrts.com/relay`.

## How the game copes with latency (what the code does)

Lockstep with a **packet router** (slot 0, normally the host). Commands of a non-router player go to the
router, which passes them on (a star); a few kinds go directly between players (disconnect votes, file
transfer, keep-alives) — the relay routes any pair. Through the relay a command crosses it twice
(player → relay → router → relay → player).

- **Run-ahead** (frames a command is scheduled ahead): the router recomputes it every 500 ms from the players'
  reported latency: `ceil(mean of the two largest average latencies × 1.1 × frame rate)`, 4 to 64 frames
  (`ConnectionManager::updateRunAhead`). The latency is the time from sending a frame's FRAMEINFO to its first
  ack, averaged over 200 frames. Start: 30 frames.
- **Send grouping**: each connection sends at most every `run-ahead time / 2` (router `/ 4`). The wait is part of
  the measured latency, so run-ahead and grouping feed each other.
- **Stalls**: a frame runs only when every player's commands for it are in; otherwise the game waits; after
  5 s without progress the disconnect screen appears; a player is dropped after 60 s without keep-alives.
- **Retries**: every 2 s; over TCP nothing is lost, so retries happen only after long stalls.
- **Buffers**: `Transport` takes 256 datagrams per update and silently drops the rest. After a TCP stall the
  relay delivers a burst at once, so the game's relay reader stops after 128 datagrams in a row and keeps the
  rest for the next read (no loss). The server itself buffers nothing beyond the socket: holding packets back
  cannot help a lockstep game.

## Measurements

Casablanca (Linux), headless instances each in its own container and network, reaching only the relay;
Hormuz map, every human gives orders (`-lanTestBot`), 1800 frames (60 s). The impairment adds *delay ± jitter*
to every frame the relay sends, so the round trip between two players is about 2 × delay; a *stall* holds a frame
(and the frames behind it) as a lost and resent TCP segment does. "Stalled" is time the game waited for others.

Before the send grouping cap (EA's grouping):

| Game | Round trip | Run-ahead | Input delay | Frames/s | Stalled |
|---|---|---|---|---|---|
| 2 players, no delay | ~1 ms | 4 | 133 ms | 30.0 | 0 s |
| 2 players | 100 ms | 7 | 233 ms | 30.0 | 0.4 s |
| 2 players | 250 ms | 15 | 500 ms | 29.5 | 1.4 s |
| 2 players | 200 ms ± 40, 1% stalls of 300 ms | 13 | 433 ms | 29.2 | 2.1 s |
| 2 players | 500 ms | 29 | 967 ms | 28.0 | 4.0 s |
| 4 players, no delay | ~1 ms | 6 | 200 ms | 28.3 | 2.2 s |
| 4 players, plain LAN (no relay) | — | 4 | 133 ms | 28.4 | 2.0 s |
| 4 players | 150 ms | 23 | 767 ms | 26.9 | 7.1 s |
| 4 players | 150 ms ± 25 | 27–30 | ~950 ms | 27.2 | 5.5 s |
| 4 players | 150 ms ± 25, 0.5% stalls of 400 ms | 33 | 1100 ms | 24.5 | 12 s |

The relay itself adds nothing measurable (4 players without delay: the same frame rate and stalls as a plain
LAN on that machine, whose 2 s of stalls come from four game instances and bots sharing its CPU). Everything
else is the network's delay as the game's own run-ahead logic handles it: games never desynced, nobody was
dropped, maps arrived through the relay every time.

A try: the send grouping capped at one logic frame while online (`Network::processRunAheadCommand`), to break
the feedback. Kept out (reverted), because it did not help where it matters most:

| Game | Round trip | Run-ahead | Frames/s | Stalled |
|---|---|---|---|---|
| 2 players | 100 ms | 5 (was 7) | 30.0 | 0.2 s |
| 2 players | 250 ms | 10 (was 15) | 29.7 | 0.9 s |
| 2 players | 200 ms ± 40, 1% stalls | 10 (was 13) | 28.7 | 3.1 s |
| 2 players | 500 ms | 19 (was 29) | 28.3 | 2.3 s |
| 4 players | 150 ms | 22 (was 23) | 22.1 (was 26.9) | 20 s (was 7 s) |
| 4 players | 150 ms ± 25, 0.5% stalls, garbage | 22 | 20.6 | 27 s |

So with 4 players the run-ahead does not come from the grouping; why the router measures ~0.6 s for a 150 ms
round trip is the next thing to find (the ack path through the router, `ConnectionManager::ackCommand`, is the
suspect). Until then EA's timing stays: it never desynced or dropped anyone in any of these runs.

## Malformed packets (a stranger in the room)

`scripts/qa/online/online_garbage.py` joins the players' room and sends lobby and game packets that pass the
game's transport check (CRC and obfuscation) but carry garbage. Before the fixes every game crashed within
seconds of the start: `NetPacket::readWrapperMessage` copied a 1.2 GB chunk, `DisconnectManager` wrote a vote
into `m_playerVotes[slot]` for any slot. Fixed by checking before reading: `LANMessageSanitizer` (lobby) and
`NetPacketValidator` (game packets and reassembled wrapped commands); two string helpers of the lobby read past
their source and wrote past their buffer. In-game chat and wide character command arguments were sent as
`wchar_t` (2 bytes on Windows, 4 on macOS and Linux), so a Windows player's chat was misread by the others
(and the rest of its packet with it); they cross the network as 16 bits on every platform now. After the fixes 4 players at 150 ms with jitter and stalls played to
the end with equal CRCs under 16 785 garbage packets, 3 players under 24 195.

## Open problems

- **Input delay at high latency** is the game's lockstep design: a command waits for the round trip through the
  router. With the server in Europe, players across the Atlantic will feel 300–500 ms. Options later: the
  server as the packet router (one relay crossing instead of two), a UDP path next to the WebSocket (no TCP
  head-of-line stalls), servers per region.
- **TCP stalls**: a lost segment holds everything behind it for the retransmission time; at 0.5% loss with
  4 players the game lost ~15% of its frame rate. A UDP path would remove that.
- **Trust inside a game**: packets are now well formed, but a player can still send game commands for other
  players' objects (EA's design trusts players; the same on a LAN). The server could check the player id in
  game packets in a later phase.
- **Nicknames** are not bound to accounts yet (the development login); the real sign-in needs the domain.
