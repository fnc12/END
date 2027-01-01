# END @build fnc12 01/01/2027 vcpkg overlay triplet for Intel Macs (the macos-vulkan-x64 preset), the x86_64 twin of
# arm64-osx.cmake: vcpkg's packages get the game's minimum macOS, so the package check sees no newer Mach-O.
# END @build fnc12 01/01/2027 The same minimum as CMAKE_OSX_DEPLOYMENT_TARGET of macos-vulkan-x64 in CMakePresets.json
# (inherited from macos-vulkan). Below 13.3 the game does not compile yet (std::format, atomic wait).
# On an Apple Silicon Mac vcpkg cross-builds them (the host triplet stays arm64-osx for the tools).
#
# AFTER changing this triplet, the installed vcpkg packages must be rebuilt:
#   rm -rf build/macos-vulkan-x64/vcpkg_installed
#   cmake --preset macos-vulkan-x64

set(VCPKG_TARGET_ARCHITECTURE x64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_CMAKE_SYSTEM_NAME Darwin)
set(VCPKG_OSX_ARCHITECTURES x86_64)
set(VCPKG_OSX_DEPLOYMENT_TARGET "14.0")
