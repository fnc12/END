# GeneralsX @build fnc12 11/12/2026 Keeps END's Woodpecker agent (ci.endrts.com) running on the gaming PC, but never
# while the owner plays: when a game process (END.exe, GeneralsXZH.exe, generals.exe) runs from anywhere outside the CI
# folder (D:\ci\), the agent and every job it runs are stopped at once; the agent starts again 2 minutes after the last
# game closed. Started at boot by the scheduled task "END Woodpecker agent" (install-agent.ps1), as SYSTEM.
#
# The agent runs at idle CPU priority with very low I/O and memory priority (scripts/qa/windows-low-priority.ps1);
# the jobs it starts inherit that. Its environment: etc\agent.env and etc\agent-secret.env (KEY=VALUE lines).
# Log: logs\watchdog.log, the agent's own output: logs\agent.log.
param(
    [string]$Root = 'D:\ci\woodpecker',
    [int]$PollSeconds = 10,
    [int]$RestartDelaySeconds = 120
)
$ErrorActionPreference = 'Stop'

. (Join-Path $Root 'bin\windows-low-priority.ps1')

$gameNames = @('END', 'GeneralsXZH', 'generals')
$ciPrefix = 'D:\ci\'
$logFile = Join-Path $Root 'logs\watchdog.log'

function Write-Log([string]$message) {
    "$(Get-Date -Format 'yyyy-MM-dd HH:mm:ss') $message" | Add-Content -LiteralPath $logFile
}

# KEY=VALUE lines into a hashtable; blank lines and # comments are skipped.
function Read-EnvFile([string]$path) {
    $values = @{}
    foreach ($line in Get-Content -LiteralPath $path) {
        if ($line -match '^\s*(#|$)') { continue }
        $index = $line.IndexOf('=')
        if ($index -gt 0) { $values[$line.Substring(0, $index).Trim()] = $line.Substring($index + 1) }
    }
    return $values
}

# A game the owner started: one whose executable is not under the CI folder (the CI's own test games are).
function Get-OwnerGame {
    foreach ($process in Get-Process -Name $gameNames -ErrorAction SilentlyContinue) {
        $path = $process.Path
        if (-not $path -or -not $path.StartsWith($ciPrefix, [StringComparison]::OrdinalIgnoreCase)) { return $process }
    }
    return $null
}

function Start-Agent {
    $environment = Read-EnvFile (Join-Path $Root 'etc\agent.env')
    $secret = Read-EnvFile (Join-Path $Root 'etc\agent-secret.env')
    foreach ($key in $environment.Keys) {
        if ($key -eq 'PATH_PREPEND') { continue }
        [Environment]::SetEnvironmentVariable($key, $environment[$key], 'Process')
    }
    if ($environment.ContainsKey('PATH_PREPEND')) {
        [Environment]::SetEnvironmentVariable('PATH', $environment['PATH_PREPEND'] + ';' + [Environment]::GetEnvironmentVariable('PATH', 'Machine'), 'Process')
    }
    [Environment]::SetEnvironmentVariable('WOODPECKER_AGENT_SECRET', $secret['WOODPECKER_AGENT_SECRET'], 'Process')
    $agent = Start-Process -FilePath (Join-Path $Root 'bin\woodpecker-agent.exe') -WorkingDirectory $Root -PassThru -WindowStyle Hidden `
        -RedirectStandardOutput (Join-Path $Root 'logs\agent.log') -RedirectStandardError (Join-Path $Root 'logs\agent-error.log')
    # The secret stays in this process' environment only as long as needed to start the agent.
    [Environment]::SetEnvironmentVariable('WOODPECKER_AGENT_SECRET', $null, 'Process')
    Set-LowPriority -Id $agent.Id
    Write-Log "agent started (pid $($agent.Id))"
    return $agent
}

function Stop-Agent($agent, [string]$reason) {
    # /T: the job's processes too (compilers, test games).
    & taskkill.exe /PID $agent.Id /T /F | Out-Null
    Write-Log "agent stopped (pid $($agent.Id)): $reason"
}

Write-Log 'watchdog started'
# An agent left by an earlier watchdog (killed or restarted) would be a second one: stop it first.
$agentPath = Join-Path $Root 'bin\woodpecker-agent.exe'
foreach ($stale in Get-Process -Name 'woodpecker-agent' -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $agentPath }) {
    Stop-Agent $stale 'left by an earlier watchdog'
}
$agent = $null
$lastGameSeen = [DateTime]::MinValue
while ($true) {
    try {
        $game = Get-OwnerGame
        if ($game) { $lastGameSeen = Get-Date }
        $running = $agent -and -not $agent.HasExited
        if ($game -and $running) {
            Stop-Agent $agent "the owner's game runs ($($game.Name), pid $($game.Id))"
            $agent = $null
        } elseif (-not $game -and -not $running -and ((Get-Date) - $lastGameSeen).TotalSeconds -ge $RestartDelaySeconds) {
            $agent = Start-Agent
        }
    } catch {
        Write-Log "error: $($_.Exception.Message)"
    }
    Start-Sleep -Seconds $PollSeconds
}
