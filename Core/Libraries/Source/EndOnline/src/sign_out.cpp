#include "end_online/sign_out.h"

#include "end_online/http_json_request.h"
#include "end_online/sign_in_endpoints.h"
#include "end_online/sign_in_store.h"

#include <chrono>
#include <nlohmann/json.hpp>

namespace end_online {

    namespace {

        constexpr std::chrono::seconds logoutTimeout{5};

    }

    SignOut::~SignOut() {
        if (this->worker.joinable()) {
            this->worker.join();
        }
    }

    bool SignOut::signOut(std::string_view relayUrl, const std::filesystem::path& storePath) {
        const SignInEndpoints signInEndpoints(relayUrl);
        if (!signInEndpoints.valid()) {
            return false;
        }
        const SignInStore signInStore(storePath);
        const auto refreshToken = signInStore.refreshToken(signInEndpoints.origin());
        signInStore.forget(signInEndpoints.origin());
        if (!refreshToken) {
            return false;
        }
        if (this->worker.joinable()) {
            this->worker.join();
        }
        this->worker = std::thread([url = signInEndpoints.logoutUrl(), body = nlohmann::json({{"refresh_token", *refreshToken}}).dump()]() {
            HttpJsonRequest httpJsonRequest;
            httpJsonRequest.start(url, body);
            const auto deadline = std::chrono::steady_clock::now() + logoutTimeout;
            while (!httpJsonRequest.done() && std::chrono::steady_clock::now() < deadline) {
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
                httpJsonRequest.update();
            }
        });
        return true;
    }

}
