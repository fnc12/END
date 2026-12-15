#pragma once

#include <string>
#include <string_view>

namespace end_online {

    // The User-Agent of the game's update check, "END/<version> (<system>; <architecture>)", e.g.
    // "END/0.1.4 (macOS; arm64)": the site's log keeps only it (no address), so the site's numbers can count game
    // starts by version and system (end-server tools/site_counts.py, "Version checks").
    class UpdateCheckUserAgent {
      public:
        std::string text(std::string_view version, std::string_view systemName, std::string_view architecture) const;

        // The text for this build's system and architecture.
        std::string textForThisBuild(std::string_view version) const;

        // Windows, macOS, Linux, iOS, or "other".
        std::string_view systemOfThisBuild() const;

        // x86, x86_64, arm64, arm, wasm32, or "other".
        std::string_view architectureOfThisBuild() const;
    };

}
