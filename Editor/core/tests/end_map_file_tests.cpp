// The END map file (Core/Libraries/Source/EndMap): the canonical writer, the reader of untrusted
// files, the content digest, and files that are refused: a wrong header, application id or
// version, extra or missing tables, columns and indexes, values of the wrong type or too large,
// truncated files and random damage (a fixed-seed fuzz loop: refused or read, never a crash).
#include "end_map_fixtures.h"

#include "end_map/content_checker.h"
#include "end_map/content_digester.h"
#include "end_map/end_map_reader.h"
#include "end_map/end_map_writer.h"
#include "end_map/engine_crc.h"
#include "end_map/format_version_rule.h"
#include "end_map/sha256.h"
#include "schema.h"
#include "temporary_folder.h"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <random>

using namespace end_map;
using namespace end_map_tests;

namespace {
    const EndMapWriter endMapWriter;

    const EndMapReader endMapReader;

    const ContentDigester contentDigester;

    // The files of these tests, in a folder of this run's own, removed when the tests end.
    const end_editor_tests::TemporaryFolder& temporaryFolder() {
        static const end_editor_tests::TemporaryFolder folder("end-map");
        return folder;
    }

    std::filesystem::path temporaryFile(const std::string& name) {
        const auto path = temporaryFolder().path() / name;
        std::filesystem::remove(path);
        return path;
    }

    std::string readFile(const std::filesystem::path& path) {
        std::ifstream file(path, std::ios::binary);
        return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    }

    std::string written(const MapContent& mapContent) {
        return valueOf<std::string>(endMapWriter.write(mapContent));
    }

    std::filesystem::path writtenFile(const std::string& name, const MapContent& mapContent) {
        const auto path = temporaryFile(name);
        REQUIRE_FALSE(endMapWriter.writeFile(mapContent, path));
        return path;
    }

    ReadError refusal(std::string bytes, const ReadLimits& readLimits = {}) {
        auto read = endMapReader.read(std::move(bytes), readLimits);
        const auto* readError = std::get_if<ReadError>(&read);
        REQUIRE(readError);
        INFO(readError->message);
        return *readError;
    }

    std::uint32_t bigEndian(std::string_view bytes, std::size_t offset) {
        std::uint32_t value = 0;
        for (std::size_t index = 0; index < 4; ++index) {
            value = (value << 8) | std::uint8_t(bytes.at(offset + index));
        }
        return value;
    }

    void setBigEndian(std::string& bytes, std::size_t offset, std::uint32_t value) {
        for (std::size_t index = 0; index < 4; ++index) {
            bytes.at(offset + index) = char((value >> (8 * (3 - index))) & 0xFF);
        }
    }

    std::string sha256Hex(std::string_view bytes) {
        Sha256 sha256;
        sha256.add(bytes);
        ContentDigest contentDigest;
        contentDigest.sha256 = sha256.finish();
        return contentDigest.sha256Hex();
    }

    // Rows of tables the format does not have, or not as it has them (what hostile files hold).
    struct ExtraRow {
        std::int64_t id = 0;

        std::string note;
    };

    struct MapStringWithExtraColumnRow {
        std::int64_t position = 0;

        std::string label;

        std::string text;

        std::optional<std::int64_t> extra;
    };

    struct MapInfoWithTextGameRow {
        std::int64_t id = 1;

        std::int64_t formatVersion = 0;

        std::string game;

        std::int64_t converterVersion = 0;
    };
}

