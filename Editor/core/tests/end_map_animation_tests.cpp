// END @feature fnc12 17/12/2026 A map's own animation clips (end_map::MapAssetFileName): the names map_files takes for
// them, what W3dAnimationFileChecker accepts (only animations, named as the file), the END map file that carries
// them, and the editor's MapAnimationFolder that reads them from <map folder>/art/w3d.
#include "end_map_fixtures.h"
#include "map_animation_folder.h"
#include "temporary_folder.h"
#include "test_w3d_writer.h"

#include "end_map/end_map_reader.h"
#include "end_map/end_map_writer.h"
#include "end_map/format.h"
#include "end_map/format_version_rule.h"
#include "end_map/map_animation_files.h"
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
    mapContent.mapInfo.formatVersion = FormatVersionRule::mapAnimationsVersion;
    const auto written = EndMapWriter().write(mapContent);
    const auto* bytes = std::get_if<std::string>(&written);
    REQUIRE(bytes != nullptr);
    CHECK(valueOf<MapContent>(EndMapReader().read(*bytes)) == mapContent);

    const auto refused = [](const MapContent& refusedMapContent) {
        const auto result = EndMapWriter().write(refusedMapContent);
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
    upperCase.mapInfo.formatVersion = Format::firstVersion;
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

TEST_CASE("Map format version: a map is the version its content needs, a newer one is refused as a newer END's") {
    const FormatVersionRule formatVersionRule;
    const auto iniContent = [](const std::string& text) {
        MapContent mapContent = fullContent();
        mapContent.mapIni.at(0).text = bytesOfString(text);
        return mapContent;
    };
    // Nothing new: version 1, the version every END reads (the maps of before stay byte for byte).
    CHECK(formatVersionRule.requiredVersion(fullContent()) == Format::firstVersion);
    CHECK(formatVersionRule.requiredVersion(iniContent("Object A\n  Draw = W3DModelDraw ModuleTag_01\n  End\nEnd\n")) ==
          Format::firstVersion);
    // ExtendModule as the INI parser reads a field name: first word of a line, any case.
    CHECK(formatVersionRule.requiredVersion(iniContent("Object A\n  ExtendModule ModuleTag_01\n  End\nEnd\n")) ==
          FormatVersionRule::mapAnimationsVersion);
    CHECK(formatVersionRule.requiredVersion(iniContent("Object A\r\n\textendmodule\r\nEnd\r\n")) ==
          FormatVersionRule::mapAnimationsVersion);
    CHECK(formatVersionRule.requiredVersion(iniContent("; ExtendModule in a comment\nObject A\nEnd\n")) ==
          Format::firstVersion);
    CHECK(formatVersionRule.requiredVersion(iniContent("Object A\n  ExtendModuleTag = 1\nEnd\n")) ==
          Format::firstVersion);

    // A clip: version 2, set by MapAnimationFiles (the editor and end-editor-cli), written into the file's header.
    MapContent clipMapContent = fullContent();
    const MapAnimationFiles mapAnimationFiles;
    mapAnimationFiles.addTo(clipMapContent, {{"art/w3d/endprone.w3d", animationFile("ENDPRONE")}});
    CHECK(clipMapContent.mapInfo.formatVersion == FormatVersionRule::mapAnimationsVersion);
    CHECK(std::is_sorted(clipMapContent.mapFiles.begin(),
                         clipMapContent.mapFiles.end(),
                         [](const auto& left, const auto& right) {
                             return left.name < right.name;
                         }));
    const auto written = EndMapWriter().write(clipMapContent);
    const auto* bytes = std::get_if<std::string>(&written);
    REQUIRE(bytes != nullptr);
    CHECK(std::uint8_t(bytes->at(63)) == FormatVersionRule::mapAnimationsVersion);
    CHECK(valueOf<MapContent>(EndMapReader().read(*bytes)) == clipMapContent);
    // Without the clip again: back to version 1.
    MapContent plainMapContent = clipMapContent;
    plainMapContent.mapFiles.erase(std::remove_if(plainMapContent.mapFiles.begin(),
                                                  plainMapContent.mapFiles.end(),
                                                  [](const MapFileRow& row) {
                                                      return row.name.starts_with("art/");
                                                  }),
                                   plainMapContent.mapFiles.end());
    mapAnimationFiles.addTo(plainMapContent, {});
    CHECK(plainMapContent.mapInfo.formatVersion == Format::firstVersion);

    // Declared other than its content needs: refused, so a map never claims less than it uses.
    MapContent claimsLessMapContent = clipMapContent;
    claimsLessMapContent.mapInfo.formatVersion = Format::firstVersion;
    CHECK(std::holds_alternative<WriteError>(EndMapWriter().write(claimsLessMapContent)));

    // A map of a newer END (its header's version above Format::version): unsupportedVersion, which the game's map
    // lists show as "needs a newer END".
    std::string newer = *bytes;
    newer.at(63) = char(Format::version + 1);
    const auto newerResult = EndMapReader().read(newer);
    const auto* readError = std::get_if<ReadError>(&newerResult);
    REQUIRE(readError != nullptr);
    CHECK(readError->readErrorKind == ReadErrorKind::unsupportedVersion);
}
