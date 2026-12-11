# The Windows half of run-resolution-change-windows-vm.sh (runs inside the VM, in the signed-in user's session): the
# game (C:\endgame\END.exe) starts at -Start ("W H", from Options.ini), windowed or fullscreen, changes its resolution
# through OPTIONS to -Target ("W x H", as the menu lists it) by -shellClicks, then either lets the "keep this
# resolution?" dialog time out (-Answer timeout) or presses OK (-Answer ok). Prints the game's SHELL_ lines, the
# reset lines and Options.ini's Resolution at the end; the game's screenshots stay in C:\endres\user\Screenshots.
param(
    [Parameter(Mandatory = $true)][string]$Start,
    [Parameter(Mandatory = $true)][string]$Target,
    [ValidateSet('timeout', 'ok')][string]$Answer = 'timeout',
    [switch]$Windowed,
    [string]$ExtraArgs = "",
    [string]$ExtraOptions = "",
    [string]$ExtraEnvironment = "",
    [int]$TimeoutSeconds = 240
)
# prlctl exec keeps the quotes that hold a value with spaces together.
$Start = $Start.Trim("'")
$Target = $Target.Trim("'")
$work = 'C:\endres'
Get-Process END -ErrorAction SilentlyContinue | Where-Object { $_.Path -like 'C:\endgame\*' } | Stop-Process -Force
if (Test-Path $work) { Remove-Item $work -Recurse -Force }
New-Item -ItemType Directory "$work\user" -Force | Out-Null
"Resolution = $Start`r`nCursorCaptureEnabledInWindowedGame = no`r`nScreenEdgeScrollEnabledInWindowedApp = no`r`n" |
    Set-Content -Encoding ascii "$work\user\Options.ini"
# More Options.ini lines, ";" between them.
foreach ($line in $ExtraOptions.Trim("'").Split(';')) { if ($line) { Add-Content -Encoding ascii "$work\user\Options.ini" $line } }
$env:CNC_GENERALS_ZH_PATH = '\\Mac\Home\GeneralsX\steam\Command & Conquer Generals - Zero Hour'
$env:CNC_GENERALS_PATH = '\\Mac\Home\GeneralsX\steam\Command and Conquer Generals'
$env:GENERALSX_USER_DATA_DIR = "$work\user"
# More environment variables, "NAME=value;NAME=value".
foreach ($assignment in $ExtraEnvironment.Trim("'").Split(';')) {
    if ($assignment -match '^([^=]+)=(.*)$') { Set-Item "env:$($Matches[1])" $Matches[2] }
}
# Seconds are counted from the step before (the first from the shell's start).
$change = "@display,25;MainMenu.wnd:ButtonOptions,1;OptionsMenu.wnd:ComboBoxResolution=$Target,3;OptionsMenu.wnd:ButtonAccept,1;@display,4;@screenshot,0.5"
if ($Answer -eq 'ok') {
    $clicks = "$change;MessageBox.wnd:ButtonOk,1;@display,20;@screenshot,0.5;@display,1;@quit,1"
} else {
    $clicks = "$change;@display,6;@display,12;@screenshot,0.5;@display,1;@quit,1"
}
$arguments = "-noaudio -nologo $($ExtraArgs.Trim("'")) -shellClicks `"$clicks`""
if ($Windowed) { $arguments = "-win $arguments" }
$process = Start-Process -FilePath C:\endgame\END.exe -ArgumentList $arguments -WorkingDirectory C:\endgame `
    -RedirectStandardOutput "$work\game.log" -RedirectStandardError "$work\error.log" -PassThru
$null = $process.Handle
if (-not $process.WaitForExit($TimeoutSeconds * 1000)) { $process.Kill(); $code = 124 } else { $code = $process.ExitCode }
Get-Content C:\endgame\BUILD.txt -ErrorAction SilentlyContinue | ForEach-Object { "build: $_" }
Get-Content "$work\game.log", "$work\error.log" | Select-String '^(SHELL_|\[END\] Display)' | ForEach-Object { $_.Line }
Get-Content "$work\user\Options.ini" | Select-String '^Resolution =' | ForEach-Object { "options: $($_.Line)" }
"exit $code"
