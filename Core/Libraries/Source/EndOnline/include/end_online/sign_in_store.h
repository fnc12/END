#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace end_online {

    // The game's long-lived sign-in: the refresh token per server (its origin, so a test server's token
    // never goes to the public one), in one JSON file in the user data folder. Only its owner may read
    // it: created with mode 0600 on macOS and Linux; on Windows the user data folder is the user's own
    // (its ACL). Written to a temporary file and renamed, so a crash never leaves half a file.
    class SignInStore {
      public:
        explicit SignInStore(std::filesystem::path path);

        std::optional<std::string> refreshToken(std::string_view origin) const;

        // False when the file cannot be written.
        bool save(std::string_view origin, std::string_view refreshToken) const;

        void forget(std::string_view origin) const;

      private:
        std::string read() const;

        bool write(const std::string& text) const;

        std::filesystem::path path;
    };

}
