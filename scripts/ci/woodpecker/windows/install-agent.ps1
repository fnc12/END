# GeneralsX @build fnc12 11/12/2026 Installs END's Woodpecker agent (ci.endrts.com) on the gaming PC: Woodpecker
# v3.20.1 (checksum verified), local backend, one workflow at a time, label platform=windows, everything in
# D:\ci\woodpecker. A scheduled task "END Woodpecker agent" starts agent-watchdog.ps1 at boot as SYSTEM; the watchdog
# runs the agent at idle priority and restarts it if it dies (it keeps running while the owner plays).
#
# Run it elevated (an SSH session is not: use a one-shot SYSTEM scheduled task, docs/WORKDIR/support/WOODPECKER-CI.md),
# from a checkout of END:
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\ci\woodpecker\windows\install-agent.ps1
# The shared agent secret must already be in D:\ci\woodpecker\etc\agent-secret.env (one line
# WOODPECKER_AGENT_SECRET=..., piped there over SSH from the server's server.env; never typed, printed or committed).
# The game data and vcpkg paths are taken from the GitHub runner's .env (-RunnerEnv), or given as parameters.
param(
    [string]$Root = 'D:\ci\woodpecker',
    [string]$Version = '3.20.1',
    [string]$RunnerEnv = '',
    [string]$ZeroHourData = '',
    [string]$GeneralsData = '',
    [string]$VcpkgRoot = '',
    [string]$VcpkgBinaryCache = '',
    [string]$VcpkgDownloads = '',
    [string]$PythonDir = 'C:\Python312'
)
$ErrorActionPreference = 'Stop'
# Invoke-WebRequest's progress bar makes Windows PowerShell 5 download very slowly.
$ProgressPreference = 'SilentlyContinue'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$repo = (Resolve-Path (Join-Path $here '..\..\..\..')).Path
$taskName = 'END Woodpecker agent'

foreach ($dir in 'bin', 'etc', 'work', 'tmp', 'logs', 'dl') { New-Item -ItemType Directory -Force (Join-Path $Root $dir) | Out-Null }

$secretFile = Join-Path $Root 'etc\agent-secret.env'
if (-not (Test-Path $secretFile) -or -not (Select-String -LiteralPath $secretFile -Pattern '^WOODPECKER_AGENT_SECRET=.+' -Quiet)) {
    throw "$secretFile with the line WOODPECKER_AGENT_SECRET=... is missing"
}
# Only SYSTEM and the administrators may read the secret.
& icacls.exe $secretFile /inheritance:r /grant:r 'SYSTEM:(R)' 'Administrators:(F)' | Out-Null

# The agent, checked against the release's checksums.
$download = Join-Path $Root 'dl'
$base = "https://github.com/woodpecker-ci/woodpecker/releases/download/v$Version"
$zip = Join-Path $download 'woodpecker-agent_windows_amd64.zip'
Invoke-WebRequest -UseBasicParsing "$base/checksums.txt" -OutFile (Join-Path $download 'checksums.txt')
Invoke-WebRequest -UseBasicParsing "$base/woodpecker-agent_windows_amd64.zip" -OutFile $zip
$expected = (Select-String -LiteralPath (Join-Path $download 'checksums.txt') -Pattern ' woodpecker-agent_windows_amd64\.zip$').Line.Split(' ')[0]
$actual = (Get-FileHash -Algorithm SHA256 $zip).Hash.ToLowerInvariant()
if ($expected -ne $actual) { throw "checksum mismatch: expected $expected, got $actual" }
Expand-Archive -Force $zip (Join-Path $download 'x')
# Installing again: the running watchdog and agent hold the files.
if (Get-ScheduledTask -TaskName $taskName -ErrorAction SilentlyContinue) { Stop-ScheduledTask -TaskName $taskName }
Get-Process -Name 'woodpecker-agent' -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq (Join-Path $Root 'bin\woodpecker-agent.exe') } |
    ForEach-Object { & taskkill.exe /PID $_.Id /T /F | Out-Null }
Copy-Item -Force (Join-Path $download 'x\woodpecker-agent.exe') (Join-Path $Root 'bin\woodpecker-agent.exe')
Copy-Item -Force (Join-Path $here 'agent-watchdog.ps1') (Join-Path $Root 'bin\agent-watchdog.ps1')
Copy-Item -Force (Join-Path $repo 'scripts\qa\windows-low-priority.ps1') (Join-Path $Root 'bin\windows-low-priority.ps1')
"agent: $(& (Join-Path $Root 'bin\woodpecker-agent.exe') --version)"

