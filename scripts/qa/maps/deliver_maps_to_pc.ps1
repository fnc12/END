# The Windows half of deliver_maps.sh (runs on the gaming PC): put the maps the Mac built, uploaded into
# -Staging, into the player's game and map folders, and check them by their SHA-256.
#
#   - EndMaps.big ("Straight to Hormuz", "Bay of Pigs" and "Pripyat V3", END's official maps) over the game's own
#     EndMaps.big under -Game (the one already there, wherever it is in the game folder; next to END.exe when there is none).
#   - One map is one copy: every user map copy of a map in EndMaps.big (official-maps.txt in -Staging, the names
#     official_map_copies.py read from it) is removed from [MyDocuments]\Command and Conquer Generals Zero Hour
#     Data\Maps and <-UserData>\Maps (Bay of Pigs, a user map before END 0.1.6), or the map is listed twice
#     (remove_official_map_copies.ps1).
#
# When the player's game (an END.exe under -Game) runs, nothing is replaced: the files stay in -Staging and the exit
# code is 3 (run the script again when the game is closed). The CI's games (D:\ci\...) do not count.
# -Check: each map is played headless for 300 frames by -Game's END.exe at low priority, with a throwaway user data
# folder (every map as an official map from the new EndMaps.big); each must print TEST_MAP ok.
# On success -Staging is deleted. Exit code: 0 delivered (and checked), 3 staged only, 1 a failure.
param(
    [Parameter(Mandatory = $true)][string]$Staging,
    [Parameter(Mandatory = $true)][string]$EndMapsHash,
    [string]$Game = 'D:\END\Game',
    [string]$UserData = 'D:\END\UserData',
    [switch]$Check,
    [int]$TimeoutSeconds = 600
)
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8

$stagedEndMaps = Join-Path $Staging 'EndMaps.big'
function Get-Sha256([string]$Path) { (Get-FileHash -Algorithm SHA256 -LiteralPath $Path).Hash.ToLowerInvariant() }

$hash = Get-Sha256 $stagedEndMaps
if ($hash -ne $EndMapsHash.ToLowerInvariant()) { Write-Output "FAIL upload of ${stagedEndMaps}: $hash, expected $EndMapsHash"; exit 1 }

$gameFolder = (Resolve-Path -LiteralPath $Game).Path.TrimEnd('\') + '\'
$running = @(Get-CimInstance Win32_Process | Where-Object {
        $_.ExecutablePath -and $_.ExecutablePath.StartsWith($gameFolder, [StringComparison]::OrdinalIgnoreCase) })
if ($running.Count -gt 0) {
    $running | ForEach-Object { Write-Output "the game runs: $($_.ExecutablePath) (process $($_.ProcessId))" }
    Write-Output "STAGED in $Staging (nothing replaced; run again when the game is closed)"
    exit 3
}

$endMapsTargets = @(Get-ChildItem -LiteralPath $Game -Recurse -Filter 'EndMaps.big' -File | ForEach-Object FullName)
if ($endMapsTargets.Count -eq 0) { $endMapsTargets = @(Join-Path $Game 'EndMaps.big') }
$documents = [Environment]::GetFolderPath('MyDocuments')
$userMapsFolders = @(
    (Join-Path $documents 'Command and Conquer Generals Zero Hour Data\Maps'),
    (Join-Path $UserData 'Maps'))
$officialMaps = @(Get-Content -LiteralPath (Join-Path $Staging 'official-maps.txt') -Encoding UTF8 | Where-Object { $_ })
. (Join-Path $Staging 'remove_official_map_copies.ps1')

$failed = 0
function Install-File([string]$Source, [string]$Target, [string]$Hash) {
    $old = if (Test-Path -LiteralPath $Target) { Get-Sha256 $Target } else { 'none' }
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $Target) | Out-Null
    # Copy-Item, not robocopy: robocopy skips a file of the same size and time.
    Copy-Item -LiteralPath $Source -Destination $Target -Force
    $new = Get-Sha256 $Target
    if ($new -eq $Hash.ToLowerInvariant()) {
        Write-Output "OK   $Target  $new (was $old)"
    } else {
        Write-Output "FAIL $Target  $new, expected $Hash"
        $script:failed++
    }
}
foreach ($target in $endMapsTargets) { Install-File $stagedEndMaps $target $EndMapsHash }
Remove-OfficialMapCopies -Names $officialMaps -MapsFolders $userMapsFolders |
    ForEach-Object { Write-Output "removed the user map copy $_ (the map is in EndMaps.big)" }
if ($failed -gt 0) { exit 1 }

if ($Check) {
    . (Join-Path $Staging 'windows-low-priority.ps1')
    $exe = Join-Path $Game 'END.exe'
    $work = Join-Path $Staging 'check'
    New-Item -ItemType Directory -Force -Path "$work\user" | Out-Null
    $runs = @(
        @('Straight to Hormuz', 'Maps\Straight to Hormuz\Straight to Hormuz.endmap'),
        @('Pripyat V3', 'Maps\Pripyat V3\Pripyat V3.endmap'),
        @('Bay of Pigs', 'Maps\Bay of Pigs\Bay of Pigs.endmap'))
    $previousUserData = $env:GENERALSX_USER_DATA_DIR
    $env:GENERALSX_USER_DATA_DIR = "$work\user"
    foreach ($run in $runs) {
        $log = Join-Path $work ($run[0] -replace ' ', '-')
        $arguments = "-headless -noaudio -testMap `"$($run[1])`" -testMapFrames 300"
        $process = Start-Process -FilePath $exe -ArgumentList $arguments -WorkingDirectory $Game -PassThru `
            -WindowStyle Hidden -RedirectStandardOutput "$log.out" -RedirectStandardError "$log.err"
        $null = $process.Handle
        Set-LowPriority -Id $process.Id
        if (-not $process.WaitForExit($TimeoutSeconds * 1000)) { $process.Kill(); $code = 124 } else { $code = $process.ExitCode }
        $lines = @(Get-Content "$log.out", "$log.err" | Select-String '^TEST_MAP (ok|error|map_name)' | ForEach-Object { $_.Line })
        $lines | ForEach-Object { Write-Output "     $_" }
        if ($code -eq 0 -and ($lines -match '^TEST_MAP ok')) {
            Write-Output "OK   $($run[0]) plays 300 frames (exit $code)"
        } else {
            Write-Output "FAIL $($run[0]) (exit $code)"
            $failed++
        }
    }
    $env:GENERALSX_USER_DATA_DIR = $previousUserData
    if ($failed -gt 0) { Write-Output "logs kept in $work"; exit 1 }
}

Remove-Item -LiteralPath $Staging -Recurse -Force
exit 0
