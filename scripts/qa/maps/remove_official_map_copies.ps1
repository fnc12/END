# One map is one copy (official_map_copies.py, its Windows half for deliver_maps_to_pc.ps1): a map that ships in
# EndMaps.big is not also a user map. Remove-OfficialMapCopies removes each <Maps>\<name>\<name>.endmap of the names
# (the folder's name in any case) and the folder when it is empty then; the user's other maps stay. It returns the
# files removed. Tested by test_remove_official_map_copies.ps1.
function Remove-OfficialMapCopies([string[]]$Names, [string[]]$MapsFolders) {
    $wanted = @{}
    foreach ($name in $Names) { $wanted[$name.ToLowerInvariant()] = $true }
    foreach ($maps in $MapsFolders) {
        if (-not (Test-Path -LiteralPath $maps -PathType Container)) { continue }
        foreach ($folder in @(Get-ChildItem -LiteralPath $maps -Directory -Force | Sort-Object Name)) {
            if (-not $wanted.ContainsKey($folder.Name.ToLowerInvariant())) { continue }
            foreach ($file in @(Get-ChildItem -LiteralPath $folder.FullName -File -Force)) {
                if ($file.Name -ieq ($folder.Name + '.endmap')) {
                    Remove-Item -LiteralPath $file.FullName -Force
                    $file.FullName
                }
            }
            if (-not (Get-ChildItem -LiteralPath $folder.FullName -Force)) { Remove-Item -LiteralPath $folder.FullName -Force }
        }
    }
}
