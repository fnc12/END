// GeneralsX @feature fnc12 09/12/2026 Map links from the web (Core/Libraries/Source/EndLinks): the link endrts://map/
// <owner>/<map>, the site's map.json, the download's check and the single-instance handoff.

#include "end_links/instance_handoff_client.h"
#include "end_links/instance_handoff_server.h"
#include "end_links/map_file_checker.h"
#include "end_links/map_link_parser.h"
#include "end_links/map_manifest_parser.h"
#include "end_links/map_name_rules.h"
#include "end_links/map_site.h"

#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <thread>

using end_links::MapLink;
using end_links::MapLinkMode;

namespace {

    std::filesystem::path temporaryPortFile() {
        std::random_device device;
        return std::filesystem::temp_directory_path() /
               ("end-links-test-" + std::to_string(device()) + "/instance.port");
    }

    std::string manifestJson(std::string_view owner,
                             std::string_view installName,
                             std::string_view sha256,
                             std::string_view size = "11") {
        return std::string("{\"format\":1,\"owner\":\"") + std::string(owner) +
               "\",\"map\":\"hormuz\",\"title\":\"Straight to Hormuz\",\"version\":\"1.0\",\"file\":\"hormuz.endmap\","
               "\"install_name\":\"" +
               std::string(installName) + "\",\"size\":" + std::string(size) + ",\"sha256\":\"" + std::string(sha256) +
               "\"}";
    }

    // SHA-256 of "hello world" (11 bytes).
    constexpr std::string_view helloWorldSha256{"b94d27b9934d3e08a52e52d7da7dabfac484efe37a5380ee9088f7ace2efcde9"};

}

TEST_CASE("A map link gives its owner, map and mode", "[end_links]") {
    const end_links::MapLinkParser parser;
    CHECK(parser.parse("endrts://map/fnc12/hormuz") == MapLink{"fnc12", "hormuz", MapLinkMode::skirmish});
    CHECK(parser.parse("endrts://map/fnc12/hormuz/") == MapLink{"fnc12", "hormuz", MapLinkMode::skirmish});
    CHECK(parser.parse("ENDRTS://Map/fnc12/hormuz") == MapLink{"fnc12", "hormuz", MapLinkMode::skirmish});
    CHECK(parser.parse("endrts://map/fnc12/hormuz?mode=skirmish") == MapLink{"fnc12", "hormuz", MapLinkMode::skirmish});
    CHECK(parser.parse("endrts://map/fnc12/hormuz?mode=online") == MapLink{"fnc12", "hormuz", MapLinkMode::online});
    CHECK(parser.parse("endrts://map/fnc12/hormuz/?utm=x&mode=online") ==
          MapLink{"fnc12", "hormuz", MapLinkMode::online});
    CHECK(parser.parse("endrts://map/some-one_2/map-3_b") == MapLink{"some-one_2", "map-3_b", MapLinkMode::skirmish});
}

TEST_CASE("A map link with another scheme, kind, shape or mode gives nothing", "[end_links]") {
    const end_links::MapLinkParser parser;
    CHECK_FALSE(parser.parse("").has_value());
    CHECK_FALSE(parser.parse("https://endrts.com/map/fnc12/hormuz").has_value());
    CHECK_FALSE(parser.parse("endrts:map/fnc12/hormuz").has_value());
    CHECK_FALSE(parser.parse("endrts://match/123").has_value());
    CHECK_FALSE(parser.parse("endrts://map/fnc12").has_value());
    CHECK_FALSE(parser.parse("endrts://map/fnc12/").has_value());
    CHECK_FALSE(parser.parse("endrts://map//hormuz").has_value());
    CHECK_FALSE(parser.parse("endrts://map/fnc12/hormuz/extra").has_value());
    CHECK_FALSE(parser.parse("endrts://map/fnc12/hormuz//").has_value());
    CHECK_FALSE(parser.parse("endrts://map/fnc12/hormuz?mode=ranked").has_value());
    CHECK_FALSE(parser.parse("endrts://map/fnc12/hormuz?mode").has_value());
    CHECK_FALSE(parser.parse("endrts://map/fnc12/hormuz?mode=online&mode=skirmish").has_value());
    CHECK_FALSE(parser.parse("endrts://map/fnc12/hormuz#top").has_value());
    CHECK_FALSE(parser.parse("endrts://user@map/fnc12/hormuz").has_value());
    CHECK_FALSE(parser.parse("endrts://map:80/fnc12/hormuz").has_value());
    CHECK_FALSE(parser.parse("endrts://map/FNC12/hormuz").has_value());
    CHECK_FALSE(parser.parse("endrts://map/fnc 12/hormuz").has_value());
    CHECK_FALSE(parser.parse("endrts://map/fnc12/hormuz\n").has_value());
    CHECK_FALSE(parser.parse("endrts://map/" + std::string(65, 'a') + "/hormuz").has_value());
    CHECK_FALSE(parser.parse("endrts://map/fnc12/hormuz?" + std::string(600, 'a')).has_value());
}

