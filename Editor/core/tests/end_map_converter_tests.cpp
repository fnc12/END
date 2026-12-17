// The EA map converter (EndMap, END-TRIGGERS-DESIGN.md 7.6): the .map and its side files into END
// map content, deterministically. The digests of fixture maps (test_map_writer.h, made up content)
// are fixed values: Linux, macOS and Windows must compute the same ones.
#include "end_map_fixtures.h"
#include "test_map_writer.h"

#include "end_map/content_digester.h"
#include "end_map/ea_map_cache_key.h"
#include "end_map/ea_map_converter.h"
#include "end_map/end_map_reader.h"
#include "end_map/end_map_writer.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <string>
#include <vector>

using namespace end_map;
using namespace end_map_tests;

namespace {
    const EaMapConverter eaMapConverter;

    const ContentDigester contentDigester;

    const std::string mapIni = "Object TestTreeRed\r\n  Scale = 2.0\r\nEnd\r\n";

    const std::string soloIni = "; solo only\nAIData\nEnd\n";

    const std::string mapStringFile = "MAP:Test\n\"A test map\"\nEND\n\nOBJECT:Tree\n\"Red\ntree\"\nEND\n";

    const std::string readme = "Made for the tests.\n";

    const std::string assetUsage = "art/textures/test.tga\n";

    const std::string preview(18 + 4 * 4 * 4, '\x7F');

    EaMapSources allSources(std::string_view map) {
        EaMapSources eaMapSources;
        eaMapSources.map = map;
        eaMapSources.mapIni = mapIni;
        eaMapSources.soloIni = soloIni;
        eaMapSources.mapStringFile = mapStringFile;
        eaMapSources.preview = preview;
        eaMapSources.readme = readme;
        eaMapSources.assetUsage = assetUsage;
        return eaMapSources;
    }

    struct ExpectedDigest {
        std::uint32_t crc = 0;

        std::uint64_t size = 0;

        std::string sha256;
    };

    void checkDigest(const MapContent& mapContent, const ExpectedDigest& expectedDigest) {
        const auto contentDigest = contentDigester.digest(mapContent);
        INFO("crc 0x" << std::hex << contentDigest.crc << std::dec << ", size " << contentDigest.size << ", sha256 "
                      << contentDigest.sha256Hex());
        CHECK(contentDigest.crc == expectedDigest.crc);
        CHECK(contentDigest.size == expectedDigest.size);
        CHECK(contentDigest.sha256Hex() == expectedDigest.sha256);
    }
}

TEST_CASE("EA map converter: the .map and every side file, in the engine's order") {
    const auto map = end_editor_tests::testMap();
    const auto mapContent = eaMapConverter.convert(allSources(map));
    CHECK(mapContent.mapInfo ==
          MapInfoRow{1, Format::firstVersion, std::int64_t(Game::zeroHour), EaMapConverter::version});
    CHECK(mapContent.mapChunks.bytes == bytesOf(map));
    REQUIRE(mapContent.mapIni.size() == 2);
    CHECK(mapContent.mapIni.at(0) == MapIniRow{0, "map.ini", bytesOf(mapIni)});
    CHECK(mapContent.mapIni.at(1) == MapIniRow{1, "solo.ini", bytesOf(soloIni)});
    CHECK(mapContent.mapStrings ==
          std::vector<MapStringRow>{{0, "MAP:Test", "A test map"}, {1, "OBJECT:Tree", "Red tree"}});
    REQUIRE(mapContent.mapFiles.size() == 3);
    CHECK(mapContent.mapFiles.at(0) == MapFileRow{"assetusage.txt", bytesOf(assetUsage)});
    CHECK(mapContent.mapFiles.at(1) == MapFileRow{"preview.tga", bytesOf(preview)});
    CHECK(mapContent.mapFiles.at(2) == MapFileRow{"readme.txt", bytesOf(readme)});
    CHECK(mapContent.triggers.empty());
    CHECK(mapContent.predefinedInitials.empty());

    // Only the files that exist; solo.ini alone is the first INI row.
    EaMapSources onlySolo;
    onlySolo.map = map;
    onlySolo.soloIni = soloIni;
    onlySolo.game = Game::generals;
    const auto solo = eaMapConverter.convert(onlySolo);
    CHECK(solo.mapInfo.game == std::int64_t(Game::generals));
    CHECK(solo.mapIni == std::vector<MapIniRow>{{0, "solo.ini", bytesOf(soloIni)}});
    CHECK(solo.mapStrings.empty());
    CHECK(solo.mapFiles.empty());

    // Written and read back: the same content, the same digest.
    const EndMapWriter endMapWriter;
    const EndMapReader endMapReader;
    const auto bytes = valueOf<std::string>(endMapWriter.write(mapContent));
    const auto read = valueOf<MapContent>(endMapReader.read(bytes));
    CHECK(read == mapContent);
    CHECK(contentDigester.digest(read) == contentDigester.digest(mapContent));
}

