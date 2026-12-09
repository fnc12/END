# Base headers and debug utilities shared by all libraries
add_subdirectory(Source/Lib)

# WW common libraries decended from earliest C&C games
add_subdirectory(Source/WWVegas)

# profiling library
add_subdirectory(Source/profile)

# debugging library
add_subdirectory(Source/debug)

# crash dump library
add_subdirectory(Source/MiniDumper)

add_subdirectory(Source/Compression)

# GeneralsX @feature fnc12 01/12/2026 The END map file: schema, reader, writer, digest, EA map converter
# (docs/WORKDIR/planning/END-TRIGGERS-DESIGN.md 7). The editor core adds the same directory by path.
add_subdirectory(Source/EndMap)

# GeneralsX @feature fnc12 02/12/2026 The END trigger system: model, text form, checker, compiler and
# virtual machine (docs/WORKDIR/planning/END-TRIGGERS-DESIGN.md 5, 9). The editor core adds the same
# directory by path.
add_subdirectory(Source/EndTriggers)

# GeneralsX @feature fnc12 07/12/2026 The game's models without the engine: W3D, textures, the model loader
# and the cameo renderer (GameClient/ModelCameo.h). The editor core adds the same directory by path.
add_subdirectory(Source/EndModel)

# GeneralsX @feature fnc12 03/12/2026 The replay trace database (-replayTrace, GeneralsMD GameLogic/ReplayTrace.h):
# its schema in sqlite_orm and the writer.
add_subdirectory(Source/ReplayTraceStore)

# GeneralsX @feature fnc12 07/12/2026 END online: the relay protocol and the WebSocket connection to the END
# server (the engine's GameNetwork/OnlineRelay.h).
add_subdirectory(Source/EndOnline)

# GeneralsX @feature fnc12 09/12/2026 Map links from the web (endrts://map/<owner>/<map>): the link, the site's
# map.json, the download's check and the single-instance handoff (Common/MapLinks.h).
add_subdirectory(Source/EndLinks)

# GeneralsX @bugfix fnc12 07/12/2026 Windows: the user data of builds before the UTF-8 code page.
if(WIN32)
    add_subdirectory(Source/UserDataFolder)
endif()
