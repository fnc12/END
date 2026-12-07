# EndModel: the game's models read without the engine: the W3D reader (meshes, skeletons, HLODs,
# animations), the texture decoder (DDS, TGA), the model loader (a model's meshes, bones and textures
# from the game's files, through ModelFiles) and the cameo renderer (a model drawn into a picture in
# software, the way a ModelCameo block of an INI file asks; docs/WORKDIR/planning/END-SHIPYARD-DESIGN.md
# 11). Plain C++20 with no engine headers and no dependencies. The editor core adds it by path
# (Editor/core/CMakeLists.txt) for its model preview; the game draws its ModelCameo pictures with it
# (GameClient/ModelCameo.h). Its tests are in the editor core's suite (Editor/core/tests/model_tests.cpp,
# Editor/core/tests/cameo_tests.cpp).
add_library(end_model STATIC
    src/w3d.cpp
    src/texture.cpp
    src/model_loader.cpp
    src/image_encoder.cpp
    src/cameo_renderer.cpp
    src/recording_model_files.cpp
    src/cameo_cache.cpp
)
target_include_directories(end_model PUBLIC include PRIVATE src)
target_compile_features(end_model PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(end_model PRIVATE /W4 /utf-8)
else()
    target_compile_options(end_model PRIVATE -Wall -Wextra)
endif()
