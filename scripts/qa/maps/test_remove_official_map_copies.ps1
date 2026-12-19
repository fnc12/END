# Test of remove_official_map_copies.ps1: powershell -NoProfile -ExecutionPolicy Bypass -File <this>. Exit code 0 passed.
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'remove_official_map_copies.ps1')
$root = Join-Path ([IO.Path]::GetTempPath()) ('end-official-copies-' + [Guid]::NewGuid().ToString('N'))
function Write-Map([string]$Relative) {
    $path = Join-Path $root $Relative
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $path) | Out-Null
    Set-Content -LiteralPath $path -Value 'map'
    $path
}
$failures = 0
function Check([string]$What, [bool]$Ok) {
    if ($Ok) { Write-Output "ok   $What" } else { Write-Output "FAIL $What"; $script:failures++ }
}
try {
    $hormuz = Write-Map 'Documents\Maps\straight to hormuz\Straight to Hormuz.endmap'
    $pripyat = Write-Map 'UserData\Maps\Pripyat V3\Pripyat V3.endmap'
    $note = Write-Map 'UserData\Maps\Pripyat V3\notes.txt'
    $mine = Write-Map 'Documents\Maps\Straight to Hormuz (my edit)\Straight to Hormuz (my edit).endmap'
    $other = Write-Map 'Documents\Maps\Alpine\Alpine.map'
    $removed = @(Remove-OfficialMapCopies -Names @('Straight to Hormuz', 'Pripyat V3') `
            -MapsFolders @((Join-Path $root 'Documents\Maps'), (Join-Path $root 'UserData\Maps'), (Join-Path $root 'missing')))
    Check 'both copies removed' ($removed.Count -eq 2 -and $removed -contains $hormuz -and $removed -contains $pripyat)
    Check 'the empty folder is gone' (-not (Test-Path -LiteralPath (Split-Path -Parent $hormuz)))
    Check 'the other files of a folder stay' (Test-Path -LiteralPath $note)
    Check "the user's own maps stay" ((Test-Path -LiteralPath $mine) -and (Test-Path -LiteralPath $other))
} finally {
    Remove-Item -LiteralPath $root -Recurse -Force -ErrorAction SilentlyContinue
}
exit $failures
