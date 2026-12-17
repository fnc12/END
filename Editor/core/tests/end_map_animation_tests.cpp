// END @feature fnc12 17/12/2026 A map's own animation clips (end_map::MapAssetFileName): the names map_files takes for
// them, what W3dAnimationFileChecker accepts (only animations, named as the file), the END map file that carries
// them, and the editor's MapAnimationFolder that reads them from <map folder>/art/w3d.
#include "end_map_fixtures.h"
#include "map_animation_folder.h"
#include "temporary_folder.h"
#include "test_w3d_writer.h"

#include "end_map/end_map_reader.h"
#include "end_map/end_map_writer.h"
#include "end_map/map_asset_file_name.h"
#include "end_map/w3d_animation_file_checker.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>

using namespace end_map;
using namespace end_map_tests;
using namespace end_editor_tests;

namespace {
    // An uncompressed animation of two frames, one rotation channel: the smallest clip the game loads.
    std::string animationFile(const std::string& animationName, bool compressed = false) {
        if (compressed) {
            return container(0x280,
                             {animationHeader(animationName, "AIRNGR_SKL", 2, true),
                              timeCodedChannel(0, 2, {{0, 0.0f}, {1, 1.0f}})});
        }
        return container(0x200,
                         {animationHeader(animationName, "AIRNGR_SKL", 2, false),
                          rawChannel(6, 2, 0, 1, 4, {0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.7071f, 0.7071f})});
    }

    std::vector<char> bytesOfString(const std::string& text) {
        return std::vector<char>(text.begin(), text.end());
    }

    std::optional<std::string> problemOf(std::string_view clipName, const std::string& bytes) {
        return W3dAnimationFileChecker().check(clipName, bytesOfString(bytes));
    }
}

TEST_CASE("Map animation clips: the names map_files takes for them") {
    const MapAssetFileName mapAssetFileName;
    CHECK(mapAssetFileName.isAnimationFileName("art/w3d/endprone.w3d"));
    CHECK(mapAssetFileName.isAnimationFileName("art/w3d/a.w3d"));
    CHECK(mapAssetFileName.isAnimationFileName("art/w3d/airngr_crawl_01.w3d"));
    CHECK(mapAssetFileName.clipName("art/w3d/endprone.w3d") == "endprone");
    CHECK(mapAssetFileName.isAnimationFileName("art/w3d/fifteen_chars_x.w3d"));
    CHECK_FALSE(mapAssetFileName.isAnimationFileName("art/w3d/sixteen_chars_xx.w3d"));
    CHECK_FALSE(mapAssetFileName.isAnimationFileName("Art/W3D/endprone.w3d"));
    CHECK_FALSE(mapAssetFileName.isAnimationFileName("art/w3d/EndProne.w3d"));
    CHECK_FALSE(mapAssetFileName.isAnimationFileName("art/w3d/.w3d"));
    CHECK_FALSE(mapAssetFileName.isAnimationFileName("art/w3d/end prone.w3d"));
    CHECK_FALSE(mapAssetFileName.isAnimationFileName("art/w3d/../x.w3d"));
    CHECK_FALSE(mapAssetFileName.isAnimationFileName("art/w3d/sub/x.w3d"));
    CHECK_FALSE(mapAssetFileName.isAnimationFileName("art/textures/x.tga"));
    CHECK_FALSE(mapAssetFileName.isAnimationFileName("art/w3d/x.dds"));
    CHECK_FALSE(mapAssetFileName.isAnimationFileName("readme.txt"));
    CHECK(mapAssetFileName.clipName("readme.txt").empty());
}

