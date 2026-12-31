# macOS test replays (re-based)

These are the `macos_*.rep` recordings from
[GeneralsXReplays](https://github.com/fbraz3/GeneralsXReplays) (commit 113cabc,
`GeneralsXZH/Replays`, MIT License, see `LICENSE.GeneralsXReplays`), modified:

- converted from the old 4-byte wide char layout to the retail 2-byte layout
  (`scripts/replays/convert_wchar32_replay.py`);
- their logic CRCs replaced with the ones the build after the GeneralsX merge computes
  (`scripts/replays/rewrite_replay_crc.py`). The player commands are unchanged.

Why: the original recordings were made by an old macOS build whose float trig
(`cosf`, `atan2f`, ...), CRC format (no DeepCRC, `RETAIL_COMPATIBLE_CRC=1`) and headless
particle handling differ from the current code, so they desync from frame 100 on.
They are still needed: `GeneralsReplays/GeneralsXZH/Maps` holds the custom maps.

Re-based again on 17/12/2026 (the owner's Bay of Pigs playtest): a unit on the ground gets hierarchical paths
(`Pathfinder::processHierarchicalCell`), and updates due in the same frame run in the order of their objects' IDs
(`GameLogic.cpp`, `isLowerPriority`), so that a game loaded from a save goes on as the saved one did.

`scripts/qa/replays/run-replay-tests-macos.sh` uses a replay here instead of the
one with the same name in `GeneralsReplays`. Re-base again only after a deliberate
change of the simulation or of the CRC format: play the replay with
`-ignoreReplaySyncErrors`, then run `rewrite_replay_crc.py` on the log.

## Our own recordings

`macos_1p_hormuz_end_triggers.rep` (02/12/2026, recorded again 03/12/2026 for the second playtest's
areas and radar events, again for the third playtest's rules, END-TRIGGERS-DESIGN.md 13.3, and again 08/12/2026 for the "First shot" trigger, 13.4; not from GeneralsXReplays): a skirmish of 3330 frames on `HormuzTest`, the END
test map with the Hormuz tension triggers (`docs/WORKDIR/planning/END-TRIGGERS-DESIGN.md` 13.1, 13.2). The map is not in the repository (it is
built from the game's Tournament B): `scripts/qa/maps/make_test_maps.py <Zero Hour data>
<end-editor-cli> build/replay-maps` builds it from `Tests/replays/generated-maps.json`, and the
replay runners copy `build/replay-maps` into the profile's Maps folder. Recorded headless with the
game itself (the player gives no orders; the map's EA scripts and the AI play):

    make_test_maps.py ~/GeneralsX/GeneralsZH build/editor-core/end-editor-cli <profile>/Maps HormuzTest
    run.sh -headless -testMap <profile>/Maps/HormuzTest/HormuzTest.endmap -testMapFrames 3330 -testMapSeed 1

with HOME at a throwaway profile; the replay is the one file in `<profile>/Replays`. Record it again
(rather than re-base it) when the test map's recipe or the triggers change on purpose.

`macos_2p_pripyat_gui_save_start.rep` (the owner's game of 18/12/2026, recorded on Windows with END 0.1.5,
7e8e17091; not from GeneralsXReplays): Pripyat V3, the owner against a hard AI, continued from a save made in the
windowed game (a replay that starts from a save, see below). Cut after frame 30500 (`frameCount` and the commands
after it), 18 CRC checks from the load at frame 28619. A windowed game's save holds the logic height map (the
terrain flattened under every structure) in the terrain visual's block; before 20/12/2026 a headless game skipped
that block, played on the map's own heights and desynced from frame 28800. The game does not depend on the
platform: Windows and macOS compute the same CRCs. Later frames of the game are not kept: the simulation changed
after 0.1.5 on purpose (for example the update order of PR #22), so they no longer match.

## Save games

`Tests/replays/save-games.json` lists replays that are also played with a save in the middle:
the runners play each listed replay once more with `-replaySaveFrame <saveFrame>` (the game saves
once at that frame, as a player's save from the menu, and plays on) and log it as
`<name>.save<frame>`. A save must not change the simulation, so these runs must stay in sync with
the same CRCs as the plain ones.

## Games saved and loaded

A save holds its match's replay as far as it was recorded (`GeneralsMD/Code/GameEngine/Include/Common/SaveGameReplay.h`,
the `CHUNK_MatchReplay` block). When such a save is loaded in a game (from the main menu or in a game), "Last Replay"
is that replay and the recorder goes on writing after it, so the replay of the game is the match from its start, not
a replay of the game after the load (the owner's Corridors playtest of 30/12/2026).
A load restores the game exactly (since 04/12/2026, see `docs/WORKLOG/2026-12-DIARY.md`), so the replay plays on
through the save's frame with the recorded CRCs.

`Tests/replays/save-start-replays.json` lists such games for the runners. Their replays are not committed (the
save holds the map, built from the game's own data): each runner records one at run time with
`-testMap <map> -testMapFrames <frames> -testMapSeed <seed> -testMapSaveFrame <saveFrame>` (the game saves at
that frame, loads the save in the game and plays on; the continued game is the Last Replay, it must begin with
`GENMAP`, see below), then plays it as `<name>.rep` (and `<name>.trace.rep` with `-replayTrace`), and once more as
`<name>.nomap.rep` with the map's folder taken out of the profile: it must play on the map it carries with the same
CRCs, and the copy of the map it plays on is deleted when the playback is over (nothing is left in `Replays/Maps`).
It passes when every CRC
matches and its CRCs, from frame 0 on, are the original replay's (`scripts/qa/replays/compare_save_start_crcs.py`
with save frame 0); the CI compares its CRCs across platforms like the others. With `"matchesOriginal": false` a
difference from the original would only be reported.

## Replays that carry their map

A replay names its map by its path. A new game on an END map (`.endmap`) is recorded as `GENMAP`: the `GENREP`
header, then the map section (a version, the map file's size, CRC and bytes), then the commands as usual. Playback
writes that map to the replay folder's `Maps/<CRC>/` (no map list shows a map there), reads it into the map cache and
plays on it, so the replay plays the recorded game on the recorded map when the map was changed or deleted since (the
playtest copies of Hormuz, the Corridors map rebuilt between playtests: "the map was not found on this device").
Replays of EA's maps stay `GENREP`.

## Replays that start from a save

A save of an older build holds no match's replay. A game loaded from it is recorded as a replay that holds the save
(`GeneralsMD/Code/GameEngine/Include/Common/ReplayStart.h`): such a replay begins with `GENSAV` instead of `GENREP` (a
build that does not know it refuses the file as not a replay); after the GENREP header fields come a section
version, the start frame, the save's size, CRC and bytes; then the commands as usual (version 1, from before the save
held the logic random state, also has that state after the start frame). Playback loads the save as a player does
from the main menu and plays the commands from the start frame on, as a replay (observer, replay controls).
`macos_2p_pripyat_gui_save_start.rep` is one; the runners play it with the other replays.

With `"damagedSave": true` the runners also make `<name>.damaged.rep`, a copy of `macos_2p_pripyat_gui_save_start.rep`
whose save is cut in the middle of its GameLogic block (`scripts/qa/replays/damage_start_save.py`, the size and CRC
rewritten for the shorter save): the game loads the save's first objects, then the load fails. It passes when the
game refuses it with exit code 1 and `REPLAY_START_SAVE ... did not load`; a crash or any other exit code fails. No
CRCs are compared for it.

## Traces

`Tests/replays/trace-replays.json` lists replays that are also played with `-replayTrace
<name>.trace.sqlite` (`GeneralsMD/Code/GameEngine/Include/GameLogic/ReplayTrace.h`, the database of what
happened; `scripts/qa/replays/trace_summary.py` reads it). The trace only reads the game, so these runs
(`<name>.trace`) must give exactly the CRCs of the plain runs; the runners compare the two `.crc` files and
require the game's `[ReplayTrace] wrote ...` line. CI keeps the `.trace.sqlite` files with the CRCs.
