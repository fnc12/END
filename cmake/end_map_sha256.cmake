# GeneralsX @feature fnc12 08/12/2026 SHA-256 of the EndMap library (Core/Libraries/Source/EndMap/src/sha256.cpp) as
# a target of its own: the map digests use it, and so does EndOnline's sign-in (PKCE), which must not pull in
# the map library and its SQLite. Included by both; whichever comes first defines the target.
include_guard(GLOBAL)

add_library(end_map_sha256 STATIC ${CMAKE_CURRENT_LIST_DIR}/../Core/Libraries/Source/EndMap/src/sha256.cpp)
target_include_directories(end_map_sha256 PUBLIC ${CMAKE_CURRENT_LIST_DIR}/../Core/Libraries/Source/EndMap/include)
target_compile_features(end_map_sha256 PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(end_map_sha256 PRIVATE /W4 /utf-8)
else()
    target_compile_options(end_map_sha256 PRIVATE -Wall -Wextra)
endif()