TEST_CASE("Map animation clips: only W3D animations named as their file are accepted") {
    CHECK_FALSE(problemOf("endprone", animationFile("ENDPRONE")));
    CHECK_FALSE(problemOf("endprone", animationFile("EndProne")));
    CHECK_FALSE(problemOf("endprone", animationFile("ENDPRONE", true)));
    // Two animations in one file.
    CHECK_FALSE(problemOf("endprone", animationFile("ENDPRONE") + animationFile("ENDPRONE", true)));

    CHECK(problemOf("endprone", animationFile("ENDCRAWL"))->find("named 'endcrawl'") != std::string::npos);
    CHECK(problemOf("endprone", "")->find("empty") != std::string::npos);
    // A mesh, a hierarchy: not an animation.
    CHECK(problemOf("endprone", container(0x000, {chunk(0x01F, std::string(116, '\0'))}))->find("not an animation") !=
          std::string::npos);
    CHECK(problemOf("endprone", animationFile("ENDPRONE") + container(0x100, {}))->find("not an animation") !=
          std::string::npos);
    // Cut short anywhere: refused, never read past the end.
    const std::string whole = animationFile("ENDPRONE");
    for (std::size_t size = 1; size < whole.size(); ++size) {
        CHECK(problemOf("endprone", whole.substr(0, size)).has_value());
    }
    // A sub chunk that claims more than its animation holds.
    std::string overlong = whole;
    overlong.at(8 + 4) = char(0x7F);
    CHECK(problemOf("endprone", overlong).has_value());
    // Without its header first.
    CHECK(problemOf("endprone", container(0x200, {rawChannel(6, 2, 0, 0, 4, {0.0f, 0.0f, 0.0f, 1.0f})}))
              ->find("header") != std::string::npos);
    CHECK(problemOf("endprone", container(0x200, {}))->find("header") != std::string::npos);
}

TEST_CASE("Map animation clips: an END map file carries them; a bad clip or name is refused") {
    MapContent mapContent = fullContent();
    mapContent.mapFiles.insert(mapContent.mapFiles.begin(),
                               MapFileRow{"art/w3d/endprone.w3d", bytesOfString(animationFile("ENDPRONE"))});
    const auto written = EndMapWriter().write(mapContent);
    const auto* bytes = std::get_if<std::string>(&written);
    REQUIRE(bytes != nullptr);
    CHECK(valueOf<MapContent>(EndMapReader().read(*bytes)) == mapContent);

    const auto refused = [](const MapContent& content) {
        const auto result = EndMapWriter().write(content);
        if (const auto* writeError = std::get_if<WriteError>(&result)) {
            return writeError->message;
        }
        return std::string();
    };
    auto wrongName = mapContent;
    wrongName.mapFiles.at(0).bytes = bytesOfString(animationFile("ENDCRAWL"));
    CHECK(refused(wrongName).find("map_files: art/w3d/endprone.w3d") != std::string::npos);
    auto mesh = mapContent;
    mesh.mapFiles.at(0).bytes = bytesOfString(container(0x000, {}));
    CHECK(refused(mesh).find("not an animation") != std::string::npos);
    auto upperCase = mapContent;
    upperCase.mapFiles.at(0).name = "Art/W3D/endprone.w3d";
    std::sort(upperCase.mapFiles.begin(), upperCase.mapFiles.end(), [](const auto& left, const auto& right) {
        return left.name < right.name;
    });
    CHECK(refused(upperCase).find("unknown file name") != std::string::npos);
}

TEST_CASE("Map animation clips: the editor reads them from the map's art/w3d folder, in any case of its names") {
    TemporaryFolder temporaryFolder("map-animation-folder");
    const auto mapFolder = temporaryFolder.path() / "My Map";
    std::filesystem::create_directories(mapFolder / "Art" / "W3D");
    const auto write = [](const std::filesystem::path& path, const std::string& bytes) {
        std::ofstream(path, std::ios::binary) << bytes;
    };
    write(mapFolder / "Art" / "W3D" / "EndProne.W3D", animationFile("ENDPRONE"));
    write(mapFolder / "Art" / "W3D" / "endcrawl.w3d", animationFile("ENDCRAWL"));
    write(mapFolder / "Art" / "W3D" / "not a clip.w3d", animationFile("ENDCRAWL"));
    write(mapFolder / "Art" / "W3D" / "readme.txt", "x");
    std::filesystem::create_directories(mapFolder / "Art" / "W3D" / "sub");

    const auto files = end_editor::MapAnimationFolder().read(mapFolder);
    REQUIRE(files.size() == 2);
    CHECK(files.at("art/w3d/endcrawl.w3d") == animationFile("ENDCRAWL"));
    CHECK(files.at("art/w3d/endprone.w3d") == animationFile("ENDPRONE"));

    CHECK(end_editor::MapAnimationFolder().read(temporaryFolder.path()).empty());
    CHECK(end_editor::MapAnimationFolder().read(temporaryFolder.path() / "missing").empty());
}
