# Headless campaign smoke test, Windows: the Windows half of scripts/qa/campaign/run-campaign-tests.sh (see there).
# Every campaign is played through in one game process (-campaignTest, Common/CampaignTest.h): each mission loads as
# the campaign loads it, runs -Frames logic frames, is won, and the next mission loads into the same process.
#
#   powershell -ExecutionPolicy Bypass -File scripts\qa\campaign\run-campaign-tests-windows.ps1 -Game <END.exe>
#       [-Campaigns USA,GLA,China,TRAINING] [-Frames 300] [-Windowed]
#
# -Windowed plays the campaigns in a window instead (the renderer's side of every mission load: terrain textures,
# the campaign load screen; the run quits after the last mission). The game runs below normal priority.
# Logs: logs\campaign-tests\ (missions.txt: the "CAMPAIGN_TEST mission" lines, crc.txt: campaign, mission, name and
# logic CRC). Exit code: the failed campaigns.
param(
    [Parameter(Mandatory = $true)][string]$Game,
    [string[]]$Campaigns = @('USA', 'GLA', 'China', 'TRAINING'),
    [int]$Frames = 300,
    [int]$Seed = 1,
    [string]$Difficulty = 'normal',
    [string]$ZeroHourData = $env:CNC_GENERALS_ZH_PATH,
    [string]$GeneralsData = $env:CNC_GENERALS_PATH,
    [string]$WorkDir = $env:TEMP,
    [int]$TimeoutSeconds = 1800,
    [switch]$Windowed
)
$ErrorActionPreference = 'Stop'

$projectRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
. (Join-Path $projectRoot 'scripts\ci\Wait-ProcessWithTimeout.ps1')  # the game runs with a time limit
$Game = (Resolve-Path $Game).Path
# As run-replay-tests-windows.ps1: the environment, else the install paths in the registry.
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
if (-not $ZeroHourData) { $ZeroHourData = Get-InstallPath 'Software\Electronic Arts\EA Games\Command and Conquer Generals Zero Hour' }
if (-not $GeneralsData) { $GeneralsData = Get-InstallPath 'Software\Electronic Arts\EA Games\Generals' }
if (-not $ZeroHourData -or -not (Test-Path $ZeroHourData)) { Write-Error "Zero Hour data not found (CNC_GENERALS_ZH_PATH)"; exit 100 }
if (-not $GeneralsData -or -not (Test-Path $GeneralsData)) { Write-Error "Generals data not found (CNC_GENERALS_PATH)"; exit 100 }

$logDir = Join-Path $projectRoot 'logs\campaign-tests'
New-Item -ItemType Directory -Force $logDir | Out-Null
Remove-Item (Join-Path $logDir '*') -Force -ErrorAction SilentlyContinue
$userData = Join-Path $WorkDir ("campaign-profile-" + [guid]::NewGuid().ToString('N').Substring(0, 8))
New-Item -ItemType Directory -Force $userData | Out-Null
$env:GENERALSX_USER_DATA_DIR = $userData
$env:CNC_GENERALS_ZH_PATH = $ZeroHourData
$env:CNC_GENERALS_PATH = $GeneralsData
$gameDir = Split-Path $Game

$failed = 0
try {
    foreach ($campaign in $Campaigns) {
        $log = Join-Path $logDir "$campaign.log"
        $arguments = "-noaudio -campaignTest $campaign -campaignTestFrames $Frames -campaignTestSeed $Seed -campaignTestDifficulty $Difficulty"
        if ($Windowed) { $arguments = "-win $arguments -campaignTestQuit" } else { $arguments = "-headless $arguments" }
        $start = Get-Date
        $p = Start-Process -FilePath $Game -ArgumentList $arguments -WorkingDirectory $gameDir `
            -RedirectStandardOutput "$log.stdout.tmp" -RedirectStandardError "$log.stderr.tmp" -PassThru
        $null = $p.Handle  # without a cached handle, ExitCode stays empty after the process exits
        try { $p.PriorityClass = 'BelowNormal' } catch { }
        $code = Wait-ProcessWithTimeout -Process $p -TimeoutSeconds $TimeoutSeconds -CommandLine "$Game $arguments"
        Get-Content "$log.stderr.tmp", "$log.stdout.tmp" -ErrorAction SilentlyContinue | Set-Content $log
        Remove-Item "$log.stdout.tmp", "$log.stderr.tmp" -ErrorAction SilentlyContinue
        $seconds = [int]((Get-Date) - $start).TotalSeconds
        $missions = @(Select-String -LiteralPath $log -Pattern '^CAMPAIGN_TEST mission ' | ForEach-Object { $_.Line })
        $missions | Add-Content (Join-Path $logDir 'missions.txt')
        foreach ($line in $missions) {
            if ($line -match ' campaign=(\S+) mission=(\d+) name=(\S+) .* crc=([0-9A-F]+)') {
                "$($Matches[1]) $($Matches[2]) $($Matches[3]) $($Matches[4])" | Add-Content (Join-Path $logDir 'crc.txt')
            }
            "   " + $line.Substring('CAMPAIGN_TEST mission '.Length)
        }
        $result = Select-String -LiteralPath $log -Pattern '^CAMPAIGN_TEST (ok|error)' | Select-Object -First 1
        if ($code -eq 0 -and $result -and $result.Line.StartsWith('CAMPAIGN_TEST ok ')) {
            "PASS  $campaign  ($seconds s)  $($result.Line.Substring('CAMPAIGN_TEST '.Length))"
        } else {
            $failed++
            $last = (Select-String -LiteralPath $log -Pattern 'CAMPAIGN_TEST start|terrain atlas|ERROR|crash' | Select-Object -Last 2 | ForEach-Object { $_.Line }) -join ' '
            $what = if ($result) { $result.Line } else { "no result line; last: $last" }
            "FAIL  $campaign  ($seconds s)  exit ${code}: $what"
        }
    }
} finally {
    Remove-Item $userData -Recurse -Force -ErrorAction SilentlyContinue
}
"-- $($Campaigns.Count) campaigns, $failed failed (logs: $logDir)"
exit $failed
