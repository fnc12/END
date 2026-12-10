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

# GeneralsX @build fnc12 10/12/2026 The Windows version resource (endversion/endversion.rc.in) for END's own programs:
# ProductName "END", ProductVersion end-version.txt, as the code signing service requires of every file it signs.
# end_add_version_resource(<target> <description> <original file name>) adds it to an executable or a DLL.
string(REPLACE "." ";" END_VERSION_PARTS "${END_VERSION}")
list(GET END_VERSION_PARTS 0 END_VERSION_MAJOR)
list(GET END_VERSION_PARTS 1 END_VERSION_MINOR)
list(GET END_VERSION_PARTS 2 END_VERSION_PATCH)
set_property(GLOBAL PROPERTY END_VERSION "${END_VERSION}")
set_property(GLOBAL PROPERTY END_VERSION_MAJOR "${END_VERSION_MAJOR}")
set_property(GLOBAL PROPERTY END_VERSION_MINOR "${END_VERSION_MINOR}")
set_property(GLOBAL PROPERTY END_VERSION_PATCH "${END_VERSION_PATCH}")
set_property(GLOBAL PROPERTY END_VERSION_RC_TEMPLATE "${CMAKE_CURRENT_SOURCE_DIR}/endversion/endversion.rc.in")

function(end_add_version_resource target description original_filename)
    if(NOT MSVC)  # as RTS.RC: the MinGW builds go without resource files
        return()
    endif()
    foreach(part END_VERSION END_VERSION_MAJOR END_VERSION_MINOR END_VERSION_PATCH END_VERSION_RC_TEMPLATE)
        get_property(${part} GLOBAL PROPERTY ${part})
    endforeach()
    get_target_property(target_type ${target} TYPE)
    if(target_type STREQUAL "SHARED_LIBRARY")
        set(END_PROGRAM_FILETYPE "VFT_DLL")
    else()
        set(END_PROGRAM_FILETYPE "VFT_APP")
    endif()
    set(END_PROGRAM_DESCRIPTION "${description}")
    set(END_PROGRAM_ORIGINAL_FILENAME "${original_filename}")
    get_filename_component(END_PROGRAM_INTERNAL_NAME "${original_filename}" NAME_WE)
    set(rc_file "${CMAKE_CURRENT_BINARY_DIR}/${target}_endversion.rc")
    configure_file("${END_VERSION_RC_TEMPLATE}" "${rc_file}" @ONLY)
    target_sources(${target} PRIVATE "${rc_file}")
endfunction()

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
