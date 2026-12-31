# Play every test replay headless and report PASS/FAIL (Windows), the counterpart of
# run-replay-tests-macos.sh. The replays are the macOS recordings, so a pass here means
# the Windows build simulates exactly like the macOS one (cross-platform determinism).
#
#   powershell -ExecutionPolicy Bypass -File scripts\qa\replays\run-replay-tests-windows.ps1 `
#       -Game <END.exe> [-ReplayDir <dir>] [-ZeroHourData <dir>] [-GeneralsData <dir>]
#
# Defaults: replays are macos_*.rep from GeneralsReplays\GeneralsXZH\Replays and
# Tests\replays\macos (a later dir replaces a replay with the same name); with -ReplayDir
# only that dir is used. Old 4-byte wide char replays are converted with
# convert_wchar32_replay.py when Python is found. Maps come from GeneralsReplays\GeneralsXZH\Maps
# and from the END test maps built from the game's own maps (-GeneratedMapsDir, default
# build\replay-maps: scripts\qa\maps\make_test_maps.py).
# Game data: -ZeroHourData / -GeneralsData, else CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH,
# else the InstallPath registry values.
#
# The run uses a throwaway user data folder (GENERALSX_USER_DATA_DIR under -WorkDir, default
# %TEMP%; its name has letters outside ASCII), so the real Documents profile, maps and replays
# are not touched. The game runs with -headless: no window. Logs: logs\replay-tests\ (<name>.log,
# and <name>.crc with the compared CRCs as "frame crc" lines, for diffing against another platform). -KeepDebug <dir>
# keeps the game's Debug folder (deep CRC dumps written on a mismatch).
#
# Tests\replays\save-start-replays.json adds replays that start from a save: recorded here first
# (-testMap ... -testMapSaveFrame), then played like the others (see the end of this script).
#
# A replay passes only if the game exits 0 AND compared at least one CRC (REPLAY_CRC_COMPARE
# lines) AND none of them mismatched. Exit code: number of failed replays (0 = all passed).
param(
    [Parameter(Mandatory = $true)][string]$Game,
    [string]$ReplayDir = "",
    [string]$ZeroHourData = "",
    [string]$GeneralsData = "",
    [string]$WorkDir = $env:TEMP,
    [string]$ExtraArgs = "",
    [int]$TimeoutSeconds = 900,
    [string]$KeepDebug = "",
    [string]$GeneratedMapsDir = ""
)
$ErrorActionPreference = 'Stop'

$projectRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
. (Join-Path $projectRoot 'scripts\ci\Wait-ProcessWithTimeout.ps1')  # the game runs with a time limit
# The games run at idle CPU, low I/O and very low memory priority: this runs on a PC someone plays on (the gaming PC's
# CI runner); a test game must never make their game stutter.
. (Join-Path $PSScriptRoot '..\windows-low-priority.ps1')
$Game = (Resolve-Path $Game).Path

