# The END bot pool: rooms against the computer, always open

The online lobby always has rooms where one person can play against the computer at once, whatever the time:

| Room (`-botRoom`) | Lobby title | Who plays |
|---|---|---|
| `1v1-easy`, `1v1-medium`, `1v1-hard` | `[BOT] vs Hard AI · 1v1 · Straight to Hormuz` | you against one computer |
| `2v2-easy`, `2v2-medium`, `2v2-hard` | `[BOT] vs Medium AI · 2v2 · Straight to Hormuz` | you and a computer ally (team 1) against two computers (team 2) |
| `ffa-easy`, `ffa-medium`, `ffa-hard` | `[BOT] vs Medium AI · FFA · Straight to Hormuz` | you against three computers, each on its own |

The map is Straight to Hormuz unless the pool's `map` says otherwise.

## How a bot room works

- **The host:** each room is hosted by a headless END process, the game's `-botRoom <room>` (Common/LanTest.h). It signs
  in as a bot account and joins the relay. It hosts the room as a **dedicated host**: its own slot is an observer
  slot, and the room is marked `DH=Y` in its options. The person and the computers are the players, and the host is
  nobody's player.
- **What players see:** every client hides the host's slot (in game options, the lobby's game info, the diplomacy
  window and the score screen). The lobby lists the room by the title built from its seats and map, not by the host's
  name. Slots the room does not need are closed. The person who joins gets the free slot, and in 2v2 is put on team 1.
- **During the game:** the host still runs the simulation (lockstep: every machine does) and is checked in the CRC
  comparisons like any player. It plays until one side has won, or until no person is left in the game: once every
  human player has left, surrendered (defeated) or been dropped by the network's disconnect manager, it prints
  `LAN_TEST game_end reason=no_humans ...` and exits, and the pool counts the slot free. In 1v1 the computer wins at
  once; in FFA and 2v2 the computers would otherwise fight on for nobody (before 13/12/2026 such a game ran for 1.5
  hours on the VPS).
- **The backstop:** the pool ends any game still running after `game_max_hours` (default 3).

`scripts/qa/online/run-bot-host-test-macos.sh` plays all of this through a development server: 1v1, 2v2, FFA, the
person vanishing, the person leaving an FFA or 1v1 game early (surrendering, or killed), and a bot with no sign-in.

## The pool on the VPS (`ssh generals`)

`scripts/server/bot-pool/`:

| File | What it is |
|---|---|
| `end_bot_pool.py` | The supervisor (Python 3 standard library). For every room in `pool.json` exactly one room is OPEN. When a person's game starts, a replacement room opens at once. Games in progress are capped (`max_games`, default 6): at the cap the open rooms close, and they reopen when a game ends. A game longer than `game_max_hours` (default 3, 0: no limit) is ended. Each process runs at `nice 19` with `-headless -noaudio`, with its own account folder as `-userDataDir`. It writes `logs/status.json` and per-process logs (kept 7 days). |
| `end-bot-pool.service` | The systemd unit (`Restart=always`). It runs as the system user `endbot`, never as fnc, whose home holds the CI secrets. Limits: 300 % CPU, `MemoryMax=5G`, read-only system except `accounts/` and `logs/`. |
| `pool.example.json` | The configuration: rooms `1v1-easy`, `1v1-medium`, `1v1-hard`, `2v2-medium`, `ffa-medium`, `max_games` 6. |
| `make-bot-runtime-linux.sh` | Packs a Linux build into a runtime for `/srv/end-bots/runtime/current` (details below). |
| `run-end-bot.sh` | Starts one bot from a runtime. |
| `deploy-bot-runtime.sh` | Copies a runtime to the VPS and makes it current, without a restart. Runs as fnc. |

The runtime contains the game, `generalsx.big`, the release's `EndMaps.big`, and every library the game loads,
including glibc and its loader. It needs this because the builder image is Ubuntu 26.04 (glibc 2.43) and the VPS
is Ubuntu 24.04 (glibc 2.39). `bin/END`'s interpreter is set with patchelf to
`/srv/end-bots/runtime/current/lib/ld-linux-x86-64.so.2`, so the runtime only works from that path. Starting the
game through the loader explicitly would break the game's search for its archives next to `/proc/self/exe`.

Layout:

```
/srv/end-bots/                 fnc:endbot 2750
  pool.json                    the configuration (fnc edits it; sudo systemctl reload end-bot-pool)
  pool/end_bot_pool.py         the supervisor (deploy-bot-runtime.sh updates it)
  runtime/current -> end-bot-runtime-<version>-<commit>/   the build the bots run (two older ones kept)
  game-data/GeneralsZH/        Zero Hour data (the owner's own copy, never in git)
  game-data/Generals/          Generals data (the same)
  accounts/botNN/              endbot 0700: one bot account session per process (EndOnlineSignIn.json)
  logs/                        endbot:endbot 2770: process logs and status.json
```

