// GeneralsX @feature fnc12 15/12/2026 The update check's parts (Core/Libraries/Source/EndOnline, the engine's
// Common/UpdateCheck.h): Semantic Versioning, latest.json, whether to tell the player and the User-Agent.
#include <catch2/catch_all.hpp>

#include "end_online/latest_release_parser.h"
#include "end_online/release_version_comparator.h"
#include "end_online/release_version_parser.h"
#include "end_online/update_availability.h"
#include "end_online/update_check_user_agent.h"

#include <string>
#include <vector>

using namespace end_online;

namespace {
    ReleaseVersion versionOf(std::string_view text) {
        const std::optional<ReleaseVersion> releaseVersion = ReleaseVersionParser().parse(text);
        REQUIRE(releaseVersion.has_value());
        return *releaseVersion;
    }

    bool comesBefore(std::string_view left, std::string_view right) {
        return ReleaseVersionComparator().compare(versionOf(left), versionOf(right)) < 0;
    }
}

TEST_CASE("Update check: versions are read as Semantic Versioning writes them") {
    const ReleaseVersionParser releaseVersionParser;
    const ReleaseVersion version = versionOf("0.1.4");
    CHECK(version.majorNumber == 0);
    CHECK(version.minorNumber == 1);
    CHECK(version.patchNumber == 4);
    CHECK(version.preRelease.empty());
    CHECK(versionOf("v1.2.3") == versionOf("1.2.3"));
    CHECK(versionOf("1.0.0-rc.1").preRelease == std::vector<std::string>{"rc", "1"});
    CHECK(versionOf("1.0.0+build.5") == versionOf("1.0.0"));
    CHECK(versionOf("1.0.0-alpha+001").preRelease == std::vector<std::string>{"alpha"});
    CHECK(versionOf("10.20.30").minorNumber == 20);

    for (const char* wrong: {"",
                             "1",
                             "1.2",
                             "1.2.3.4",
                             "01.2.3",
                             "1.02.3",
                             "1.2.03",
                             "1.2.3-",
                             "1.2.3-rc..1",
                             "1.2.3-01",
                             "1.2.3+",
                             "1.2.3 ",
                             " 1.2.3",
                             "1.2.x",
                             "a.b.c",
                             "1..3",
                             "-1.2.3",
                             "1.2.3-rc_1",
                             "99999999999999999999.0.0",
                             "END 0.1.4"}) {
        INFO(wrong);
        CHECK_FALSE(releaseVersionParser.parse(wrong).has_value());
    }
}

TEST_CASE("Update check: versions compare in Semantic Versioning's order") {
    // The example list of semver.org 2.0.0, section 11.
    const std::vector<std::string> ordered = {"1.0.0-alpha",
                                              "1.0.0-alpha.1",
                                              "1.0.0-alpha.beta",
                                              "1.0.0-beta",
                                              "1.0.0-beta.2",
                                              "1.0.0-beta.11",
                                              "1.0.0-rc.1",
                                              "1.0.0",
                                              "1.0.1",
                                              "1.1.0",
                                              "2.0.0"};
    for (size_t index = 0; index + 1 < ordered.size(); ++index) {
        INFO(ordered.at(index) << " < " << ordered.at(index + 1));
        CHECK(comesBefore(ordered.at(index), ordered.at(index + 1)));
        CHECK_FALSE(comesBefore(ordered.at(index + 1), ordered.at(index)));
    }
    // Numbers as numbers, not as text.
    CHECK(comesBefore("0.1.9", "0.1.10"));
    CHECK(comesBefore("0.9.0", "0.10.0"));
    CHECK(comesBefore("9.0.0", "10.0.0"));
    CHECK(comesBefore("1.0.0-rc.9", "1.0.0-rc.10"));
    // The build part does not count.
    CHECK(ReleaseVersionComparator().compare(versionOf("1.0.0+a"), versionOf("1.0.0+b")) == 0);
    CHECK(ReleaseVersionComparator().isNewer(versionOf("0.1.5"), versionOf("0.1.4")));
    CHECK_FALSE(ReleaseVersionComparator().isNewer(versionOf("0.1.4"), versionOf("0.1.4")));
    CHECK_FALSE(ReleaseVersionComparator().isNewer(versionOf("0.1.3"), versionOf("0.1.4")));
}

