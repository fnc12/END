# Headless test (Windows): the Windows half of scripts/qa/maps/run-update-order-test-macos.sh (see there). A game runs
# its objects' updates in the same order whatever the process played before it: the test map (Tournament Desert with
# objects of scripts/qa/maps/shipyard/map.ini, update-order/scripts.json) played alone and after the shell map
# (-testMapFirstMap) must give the same update order and logic CRC every frame (update-order/compare_runs.py).
#
#   powershell -ExecutionPolicy Bypass -File scripts\qa\maps\run-update-order-test-windows.ps1 -Game <END.exe>
#
# The game runs below normal priority. Logs: logs\update-order\. Exit code: the failed checks.
param(
    [Parameter(Mandatory = $true)][string]$Game,
    [string]$ZeroHourData = $env:CNC_GENERALS_ZH_PATH,
    [string]$GeneralsData = $env:CNC_GENERALS_PATH,
    [string]$WorkDir = $env:TEMP,
    # Per game run: a run takes about 500 s on gaming-pc (300 frames with every object's CRC each frame, below
    # normal priority); 600 s stopped a slow but working run (pipeline 139).
    [int]$TimeoutSeconds = 1500
)
$ErrorActionPreference = 'Stop'

$frames = 300
$projectRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
. (Join-Path $projectRoot 'scripts\ci\Wait-ProcessWithTimeout.ps1')  # the game runs with a time limit
$Game = (Resolve-Path $Game).Path
if (-not $ZeroHourData -or -not (Test-Path $ZeroHourData)) { Write-Error "Zero Hour data not found (CNC_GENERALS_ZH_PATH)"; exit 100 }
if (-not $GeneralsData -or -not (Test-Path $GeneralsData)) { Write-Error "Generals data not found (CNC_GENERALS_PATH)"; exit 100 }

$logDir = Join-Path $projectRoot 'logs\update-order'
New-Item -ItemType Directory -Force $logDir | Out-Null
Remove-Item (Join-Path $logDir '*') -Force -ErrorAction SilentlyContinue
$userData = Join-Path $WorkDir ("update-order-profile-" + [guid]::NewGuid().ToString('N').Substring(0, 8))
$mapDir = Join-Path $userData 'Maps\UpdateOrderTest'
New-Item -ItemType Directory -Force $mapDir | Out-Null
$env:GENERALSX_USER_DATA_DIR = $userData
$env:CNC_GENERALS_ZH_PATH = $ZeroHourData
$env:CNC_GENERALS_PATH = $GeneralsData
$gameDir = Split-Path $Game
$tool = Join-Path $projectRoot 'scripts\qa\maps\add_map_scripts.py'

try {
    $stock = Join-Path $userData 'stock.map'
    & python -I $tool --extract (Join-Path $ZeroHourData 'MapsZH.big') 'Maps\Tournament Desert\Tournament Desert.map' $stock
    if ($LASTEXITCODE -ne 0) { Write-Error "could not read Tournament Desert from MapsZH.big"; exit 100 }
    & python -I $tool $stock (Join-Path $mapDir 'UpdateOrderTest.map') (Join-Path $projectRoot 'scripts\qa\maps\update-order\scripts.json')
    if ($LASTEXITCODE -ne 0) { exit 100 }
    Copy-Item (Join-Path $projectRoot 'scripts\qa\maps\shipyard\map.ini') (Join-Path $mapDir 'map.ini')

    foreach ($run in @(@('Alone', ''), @('AfterShellMap', '-testMapFirstMap Maps\ShellMapMD\ShellMapMD.map'))) {
        $log = Join-Path $logDir "$($run[0]).log"
        $arguments = "-headless -noaudio -testMap UpdateOrderTest -testMapFrames $frames -testMapSeed 1 -testMapCrcLog 1-$frames $($run[1])"
        $p = Start-Process -FilePath $Game -ArgumentList $arguments -WorkingDirectory $gameDir `
            -RedirectStandardOutput "$log.stdout.tmp" -RedirectStandardError "$log.stderr.tmp" -PassThru
        $null = $p.Handle  # without a cached handle, ExitCode stays empty after the process exits
        try { $p.PriorityClass = 'BelowNormal' } catch { }
        $code = Wait-ProcessWithTimeout -Process $p -TimeoutSeconds $TimeoutSeconds -CommandLine "$Game $arguments"
        Get-Content "$log.stderr.tmp", "$log.stdout.tmp" -ErrorAction SilentlyContinue | Set-Content $log
        Remove-Item "$log.stdout.tmp", "$log.stderr.tmp" -ErrorAction SilentlyContinue
        "exit $code" | Add-Content $log
    }
    & python -I (Join-Path $projectRoot 'scripts\qa\maps\update-order\compare_runs.py') (Join-Path $logDir 'Alone.log') (Join-Path $logDir 'AfterShellMap.log') $frames
    $failed = $LASTEXITCODE
} finally {
    Remove-Item $userData -Recurse -Force -ErrorAction SilentlyContinue
}
exit $failed