TEST_CASE("A map link never names a way out of a folder", "[end_links]") {
    const end_links::MapLinkParser parser;
    CHECK_FALSE(parser.parse("endrts://map/../hormuz").has_value());
    CHECK_FALSE(parser.parse("endrts://map/fnc12/..").has_value());
    CHECK_FALSE(parser.parse("endrts://map/./hormuz").has_value());
    CHECK_FALSE(parser.parse("endrts://map/fnc12/..%2F..%2Fetc").has_value());
    CHECK_FALSE(parser.parse("endrts://map/%2e%2e/hormuz").has_value());
    CHECK_FALSE(parser.parse("endrts://map/fnc12/..\\..\\Windows").has_value());
    CHECK_FALSE(parser.parse("endrts://map/fnc12/C:").has_value());
    CHECK_FALSE(parser.parse("endrts://map/.hidden/hormuz").has_value());
    CHECK_FALSE(parser.parse("endrts://map/-x/hormuz").has_value());
    CHECK_FALSE(parser.parse(std::string("endrts://map/fnc12/hor\0muz", 26)).has_value());
}

TEST_CASE("Only endrts: text is a game link", "[end_links]") {
    const end_links::MapLinkParser parser;
    CHECK(parser.isGameLink("endrts://map/fnc12/hormuz"));
    CHECK(parser.isGameLink("EndRts://anything"));
    CHECK_FALSE(parser.isGameLink("-noaudio"));
    CHECK_FALSE(parser.isGameLink("endrts"));
    CHECK_FALSE(parser.isGameLink("/Users/x/endrts://"));
}

TEST_CASE("Install names are one safe path component", "[end_links]") {
    const end_links::MapNameRules rules;
    CHECK(rules.isInstallName("Straight to Hormuz"));
    CHECK(rules.isInstallName("Tournament Desert (v2.1)"));
    CHECK(rules.isInstallName("Hell's Gate"));
    CHECK_FALSE(rules.isInstallName(""));
    CHECK_FALSE(rules.isInstallName(".."));
    CHECK_FALSE(rules.isInstallName("a..b"));
    CHECK_FALSE(rules.isInstallName("../Maps"));
    CHECK_FALSE(rules.isInstallName("Maps/Other"));
    CHECK_FALSE(rules.isInstallName("Maps\\Other"));
    CHECK_FALSE(rules.isInstallName("C:"));
    CHECK_FALSE(rules.isInstallName(" leading"));
    CHECK_FALSE(rules.isInstallName("trailing "));
    CHECK_FALSE(rules.isInstallName("trailing."));
    CHECK_FALSE(rules.isInstallName("Карта"));
    CHECK(rules.isFileName("hormuz.endmap"));
    CHECK_FALSE(rules.isFileName(".endmap"));
    CHECK_FALSE(rules.isFileName("hormuz.map"));
    CHECK_FALSE(rules.isFileName("../hormuz.endmap"));
    CHECK(rules.isSha256(helloWorldSha256));
    CHECK_FALSE(rules.isSha256("B94D27B9934D3E08A52E52D7DA7DABFAC484EFE37A5380EE9088F7ACE2EFCDE9"));
    CHECK_FALSE(rules.isSha256("b94d27"));
}

TEST_CASE("map.json gives the manifest of the link's map", "[end_links]") {
    const end_links::MapManifestParser parser;
    const MapLink link{"fnc12", "hormuz", MapLinkMode::skirmish};
    const auto manifest = parser.parse(manifestJson("fnc12", "Straight to Hormuz", helloWorldSha256), link);
    REQUIRE(manifest.has_value());
    CHECK(manifest->title == "Straight to Hormuz");
    CHECK(manifest->version == "1.0");
    CHECK(manifest->file == "hormuz.endmap");
    CHECK(manifest->installName == "Straight to Hormuz");
    CHECK(manifest->size == 11);
    CHECK(manifest->sha256 == helloWorldSha256);
    const end_links::MapSite site;
    CHECK(site.pageUrl(link) == "https://endrts.com/map/fnc12/hormuz/");
    CHECK(site.manifestUrl(link) == "https://endrts.com/map/fnc12/hormuz/map.json");
    CHECK(site.fileUrl(*manifest) == "https://endrts.com/map/fnc12/hormuz/hormuz.endmap");
}

