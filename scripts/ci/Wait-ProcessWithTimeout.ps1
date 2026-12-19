# The Windows twin of scripts/ci/run-with-timeout.sh, for a game run started with Start-Process -PassThru:
#
#   . (Join-Path $projectRoot 'scripts\ci\Wait-ProcessWithTimeout.ps1')
#   $code = Wait-ProcessWithTimeout -Process $p -TimeoutSeconds 900 -CommandLine "$Game $arguments"
#
# Returns the process's exit code when it ends in time. When it is still running after -TimeoutSeconds, the process
# and every process it started are killed (taskkill /T /F), the line "TIMEOUT: <command> after N s" goes to stderr and
# the result is 'timeout' (the scripts count it as a failed run). Read $p.Handle right after Start-Process: without a
# cached handle the exit code stays empty.

function Stop-ProcessTree {
    param([Parameter(Mandatory = $true)][int]$Id)
    if ($env:OS -eq 'Windows_NT') {
        & taskkill.exe /T /F /PID $Id 2>&1 | Out-Null
    } else {
        # pwsh on macOS or Linux (the helper's own test): the children first, then the process.
        $children = @(& pgrep -P $Id 2> $null)
        foreach ($child in $children) { if ($child) { Stop-ProcessTree -Id ([int]$child) } }
        Stop-Process -Id $Id -Force -ErrorAction SilentlyContinue
    }
}

function Wait-ProcessWithTimeout {
    param(
        [Parameter(Mandatory = $true)][System.Diagnostics.Process]$Process,
        [Parameter(Mandatory = $true)][int]$TimeoutSeconds,
        [Parameter(Mandatory = $true)][string]$CommandLine
    )
    if ($Process.WaitForExit($TimeoutSeconds * 1000)) {
        $Process.WaitForExit()
        return $Process.ExitCode
    }
    Stop-ProcessTree -Id $Process.Id
    $null = $Process.WaitForExit(10000)
    [Console]::Error.WriteLine("TIMEOUT: $CommandLine after $TimeoutSeconds s")
    return 'timeout'
}
