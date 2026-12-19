# Checks scripts/ci/Wait-ProcessWithTimeout.ps1 (Windows; pwsh on macOS and Linux too): a hung process is killed with
# its children and gives 'timeout' and the TIMEOUT line on stderr; a process that ends in time gives its exit code.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\ci\tests\test-wait-process-with-timeout.ps1
# Exit code: the failed checks.
param([string]$Case = '')
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '..\Wait-ProcessWithTimeout.ps1')
$onWindows = $env:OS -eq 'Windows_NT'

# The cases run in a child shell, so that its stderr (where the TIMEOUT line goes) can be read.
if ($Case) {
    $childFile = $args[0]
    if ($Case -eq 'hang') {
        # A process that hangs (30 s) and has a child of its own (the child's id goes to $childFile).
        if ($onWindows) {
            $command = "`$c = Start-Process -FilePath powershell.exe -ArgumentList '-NoProfile','-Command','Start-Sleep 30' -PassThru -WindowStyle Hidden; `$c.Id | Set-Content '$childFile'; Start-Sleep 30"
            $p = Start-Process -FilePath 'powershell.exe' -ArgumentList @('-NoProfile', '-Command', $command) -PassThru -WindowStyle Hidden
        } else {
            $script = "$childFile.sh"
            "sleep 30 &`necho `$! > '$childFile'`nwait`n" | Set-Content $script
            $p = Start-Process -FilePath 'bash' -ArgumentList $script -PassThru
        }
        $null = $p.Handle
        $code = Wait-ProcessWithTimeout -Process $p -TimeoutSeconds 3 -CommandLine 'hang 30'
    } else {
        if ($onWindows) {
            $p = Start-Process -FilePath 'cmd.exe' -ArgumentList @('/c', 'exit 7') -PassThru -WindowStyle Hidden
        } else {
            $script = "$childFile.sh"
            "exit 7`n" | Set-Content $script
            $p = Start-Process -FilePath 'bash' -ArgumentList $script -PassThru
        }
        $null = $p.Handle
        $code = Wait-ProcessWithTimeout -Process $p -TimeoutSeconds 30 -CommandLine 'exit 7'
    }
    Write-Output "code=$code"
    exit 0
}

$failed = 0
function Check([string]$description, [bool]$condition) {
    if ($condition) { Write-Host "PASS  $description" } else { Write-Host "FAIL  $description"; $script:failed++ }
}
$shell = (Get-Process -Id $PID).Path
$work = Join-Path ([System.IO.Path]::GetTempPath()) ("wait-process-test-" + [guid]::NewGuid().ToString('N').Substring(0, 8))
New-Item -ItemType Directory -Force $work | Out-Null
try {
    function Run-Case([string]$name) {
        $out = Join-Path $work "$name.out"
        $err = Join-Path $work "$name.err"
        $child = Join-Path $work "$name.child"
        $start = Get-Date
        $p = Start-Process -FilePath $shell -PassThru -Wait -NoNewWindow -RedirectStandardOutput $out -RedirectStandardError $err `
            -ArgumentList @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $PSCommandPath, '-Case', $name, $child)
        return @{
            Output = (Get-Content $out -Raw -ErrorAction SilentlyContinue)
            Error = (Get-Content $err -Raw -ErrorAction SilentlyContinue)
            Child = (Get-Content $child -ErrorAction SilentlyContinue | Select-Object -First 1)
            Seconds = ((Get-Date) - $start).TotalSeconds
        }
    }
    $hang = Run-Case 'hang'
    Check "a hung process gives 'timeout' ($($hang.Output.Trim()))" ($hang.Output -match 'code=timeout')
    Check "... and the line 'TIMEOUT: hang 30 after 3 s' on stderr" ($hang.Error -match '(?m)^TIMEOUT: hang 30 after 3 s')
    Check "... after its limit, not its own 30 s ($([int]$hang.Seconds) s)" ($hang.Seconds -lt 25)
    Check "... and the process it started is gone too" ([bool]$hang.Child -and -not (Get-Process -Id ([int]$hang.Child) -ErrorAction SilentlyContinue))
    $quick = Run-Case 'quick'
    Check "a process that ends in time gives its exit code ($($quick.Output.Trim()))" ($quick.Output -match 'code=7')
    Check "... and no TIMEOUT line" (-not ($quick.Error -match 'TIMEOUT'))
} finally {
    Remove-Item $work -Recurse -Force -ErrorAction SilentlyContinue
}
Write-Host "Failed checks: $failed"
exit $failed