TEST_CASE("Update check: latest.json") {
    const LatestReleaseParser latestReleaseParser;
    const std::optional<LatestRelease> latestRelease = latestReleaseParser.parse(
        R"({"version": "0.1.5", "commit": "48c101a16abc", "url": "https://endrts.com/download/", "date": "2026-12-20", "more": [1, 2]})");
    REQUIRE(latestRelease.has_value());
    CHECK(latestRelease->versionText == "0.1.5");
    CHECK(latestRelease->version == versionOf("0.1.5"));
    CHECK(latestRelease->commit == "48c101a16abc");
    CHECK(latestRelease->url == "https://endrts.com/download/");
    CHECK(latestRelease->date == "2026-12-20");

    const std::optional<LatestRelease> minimal =
        latestReleaseParser.parse(R"({"version":"1.0.0","url":"https://endrts.com/download/"})");
    REQUIRE(minimal.has_value());
    CHECK(minimal->commit.empty());
    CHECK(minimal->date.empty());

    for (const char* wrong: {"",
                             "null",
                             "[]",
                             "{",
                             "not json",
                             R"({"url":"https://endrts.com/download/"})",
                             R"({"version":"0.1.5"})",
                             R"({"version":"0.1","url":"https://endrts.com/download/"})",
                             R"({"version":5,"url":"https://endrts.com/download/"})",
                             R"({"version":"0.1.5","url":"http://endrts.com/download/"})",
                             R"({"version":"0.1.5","url":"file:///etc/passwd"})",
                             R"({"version":"0.1.5","url":"javascript:void"})",
                             R"({"version":"0.1.5","url":"https://"})",
                             R"({"version":"0.1.5","url":"https:///path"})",
                             R"({"version":"0.1.5","url":"https://endrts.com/a b"})",
                             R"({"version":"0.1.5","url":"https://endrts.com/","commit":"not hex"})",
                             R"({"version":"0.1.5","url":"https://endrts.com/","commit":12})",
                             R"({"version":"0.1.5","url":"https://endrts.com/","date":false})"}) {
        INFO(wrong);
        CHECK_FALSE(latestReleaseParser.parse(wrong).has_value());
    }
}

TEST_CASE("Update check: the player is told only about a newer version") {
    const UpdateAvailability updateAvailability;
    const std::optional<LatestRelease> latestRelease =
        LatestReleaseParser().parse(R"({"version":"0.1.5","url":"https://endrts.com/download/"})");
    REQUIRE(latestRelease.has_value());
    CHECK(updateAvailability.newerRelease("0.1.4", *latestRelease).has_value());
    CHECK(updateAvailability.newerRelease("0.1.5-rc.1", *latestRelease).has_value());
    CHECK_FALSE(updateAvailability.newerRelease("0.1.5", *latestRelease).has_value());
    CHECK_FALSE(updateAvailability.newerRelease("0.1.6", *latestRelease).has_value());
    CHECK_FALSE(updateAvailability.newerRelease("0.2.0", *latestRelease).has_value());
    // A build that does not know its version is never told to update.
    CHECK_FALSE(updateAvailability.newerRelease("", *latestRelease).has_value());
    CHECK_FALSE(updateAvailability.newerRelease("unknown", *latestRelease).has_value());
}

TEST_CASE("Update check: the User-Agent names the version and the system") {
    const UpdateCheckUserAgent updateCheckUserAgent;
    CHECK(updateCheckUserAgent.text("0.1.4", "macOS", "arm64") == "END/0.1.4 (macOS; arm64)");
    CHECK(updateCheckUserAgent.text("0.1.4", "Windows", "x86") == "END/0.1.4 (Windows; x86)");
    CHECK(updateCheckUserAgent.text("", "Linux", "x86_64") == "END/0.0.0 (Linux; x86_64)");
    const std::string thisBuild = updateCheckUserAgent.textForThisBuild("0.1.4");
    CHECK(thisBuild.rfind("END/0.1.4 (", 0) == 0);
    const std::vector<std::string_view> systems = {"Windows", "macOS", "Linux", "iOS", "other"};
    CHECK(std::find(systems.begin(), systems.end(), updateCheckUserAgent.systemOfThisBuild()) != systems.end());
#if defined(__APPLE__)
    CHECK(updateCheckUserAgent.systemOfThisBuild() == "macOS");
#endif
    CHECK(updateCheckUserAgent.architectureOfThisBuild() != "");
}
