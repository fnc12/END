// A map's own animation clips (end_map::MapAssetFileName): the names map_files takes for
// them, what W3dAnimationFileChecker accepts (only animations, named as the file), the END map file that carries
// them, and the editor's MapAnimationFolder that reads them from <map folder>/art/w3d.
#include "end_map_fixtures.h"
#include "map_animation_folder.h"
#include "temporary_folder.h"
#include "test_w3d_writer.h"

#include "end_map/end_map_reader.h"
#include "end_map/end_map_writer.h"
#include "end_map/format.h"
#include "end_map/format_version_probe.h"
#include "end_map/format_version_rule.h"
#include "end_map/map_animation_files.h"
#include "end_map/map_asset_file_name.h"
#include "end_map/w3d_animation_file_checker.h"

#include <catch2/catch_test_macros.hpp>
#include <sqlite3.h>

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
    FormatVersionRule().applyTo(mapContent);
    CHECK(mapContent.mapInfo.formatVersion == FormatVersionRule::mapAnimationsVersion);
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
    upperCase.mapInfo.minimumEndVersion.clear();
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

namespace {
    // An END map file changed with SQL, as a newer END (or a damaged file) would have it.
    std::string changedFile(const std::string& bytes, const std::string& sql) {
        sqlite3* connection = nullptr;
        REQUIRE(sqlite3_open(":memory:", &connection) == SQLITE_OK);
        const auto size = sqlite3_int64(bytes.size());
        auto* copy = static_cast<unsigned char*>(sqlite3_malloc64(sqlite3_uint64(size)));
        REQUIRE(copy != nullptr);
        std::copy(bytes.begin(), bytes.end(), copy);
        REQUIRE(sqlite3_deserialize(connection,
                                    "main",
                                    copy,
                                    size,
                                    size,
                                    SQLITE_DESERIALIZE_FREEONCLOSE | SQLITE_DESERIALIZE_RESIZEABLE) == SQLITE_OK);
        char* errorMessage = nullptr;
        const int result = sqlite3_exec(connection, sql.c_str(), nullptr, nullptr, &errorMessage);
        INFO((errorMessage != nullptr ? errorMessage : ""));
        sqlite3_free(errorMessage);
        REQUIRE(result == SQLITE_OK);
        sqlite3_int64 changedSize = 0;
        unsigned char* image = sqlite3_serialize(connection, "main", &changedSize, 0);
        REQUIRE(image != nullptr);
        std::string changed(reinterpret_cast<const char*>(image), std::size_t(changedSize));
        sqlite3_free(image);
        sqlite3_close(connection);
        return changed;
    }
}

