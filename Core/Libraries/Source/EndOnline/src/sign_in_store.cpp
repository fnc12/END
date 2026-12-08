#include "end_online/sign_in_store.h"

#include <nlohmann/json.hpp>

#include <fstream>
#include <sstream>
#include <system_error>

#if !defined(_WIN32)
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace end_online {

    SignInStore::SignInStore(std::filesystem::path path) : path(std::move(path)) {}

    std::optional<std::string> SignInStore::refreshToken(std::string_view origin) const {
        const nlohmann::json json = nlohmann::json::parse(this->read(), nullptr, false);
        if (json.is_discarded() || !json.is_object()) {
            return std::nullopt;
        }
        const auto servers = json.find("servers");
        if (servers == json.end() || !servers->is_object()) {
            return std::nullopt;
        }
        const auto server = servers->find(std::string(origin));
        if (server == servers->end() || !server->is_object()) {
            return std::nullopt;
        }
        const auto token = server->find("refresh_token");
        if (token == server->end() || !token->is_string() || token->get<std::string>().empty()) {
            return std::nullopt;
        }
        return token->get<std::string>();
    }

    bool SignInStore::save(std::string_view origin, std::string_view refreshToken) const {
        nlohmann::json json = nlohmann::json::parse(this->read(), nullptr, false);
        if (json.is_discarded() || !json.is_object()) {
            json = nlohmann::json::object();
        }
        if (!json["servers"].is_object()) {
            json["servers"] = nlohmann::json::object();
        }
        json["servers"][std::string(origin)] = {{"refresh_token", std::string(refreshToken)}};
        return this->write(json.dump(2));
    }

    void SignInStore::forget(std::string_view origin) const {
        nlohmann::json json = nlohmann::json::parse(this->read(), nullptr, false);
        if (json.is_discarded() || !json.is_object() || !json.contains("servers") || !json["servers"].is_object()) {
            return;
        }
        json["servers"].erase(std::string(origin));
        this->write(json.dump(2));
    }

    std::string SignInStore::read() const {
        std::ifstream file(this->path, std::ios::binary);
        if (!file) {
            return {};
        }
        std::stringstream text;
        text << file.rdbuf();
        return text.str();
    }

    bool SignInStore::write(const std::string& text) const {
        std::error_code errorCode;
        if (this->path.has_parent_path()) {
            std::filesystem::create_directories(this->path.parent_path(), errorCode);
        }
        std::filesystem::path temporary = this->path;
        temporary += ".new";
#if defined(_WIN32)
        {
            std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
            if (!file) {
                return false;
            }
            file << text;
            if (!file) {
                return false;
            }
        }
#else
        // Created readable by its owner only, before a byte of the token is in it.
        std::filesystem::remove(temporary, errorCode);
        const int descriptor = ::open(temporary.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_TRUNC, S_IRUSR | S_IWUSR);
        if (descriptor < 0) {
            return false;
        }
        std::size_t written = 0;
        while (written < text.size()) {
            const ssize_t result = ::write(descriptor, text.data() + written, text.size() - written);
            if (result <= 0) {
                ::close(descriptor);
                std::filesystem::remove(temporary, errorCode);
                return false;
            }
            written += static_cast<std::size_t>(result);
        }
        ::fsync(descriptor);
        ::close(descriptor);
#endif
        std::filesystem::rename(temporary, this->path, errorCode);
        if (errorCode) {
            std::filesystem::remove(temporary, errorCode);
            return false;
        }
        return true;
    }

}
