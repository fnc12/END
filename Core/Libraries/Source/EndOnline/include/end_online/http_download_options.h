#pragma once

#include <chrono>
#include <string>

namespace end_online {

    // How HttpFileDownload asks: the User-Agent (empty: the game's usual "END") and how long it may take.
    struct HttpDownloadOptions {
        std::string userAgent;
        std::chrono::seconds connectTimeout{15};
        std::chrono::seconds timeout{600};
    };

}