## One-time setup (the owner, as root)

1. As fnc, copy the unit, the example configuration and the supervisor to `~/end-bot-pool/`. This was already done
   on 13/12/2026 with
   `scp scripts/server/bot-pool/{end-bot-pool.service,pool.example.json,end_bot_pool.py} generals:end-bot-pool/`.
2. Run on the VPS:

```bash
sudo bash -euo pipefail <<'EOF'
# The system user the bots run as, and fnc in its group (fnc deploys runtimes, reads the logs).
id endbot > /dev/null 2>&1 || useradd --system --user-group --home-dir /srv/end-bots --shell /usr/sbin/nologin endbot
usermod -aG endbot fnc
install -d -o fnc -g endbot -m 2750 /srv/end-bots /srv/end-bots/pool /srv/end-bots/runtime /srv/end-bots/game-data
install -d -o fnc -g endbot -m 2750 /srv/end-bots/game-data/GeneralsZH /srv/end-bots/game-data/Generals
install -d -o endbot -g endbot -m 2770 /srv/end-bots/logs
install -d -o endbot -g endbot -m 0700 /srv/end-bots/accounts
install -o fnc -g endbot -m 0640 /home/fnc/end-bot-pool/end_bot_pool.py /srv/end-bots/pool/end_bot_pool.py
[ -f /srv/end-bots/pool.json ] || install -o fnc -g endbot -m 0640 /home/fnc/end-bot-pool/pool.example.json /srv/end-bots/pool.json
install -o root -g root -m 0644 /home/fnc/end-bot-pool/end-bot-pool.service /etc/systemd/system/end-bot-pool.service

# Bot account sessions: one account, "[BOT] END", with one session per process. A process holds one session; the
# pool needs one per room plus one per game in progress: 5 rooms + 6 games = 11.
E="sudo -u end-server /usr/local/bin/end-server --config /etc/end-server/config.json"
for number in $(seq -w 1 11); do
    folder=/srv/end-bots/accounts/bot${number}
    [ -s "${folder}/EndOnlineSignIn.json" ] && continue
    install -d -o endbot -g endbot -m 0700 "${folder}"
    if [ "${number}" = 01 ]; then
        $E bot create "END" > "${folder}/EndOnlineSignIn.json"
    else
        $E bot session "END" > "${folder}/EndOnlineSignIn.json"
    fi
    chown endbot:endbot "${folder}/EndOnlineSignIn.json"
    chmod 0600 "${folder}/EndOnlineSignIn.json"
done

# fnc may restart, reload and look at the pool without a password (nothing else).
cat > /etc/sudoers.d/end-bot-pool <<'SUDOERS'
fnc ALL=(root) NOPASSWD: /usr/bin/systemctl restart end-bot-pool, /usr/bin/systemctl reload end-bot-pool, /usr/bin/systemctl start end-bot-pool, /usr/bin/systemctl stop end-bot-pool, /usr/bin/systemctl status end-bot-pool
SUDOERS
chmod 0440 /etc/sudoers.d/end-bot-pool
visudo -cf /etc/sudoers.d/end-bot-pool

systemctl daemon-reload
systemctl enable end-bot-pool
echo "Set up. Copy the game data and deploy a runtime, then: sudo systemctl start end-bot-pool"
EOF
```

Bot accounts come from end-server's `bot create` and `bot session` commands. The end-server repository's
`docs/bots.md` describes them:

- the server adds the "[BOT] " prefix to the name;
- a session lasts 30 days from its last refresh, and every bot sign-in refreshes it (the pool reopens a room nobody
  joined after `room_max_hours`, 6 by default);
- the commands refuse to print to a terminal.

Each process has a folder of its own because the refresh token rotates on every sign-in. If you raise `max_games`
or add rooms, mint more sessions for new `botNN` folders with the same loop.

3. **The game data**, from the owner's own installation. Never commit it or put it in any repository. As fnc, no root
   needed, from the Mac:

