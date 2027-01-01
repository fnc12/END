# Copy the owner's replays and user maps on a Windows machine (the gaming PC) into one folder with plain names,
# for fetch-owner-replays.sh to take them with tar over ssh (the real folders have Cyrillic names under OneDrive,
# which do not survive cmd and tar's command line).
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File stage-owner-replays-windows.ps1 [-Outbox D:\ci\replay-stand\outbox]
#
# Result: <Outbox>\replays\<first 16 hex digits of SHA-256>.rep, <Outbox>\replays\index.tsv (UTF-8: id, size, last
# write time UTC, source folder, file name) and <Outbox>\maps\<n>\ (a copy of the n-th user data folder's Maps).
# The outbox holds copies only: a replay gone from the owner's folders is removed from it too. The owner's
# folders are only read.
param([string]$Outbox = "D:\ci\replay-stand\outbox")
$ErrorActionPreference = "Stop"

# The game's user data folder: "Command and Conquer Generals Zero Hour Data" in Documents, which OneDrive may
# move (OneDrive\Documents or a localized OneDrive\<Documents>), and the END install's own Replays folder.
$dataName = "Command and Conquer Generals Zero Hour Data"
$candidates = @([Environment]::GetFolderPath("MyDocuments"), (Join-Path $env:USERPROFILE "Documents"))
if (Test-Path (Join-Path $env:USERPROFILE "OneDrive")) {
    $candidates += Get-ChildItem -Directory (Join-Path $env:USERPROFILE "OneDrive") | ForEach-Object { $_.FullName }
}
$dataFolders = $candidates | ForEach-Object { Join-Path $_ $dataName } | Where-Object { Test-Path $_ } |
    ForEach-Object { (Resolve-Path $_).Path } | Sort-Object -Unique
$replayFolders = @($dataFolders | ForEach-Object { Join-Path $_ "Replays" }) + @("D:\END\Game\Replays") |
    Where-Object { Test-Path $_ }

$replaysOut = Join-Path $Outbox "replays"
$mapsOut = Join-Path $Outbox "maps"
New-Item -ItemType Directory -Force $replaysOut, $mapsOut | Out-Null

$index = New-Object System.Collections.Generic.List[string]
$kept = @{}
foreach ($folder in $replayFolders) {
    foreach ($replay in Get-ChildItem -File -Filter *.rep $folder) {
        $id = (Get-FileHash -Algorithm SHA256 $replay.FullName).Hash.Substring(0, 16).ToLowerInvariant()
        $target = Join-Path $replaysOut "$id.rep"
        if (-not (Test-Path $target)) {
            Copy-Item $replay.FullName $target
        }
        $kept["$id.rep"] = $true
        $index.Add(("{0}`t{1}`t{2}`t{3}`t{4}" -f $id, $replay.Length,
            $replay.LastWriteTimeUtc.ToString("yyyy-MM-ddTHH:mm:ssZ"), $folder, $replay.Name))
    }
}
foreach ($stale in Get-ChildItem -File -Filter *.rep $replaysOut) {
    if (-not $kept.ContainsKey($stale.Name)) {
        Remove-Item $stale.FullName
    }
}
[System.IO.File]::WriteAllLines((Join-Path $replaysOut "index.tsv"), $index, (New-Object System.Text.UTF8Encoding $false))

# Maps: mirrored per user data folder (robocopy /MIR touches only the outbox copy).
$number = 0
foreach ($folder in $dataFolders) {
    $maps = Join-Path $folder "Maps"
    if (Test-Path $maps) {
        robocopy $maps (Join-Path $mapsOut $number) /MIR /NFL /NDL /NJH /NJS /NP | Out-Null
        if ($LASTEXITCODE -ge 8) {
            throw "robocopy $maps failed: $LASTEXITCODE"
        }
        $number += 1
    }
}
Write-Output ("staged {0} replays from {1} folders, maps of {2} folders" -f $index.Count, @($replayFolders).Count, $number)
exit 0
