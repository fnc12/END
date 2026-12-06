# The Windows half of run-test-map.sh (runs inside the VM): play a map headless, print its TEST_MAP lines.
param(
    [Parameter(Mandatory = $true)][string]$Map,
    [string]$GameArgs = "",
    [int]$TimeoutSeconds = 600
)
$work = 'C:\endtest'
$name = [IO.Path]::GetFileNameWithoutExtension($Map)
if (Test-Path $work) { Remove-Item $work -Recurse -Force }
New-Item -ItemType Directory "$work\user\Maps\$name" -Force | Out-Null
Copy-Item $Map "$work\user\Maps\$name\"
$env:CNC_GENERALS_ZH_PATH = '\\Mac\Home\GeneralsX\steam\Command & Conquer Generals - Zero Hour'
$env:CNC_GENERALS_PATH = '\\Mac\Home\GeneralsX\steam\Command and Conquer Generals'
$env:GENERALSX_USER_DATA_DIR = "$work\user"
$arguments = "-headless -noaudio -testMap `"$work\user\Maps\$name\$name.endmap`" $GameArgs"
$process = Start-Process -FilePath C:\endgame\GeneralsXZH.exe -ArgumentList $arguments -WorkingDirectory C:\endgame `
    -RedirectStandardOutput "$work\game.log" -RedirectStandardError "$work\error.log" -PassThru -WindowStyle Hidden
$null = $process.Handle
if (-not $process.WaitForExit($TimeoutSeconds * 1000)) { $process.Kill(); $code = 124 } else { $code = $process.ExitCode }
Get-Content C:\endgame\BUILD.txt -ErrorAction SilentlyContinue | ForEach-Object { "build: $_" }
Get-Content "$work\game.log", "$work\error.log" | Select-String '^TEST_MAP (start|ok|error|logic_crc|cell)' | ForEach-Object { $_.Line }
"exit $code"
exit $code