# Game data and vcpkg: as the GitHub runner of this PC has them, unless given.
if (-not $RunnerEnv) {
    $RunnerEnv = Get-ChildItem 'D:\ci' -Directory -Filter 'actions-runner*' -ErrorAction SilentlyContinue |
        ForEach-Object { Join-Path $_.FullName '.env' } | Where-Object { Test-Path $_ } |
        Where-Object { Select-String -LiteralPath $_ -Pattern '^CNC_GENERALS_ZH_PATH=' -Quiet } | Select-Object -First 1
}
$runner = @{}
if ($RunnerEnv) {
    foreach ($line in Get-Content -LiteralPath $RunnerEnv) {
        $index = $line.IndexOf('=')
        if ($index -gt 0) { $runner[$line.Substring(0, $index)] = $line.Substring($index + 1) }
    }
}
function Pick([string]$given, [string]$key) {
    if ($given) { return $given }
    if ($runner.ContainsKey($key)) { return $runner[$key] }
    throw "no value for ${key}: pass it as a parameter or point -RunnerEnv at the GitHub runner's .env"
}
$zh = Pick $ZeroHourData 'CNC_GENERALS_ZH_PATH'
$generals = Pick $GeneralsData 'CNC_GENERALS_PATH'
$vcpkg = Pick $VcpkgRoot 'GENERALSX_VCPKG_ROOT'
$vcpkgCache = Pick $VcpkgBinaryCache 'GENERALSX_VCPKG_BINARY_CACHE'
$vcpkgDownloads = Pick $VcpkgDownloads 'GENERALSX_VCPKG_DOWNLOADS'

@"
# Woodpecker agent on the gaming PC for fnc12/END (ci.endrts.com), read by bin\agent-watchdog.ps1.
# The shared agent secret is in agent-secret.env (SYSTEM and administrators only).
WOODPECKER_SERVER=ci.endrts.com:443
WOODPECKER_GRPC_SECURE=true
WOODPECKER_HOSTNAME=gaming-pc
WOODPECKER_AGENT_CONFIG_FILE=$Root\etc\agent.conf
WOODPECKER_AGENT_LABELS=platform=windows,host=gaming-pc
WOODPECKER_MAX_WORKFLOWS=1
WOODPECKER_HEALTHCHECK_ADDR=127.0.0.1:3091
WOODPECKER_LOG_LEVEL=info
WOODPECKER_BACKEND=local
WOODPECKER_BACKEND_LOCAL_TEMP_DIR=$Root\tmp
TMP=$Root\tmp
TEMP=$Root\tmp
PATH_PREPEND=$PythonDir;$PythonDir\Scripts
# The job environment (the steps inherit the agent's). The owner plays here: 2 compiler jobs.
END_CI_ROOT=$Root\work
END_CI_BUILD_DIR=D:\ci\wpb
CMAKE_BUILD_PARALLEL_LEVEL=2
CNC_GENERALS_ZH_PATH=$zh
CNC_GENERALS_PATH=$generals
GENERALSX_VCPKG_ROOT=$vcpkg
GENERALSX_VCPKG_BINARY_CACHE=$vcpkgCache
GENERALSX_VCPKG_DOWNLOADS=$vcpkgDownloads
DOTNET_INSTALL_DIR=D:\ci\_dotnet
NUGET_PACKAGES=$Root\nuget
"@ | Set-Content -Encoding ASCII (Join-Path $Root 'etc\agent.env')

# The watchdog at boot, as SYSTEM, restarted if it dies.
$action = New-ScheduledTaskAction -Execute 'powershell.exe' `
    -Argument "-NoProfile -NonInteractive -ExecutionPolicy Bypass -WindowStyle Hidden -File `"$Root\bin\agent-watchdog.ps1`" -Root `"$Root`""
$trigger = New-ScheduledTaskTrigger -AtStartup
$settings = New-ScheduledTaskSettingsSet -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries -ExecutionTimeLimit ([TimeSpan]::Zero) `
    -RestartCount 999 -RestartInterval (New-TimeSpan -Minutes 1) -MultipleInstances IgnoreNew
$principal = New-ScheduledTaskPrincipal -UserId 'SYSTEM' -LogonType ServiceAccount -RunLevel Highest
Register-ScheduledTask -TaskName $taskName -Action $action -Trigger $trigger -Settings $settings -Principal $principal -Force | Out-Null
Start-ScheduledTask -TaskName $taskName
"installed and started: scheduled task '$taskName'; logs in $Root\logs"