```bash
rsync -rtL --delete --info=progress2 --chmod=D2750,F0640 \
    --exclude='*.exe' --exclude='*.dll' --exclude='*.DLL' --exclude='*.bik' --exclude='*.log' \
    --exclude='*.dxvk-cache' --exclude='.DS_Store' --exclude='MSS/' --exclude='*.bmp' --exclude='*.doc' \
    --exclude='generalsx.big' --exclude='EndMaps.big' \
    ~/GeneralsX/GeneralsZH/ generals:/srv/end-bots/game-data/GeneralsZH/
rsync -rtL --delete --info=progress2 --chmod=D2750,F0640 \
    --exclude='*.exe' --exclude='*.dll' --exclude='*.DLL' --exclude='*.bik' --exclude='*.log' \
    --exclude='*.dxvk-cache' --exclude='.DS_Store' --exclude='MSS/' --exclude='*.bmp' --exclude='*.doc' \
    --exclude='generalsx.big' --exclude='EndMaps.big' \
    ~/GeneralsX/Generals/ generals:/srv/end-bots/game-data/Generals/
```

   That is about 2.5 GB in total. It copies the `.big` archives, `Data/` (with `Data/Scripts/*.scb` and
   `Scripts.ini`, which `run-end-bot.sh` links into the working folder) and the `.dat` files. END's own archives
   (`generalsx.big`, `EndMaps.big`) are left out: they come with the runtime, and a stale copy next to the data would
   change the INI checksum, putting the bots in another room of the relay.

4. Deploy a runtime (next section). Then run `sudo systemctl start end-bot-pool`. To check it:

```bash
systemctl status end-bot-pool
cat /srv/end-bots/logs/status.json
journalctl -u end-bot-pool -f
```

## On every release: the bots must run the released build

The relay puts players in a room by their game version, `END-<commit 12>-<INI checksum>`. Only identical builds meet.
After every release, deploy the release's commit to the bots, or the lobby shows players no bot rooms.

1. Build the release commit for Linux in the builder image. On casablanca (CI data under `/mnt/data/ci/`, at most
   16 GB, 4 CPUs, nice 19):

```bash
docker run --rm --memory=16g --memory-swap=16g --cpus=4 -v "$PWD:/src" -w /src generalsx/linux-builder:latest bash -c '
  nice -n 19 cmake --preset linux64-deploy -DRTS_BUILD_GENERALS=OFF -DRTS_BUILD_CORE_TOOLS=OFF \
      -DRTS_BUILD_ZEROHOUR_TOOLS=OFF -DRTS_BUILD_GENERALS_TOOLS=OFF &&
  nice -n 19 cmake --build build/linux64-deploy --target z_generals -j 4'
```

2. Pack it with the release's own `EndMaps.big` (from the release archive). Do not use a newer one: the map CRCs
   must match the players'.

```bash
docker run --rm --memory=16g --cpus=4 -v "$PWD:/src" -v "$HOME/release:/release" -w /src generalsx/linux-builder:latest \
    nice -n 19 scripts/server/bot-pool/make-bot-runtime-linux.sh build/linux64-deploy /release/EndMaps.big out \
    /srv/end-bots/runtime/current
```

3. Deploy as fnc: `scripts/server/bot-pool/deploy-bot-runtime.sh out/end-bot-runtime-<version>-<commit>.tar.gz`.
   The script checks that the runtime loads on the VPS, then moves `runtime/current` to it. The pool closes its open
   rooms of the old build and opens them again with the new one. Games in progress finish on the old build.
   - If `end_bot_pool.py` changed, the script says so. Then run `sudo systemctl restart end-bot-pool`, which ends
     games in progress.
   - To roll back: `ln -sfn <older runtime folder> /srv/end-bots/runtime/current.new && mv -T
     /srv/end-bots/runtime/current.new /srv/end-bots/runtime/current`.

## Cost

Measured 13/12/2026 on casablanca (i9-14900K) with docker stats, in the Linux LAN test "two" (2 humans and 2
computers on Hormuz, 3148 frames in 120 s):

- **A waiting room:** about 175 MB of memory and no CPU to speak of.
- **A game:** about 450 MB of memory. CPU is a burst of one full core while the map loads (a few seconds), then
  typically 1-25 % of one core, with peaks up to 60 %. Every machine of the game simulates the computers, the host
  too.
- **On the Mac:** the bot process of the bot-host test (arm64) used 210-490 MB of memory and one core at its peaks.

Since 13/12/2026 a headless game is slim (`GlobalData::isHeadlessSlim`): it skips the terrain's tile pixels (only
drawing needs them), allocates the memory pools' blocks only when used and keeps 8 frames of deep CRC history
instead of 64. Same measurement (Hormuz, 10 minutes of play): **a waiting room about 95 MB, a game about 176 MB**
(PSS 165 MB; the old build 194 and 479 MB); on the Mac 101 MB in the room, 145-160 MB in a game. The simulation is the same: the LAN tests and
the bot-host test put a full-data player (`-headlessFullData`) next to slim ones and require equal CRCs.

With the default pool (5 open rooms, at most 6 games) that is about 5 x 95 MB + 6 x 175 MB, roughly 1.5 GB (it
was 3.6 GB before the slim mode), and one to two cores in play. That fits the unit's `MemoryMax=5G` and `CPUQuota=300%` on the VPS's 4 cores and 7.9 GB.
Lower `max_games` if end-server or Woodpecker need more.
