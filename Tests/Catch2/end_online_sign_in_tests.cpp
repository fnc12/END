// GeneralsX @feature fnc12 08/12/2026 END online: the sign-in's parts without libcurl (PKCE, the server's
// addresses, the loopback listener with real sockets on 127.0.0.1, the token answer, the refresh token file).
#include <catch2/catch_all.hpp>

#include "end_online/loopback_listener.h"
#include "end_online/loopback_request_parser.h"
#include "end_online/pkce_generator.h"
#include "end_online/sign_in_endpoints.h"
#include "end_online/sign_in_store.h"
#include "end_online/token_response_parser.h"
#include "end_online/url_encoder.h"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#include <chrono>
#include <filesystem>
#include <fstream>
#include <thread>

using namespace end_online;

namespace {
    // A browser's request to the listener: connects, sends, reads the answer until the listener closes.
    class LoopbackBrowser {
      public:
        std::string request(LoopbackListener& listener,
                            std::string_view expectedState,
                            std::string_view requestText,
                            std::optional<LoopbackCallback>& callback) {
#if defined(_WIN32)
            const SOCKET client = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
#else
            const int client = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
#endif
            sockaddr_in address{};
            address.sin_family = AF_INET;
            address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            address.sin_port = htons(listener.port());
            REQUIRE(::connect(client, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0);
            REQUIRE(::send(client, requestText.data(), static_cast<int>(requestText.size()), 0) ==
                    static_cast<int>(requestText.size()));
            std::string answer;
            for (int attempt = 0; attempt < 200 && answer.find("</html>") == std::string::npos; ++attempt) {
                if (auto polled = listener.poll(expectedState)) {
                    callback = polled;
                }
                char buffer[4096];
#if defined(_WIN32)
                u_long available = 0;
                ioctlsocket(client, FIONREAD, &available);
#else
                int available = 0;
                ioctl(client, FIONREAD, &available);
#endif
                if (available > 0) {
                    const auto received = ::recv(client, buffer, sizeof(buffer), 0);
                    if (received > 0) {
                        answer.append(buffer, static_cast<std::size_t>(received));
                    }
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
#if defined(_WIN32)
            closesocket(client);
#else
            ::close(client);
#endif
            return answer;
        }
    };
}

TEST_CASE("EndOnline sign-in: PKCE S256 gives RFC 7636's example") {
    const std::string octets{116,
                             24,
                             static_cast<char>(223),
                             static_cast<char>(180),
                             static_cast<char>(151),
                             static_cast<char>(153),
                             static_cast<char>(224),
                             37,
                             79,
                             static_cast<char>(250),
                             96,
                             125,
                             static_cast<char>(216),
                             static_cast<char>(173),
                             static_cast<char>(187),
                             static_cast<char>(186),
                             22,
                             static_cast<char>(212),
                             37,
                             77,
                             105,
                             static_cast<char>(214),
                             static_cast<char>(191),
                             static_cast<char>(240),
                             91,
                             88,
                             5,
                             88,
                             83,
                             static_cast<char>(132),
                             static_cast<char>(141),
                             121};
    const PkcePair pkcePair = PkceGenerator().fromRandomBytes(octets);
    CHECK(pkcePair.verifier == "dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk");
    CHECK(pkcePair.challenge == "E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM");
    const PkcePair first = PkceGenerator().make();
    const PkcePair second = PkceGenerator().make();
    CHECK(first.verifier.size() == 43);
    CHECK(first.verifier != second.verifier);
    CHECK(PkceGenerator().challengeOf(first.verifier) == first.challenge);
}

TEST_CASE("EndOnline sign-in: the server's addresses come from the relay's") {
    const SignInEndpoints release("wss://lobby.endrts.com/relay");
    REQUIRE(release.valid());
    CHECK(release.origin() == "https://lobby.endrts.com");
    CHECK(release.tokenUrl() == "https://lobby.endrts.com/auth/token");
    CHECK(release.refreshUrl() == "https://lobby.endrts.com/auth/refresh");
    CHECK(release.loginUrl("st-1", "ch_2", "http://127.0.0.1:5000/callback") ==
          "https://lobby.endrts.com/login?state=st-1&code_challenge=ch_2&code_challenge_method=S256"
          "&redirect_uri=http%3A%2F%2F127.0.0.1%3A5000%2Fcallback");
    const SignInEndpoints test("ws://192.168.1.10:8790/relay");
    CHECK(test.origin() == "http://192.168.1.10:8790");
    CHECK_FALSE(SignInEndpoints("https://lobby.endrts.com/relay").valid());
    CHECK_FALSE(SignInEndpoints("wss://user@evil.example/relay").valid());
    CHECK_FALSE(SignInEndpoints("wss:///relay").valid());
}

TEST_CASE("EndOnline sign-in: URL encoding and the loopback request line") {
    const UrlEncoder urlEncoder;
    CHECK(urlEncoder.encode("a b/c~") == "a%20b%2Fc~");
    CHECK(urlEncoder.decode("a%20b%2fc") == "a b/c");
    CHECK_FALSE(urlEncoder.decode("%zz").has_value());
    CHECK_FALSE(urlEncoder.decode("%2").has_value());
    const LoopbackRequestParser parser;
    const auto request = parser.parse("GET /callback?code=abc_123&state=x%2Dy HTTP/1.1\r\nHost: 127.0.0.1");
    REQUIRE(request.has_value());
    CHECK(request->method == "GET");
    CHECK(request->path == "/callback");
    CHECK(request->query.at("code") == "abc_123");
    CHECK(request->query.at("state") == "x-y");
    CHECK(parser.parse("GET /favicon.ico HTTP/1.1")->query.empty());
    CHECK_FALSE(parser.parse("garbage").has_value());
    CHECK_FALSE(parser.parse("GET callback HTTP/1.1").has_value());
    CHECK_FALSE(parser.parse("GET /callback?code=%zz HTTP/1.1").has_value());
}

TEST_CASE("EndOnline sign-in: the loopback listener takes only its own callback") {
    LoopbackListener listener;
    REQUIRE(listener.open());
    CHECK(listener.port() >= 1024);
    CHECK(listener.redirectUri() == "http://127.0.0.1:" + std::to_string(listener.port()) + "/callback");
    LoopbackBrowser browser;
    std::optional<LoopbackCallback> callback;

    std::string answer =
        browser.request(listener, "the-state", "GET /favicon.ico HTTP/1.1\r\nHost: x\r\n\r\n", callback);
    CHECK(answer.rfind("HTTP/1.1 404", 0) == 0);
    CHECK_FALSE(callback.has_value());

    answer = browser.request(listener, "the-state", "GET /callback?code=stolen&state=other HTTP/1.1\r\n\r\n", callback);
    CHECK(answer.rfind("HTTP/1.1 400", 0) == 0);
    CHECK_FALSE(callback.has_value());

    answer = browser.request(listener, "the-state", "GET /callback?state=the-state HTTP/1.1\r\n\r\n", callback);
    CHECK(answer.rfind("HTTP/1.1 400", 0) == 0);
    CHECK_FALSE(callback.has_value());

    answer = browser.request(listener,
                             "the-state",
                             "GET /callback?code=the-code&state=the-state HTTP/1.1\r\n\r\n",
                             callback);
    CHECK(answer.rfind("HTTP/1.1 200", 0) == 0);
    CHECK(answer.find("go back to END") != std::string::npos);
    REQUIRE(callback.has_value());
    CHECK(callback->code == "the-code");

    listener.close();
    CHECK(listener.port() == 0);
}

TEST_CASE("EndOnline sign-in: the server's token answer") {
    const TokenResponseParser parser;
    const auto tokens = parser.parse(R"({"access_token":"ea_a","access_token_expires_in":900,"refresh_token":"er_r",
		"refresh_token_expires_in":2592000,"account":{"id":7,"display_name":"Ann Lee"}})");
    REQUIRE(tokens.has_value());
    CHECK(tokens->accessToken == "ea_a");
    CHECK(tokens->refreshToken == "er_r");
    CHECK(tokens->accessTokenExpiresIn == 900);
    CHECK(tokens->accountId == 7);
    CHECK(tokens->displayName == "Ann Lee");
    CHECK_FALSE(parser.parse(R"({"access_token":"ea_a"})").has_value());
    CHECK_FALSE(parser.parse("not json").has_value());
    CHECK(parser.errorText(R"({"error":"Too many requests."})") == "Too many requests.");
    CHECK(parser.errorText("<html>").empty());
}

TEST_CASE("EndOnline sign-in: the refresh token file, per server, owner-only") {
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "end_online_sign_in_store_test";
    std::filesystem::remove_all(folder);
    const std::filesystem::path path = folder / "EndOnlineSignIn.json";
    const SignInStore store(path);
    CHECK_FALSE(store.refreshToken("https://lobby.endrts.com").has_value());
    REQUIRE(store.save("https://lobby.endrts.com", "er_one"));
    REQUIRE(store.save("http://192.168.1.10:8790", "er_test"));
    CHECK(store.refreshToken("https://lobby.endrts.com") == "er_one");
    CHECK(store.refreshToken("http://192.168.1.10:8790") == "er_test");
    REQUIRE(store.save("https://lobby.endrts.com", "er_two"));
    CHECK(store.refreshToken("https://lobby.endrts.com") == "er_two");
    store.forget("https://lobby.endrts.com");
    CHECK_FALSE(store.refreshToken("https://lobby.endrts.com").has_value());
    CHECK(store.refreshToken("http://192.168.1.10:8790") == "er_test");
#if !defined(_WIN32)
    struct stat fileStatus{};
    REQUIRE(::stat(path.c_str(), &fileStatus) == 0);
    CHECK((fileStatus.st_mode & 0777) == 0600);
#endif
    // A damaged file is no token (and is replaced by the next save).
    {
        std::ofstream damaged(path, std::ios::trunc);
        damaged << "{not json";
    }
    CHECK_FALSE(store.refreshToken("http://192.168.1.10:8790").has_value());
    REQUIRE(store.save("http://192.168.1.10:8790", "er_three"));
    CHECK(store.refreshToken("http://192.168.1.10:8790") == "er_three");
    std::filesystem::remove_all(folder);
}
