# Investigating stutter ("the game hitches every few seconds")

When the picture and the sound stop for a moment, again and again, the game's main thread is blocked: everything
(logic, drawing, the sound mixer's feed, input) runs on it once per frame. The frame hitch log says which frames
were slow and what in them took the time.

## Turning it on

Either start the game with

```
GeneralsXZH.exe -frameHitchLog            (frames longer than 50 ms)
GeneralsXZH.exe -frameHitchLog 30         (frames longer than 30 ms)
```

or, with no command line (a shortcut, Steam, Launchpad), add one line to `Options.ini` in the user data folder:

```
FrameHitchLogMs = 50
```

(`0` or no line: off. The command line wins over `Options.ini`.) When off, it costs nothing measurable.

## Where the log goes

`FrameHitches.log` in the user data folder, next to `Options.ini` (on Windows the folder `GENERALSX_USER_DATA_DIR`
names, or `Documents\Command and Conquer Generals Zero Hour Data\`; on macOS
`~/Library/Application Support/GeneralsX/GeneralsZH/` or the folder the variable names). Each run appends; the game
prints the path to its console at the first frame.

## Reading it

```
2026-12-07 16:42:05.617 t=2.018 hitch frame=3602 ms=38.9 since_last=0.25s game | FileOpen=34.8 TheGameLogic=3.8 ThePartitionManager=0.2 | file_opens=9 slowest=13.7ms Art/W3D/avcargopln.w3d
2026-12-07 16:43:03.599 t=60.000 summary minute frames=1795 hitches=1 longest_ms=38.9
2026-12-07 16:44:06.646 t=123.047 summary run frames=3676 hitches=6 longest_ms=38.9
```

- `t=` seconds since the game started; `frame=` the logic frame; `ms=` how long the whole frame took;
  `since_last=` the time since the previous hitch: a periodic stall shows the same gap again and again.
- `game` or `shell` (menus, the shell map, loading).
- After `|`: where the time went, longest first, in milliseconds. Each name is a part of the frame by itself (an
  inner part is not counted again in the outer one): a subsystem's update (`TheAudio`, `TheGameLogic`, `TheAI`,
  `TheScriptEngine`, `TheRadar`, `TheGameClient`, the display's `W3DDisplay`, ...), `Draw` (drawing the frame),
  `OSEvents` (the window system's messages), `MessageStream`, `OnlineServices`, `GameClientStep`, `FramePacer`
  (the wait that holds the FPS limit: a long one there is the pacer, not work), `FileOpen` (opening files), and
  `Other` (anything not in a named part).
- `file_opens=` how many files the main thread opened in that frame and the slowest of them.
- `summary minute` every minute and `summary run` at exit: frames, hitches, the longest frame.

A few hitches right after a mission starts are normal (models and sounds load on first use). A line every few
seconds after that, with the same part each time, is the bug: that part is what to look at. If the log shows no
hitches while the player still sees stutter, the game's frames were fast and the stall is outside the game (another
program using the CPU or the disk, the antivirus scanning, the driver).

## The automated check

`scripts/qa/smoke/run-campaign-hitch-test-linux.sh <GeneralsXZH>` plays the first mission of each campaign headless
at the game's speed (`-testMapRealTime`) with the log on and fails when frames stall again and again after the load
(`scripts/qa/smoke/check_frame_hitches.py`). It runs in the Linux job of the cross-platform replay CI. Headless means
no drawing and no sound device, so it covers the logic, the scripts and the main loop's timers, not the renderer.
