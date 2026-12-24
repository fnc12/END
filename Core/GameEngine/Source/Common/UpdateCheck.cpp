/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// END's check for a newer version (Common/UpdateCheck.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/UpdateCheck.h"

#include "Common/CampaignTest.h"
#include "Common/GameEngine.h"
#include "Common/GlobalData.h"
#include "Common/LanTest.h"
#include "Common/OptionPreferences.h"
#include "Common/TestMap.h"

#include "endversion.h"
#include "gitinfo.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <optional>

#if END_ONLINE_RELAY
#include "end_online/http_file_download.h"
#include "end_online/latest_release_parser.h"
#include "end_online/update_availability.h"
#include "end_online/update_check_user_agent.h"
#endif

UpdateCheck TheUpdateCheck;

namespace {
    constexpr std::string_view publishedLatestUrl = "https://endrts.com/download/latest.json";

    constexpr std::string_view fileScheme = "file://";

    constexpr std::uint64_t maximumSize = 64 * 1024;

    constexpr long httpOk = 200;

#if END_ONLINE_RELAY
    end_online::HttpFileDownload latestDownload;
#endif

    // The path of a file:// address: file:///Users/... is /Users/..., file:///C:/... is C:/....
    std::string pathOfFileUrl(std::string_view url) {
        std::string_view path = url.substr(fileScheme.size());
        if (path.size() >= 3 && path.at(0) == '/' && path.at(2) == ':') {
            path.remove_prefix(1);
        }
        return std::string(path);
    }

    Bool isDevelopmentBuild() {
#if defined(RTS_DEBUG)
        return TRUE;
#else
        return GitUncommittedChanges;
#endif
    }
}

void UpdateCheck::disable() {
    disabled = TRUE;
}

void UpdateCheck::setSourceOverride(std::string_view url) {
    sourceOverride = std::string(url);
}

void UpdateCheck::allowDevelopmentBuild() {
    developmentBuildAllowed = TRUE;
}

void UpdateCheck::markScriptedRun() {
    scriptedRun = TRUE;
}

std::string_view UpdateCheck::offReason() const {
    if (disabled) {
        return "-noUpdateCheck";
    }
    if (!OptionPreferences().getUpdateCheckEnabled()) {
        return "Options.ini";
    }
    if (isDevelopmentBuild() && !developmentBuildAllowed) {
        return "development build";
    }
    if (!sourceOverride.empty()) {
        return {};
    }
    if (TheGlobalData != nullptr && TheGlobalData->m_headless) {
        return "headless";
    }
    const TestMap* testMap = TheGameEngine != nullptr ? TheGameEngine->getTestMap() : nullptr;
    const Bool testMapRequested = testMap != nullptr && testMap->isRequested();
    if (scriptedRun || testMapRequested || TheLanTest.isRequested() || TheCampaignTest.isRequested()) {
        return "test run";
    }
    if (TheGlobalData != nullptr && !TheGlobalData->m_simulateReplays.empty()) {
        return "test run";
    }
    return {};
}

std::string UpdateCheck::sourceUrl() const {
    if (!sourceOverride.empty()) {
        return sourceOverride;
    }
    return std::string(publishedLatestUrl);
}

void UpdateCheck::start() {
    if (started) {
        return;
    }
    started = TRUE;
    const std::string_view reason = offReason();
    if (!reason.empty()) {
        std::fprintf(stderr, "UPDATE_CHECK state=off reason='%.*s'\n", static_cast<int>(reason.size()), reason.data());
        return;
    }
    const std::string url = sourceUrl();
    if (url.compare(0, fileScheme.size(), fileScheme) == 0) {
        std::ifstream stream(pathOfFileUrl(url), std::ios::binary);
        if (!stream.is_open()) {
            std::fprintf(stderr, "UPDATE_CHECK state=failed reason='cannot read %s'\n", url.c_str());
            return;
        }
        const std::string body{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
        finish(body);
        return;
    }
#if END_ONLINE_RELAY
    end_online::HttpDownloadOptions httpDownloadOptions;
    httpDownloadOptions.userAgent = end_online::UpdateCheckUserAgent().textForThisBuild(EndVersion);
    httpDownloadOptions.connectTimeout = std::chrono::seconds(5);
    httpDownloadOptions.timeout = std::chrono::seconds(10);
    std::fprintf(stderr,
                 "UPDATE_CHECK state=started url=%s agent='%s'\n",
                 url.c_str(),
                 httpDownloadOptions.userAgent.c_str());
    latestDownload.start(url, maximumSize, httpDownloadOptions);
    downloading = TRUE;
    update();
#else
    std::fprintf(stderr, "UPDATE_CHECK state=off reason='no network library in this build'\n");
#endif
}

void UpdateCheck::update() {
#if END_ONLINE_RELAY
    if (!downloading) {
        return;
    }
    latestDownload.update();
    if (!latestDownload.done()) {
        return;
    }
    downloading = FALSE;
    if (latestDownload.status() != httpOk) {
        std::fprintf(stderr,
                     "UPDATE_CHECK state=failed status=%ld reason='%s'\n",
                     latestDownload.status(),
                     latestDownload.failureText().c_str());
        latestDownload.cancel();
        return;
    }
    const std::string body = latestDownload.body();
    latestDownload.cancel();
    finish(body);
#endif
}

void UpdateCheck::finish(std::string_view body) {
#if END_ONLINE_RELAY
    const std::optional<end_online::LatestRelease> latestRelease = end_online::LatestReleaseParser().parse(body);
    if (!latestRelease) {
        std::fprintf(stderr, "UPDATE_CHECK state=failed reason='not a latest.json'\n");
        return;
    }
    const std::optional<end_online::LatestRelease> newerRelease =
        end_online::UpdateAvailability().newerRelease(EndVersion, *latestRelease);
    std::fprintf(stderr,
                 "UPDATE_CHECK state=done latest=%s running=%s newer=%s\n",
                 latestRelease->versionText.c_str(),
                 EndVersion,
                 newerRelease ? "yes" : "no");
    if (!newerRelease) {
        return;
    }
    newerReleaseFound = TRUE;
    latestVersion = newerRelease->versionText;
    latestUrl = newerRelease->url;
#else
    (void)body;
#endif
}

Bool UpdateCheck::hasNewerRelease() const {
    return newerReleaseFound;
}

const std::string& UpdateCheck::newerVersion() const {
    return latestVersion;
}

const std::string& UpdateCheck::downloadUrl() const {
    return latestUrl;
}
