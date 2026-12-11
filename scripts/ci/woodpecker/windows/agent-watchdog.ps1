# GeneralsX @build fnc12 11/12/2026 Keeps END's Woodpecker agent (ci.endrts.com) running on the gaming PC: starts it,
# and starts it again when it dies. It keeps running while the owner plays (his decision, 11/12/2026: CI matters more
# than a game in progress); it stays out of his way through priority instead: idle CPU priority with very low I/O and
# memory priority (scripts/qa/windows-low-priority.ps1), inherited by every job, and 2 build jobs (etc\agent.env).
# The CI's own test games run headless from D:\ci\ (the build tree END_CI_BUILD_DIR), never from his game folder.
# Started at boot by the scheduled task "END Woodpecker agent" (install-agent.ps1), as SYSTEM.
#
# The agent's environment: etc\agent.env and etc\agent-secret.env (KEY=VALUE lines).
# Log: logs\watchdog.log, the agent's own output: logs\agent.log.
param(
    [string]$Root = 'D:\ci\woodpecker',
    [int]$PollSeconds = 15
)
$ErrorActionPreference = 'Stop'

. (Join-Path $Root 'bin\windows-low-priority.ps1')

$logFile = Join-Path $Root 'logs\watchdog.log'
$agentPath = Join-Path $Root 'bin\woodpecker-agent.exe'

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
    $agent = Start-Process -FilePath $agentPath -WorkingDirectory $Root -PassThru -WindowStyle Hidden `
        -RedirectStandardOutput (Join-Path $Root 'logs\agent.log') -RedirectStandardError (Join-Path $Root 'logs\agent-error.log')
    # The secret stays in this process' environment only as long as needed to start the agent.
    [Environment]::SetEnvironmentVariable('WOODPECKER_AGENT_SECRET', $null, 'Process')
    Set-LowPriority -Id $agent.Id
    Write-Log "agent started (pid $($agent.Id))"
    return $agent
}

Write-Log 'watchdog started'
# An agent already running (the watchdog was restarted, the agent was not) is kept, with its job.
$agent = Get-Process -Name 'woodpecker-agent' -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $agentPath } | Select-Object -First 1
if ($agent) {
    Set-LowPriority -Id $agent.Id
    Write-Log "agent already running (pid $($agent.Id)), kept"
}
while ($true) {
    try {
        if (-not $agent -or $agent.HasExited) {
            if ($agent) { Write-Log "agent exited (pid $($agent.Id))" }
            $agent = Start-Agent
        }
    } catch {
        Write-Log "error: $($_.Exception.Message)"
        Start-Sleep -Seconds 60
    }
    Start-Sleep -Seconds $PollSeconds
}