// The owner's review of 18/12/2026: an END too old for a map says exactly which END the
// map needs ("needs END 0.1.6 or newer"), so a map of a newer format version carries that release next to its
// format version (map_info.minimum_end_version).
TEST_CASE("Map format version: a newer map says which END release reads it") {
    const FormatVersionRule formatVersionRule;
    CHECK(formatVersionRule.minimumEndVersion(Format::firstVersion).empty());
    CHECK(formatVersionRule.minimumEndVersion(FormatVersionRule::mapAnimationsVersion) == "0.1.6");
    CHECK(formatVersionRule.minimumEndVersion(Format::version + 1).empty());

    const FormatVersionProbe formatVersionProbe;
    // Version 1: no such column, the file as before.
    const auto plainWritten = EndMapWriter().write(fullContent());
    const auto* plainBytes = std::get_if<std::string>(&plainWritten);
    REQUIRE(plainBytes != nullptr);
    CHECK_FALSE(formatVersionProbe.minimumEndVersion(*plainBytes).has_value());

    // Version 2: "0.1.6", read back by the reader (which checks it) and by the probe.
    MapContent clipMapContent = fullContent();
    const MapAnimationFiles mapAnimationFiles;
    mapAnimationFiles.addTo(clipMapContent, {{"art/w3d/endprone.w3d", animationFile("ENDPRONE")}});
    const auto clipWritten = EndMapWriter().write(clipMapContent);
    const auto* clipBytes = std::get_if<std::string>(&clipWritten);
    REQUIRE(clipBytes != nullptr);
    CHECK(clipMapContent.mapInfo.minimumEndVersion == "0.1.6");
    CHECK(formatVersionProbe.minimumEndVersion(*clipBytes) == "0.1.6");
    CHECK(valueOf<MapContent>(EndMapReader().read(*clipBytes)) == clipMapContent);
    CHECK(valueOf<MapContent>(EndMapReader().read(*plainBytes)).mapInfo.minimumEndVersion.empty());
    // The content must carry its version's release: the writer refuses another one, or none.
    for (const std::string wrongVersion: {"", "0.1.7"}) {
        MapContent wrongMapContent = clipMapContent;
        wrongMapContent.mapInfo.minimumEndVersion = wrongVersion;
        const auto wrongWritten = EndMapWriter().write(wrongMapContent);
        const auto* wrongError = std::get_if<WriteError>(&wrongWritten);
        REQUIRE(wrongError != nullptr);
        CHECK(wrongError->message.find("minimum_end_version") != std::string::npos);
    }
    MapContent plainWithVersion = fullContent();
    plainWithVersion.mapInfo.minimumEndVersion = "0.1.6";
    CHECK(std::holds_alternative<WriteError>(EndMapWriter().write(plainWithVersion)));

    // A map of an END to come: refused as a newer END's, and the probe reads which END it needs.
    const std::string futureBytes =
        changedFile(*clipBytes,
                    "UPDATE map_info SET minimum_end_version = '0.2.0'; PRAGMA user_version = " +
                        std::to_string(Format::version + 1) + ";");
    CHECK(formatVersionProbe.isOfNewerEnd(futureBytes));
    CHECK(formatVersionProbe.minimumEndVersion(futureBytes) == "0.2.0");
    const auto futureResult = EndMapReader().read(futureBytes);
    const auto* futureError = std::get_if<ReadError>(&futureResult);
    REQUIRE(futureError != nullptr);
    CHECK(futureError->readErrorKind == ReadErrorKind::unsupportedVersion);
    // Text that is not a version is not shown.
    CHECK_FALSE(formatVersionProbe
                    .minimumEndVersion(changedFile(futureBytes, "UPDATE map_info SET minimum_end_version = '0.2.0 x';"))
                    .has_value());
    CHECK_FALSE(formatVersionProbe
                    .minimumEndVersion(changedFile(futureBytes, "UPDATE map_info SET minimum_end_version = '1.2';"))
                    .has_value());

    // Another release than the version's own: refused, one content has one file.
    const auto otherResult =
        EndMapReader().read(changedFile(*clipBytes, "UPDATE map_info SET minimum_end_version = '0.1.7';"));
    const auto* otherError = std::get_if<ReadError>(&otherResult);
    REQUIRE(otherError != nullptr);
    CHECK(otherError->readErrorKind == ReadErrorKind::badValue);

    // A version 2 file an END build of before 18/12/2026 wrote, without the column: still read; the probe says nothing.
    const std::string olderBytes =
        changedFile(*clipBytes, "ALTER TABLE map_info DROP COLUMN minimum_end_version; VACUUM;");
    const std::string olderBytesBeforeRead = olderBytes;
    CHECK(valueOf<MapContent>(EndMapReader().read(olderBytes)) == clipMapContent);
    CHECK_FALSE(formatVersionProbe.minimumEndVersion(olderBytes).has_value());
    // Reading changes nothing in the file.
    CHECK(olderBytes == olderBytesBeforeRead);
    // A version 2 file of the first build with the column (it added the column with ALTER TABLE): still read.
    const std::string alteredBytes = changedFile(olderBytes,
                                                 "ALTER TABLE map_info ADD COLUMN minimum_end_version TEXT NOT NULL "
                                                 "DEFAULT ''; UPDATE map_info SET minimum_end_version = '0.1.6';");
    CHECK(valueOf<MapContent>(EndMapReader().read(alteredBytes)) == clipMapContent);
    CHECK(formatVersionProbe.minimumEndVersion(alteredBytes) == "0.1.6");
    // A value of another storage type than text: refused by the reader, not shown by the probe.
    const auto numberResult =
        EndMapReader().read(changedFile(*clipBytes, "UPDATE map_info SET minimum_end_version = 16;"));
    const auto* numberError = std::get_if<ReadError>(&numberResult);
    REQUIRE(numberError != nullptr);
    CHECK(numberError->readErrorKind == ReadErrorKind::badValue);
    CHECK_FALSE(formatVersionProbe
                    .minimumEndVersion(changedFile(futureBytes, "UPDATE map_info SET minimum_end_version = 16;"))
                    .has_value());
    // A version 1 file with the column: not the format's.
    const auto plainWithColumn = EndMapReader().read(
        changedFile(*plainBytes, "ALTER TABLE map_info ADD COLUMN minimum_end_version TEXT NOT NULL DEFAULT '';"));
    const auto* plainWithColumnError = std::get_if<ReadError>(&plainWithColumn);
    REQUIRE(plainWithColumnError != nullptr);
    CHECK(plainWithColumnError->readErrorKind == ReadErrorKind::schemaMismatch);
}
