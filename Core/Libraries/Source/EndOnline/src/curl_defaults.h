#pragma once

namespace end_online {

    // The options every libcurl handle of the game's online code gets: certificate checks on, no
    // signals, the user agent, and on Linux the system's CA bundle (a curl built against OpenSSL
    // looks where the build machine had it).
    class CurlDefaults {
      public:
        // `handle` is a CURL*.
        void apply(void* handle) const;
    };

}
