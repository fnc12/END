set(gamemath_SHARED_LIBS OFF CACHE BOOL "Force GameMath as static lib" FORCE)
set(GM_ENABLE_INTRINSICS OFF CACHE BOOL "Disable intrinsics for cross-arch determinism" FORCE)
set(GM_ENABLE_TESTS OFF CACHE BOOL "Disable GameMath tests" FORCE)

FetchContent_Declare(
    gamemath
    GIT_REPOSITORY https://github.com/TheSuperHackers/GameMath.git
    GIT_TAG        59f7ccd494f7e7c916a784ac26ef266f9f09d78d
)

FetchContent_MakeAvailable(gamemath)

# Ensure gamemath has position-independent code for 64-bit / PIE targets
if(TARGET gamemath)
    set_target_properties(gamemath PROPERTIES POSITION_INDEPENDENT_CODE ON)
    if(EMSCRIPTEN)
        # GeneralsX @build WebAssembly has no floating-point exception flags; preserve numeric results with no-op flags.
        target_compile_definitions(gamemath PRIVATE FE_INVALID=0 FE_INEXACT=0 FE_UNDERFLOW=0)
    endif()
    # GeneralsX @bugfix fnc12 06/12/2026 MSVC x86 with optimization gives gm_atan2f results one bit off from clang
    # and GCC (macOS arm64, Linux x86_64) for about 1 % of the inputs whose x and y are both negative (a unit's heading
    # in the third quadrant): measured over a million unit vectors around the circle, 11969 differed. Without
    # optimization for these two files (atan2f and the atanf it calls) all of them agree. Matrix3D::Get_Z_Rotation
    # uses it for every object's cached angle, so a turning ship desynced Windows (END-SHIPYARD-DESIGN.md 10.7).
    if(MSVC AND CMAKE_SIZEOF_VOID_P EQUAL 4)
        set_source_files_properties(
            "${gamemath_SOURCE_DIR}/float/e_atan2f.c"
            "${gamemath_SOURCE_DIR}/float/s_atanf.c"
            TARGET_DIRECTORY gamemath
            PROPERTIES COMPILE_OPTIONS "/Od")
    endif()
endif()

# Ensure GameMath includes are available to ALL targets
# to prevent one-definition-rule violations and ensure USE_DETERMINISTIC_MATH activates consistently.
include_directories(${gamemath_SOURCE_DIR}/include)

