# One headless player of an online game through an END relay server, on Windows (Common/LanTest.h with
# -onlineServer): for mixed-platform games with a host elsewhere. A throwaway user data folder under -WorkDir,
# -noaudio, below-normal priority (the machine may be someone's).
#
#   powershell -ExecutionPolicy Bypass -File scripts\qa\online\run-online-player-windows.ps1 `
#       -Game <GeneralsXZH.exe> -Server ws://<server>:<port>/relay -Role join -Name Win [-Maps <folder>] [-Frames 1800]
#
# A host needs -Maps (the folder holding the map, -Map picks it, default "straight to hormuz.endmap"). Prints the
# LAN_TEST lines; the exit code is the game's.
param(
    [Parameter(Mandatory = $true)][string]$Game,
    [Parameter(Mandatory = $true)][string]$Server,
    [ValidateSet('host', 'join')][string]$Role = 'join',
    [string]$Name = 'Windows',
    [string]$Maps = '',
    [string]$Map = 'straight to hormuz.endmap',
    [int]$Players = 2,
    [string]$AI = '',
    [int]$Frames = 1800,
    [int]$Seed = 1,
    [switch]$Bot,
    [string]$WorkDir = $env:TEMP,
    [string]$ZeroHourData = $env:CNC_GENERALS_ZH_PATH,
    [string]$GeneralsData = $env:CNC_GENERALS_PATH,
    [int]$TimeoutSeconds = 1200
)
$ErrorActionPreference = 'Stop'
$userData = Join-Path $WorkDir ("online-profile-" + [guid]::NewGuid().ToString('N').Substring(0, 8))
New-Item -ItemType Directory -Force (Join-Path $userData 'Maps') | Out-Null
if ($Maps) { Copy-Item (Join-Path $Maps '*') (Join-Path $userData 'Maps') -Recurse -Force }
$env:GENERALSX_USER_DATA_DIR = $userData
$env:CNC_GENERALS_ZH_PATH = $ZeroHourData
$env:CNC_GENERALS_PATH = $GeneralsData

$arguments = "-headless -noaudio -onlineServer $Server -lanTest $Role -lanTestName $Name -lanTestFrames $Frames -lanTestCRCInterval 100 -lanTestTimeout 300"
if ($Role -eq 'host') {
    $arguments += " -lanTestMap `"$Map`" -lanTestPlayers $Players -lanTestSeed $Seed"
    if ($AI) { $arguments += " -lanTestAI `"$AI`"" }
}
if ($Bot) { $arguments += ' -lanTestBot' }

$log = Join-Path $userData 'game.log'
$p = Start-Process -FilePath $Game -ArgumentList $arguments -WorkingDirectory (Split-Path $Game) `
    -RedirectStandardOutput "$log.out" -RedirectStandardError "$log.err" -PassThru -WindowStyle Hidden
$null = $p.Handle
try { $p.PriorityClass = 'BelowNormal' } catch { }
if (-not $p.WaitForExit($TimeoutSeconds * 1000)) {
    Stop-Process -Id $p.Id -Force
    $code = 1
    Write-Output "LAN_TEST error: timed out after $TimeoutSeconds seconds"
} else {
    $p.WaitForExit(); $code = $p.ExitCode
}
Get-Content "$log.err", "$log.out" -ErrorAction SilentlyContinue | Where-Object { $_ -match '^LAN_TEST|TEST_MAP end_map' }
Remove-Item $userData -Recurse -Force -ErrorAction SilentlyContinue
exit $code
