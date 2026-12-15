@echo off
rem build-end-maps.sh's steps on Windows (the gaming PC, it holds the game data): end-editor-cli (x64), END's official
rem maps made from nothing with it, packed into EndMaps.big. Used by end-release-packages.yml (the release) and ci.yml
rem (every master build's Windows game).
rem
rem   scripts\release\build-end-maps-windows.cmd <build dir of end-editor-cli> <work dir> <out\EndMaps.big>
rem
rem Game data: CNC_GENERALS_ZH_PATH, CNC_GENERALS_PATH (the runner's .env). Python 3.12 in C:\Python312, Visual Studio
rem 2022 Community. Builds with 2 jobs (the owner plays on this PC). Exit code 0 when the archive is written.
setlocal
set "CLI_BUILD=%~1"
set "WORK=%~2"
set "OUT=%~3"
if "%OUT%"=="" (echo usage: build-end-maps-windows.cmd ^<cli build dir^> ^<work dir^> ^<out\EndMaps.big^> & exit /b 100)
set "PATH=C:\Python312;C:\Python312\Scripts;%PATH%"
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul || exit /b 1
set "NINJA=C:/Program Files/Microsoft Visual Studio/2022/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/Ninja/ninja.exe"
cmake -S Editor\core -B "%CLI_BUILD%" -G Ninja -DCMAKE_MAKE_PROGRAM="%NINJA%" -DCMAKE_BUILD_TYPE=Release -DEND_EDITOR_BUILD_TESTS=OFF || exit /b 2
cmake --build "%CLI_BUILD%" --target end-editor-cli --parallel 2 || exit /b 3
if exist "%WORK%" rmdir /s /q "%WORK%"
python -I scripts\qa\maps\hormuz\build_hormuz_map.py "%CLI_BUILD%\end-editor-cli.exe" "%CNC_GENERALS_ZH_PATH%" "%CNC_GENERALS_PATH%" "%WORK%\maps" || exit /b 4
if not exist "%WORK%\maps\Straight to Hormuz\Straight to Hormuz.endmap" (echo the map was not written & exit /b 5)
mkdir "%WORK%\archive\Maps\Straight to Hormuz"
copy "%WORK%\maps\Straight to Hormuz\Straight to Hormuz.endmap" "%WORK%\archive\Maps\Straight to Hormuz\" >nul || exit /b 6
for %%F in ("%OUT%") do if not exist "%%~dpF" mkdir "%%~dpF"
if exist "%OUT%" del "%OUT%"
python -I scripts\tooling\build_big.py pack "%WORK%\archive" "%OUT%" || exit /b 7
certutil -hashfile "%WORK%\archive\Maps\Straight to Hormuz\Straight to Hormuz.endmap" SHA256
certutil -hashfile "%OUT%" SHA256
exit /b 0