function Get-InstallPath([string]$key) {
    foreach ($view in @('Registry32', 'Registry64')) {
        foreach ($hive in @('CurrentUser', 'LocalMachine')) {
            try {
                $base = [Microsoft.Win32.RegistryKey]::OpenBaseKey($hive, $view)
                $k = $base.OpenSubKey($key)
                if ($k) { $v = $k.GetValue('InstallPath'); if ($v) { return $v.TrimEnd('\') } }
            } catch { }
        }
    }
    return ""
}
if (-not $ZeroHourData) { $ZeroHourData = $env:CNC_GENERALS_ZH_PATH }
if (-not $ZeroHourData) { $ZeroHourData = Get-InstallPath 'Software\Electronic Arts\EA Games\Command and Conquer Generals Zero Hour' }
if (-not $GeneralsData) { $GeneralsData = $env:CNC_GENERALS_PATH }
if (-not $GeneralsData) { $GeneralsData = Get-InstallPath 'Software\Electronic Arts\EA Games\Generals' }
if (-not $ZeroHourData -or -not (Test-Path $ZeroHourData)) { Write-Error "Zero Hour data not found"; exit 100 }
if (-not $GeneralsData -or -not (Test-Path $GeneralsData)) { Write-Error "Generals data not found"; exit 100 }

if ($ReplayDir) { $replayDirs = @($ReplayDir) }
else { $replayDirs = @((Join-Path $projectRoot 'GeneralsReplays\GeneralsXZH\Replays'), (Join-Path $projectRoot 'Tests\replays\macos')) }
$replays = [ordered]@{}
foreach ($dir in $replayDirs) {
    if (-not (Test-Path $dir)) { continue }
    foreach ($rep in Get-ChildItem $dir -Filter 'macos_*.rep' | Sort-Object Name) { $replays[$rep.Name] = $rep.FullName }
}
if ($replays.Count -eq 0) { Write-Error "no macos_*.rep in $($replayDirs -join ', ')"; exit 100 }

$converter = Join-Path $projectRoot 'scripts\replays\convert_wchar32_replay.py'
$python = Get-Command python -ErrorAction SilentlyContinue
$logDir = Join-Path $projectRoot 'logs\replay-tests'
# The folder's name has Cyrillic and CJK letters (built from their code points: Windows PowerShell 5 reads a
# script without a byte order mark in the ANSI code page), as a Russian user's OneDrive Documents folder: the
# game must find its maps, replays and saves there (docs/WORKDIR/planning/WINDOWS-UTF8-PATHS.md). No legacy
# code page holds both scripts, so a game that reads its narrow paths in one fails here.
$nonAsciiName = -join ([char[]](0x0414, 0x043E, 0x043A, 0x0443, 0x043C, 0x0435, 0x043D, 0x0442, 0x044B, 0x0020, 0x5730, 0x56F3))
$userData = Join-Path $WorkDir ("replay-profile-" + [guid]::NewGuid().ToString('N').Substring(0, 8) + " " + $nonAsciiName)
New-Item -ItemType Directory -Force (Join-Path $userData 'Maps'), (Join-Path $userData 'Replays'), $logDir | Out-Null
$mapsDir = Join-Path $projectRoot 'GeneralsReplays\GeneralsXZH\Maps'
if (Test-Path $mapsDir) { Copy-Item (Join-Path $mapsDir '*') (Join-Path $userData 'Maps') -Recurse -Force }
if (-not $GeneratedMapsDir) { $GeneratedMapsDir = Join-Path $projectRoot 'build\replay-maps' }
if (Test-Path $GeneratedMapsDir) { Copy-Item (Join-Path $GeneratedMapsDir '*') (Join-Path $userData 'Maps') -Recurse -Force }

# The game makes the folder of the exe its working directory (unless -useCwd) and reads the .big
# archives and the loose files (e.g. Data\Scripts\SkirmishScripts.scb) from CNC_GENERALS_ZH_PATH,
# so the exe runs from where it was built. (-useCwd with the Zero Hour folder as the working
# directory crashes in audio init, presumably on the retail mss32.dll found there: not used.)
$gameDir = Split-Path $Game

$env:GENERALSX_USER_DATA_DIR = $userData
$env:CNC_GENERALS_ZH_PATH = $ZeroHourData
$env:CNC_GENERALS_PATH = $GeneralsData

# Save games (Tests\replays\save-games.json): a listed replay is played once more and the game
# saves at the given frame (-replaySaveFrame) and plays on. A save must not change the simulation,
# so that run must stay in sync too. Its log and CRCs are <name>.save<frame>.log / .crc.
$runs = @()
foreach ($name in $replays.Keys) { $runs += ,@($name, 0) }
$saveGames = Join-Path $projectRoot 'Tests\replays\save-games.json'
if (Test-Path $saveGames) {
    foreach ($entry in (Get-Content $saveGames -Raw | ConvertFrom-Json)) {
        if ($replays.Contains($entry.replay)) { $runs += ,@($entry.replay, [int]$entry.saveFrame) }
    }
}
# Traces (Tests\replays\trace-replays.json): a listed replay is played once more with -replayTrace
# (GameLogic/ReplayTrace.h). The trace only reads, so that run must give the CRCs of the plain run;
# its log, CRCs and trace database are <name>.trace.log / .trace.crc / .trace.sqlite. (Save frame -1 marks it.)
$traceReplays = Join-Path $projectRoot 'Tests\replays\trace-replays.json'
if (Test-Path $traceReplays) {
    foreach ($entry in (Get-Content $traceReplays -Raw | ConvertFrom-Json)) {
        if ($replays.Contains($entry.replay)) { $runs += ,@($entry.replay, -1) }
    }
}

# Runs the game with these arguments (from $gameDir, the throwaway profile), its stderr and stdout into $log;
# returns its exit code, or 'timeout'.
function Invoke-Game([string]$arguments, [string]$log) {
    $out = "$log.stdout.tmp"
    $err = "$log.stderr.tmp"
    $p = Start-Process -FilePath $Game -ArgumentList $arguments -WorkingDirectory $gameDir `
        -RedirectStandardOutput $out -RedirectStandardError $err -PassThru -WindowStyle Hidden
    $null = $p.Handle  # without a cached handle, ExitCode stays empty after the process exits
    Set-LowPriority -Id $p.Id
    $code = Wait-ProcessWithTimeout -Process $p -TimeoutSeconds $TimeoutSeconds -CommandLine "$Game $arguments"
    Get-Content $err, $out -ErrorAction SilentlyContinue | Set-Content $log
    Remove-Item $out, $err -ErrorAction SilentlyContinue
    return $code
}

$pass = 0; $fail = 0
try {
    foreach ($run in $runs) {
        $name = $run[0]
        $saveFrame = $run[1]
        $src = $replays[$name]
        $dst = Join-Path $userData "Replays\$name"
        # The converter refuses a replay that is already in the new format; then copy it as it is.
        $converted = $false
        if ($python) {
            # Windows PowerShell 5 turns a native command's stderr into an error under 'Stop'.
            $ErrorActionPreference = 'Continue'
            & $python.Source -I $converter $src $dst 2>&1 | Out-Null
            $converted = ($LASTEXITCODE -eq 0)
            $ErrorActionPreference = 'Stop'
        }
        if (-not $converted) { Copy-Item $src $dst -Force }

        $base = [IO.Path]::GetFileNameWithoutExtension($name)
        $plainBase = $base
        $label = $name
        $saveArgs = ""
        $trace = $null
        if ($saveFrame -lt 0) {
            $trace = Join-Path $logDir "$base.trace.sqlite"
            $base = "$base.trace"
            $label = "$base.rep"
            $saveArgs = "-replayTrace `"$trace`""
        } elseif ($saveFrame -gt 0) {
            $base = "$base.save$saveFrame"
            $label = "$base.rep"
            $saveArgs = "-replaySaveFrame $saveFrame"
        }
        $log = Join-Path $logDir "$base.log"
        $out = Join-Path $logDir "$base.stdout.tmp"
        $err = Join-Path $logDir "$base.stderr.tmp"
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $p = Start-Process -FilePath $Game -ArgumentList "-headless $ExtraArgs $saveArgs -replay `"$dst`"" `
            -WorkingDirectory $gameDir -RedirectStandardOutput $out -RedirectStandardError $err `
            -PassThru -WindowStyle Hidden
        $null = $p.Handle  # without a cached handle, ExitCode stays empty after the process exits
        Set-LowPriority -Id $p.Id
        $code = Wait-ProcessWithTimeout -Process $p -TimeoutSeconds $TimeoutSeconds -CommandLine "$Game -headless $ExtraArgs $saveArgs -replay $dst"
        $secs = [int]$sw.Elapsed.TotalSeconds
        Get-Content $err, $out -ErrorAction SilentlyContinue | Set-Content $log
        Remove-Item $out, $err -ErrorAction SilentlyContinue

        $lines = @(Select-String -LiteralPath $log -Pattern 'REPLAY_CRC_COMPARE frame=(\d+) inGame=0x([0-9A-F]+)')
        $lines | ForEach-Object { "$($_.Matches[0].Groups[1].Value) $($_.Matches[0].Groups[2].Value)" } |
            Set-Content (Join-Path $logDir "$base.crc")
        $compares = $lines.Count
        $mismatches = @($lines | Where-Object { $_.Line -match ' MISMATCH' }).Count
        $traceProblem = ""
        $traceNote = ""
        if ($trace) {
            $plainCrc = Join-Path $logDir "$plainBase.crc"
            # The game prints "[ReplayTrace] wrote ..." when the replay ended and the trace was closed.
            if (-not (Test-Path $trace) -or -not (Select-String -LiteralPath $log -Pattern '\[ReplayTrace\] wrote' -Quiet)) {
                $traceProblem = "no complete trace $trace"
            } elseif (-not (Test-Path $plainCrc) -or
                      (Compare-Object (Get-Content $plainCrc) (Get-Content (Join-Path $logDir "$base.crc")))) {
                $traceProblem = "the CRCs differ from the run without -replayTrace"
            }
            if (Test-Path $trace) { $traceNote = ", trace $((Get-Item $trace).Length) bytes" }
        }
        if ($code -eq 0 -and $compares -eq 0) {
            # Exit 0 without a single compared CRC (map did not load, CRC sent by another slot,
            # replay too short) means nothing, so it does not count as a pass.
            $fail++
            "FAIL  $label  ($($secs)s)  CRC was never compared  log: $log"
        } elseif ($code -eq 0 -and $mismatches -eq 0 -and -not $traceProblem) {
            $pass++
            "PASS  $label  ($($secs)s)  $compares CRC compares, all equal$traceNote"
        } else {
            $fail++
            $detail = (Select-String -LiteralPath $log -Pattern 'CRC Mismatch|Cannot open replay|Game Time' |
                ForEach-Object { $_.Line.Trim() } | Sort-Object -Unique | Select-Object -Last 2) -join ' '
            if ($traceProblem) { $detail = "$traceProblem  $detail" }
            "FAIL  $label  exit $code ($($secs)s)  $compares compares, $mismatches mismatched  $detail  log: $log"
        }
    }

    # Games saved and loaded (Tests\replays\save-start-replays.json, GeneralsMD Common/SaveGameReplay.h):
    # the game plays the entry's test map headless (-testMap), saves at saveFrame, loads that save in the
    # game and plays on to the last frame. The save holds the match's replay, so the continued game is
    # recorded on from it: its replay (GENMAP, GENREP that carries its END map) is the match from its start (made from the game's own map: it
    # stays in the throwaway profile). That replay is played back like the others and must give every CRC of the
    # original replay, the ones before the save too (compare_save_start_crcs.py from frame 0;
    # with "matchesOriginal": false the difference is only reported);
    # with "trace", once more with -replayTrace (the same CRCs); always once more as <name>.nomap.rep with the map's folder
    # taken out of the profile: the replay carries its END map (GENMAP, the Corridors playtest's "the map was not found on
    # this device") and must play on it with the same CRCs. With "damagedSave", a copy of the replay that starts
    # from a save (GENSAV, Common/ReplayStart.h: a game loaded from an older build's save) in the replay dir,
    # SAVE_START_REPLAY, whose save is cut in its GameLogic block (damage_start_save.py) must be refused with exit
    # code 1 and "did not load", not crash (no .crc: nothing is compared). Logs: <name>.record.log, <name>.log / .crc,
    # <name>.trace.log / .crc / .sqlite, <name>.damaged.log.
    $saveStart = Join-Path $projectRoot 'Tests\replays\save-start-replays.json'
    $compareSaveStart = Join-Path $projectRoot 'scripts\qa\replays\compare_save_start_crcs.py'
    $damageStartSave = Join-Path $projectRoot 'scripts\qa\replays\damage_start_save.py'
    $saveStartReplay = Join-Path $userData 'Replays\macos_2p_pripyat_gui_save_start.rep'
    if (Test-Path $saveStart) {
        foreach ($entry in (Get-Content $saveStart -Raw | ConvertFrom-Json)) {
            $recordLog = Join-Path $logDir "$($entry.name).record.log"
            $lastReplay = Join-Path $userData 'Replays\00000000.rep'
            Remove-Item $lastReplay -ErrorAction SilentlyContinue
            $endMap = Join-Path $userData "Maps\$($entry.map)\$($entry.map).endmap"
            $sw = [Diagnostics.Stopwatch]::StartNew()
            $code = Invoke-Game "-headless $ExtraArgs -testMap `"$endMap`" -testMapFrames $($entry.frames) -testMapSeed $($entry.seed) -testMapSaveFrame $($entry.saveFrame)" $recordLog
            $secs = [int]$sw.Elapsed.TotalSeconds
            $tag = ""
            if (Test-Path $lastReplay) {
                $stream = [IO.File]::OpenRead($lastReplay)
                $bytes = New-Object byte[] 6
                $null = $stream.Read($bytes, 0, 6)
                $stream.Close()
                $tag = [Text.Encoding]::ASCII.GetString($bytes)
            }
            if ($code -ne 0 -or -not (Select-String -LiteralPath $recordLog -Pattern 'TEST_MAP ok' -Quiet) -or $tag -ne 'GENMAP') {
                $fail++
                "FAIL  $($entry.name).rep  exit $code ($($secs)s)  the game continued from the save was not recorded as the match from its start with its map (GENMAP)  log: $recordLog"
                continue
            }
            $replay = Join-Path $userData "Replays\$($entry.name).rep"
            Copy-Item $lastReplay $replay -Force
            $replaySize = (Get-Item $replay).Length
            $variants = @('plain')
            if ($entry.trace) { $variants += 'trace' }
            $variants += 'nomap'
            foreach ($variant in $variants) {
                $base = $entry.name
                $traceArgs = ""
                $trace = $null
                if ($variant -eq 'trace') {
                    $trace = Join-Path $logDir "$($entry.name).trace.sqlite"
                    $base = "$($entry.name).trace"
                    $traceArgs = "-replayTrace `"$trace`""
                }
                # The map taken out of the profile: the replay plays on the map it carries.
                $mapFolder = Join-Path $userData "Maps\$($entry.map)"
                $mapAway = Join-Path $userData "$($entry.map).away"
                if ($variant -eq 'nomap') {
                    $base = "$($entry.name).nomap"
                    Move-Item -LiteralPath $mapFolder -Destination $mapAway
                }
                $label = "$base.rep"
                $log = Join-Path $logDir "$base.log"
                $crc = Join-Path $logDir "$base.crc"
                $sw = [Diagnostics.Stopwatch]::StartNew()
                $code = Invoke-Game "-headless $ExtraArgs $traceArgs -replay `"$replay`"" $log
                $secs = [int]$sw.Elapsed.TotalSeconds
                if ($variant -eq 'nomap') { Move-Item -LiteralPath $mapAway -Destination $mapFolder }
                $lines = @(Select-String -LiteralPath $log -Pattern 'REPLAY_CRC_COMPARE frame=(\d+) inGame=0x([0-9A-F]+)')
                $lines | ForEach-Object { "$($_.Matches[0].Groups[1].Value) $($_.Matches[0].Groups[2].Value)" } | Set-Content $crc
                $compares = $lines.Count
                $mismatches = @($lines | Where-Object { $_.Line -match ' MISMATCH' }).Count
                $problem = ""
                $againstOriginal = ""
                if ($trace) {
                    if (-not (Test-Path $trace) -or -not (Select-String -LiteralPath $log -Pattern '\[ReplayTrace\] wrote' -Quiet)) {
                        $problem = "no complete trace $trace"
                    } elseif (Compare-Object (Get-Content (Join-Path $logDir "$($entry.name).crc")) (Get-Content $crc)) {
                        $problem = "the CRCs differ from the run without -replayTrace"
                    }
                } elseif ($variant -eq 'nomap') {
                    if (-not (Select-String -LiteralPath $log -Pattern 'REPLAY_MAP the replay plays on its own map' -Quiet)) {
                        $problem = "the replay did not play on the map it carries"
                    } elseif (Compare-Object (Get-Content (Join-Path $logDir "$($entry.name).crc")) (Get-Content $crc)) {
                        $problem = "the CRCs differ from the run with the map in the profile"
                    } elseif (Get-ChildItem -LiteralPath (Join-Path $userData 'Replays\Maps') -File -Recurse -ErrorAction SilentlyContinue) {
                        $problem = "the copy of the map the replay carries is left in Replays\Maps"
                    }
                } elseif (-not $python) {
                    $problem = "python not found: the CRCs after the save cannot be compared with the original's"
                } else {
                    $originalCrc = Join-Path $logDir "$([IO.Path]::GetFileNameWithoutExtension($entry.original)).crc"
                    $ErrorActionPreference = 'Continue'
                    $againstOriginal = (& $python.Source -I $compareSaveStart $originalCrc $crc 0 2>&1) -join ' '
                    $compared = ($LASTEXITCODE -eq 0)
                    $ErrorActionPreference = 'Stop'
                    if (-not $compared) {
                        # "matchesOriginal": false: a load does not yet restore the game exactly, so the
                        # difference from the original is reported, not failed (Tests/replays/macos/README.md).
                        if ($entry.matchesOriginal -eq $false) { $againstOriginal = "not the original's after the load (known): $againstOriginal" }
                        else { $problem = $againstOriginal; $againstOriginal = "" }
                    }
                }
                if ($code -eq 0 -and $compares -gt 0 -and $mismatches -eq 0 -and -not $problem) {
                    $pass++
                    $note = ""
                    if ($againstOriginal) { $note = ", $againstOriginal" }
                    "PASS  $label  ($($secs)s)  $compares CRC compares, all equal$note, replay $replaySize bytes"
                } else {
                    $fail++
                    "FAIL  $label  exit $code ($($secs)s)  $compares compares, $mismatches mismatched  $problem  log: $log"
                }
            }
            if ($entry.damagedSave) {
                $label = "$($entry.name).damaged.rep"
                $log = Join-Path $logDir "$($entry.name).damaged.log"
                $damagedReplay = Join-Path $userData "Replays\$label"
                if (-not $python) {
                    $fail++
                    "FAIL  $label  python not found: the damaged replay cannot be made"
                    continue
                }
                $ErrorActionPreference = 'Continue'
                $damageNote = (& $python.Source -I $damageStartSave $saveStartReplay $damagedReplay 2>&1) -join ' '
                $damaged = ($LASTEXITCODE -eq 0)
                $ErrorActionPreference = 'Stop'
                if (-not $damaged) {
                    $fail++
                    "FAIL  $label  the damaged replay was not made: $damageNote"
                    continue
                }
                $sw = [Diagnostics.Stopwatch]::StartNew()
                $code = Invoke-Game "-headless $ExtraArgs -replay `"$damagedReplay`"" $log
                $secs = [int]$sw.Elapsed.TotalSeconds
                if ($code -eq 1 -and (Select-String -LiteralPath $log -Pattern 'REPLAY_START_SAVE.*did not load' -Quiet)) {
                    $pass++
                    "PASS  $label  ($($secs)s)  refused, did not crash ($damageNote)"
                } else {
                    $fail++
                    "FAIL  $label  exit $code ($($secs)s)  a save that does not load must be refused with exit code 1, not crash  log: $log"
                }
            }
        }
    }
} finally {
    # On a mismatch the game writes deep CRC dumps (the serialized state of the last CRC frames) to Debug.
    if ($KeepDebug -and (Test-Path (Join-Path $userData 'Debug'))) {
        New-Item -ItemType Directory -Force $KeepDebug | Out-Null
        Copy-Item (Join-Path $userData 'Debug\*') $KeepDebug -Recurse -Force
    }
    Remove-Item $userData -Recurse -Force -ErrorAction SilentlyContinue
}
"Results: $pass passed, $fail failed"
exit $fail