TEST_CASE("EA map converter: fixture maps have the same identity on every platform") {
    // A side file changes the identity (the stale map.ini gap is closed), and so does the game.
    const auto map = end_editor_tests::testMap();
    const auto compressed = end_editor_tests::refPack(end_editor_tests::testMap(2));
    EaMapSources bare;
    bare.map = map;
    checkDigest(eaMapConverter.convert(bare),
                ExpectedDigest{0x92DFBFD8u, 2471, "be995a277382a9ea9ae49cde9d9e15549fa08646891e59276e7d36752ba214b5"});
    checkDigest(eaMapConverter.convert(allSources(map)),
                ExpectedDigest{0x3DC802D5u, 2867, "6d6f9be6984a24c34d3ba6a41737ff1d6cf270e8a6b4c5d8318a96bb6c36229b"});
    auto staleIni = allSources(map);
    const std::string otherIni = mapIni + "; edited\r\n";
    staleIni.mapIni = otherIni;
    checkDigest(eaMapConverter.convert(staleIni),
                ExpectedDigest{0x6447B755u, 2877, "7702666a1551fb9e49020596a7b379ec72d642ffc5d99e4843f0dd996b44c8f4"});
    auto generals = allSources(compressed);
    generals.game = Game::generals;
    checkDigest(eaMapConverter.convert(generals),
                ExpectedDigest{0x4C59F8F1u, 1514, "7a23a3ee72e0280c552c969e8fbca4c7b26cd7594faecf48595c98b9cbf06d14"});
}

TEST_CASE("EA map converter: the cache key covers every source, the game and the converter version") {
    const EaMapCacheKey eaMapCacheKey;
    const auto map = end_editor_tests::testMap();
    const auto all = allSources(map);
    const auto key = eaMapCacheKey.compute(all);
    CHECK(key == eaMapCacheKey.compute(allSources(map)));  // a function of the bytes alone
    // A fixed value: every platform computes the same key for the same sources.
    CHECK(key == "d55c87391bf8cae7b4f33692509729987661359e14732b06887afdc9227ba319");

    std::vector<std::string> keys{key};
    const std::string otherBytes = "other";
    const std::string emptyBytes;
    for (auto field: {&EaMapSources::mapIni,
                      &EaMapSources::soloIni,
                      &EaMapSources::mapStringFile,
                      &EaMapSources::preview,
                      &EaMapSources::readme,
                      &EaMapSources::assetUsage}) {
        auto changed = all;
        changed.*field = otherBytes;
        keys.push_back(eaMapCacheKey.compute(changed));
        auto missing = all;
        missing.*field = std::nullopt;  // a side file that is not there
        keys.push_back(eaMapCacheKey.compute(missing));
        auto empty = all;
        empty.*field = emptyBytes;  // is not the same as an empty one
        keys.push_back(eaMapCacheKey.compute(empty));
    }
    auto otherMap = all;
    const auto secondMap = end_editor_tests::testMap(2);
    otherMap.map = secondMap;
    keys.push_back(eaMapCacheKey.compute(otherMap));
    auto generals = all;
    generals.game = Game::generals;
    keys.push_back(eaMapCacheKey.compute(generals));
    std::sort(keys.begin(), keys.end());
    CHECK(std::adjacent_find(keys.begin(), keys.end()) == keys.end());
}
