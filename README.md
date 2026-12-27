# END

**END stands for Empires Never Die.**

![Two fleets fight in the strait on the map Straight to Hormuz, next to a captured shipyard](website/src/img/hormuz-battle.jpg)

END is an open-source engine and modding platform for Command & Conquer Generals: Zero Hour.
It runs natively on **Windows, macOS and Linux** and plays the same game on all three: a match, a
replay or a campaign mission gives the same game logic on every platform, and our CI checks that.

**No game assets are included.** You need your own copy of Zero Hour
([Steam](https://store.steampowered.com/app/2732960/)).
END is a fan project, not affiliated with or endorsed by Electronic Arts.

## The map editor

The [**map editor**](docs/EDITOR.md) is the core of END. Every new mechanic in END reaches the game
through a map made with it. The first is *Straight to Hormuz*: a sea strait, shipyards to capture, four
kinds of ships and an oil price that follows how much fighting there is. More maps like it are planned.

The editor edits terrain (heights, textures, passability, water), places and edits objects, gives a
map its own units, weapons and buildings (`map.ini`), and has its own trigger system in the style of
Warcraft III. A map is one `.endmap` file, and players get everything in it without installing a mod.
Play starts the game on the map you are editing.

We want people to make new maps and new mechanics with us, in the editor and in the code.
[What the editor does today, and what is planned](docs/EDITOR.md).

## What END adds

- **Windows, macOS, Linux**: native builds, LAN games between all three. An online lobby through
  END's own server is in progress.
- **The END Editor**: see above and [docs/EDITOR.md](docs/EDITOR.md). It runs on macOS and Windows.
- **Maps with their own content**: one `.endmap` file holds the map and its objects, weapons,
  strings and triggers, for example the shipyards and ships of *Straight to Hormuz*.
- **Pictures from models**: button pictures for new units are drawn from their 3D models on the
  player's machine, so a map needs no EA art files to look right.
- **Same game on every platform**: on every change to master, test replays and every Zero Hour
  campaign mission are played on Windows, macOS and Linux, and their game logic checksums are
  compared. Any difference fails the check.

## Download

Ready-made builds: [endrts.com/download](https://endrts.com/download/) (END 0.1.0 for Windows and macOS;
Linux comes next). Later they will be built by our own CI. Or build from source:

## Build from source

You need the game data from your own copy of Zero Hour in every case. On Windows install the game
with Steam. On macOS and Linux, `scripts/get-assets.sh` downloads it from your Steam account with
`steamcmd` into `~/GeneralsX/GeneralsZH`.

### Windows

Prerequisites (one time):

- Visual Studio 2022 (or its Build Tools) with "Desktop development with C++";
- CMake, Git and Python 3 on the `PATH`;
- vcpkg:

  ```bat
  git clone https://github.com/microsoft/vcpkg C:\vcpkg
  C:\vcpkg\bootstrap-vcpkg.bat
  setx VCPKG_ROOT C:\vcpkg
  ```

Build, in a new "x86 Native Tools Command Prompt for VS 2022" (the game is 32-bit on Windows):

```bat
git clone https://github.com/fnc12/END.git
cd END
cmake --preset win32-vcpkg -DRTS_BUILD_GENERALS=OFF -DRTS_BUILD_OPTION_SAGE_PATCH=OFF -DSAGE_USE_DX8=ON
cmake --build build\win32-vcpkg --config Release --target z_generals
```

Install and play: copy everything in `build\win32-vcpkg\GeneralsMD\Release\` (`END.exe` and
its DLLs), `build\win32-vcpkg\generalsx.big` and the `assets\fonts` folder (as `fonts`) into your
Zero Hour folder, the one with the game's `.big` files. Keep the game's own `binkw32.dll` and
`mss32.dll`. Start `END.exe`. Or keep these files in a folder of their own and set
`CNC_GENERALS_ZH_PATH` and `CNC_GENERALS_PATH` to your Zero Hour and Generals folders.

### macOS

Apple Silicon, macOS 14 or later. Prerequisites (one time):

```sh
xcode-select --install
brew install cmake ninja meson pkgconf autoconf autoconf-archive automake libtool
brew install ffmpeg freetype fontconfig protobuf abseil openssl@3 glslang sdl3
brew install --cask steamcmd

# vcpkg: a full clone (a shallow clone breaks the manifest baseline), and recent:
# vcpkg.json names a baseline commit that an old checkout does not have yet
git clone https://github.com/microsoft/vcpkg ~/vcpkg && ~/vcpkg/bootstrap-vcpkg.sh
export VCPKG_ROOT=~/vcpkg

# the LunarG Vulkan SDK (not the Homebrew cask): https://vulkan.lunarg.com/sdk/home
export VULKAN_SDK=~/VulkanSDK/<version>/macOS
```

Build, get your game files, play:

```sh
git clone https://github.com/fnc12/END.git
cd END
./scripts/build/macos/build-macos-zh.sh
./scripts/build/macos/deploy-macos-zh.sh        # into ~/GeneralsX/GeneralsZH
./scripts/get-assets.sh <your_steam_username>   # the game data you own
cd ~/GeneralsX/GeneralsZH && ./run.sh -win
```

The first build also builds DXVK and the vcpkg packages, which takes a while.

### Linux

x86_64, Ubuntu 24.04 or newer (or another distribution with the same packages). Prerequisites (one
time):

```sh
sudo apt install build-essential cmake ninja-build git curl zip unzip tar pkg-config python3 \
  autoconf automake autoconf-archive libtool libltdl-dev patchelf nasm libprotobuf-dev protobuf-compiler \
  libasound2-dev libpulse-dev libaudio-dev libjack-dev libsndio-dev libpipewire-0.3-dev \
  libavcodec-dev libavformat-dev libavutil-dev libswresample-dev libswscale-dev \
  libpng-dev zlib1g-dev libfribidi-dev libthai-dev libdbus-1-dev libibus-1.0-dev libudev-dev liburing-dev \
  libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev libxss-dev libxtst-dev \
  libxkbcommon-dev libdrm-dev libgbm-dev libgl1-mesa-dev libgles2-mesa-dev libegl1-mesa-dev \
  libwayland-dev libdecor-0-dev libvulkan-dev

git clone https://github.com/microsoft/vcpkg ~/vcpkg && ~/vcpkg/bootstrap-vcpkg.sh
export VCPKG_ROOT=~/vcpkg
```

`steamcmd` for `get-assets.sh` comes from your distribution or from Valve.

Build, get your game files, play:

```sh
git clone https://github.com/fnc12/END.git
cd END
cmake --preset linux64-deploy -DRTS_BUILD_GENERALS=OFF
cmake --build build/linux64-deploy --target z_generals
./scripts/build/linux/deploy-linux-zh.sh         # into ~/GeneralsX/GeneralsZH
./scripts/get-assets.sh <your_steam_username>    # the game data you own
./scripts/build/linux/run-linux-zh.sh -win
```

For text that looks as on Windows, install Microsoft's core fonts (Arial): `sudo apt install
ttf-mscorefonts-installer` on Ubuntu and Debian (the multiverse or contrib repository), the corefonts package
of your distribution elsewhere. Without them the game draws with the bundled Liberation Sans: the same widths,
a slightly different look.

Without installing the packages, `./scripts/build/linux/docker-build-linux-zh.sh` builds the same
preset in a Docker image (Ubuntu 26.04). The result needs a system at least that new (glibc 2.43);
on an older one, build natively as above.

## Lineage & credits

END is a fork of [Ammaar Reshi's iPhone/iPad port](https://github.com/ammaarreshi/Generals-Mac-iOS-iPad),
which stands on a long chain of community work:

| Who | For |
|---|---|
| Westwood / EA Pacific | this amazing game |
| [EA](https://github.com/electronicarts/CnC_Generals_Zero_Hour) | open source (GPL v3) |
| [TheSuperHackers](https://github.com/TheSuperHackers/GeneralsGameCode) ([xezon](https://github.com/xezon) & team) | engine fixes, modern compiler |
| [OmniBlade](https://github.com/OmniBlade) | CMake build |
| [feliwir](https://github.com/feliwir) | SDL3, OpenAL audio, FFmpeg video, fonts |
| [Fighter19](https://github.com/Fighter19/CnC_Generals_Zero_Hour) | first Linux port, 64-bit, ARM, DXVK |
| [d10sfan](https://github.com/d10sfan) | SDL3 window & input, Linux packages |
| [fbraz3 (GeneralsX)](https://github.com/fbraz3/GeneralsX) | macOS & Linux port, DXVK for Mac |
| [GeneralsX contributors](https://github.com/fbraz3/GeneralsX/graphs/contributors) | graphics, audio, shadow fixes |
| [Ammaar Reshi](https://github.com/ammaarreshi/Generals-Mac-iOS-iPad) | iPhone & iPad port, touch controls |
| [END](https://github.com/fnc12/END) | map editor, maps with their own content, triggers, replays, the same game on every platform |
| [DXVK](https://github.com/doitsujin/dxvk), [MoltenVK](https://github.com/KhronosGroup/MoltenVK), [SDL](https://github.com/libsdl-org/SDL), [OpenAL Soft](https://github.com/kcat/openal-soft), [FFmpeg](https://github.com/FFmpeg/FFmpeg), [miniaudio](https://github.com/mackron/miniaudio), [SQLite](https://github.com/sqlite/sqlite) | the libraries it all stands on |

The iPhone and iPad port from that fork is still in the code, but it is not our focus now.

Engine code: **GPL v3** (EA's source release, then the chain above, then END).
Game assets: not included, not licensed here.