TEST_CASE("A map.json that is broken, of another map or with unsafe names gives nothing", "[end_links]") {
    const end_links::MapManifestParser parser;
    const MapLink link{"fnc12", "hormuz", MapLinkMode::skirmish};
    CHECK_FALSE(parser.parse("", link).has_value());
    CHECK_FALSE(parser.parse("not json", link).has_value());
    CHECK_FALSE(parser.parse("[1,2]", link).has_value());
    CHECK_FALSE(parser.parse(manifestJson("someone", "Straight to Hormuz", helloWorldSha256), link).has_value());
    CHECK_FALSE(parser.parse(manifestJson("fnc12", "../../Library", helloWorldSha256), link).has_value());
    CHECK_FALSE(parser.parse(manifestJson("fnc12", "..", helloWorldSha256), link).has_value());
    CHECK_FALSE(parser.parse(manifestJson("fnc12", "Straight to Hormuz", "abc"), link).has_value());
    CHECK_FALSE(parser.parse(manifestJson("fnc12", "Straight to Hormuz", helloWorldSha256, "0"), link).has_value());
    CHECK_FALSE(parser.parse(manifestJson("fnc12", "Straight to Hormuz", helloWorldSha256, "-5"), link).has_value());
    CHECK_FALSE(
        parser.parse(manifestJson("fnc12", "Straight to Hormuz", helloWorldSha256, "99999999999"), link).has_value());
    CHECK_FALSE(
        parser.parse(manifestJson("fnc12", "Straight to Hormuz", helloWorldSha256, "\"11\""), link).has_value());
    std::string otherFormat = manifestJson("fnc12", "Straight to Hormuz", helloWorldSha256);
    otherFormat.replace(otherFormat.find("\"format\":1"), 10, "\"format\":2");
    CHECK_FALSE(parser.parse(otherFormat, link).has_value());
    std::string badFile = manifestJson("fnc12", "Straight to Hormuz", helloWorldSha256);
    badFile.replace(badFile.find("hormuz.endmap"), 13, "../x.endmap");
    CHECK_FALSE(parser.parse(badFile, link).has_value());
}

TEST_CASE("A download is the map only with the manifest's size and SHA-256", "[end_links]") {
    const end_links::MapFileChecker checker;
    end_links::MapManifest manifest;
    manifest.size = 11;
    manifest.sha256 = helloWorldSha256;
    CHECK(checker.sha256("hello world") == helloWorldSha256);
    CHECK(checker.sha256("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(checker.matches("hello world", manifest));
    CHECK_FALSE(checker.matches("hello World", manifest));
    CHECK_FALSE(checker.matches("hello world!", manifest));
    CHECK_FALSE(checker.matches("", manifest));
}

TEST_CASE("A second start hands its link to the running game", "[end_links]") {
    const std::filesystem::path portFile = temporaryPortFile();
    end_links::InstanceHandoffServer server;
    REQUIRE(server.open(portFile));
    REQUIRE(std::filesystem::exists(portFile));
    std::atomic<bool> sent{false};
    std::atomic<bool> finished{false};
    std::thread secondStart([&] {
        sent = end_links::InstanceHandoffClient().send(portFile, "endrts://map/fnc12/hormuz");
        finished = true;
    });
    std::vector<std::string> links;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!finished && std::chrono::steady_clock::now() < deadline) {
        for (std::string& link: server.poll()) {
            links.push_back(std::move(link));
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    secondStart.join();
    CHECK(sent);
    REQUIRE(links.size() == 1);
    CHECK(links.at(0) == "endrts://map/fnc12/hormuz");
    server.close();
    CHECK_FALSE(std::filesystem::exists(portFile));
    std::filesystem::remove_all(portFile.parent_path());
}

TEST_CASE("Without a running game the handoff fails and the start goes on", "[end_links]") {
    const std::filesystem::path portFile = temporaryPortFile();
    const end_links::InstanceHandoffClient client;
    CHECK_FALSE(client.send(portFile, "endrts://map/fnc12/hormuz"));
    // A port file left by a game that crashed: nothing listens there any more.
    std::uint16_t stalePort = 0;
    {
        end_links::InstanceHandoffServer server;
        REQUIRE(server.open(portFile));
        stalePort = server.port();
    }
    std::filesystem::create_directories(portFile.parent_path());
    std::ofstream(portFile) << stalePort << "\n";
    CHECK_FALSE(client.send(portFile, "endrts://map/fnc12/hormuz"));
    std::ofstream(portFile) << "not a port\n";
    CHECK_FALSE(client.send(portFile, "endrts://map/fnc12/hormuz"));
    CHECK_FALSE(client.send(portFile, "endrts://map/fnc12/hormuz\nEND-LINK 1 endrts://x"));
    std::filesystem::remove_all(portFile.parent_path());
}
