#pragma once

#include "end_online/http_download_options.h"

#include <cstdint>
#include <string>
#include <string_view>

namespace end_online {

    // One HTTP GET into memory through libcurl, never blocking: start(), then update() from the game's
    // loop until done(). For the site's small files (a map's map.json and the map itself): at most
    // `maximumSize` bytes (more stops it), redirects only to https, 10 minutes at most.
    class HttpFileDownload {
      public:
        HttpFileDownload();

        ~HttpFileDownload();

        HttpFileDownload(const HttpFileDownload&) = delete;

        HttpFileDownload& operator=(const HttpFileDownload&) = delete;

        void start(std::string_view url, std::uint64_t maximumSize);

        // The same with another User-Agent or other timeouts (the update check's: a few seconds, its own agent).
        void start(std::string_view url, std::uint64_t maximumSize, const HttpDownloadOptions& httpDownloadOptions);

        void update();

        bool done() const;

        // The HTTP status, 0 when no answer came (failureText() says why).
        long status() const;

        // What arrived so far (all of it once done).
        const std::string& body() const;

        // The size the server announced, 0 while unknown.
        std::uint64_t expectedSize() const;

        const std::string& failureText() const;

        void cancel();

      private:
        static std::size_t receive(char* data, std::size_t size, std::size_t count, void* download);

        void* easyHandle = nullptr;
        void* multiHandle = nullptr;
        std::string received;
        std::string failure;
        std::uint64_t limit = 0;
        long statusCode = 0;
        bool finished = false;
    };

}