TEST_CASE("EndMap: SHA-256 and the engine's CRC") {
    CHECK(sha256Hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(sha256Hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(sha256Hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
          "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    CHECK(sha256Hex(std::string(1000000, 'a')) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    // In pieces of any size: the same digest.
    Sha256 pieces;
    const std::string million(1000000, 'a');
    for (std::size_t offset = 0; offset < million.size(); offset += 999) {
        pieces.add(std::string_view(million).substr(offset, 999));
    }
    ContentDigest contentDigest;
    contentDigest.sha256 = pieces.finish();
    CHECK(contentDigest.sha256Hex() == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");

    // CRC::computeCRC: shift left, add the byte (unsigned) and the bit that fell out.
    EngineCrc abc;
    abc.add("abc");
    CHECK(abc.value() == ((97u * 2 + 98) * 2 + 99));
    EngineCrc wrapped;
    wrapped.add(std::string(1, '\x01') + std::string(31, '\0'));
    CHECK(wrapped.value() == 0x80000000u);
    wrapped.add(std::string(1, '\0'));
    CHECK(wrapped.value() == 1);  // the high bit came back in at the bottom
    EngineCrc unsignedBytes;
    unsignedBytes.add("\xFF");
    CHECK(unsignedBytes.value() == 0xFF);
}

TEST_CASE("EndMap: written canonically, read back as the same content") {
    const auto mapContent = fullContent();
    const auto bytes = written(mapContent);
    // The header as the format says (END-TRIGGERS-DESIGN.md 7.2, 7.3).
    REQUIRE(bytes.size() > 100);
    CHECK(bytes.substr(0, 16) == std::string("SQLite format 3\0", 16));
    CHECK(std::uint8_t(bytes.at(16)) == 0x10);  // page size 4096
    CHECK(std::uint8_t(bytes.at(17)) == 0x00);
    CHECK(bytes.size() % 4096 == 0);
    CHECK(std::uint8_t(bytes.at(18)) == 1);  // rollback journal, not WAL
    CHECK(bigEndian(bytes, 60) == std::uint32_t(Format::firstVersion));
    CHECK(bytes.substr(68, 4) == "ENDM");

    CHECK(valueOf<MapContent>(endMapReader.read(bytes)) == mapContent);
    // The same bytes every time, in memory and on disk.
    CHECK(written(mapContent) == bytes);
    CHECK(readFile(writtenFile("canonical.endmap", mapContent)) == bytes);

    // The smallest map: no rows but the two required ones.
    MapContent smallest;
    smallest.mapInfo.formatVersion = Format::firstVersion;
    smallest.mapInfo.game = std::int64_t(Game::generals);
    CHECK(valueOf<MapContent>(endMapReader.read(written(smallest))) == smallest);
}

TEST_CASE("EndMap: the writer refuses content that breaks a rule") {
    const auto refused = [](const MapContent& mapContent) {
        const auto result = endMapWriter.write(mapContent);
        if (const auto* writeError = std::get_if<WriteError>(&result)) {
            return writeError->message;
        }
        return std::string();
    };
    auto mapContent = fullContent();
    CHECK(refused(mapContent).empty());

    auto version = mapContent;
    version.mapInfo.formatVersion = 2;
    CHECK(refused(version).find("format_version") != std::string::npos);
    auto game = mapContent;
    game.mapInfo.game = 7;
    CHECK(refused(game).find("game") != std::string::npos);
    auto order = mapContent;
    std::swap(order.mapStrings.at(0), order.mapStrings.at(1));
    CHECK(refused(order).find("map_strings: positions") != std::string::npos);
    auto repeated = mapContent;
    repeated.mapIni.at(1).name = "map.ini";
    CHECK(refused(repeated).find("map_ini") != std::string::npos);
    auto unknownFile = mapContent;
    unknownFile.mapFiles.at(0).name = "virus.exe";
    CHECK(refused(unknownFile).find("map_files") != std::string::npos);
    auto fileOrder = mapContent;
    std::swap(fileOrder.mapFiles.at(0), fileOrder.mapFiles.at(2));
    CHECK(refused(fileOrder).find("map_files") != std::string::npos);
    auto latin1 = mapContent;
    latin1.mapStrings.at(0).text = "Stra\xDF"
                                   "e";
    CHECK(refused(latin1).find("UTF-8") != std::string::npos);
    auto zero = mapContent;
    zero.triggers.at(0).text = std::string("a\0b", 3);
    CHECK(refused(zero).find("triggers.text") != std::string::npos);
    auto emptyLabel = mapContent;
    emptyLabel.mapStrings.at(0).label.clear();
    CHECK(refused(emptyLabel).find("label") != std::string::npos);
}

TEST_CASE("EndMap: the digest is of the content, not of the file's bytes") {
    const auto mapContent = fullContent();
    const auto contentDigest = contentDigester.digest(mapContent);
    CHECK(contentDigest.size > mapContent.mapChunks.bytes.size());
    CHECK(contentDigest.sha256Hex().size() == 64);
    // Written twice, read back: the same digest.
    CHECK(contentDigester.digest(valueOf<MapContent>(endMapReader.read(written(mapContent)))) == contentDigest);
    CHECK(contentDigester.digest(fullContent()) == contentDigest);

    // A file edited in place (rows removed and replaced: other pages, other bytes) has the digest
    // of the same content written fresh.
    auto before = mapContent;
    before.mapStrings.push_back(MapStringRow{9, "MAP:Gone", "soon"});
    before.mapFiles.at(1).bytes = everyByte(30);
    before.mapChunks.bytes = everyByte(10);
    const auto path = writtenFile("edited.endmap", before);
    {
        auto storage = makeWritingStorage(firstVersionMapInfoTable(), path.string(), {}, sqlite_orm::on_open({}));
        storage.remove<MapStringRow>(9);
        storage.replace(mapContent.mapFiles.at(1));
        storage.replace(mapContent.mapChunks);
    }
    const auto edited = readFile(path);
    CHECK(edited != written(mapContent));
    const auto read = valueOf<MapContent>(endMapReader.read(edited));
    CHECK(read == mapContent);
    CHECK(contentDigester.digest(read) == contentDigest);

    // Every table is in it: a change anywhere changes it.
    const auto changed = [&](const auto& change) {
        auto other = mapContent;
        change(other);
        return contentDigester.digest(other) != contentDigest;
    };
    CHECK(changed([](MapContent& other) {
        other.mapInfo.converterVersion = 2;
    }));
    CHECK(changed([](MapContent& other) {
        other.mapChunks.bytes.at(100) ^= 1;
    }));
    CHECK(changed([](MapContent& other) {
        other.mapIni.at(0).text.push_back(' ');
    }));
    CHECK(changed([](MapContent& other) {
        other.mapStrings.at(2).position = 6;
    }));
    CHECK(changed([](MapContent& other) {
        other.mapFiles.pop_back();
    }));
    CHECK(changed([](MapContent& other) {
        other.triggerCategories.at(0).name = "Gas";
    }));
    CHECK(changed([](MapContent& other) {
        other.triggerVariables.at(0).initialValue = "1";
    }));
    CHECK(changed([](MapContent& other) {
        other.triggers.at(0).initiallyOn = true;
    }));
    CHECK(changed([](MapContent& other) {
        other.predefinedInitials.at(0).value = "151";
    }));
    // A value moved from one column to the next is another content (lengths and tags are in it).
    CHECK(changed([](MapContent& other) {
        other.mapStrings.at(0).label = "MAP:NameH";
        other.mapStrings.at(0).text = "ormuz";
    }));
}

TEST_CASE("EndMap: files that are not END maps of this version are refused") {
    const auto bytes = written(fullContent());
    CHECK(refusal("").readErrorKind == ReadErrorKind::badHeader);
    CHECK(refusal("not a database at all, just some text").readErrorKind == ReadErrorKind::badHeader);
    CHECK(refusal(bytes.substr(0, 99)).readErrorKind == ReadErrorKind::badHeader);
    CHECK(refusal(bytes.substr(0, 1000)).readErrorKind == ReadErrorKind::badHeader);  // no whole page
    auto magic = bytes;
    magic.at(7) = 'X';
    CHECK(refusal(magic).readErrorKind == ReadErrorKind::badHeader);
    auto pageSize = bytes;
    pageSize.at(16) = 0x02;  // 512
    CHECK(refusal(pageSize).readErrorKind == ReadErrorKind::badHeader);
    auto wal = bytes;
    wal.at(18) = 2;
    wal.at(19) = 2;
    CHECK(refusal(wal).readErrorKind == ReadErrorKind::badHeader);
    auto applicationId = bytes;
    setBigEndian(applicationId, 68, 0x12345678);
    CHECK(refusal(applicationId).readErrorKind == ReadErrorKind::wrongApplicationId);
    // A map of a newer END (FormatVersionRule): refused by its header, before SQLite.
    auto version = bytes;
    setBigEndian(version, 60, std::uint32_t(Format::version + 1));
    CHECK(refusal(version).readErrorKind == ReadErrorKind::unsupportedVersion);
    auto versionZero = bytes;
    setBigEndian(versionZero, 60, 0);
    CHECK(refusal(versionZero).readErrorKind == ReadErrorKind::unsupportedVersion);
    // A header version the reader knows but map_info does not say: the file is not what it claims.
    auto otherKnownVersion = bytes;
    setBigEndian(otherKnownVersion, 60, std::uint32_t(FormatVersionRule::mapAnimationsVersion));
    CHECK(refusal(otherKnownVersion).readErrorKind == ReadErrorKind::badValue);

    // Another program's SQLite database.
    const auto other = temporaryFile("other.sqlite");
    {
        using namespace sqlite_orm;
        auto storage = make_storage(
            other.string(),
            make_table("notes", make_column("id", &ExtraRow::id, primary_key()), make_column("note", &ExtraRow::note)));
        storage.sync_schema();
        storage.replace(ExtraRow{1, "hello"});
    }
    CHECK(refusal(readFile(other)).readErrorKind == ReadErrorKind::wrongApplicationId);

    // Too large for the limits.
    CHECK(refusal(bytes, ReadLimits{.maximumFileSize = 4096}).readErrorKind == ReadErrorKind::fileTooLarge);
}

TEST_CASE("EndMap: a schema other than the format's is refused") {
    using namespace sqlite_orm;
    const auto mapContent = fullContent();

    const auto extraTable = writtenFile("extra-table.endmap", mapContent);
    {
        auto storage = make_storage(
            extraTable.string(),
            schemaTables(firstVersionMapInfoTable()),
            make_table("extra", make_column("id", &ExtraRow::id, primary_key()), make_column("note", &ExtraRow::note)));
        storage.sync_schema();
    }
    CHECK(refusal(readFile(extraTable)).readErrorKind == ReadErrorKind::schemaMismatch);

    const auto extraIndex = writtenFile("extra-index.endmap", mapContent);
    {
        auto storage = make_storage(extraIndex.string(),
                                    make_index("strings_label", &MapStringRow::label),
                                    schemaTables(firstVersionMapInfoTable()));
        storage.sync_schema();
    }
    CHECK(refusal(readFile(extraIndex)).readErrorKind == ReadErrorKind::schemaMismatch);

    const auto extraColumn = writtenFile("extra-column.endmap", mapContent);
    {
        auto storage =
            make_storage(extraColumn.string(),
                         make_table("map_strings",
                                    make_column("position", &MapStringWithExtraColumnRow::position, primary_key()),
                                    make_column("label", &MapStringWithExtraColumnRow::label),
                                    make_column("text", &MapStringWithExtraColumnRow::text),
                                    make_column("extra", &MapStringWithExtraColumnRow::extra)));
        storage.sync_schema(true);
        REQUIRE(storage.pragma.table_xinfo("map_strings").size() == 4);
    }
    CHECK(refusal(readFile(extraColumn)).readErrorKind == ReadErrorKind::schemaMismatch);

    const auto missingTable = writtenFile("missing-table.endmap", mapContent);
    {
        auto storage = makeWritingStorage(firstVersionMapInfoTable(), missingTable.string(), {}, on_open({}));
        storage.drop_table("triggers");
    }
    CHECK(refusal(readFile(missingTable)).readErrorKind == ReadErrorKind::schemaMismatch);
}

TEST_CASE("EndMap: values of the wrong type or size are refused") {
    using namespace sqlite_orm;
    auto mapContent = fullContent();

    const auto textGame = writtenFile("text-game.endmap", mapContent);
    {
        auto storage =
            make_storage(textGame.string(),
                         make_table("map_info",
                                    make_column("id", &MapInfoWithTextGameRow::id, primary_key()),
                                    make_column("format_version", &MapInfoWithTextGameRow::formatVersion),
                                    make_column("game", &MapInfoWithTextGameRow::game),
                                    make_column("converter_version", &MapInfoWithTextGameRow::converterVersion)));
        storage.replace(MapInfoWithTextGameRow{1, Format::firstVersion, "zero hour", 1});
    }
    CHECK(refusal(readFile(textGame)).readErrorKind == ReadErrorKind::badValue);

    const auto twoInfos = writtenFile("two-infos.endmap", mapContent);
    {
        auto storage = makeWritingStorage(firstVersionMapInfoTable(), twoInfos.string(), {}, on_open({}));
        storage.replace(MapInfoRow{2, Format::firstVersion, 1, 1});
    }
    CHECK(refusal(readFile(twoInfos)).readErrorKind == ReadErrorKind::badValue);

    const auto badFlag = writtenFile("bad-flag.endmap", mapContent);
    {
        auto storage = makeWritingStorage(firstVersionMapInfoTable(), badFlag.string(), {}, on_open({}));
        storage.update_all(set(c(&TriggerRow::enabled) = 5), where(c(&TriggerRow::position) == 0));
    }
    CHECK(refusal(readFile(badFlag)).readErrorKind == ReadErrorKind::badValue);

    const auto badText = writtenFile("bad-text.endmap", mapContent);
    {
        auto storage = makeWritingStorage(firstVersionMapInfoTable(), badText.string(), {}, on_open({}));
        storage.replace(MapStringRow{0,
                                     "MAP:Name",
                                     "Stra\xDF"
                                     "e"});
    }
    CHECK(refusal(readFile(badText)).readErrorKind == ReadErrorKind::badValue);

    const auto unknownFile = writtenFile("unknown-file.endmap", mapContent);
    {
        auto storage = makeWritingStorage(firstVersionMapInfoTable(), unknownFile.string(), {}, on_open({}));
        storage.replace(MapFileRow{"autorun.inf", bytesOf("[autorun]")});
    }
    CHECK(refusal(readFile(unknownFile)).readErrorKind == ReadErrorKind::badValue);

    // A row larger than the limit: refused while it is read.
    mapContent.mapChunks.bytes = everyByte(64);
    CHECK(refusal(written(mapContent), ReadLimits{.maximumValueSize = 4096}).readErrorKind ==
          ReadErrorKind::valueTooLarge);
    CHECK(std::holds_alternative<MapContent>(endMapReader.read(written(mapContent), ReadLimits{})));
}

TEST_CASE("EndMap: truncated and randomly damaged files are refused or read, never a crash") {
    const ContentChecker contentChecker;
    auto mapContent = fullContent();
    mapContent.mapStrings.push_back(MapStringRow{6, "MAP:Long", std::string(6000, 'x')});  // an overflow page
    const auto bytes = written(mapContent);
    const auto pageSize = std::size_t(Format::pageSize);
    for (std::size_t pages = 1; pages < bytes.size() / pageSize; ++pages) {
        INFO(pages);
        const auto kind = refusal(bytes.substr(0, pages * pageSize)).readErrorKind;
        CHECK((kind == ReadErrorKind::corrupt || kind == ReadErrorKind::schemaMismatch ||
               kind == ReadErrorKind::badValue));
    }

    std::mt19937 random(20261201);
    int refused = 0;
    int read = 0;
    const auto check = [&](std::string damaged) {
        auto result = endMapReader.read(std::move(damaged));
        if (const auto* readContent = std::get_if<MapContent>(&result)) {
            ++read;
            CHECK_FALSE(contentChecker.check(*readContent));
        } else {
            ++refused;
        }
    };
    for (int round = 0; round < 600; ++round) {
        auto damaged = bytes;
        const auto changes = 1 + int(random() % 8);
        // Most rounds past the header, so SQLite gets to read the damage.
        const std::size_t from = round % 4 == 0 ? 0 : 100;
        for (int change = 0; change < changes; ++change) {
            const auto offset = from + random() % (damaged.size() - from);
            damaged.at(offset) = char(random() % 256);
        }
        check(std::move(damaged));
    }
    // A valid header and first page, then garbage.
    for (int round = 0; round < 50; ++round) {
        auto damaged = bytes.substr(0, pageSize);
        const auto pages = 1 + random() % 8;
        for (std::size_t index = 0; index < pages * pageSize; ++index) {
            damaged.push_back(char(random() % 256));
        }
        check(std::move(damaged));
    }
    INFO("refused " << refused << ", read " << read);
    CHECK(refused > 0);
    CHECK(refused + read == 650);
}
