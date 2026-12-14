# Builds END Editor for Windows: the C++ core as end_editor_core_c.dll (CMake, MSVC x64, with its
# unit tests and the command line harness) and the WPF client (with its tests, EndEditor.Tests), published self-contained into one
# folder (no .NET install needed to run it).
#   powershell -ExecutionPolicy Bypass -File Editor\windows\build.ps1 [-Out <folder>] [-Build <folder>] [-SkipTests] [-Jobs <n>]
# -Jobs limits the parallel compilers (CMake and dotnet; default: all cores), e.g. while the PC is in use.
# Defaults: build\editor-windows\ (core build tree and app) next to the repository's Editor folder.
param(
    [string]$Out = "",
    [string]$Build = "",
    [switch]$SkipTests,
    [int]$Jobs = 0
)
$ErrorActionPreference = 'Stop'
$editor = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$root = Split-Path $editor
if (-not $Build) { $Build = Join-Path $root 'build\editor-windows' }
if (-not $Out) { $Out = Join-Path $Build 'END Editor' }
$coreBuild = Join-Path $Build 'core'

# MSVC x64 environment (vswhere finds Visual Studio or the Build Tools).
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw "MSVC (Visual Studio or the Build Tools with the C++ x64 tools) not found" }
$vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvarsall.bat'
# x64 binaries; on an ARM64 Windows the ARM64-hosted x64 cross compilers (the x64 ones run emulated).
$arch = if ($env:PROCESSOR_ARCHITECTURE -eq 'ARM64') { 'arm64_amd64' } else { 'x64' }
cmd /c "`"$vcvars`" $arch >nul && set" | ForEach-Object {
    if ($_ -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($matches[1], $matches[2]) }
}
$ninja = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe'
$generator = if (Test-Path $ninja) { @('-G', 'Ninja', "-DCMAKE_MAKE_PROGRAM=$ninja") } else { @() }

$tests = if ($SkipTests) { 'OFF' } else { 'ON' }
& cmake -S (Join-Path $editor 'core') -B $coreBuild @generator -DCMAKE_BUILD_TYPE=Release "-DEND_EDITOR_BUILD_TESTS=$tests"
if ($LASTEXITCODE -ne 0) { throw "cmake configure failed" }
# A number always: Windows PowerShell 5.1 splats a lone '--parallel' as '-' (cmake: "Unknown argument -").
$parallel = if ($Jobs -gt 0) { $Jobs } else { [Environment]::ProcessorCount }
& cmake --build $coreBuild --parallel $parallel
if ($LASTEXITCODE -ne 0) { throw "core build failed" }
if (-not $SkipTests) {
    & (Join-Path $coreBuild 'end_editor_tests.exe')
    if ($LASTEXITCODE -ne 0) { throw "core tests failed ($LASTEXITCODE)" }
}

if (-not $SkipTests) {
    # The client's logic without a window (Themes: the theme from the Windows app mode, the palette).
    & dotnet test (Join-Path $PSScriptRoot 'EndEditor.Tests\EndEditor.Tests.csproj') $(if ($Jobs -gt 0) { "-maxcpucount:$Jobs" })
    if ($LASTEXITCODE -ne 0) { throw "client tests failed ($LASTEXITCODE)" }
}

$dll = Join-Path $coreBuild 'end_editor_core_c.dll'
# The pinned SQLite (cmake/sqlite.cmake) the client reads the store with, from the same build.
$sqliteDll = Join-Path $coreBuild 'end_sqlite3.dll'
# The version of END (end-version.txt): the .exe's file and product version.
$version = (Get-Content (Join-Path $root 'end-version.txt') -TotalCount 1).Trim()
& dotnet publish (Join-Path $PSScriptRoot 'EndEditor\EndEditor.csproj') -c Release -r win-x64 --self-contained true `
    "-p:EndEditorCoreDll=$dll" "-p:EndEditorSqliteDll=$sqliteDll" "-p:Version=$version" -o $Out $(if ($Jobs -gt 0) { "-maxcpucount:$Jobs" })
if ($LASTEXITCODE -ne 0) { throw "dotnet publish failed" }
# No SQLite but the pinned one in the app (a NuGet e_sqlite3 would be a second build).
if (Get-ChildItem $Out -Recurse -Filter 'e_sqlite3*') { throw "a NuGet e_sqlite3 is in $Out" }
Write-Host "built: $(Join-Path $Out 'END Editor.exe')"
