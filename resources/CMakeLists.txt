# Create gitinfo.cpp
set(GIT_PRE_CONFIGURE_FILE "${CMAKE_CURRENT_SOURCE_DIR}/gitinfo/gitinfo.cpp.in")
set(GIT_POST_CONFIGURE_FILE "${CMAKE_CURRENT_BINARY_DIR}/gitinfo.cpp")

include(gitinfo/git_watcher.cmake)

# GeneralsX @feature fnc12 08/12/2026 END's version (end-version.txt, MAJOR.MINOR.PATCH): the release packages
# and the game show the same number.
set(END_VERSION_FILE "${CMAKE_CURRENT_SOURCE_DIR}/../end-version.txt")
file(STRINGS "${END_VERSION_FILE}" END_VERSION LIMIT_COUNT 1)
string(STRIP "${END_VERSION}" END_VERSION)
if(NOT END_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR "end-version.txt must hold MAJOR.MINOR.PATCH, not '${END_VERSION}'")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${END_VERSION_FILE}")
configure_file(endversion/endversion.cpp.in "${CMAKE_CURRENT_BINARY_DIR}/endversion.cpp" @ONLY)
message(STATUS "END version: ${END_VERSION}")

# Create resources library
add_library(resources STATIC)

target_sources(resources PRIVATE
    "${CMAKE_CURRENT_BINARY_DIR}/gitinfo.cpp"
    gitinfo/gitinfo.h
    "${CMAKE_CURRENT_BINARY_DIR}/endversion.cpp"
    endversion/endversion.h
)

target_include_directories(resources PUBLIC
    gitinfo
    endversion
)

# Add resources (optional)
if (MSVC_IDE)
    target_sources(resources PRIVATE
        visualstudio/asciistring.natvis
        visualstudio/stllist.natvis
        visualstudio/stlvector.natvis
        visualstudio/unicodestring.natvis
        visualstudio/wwlib/hash.natvis
        visualstudio/wwlib/hashtemplate.natvis
        visualstudio/wwlib/listnode.natvis
        visualstudio/wwlib/mpsc_intrusive_queue.natvis
        visualstudio/wwlib/multilist.natvis
        visualstudio/wwlib/sharebuf.natvis
        visualstudio/wwlib/simplevec.natvis
        visualstudio/wwlib/slist.natvis
        visualstudio/wwlib/uarray.natvis
        visualstudio/wwlib/vector.natvis
        visualstudio/wwlib/widestring.natvis
        visualstudio/wwlib/wwstring.natvis
    )
endif()
