// GeneralsX @feature fnc12 09/12/2026 END online: the sign-in through the Telegram bot without a network (the deep links
// and Telegram's start parameter rules, the server's answers to start and poll, the poll timing, the addresses).
#include <catch2/catch_all.hpp>

#include "end_online/bot_sign_in_answers.h"
#include "end_online/pkce_generator.h"
#include "end_online/poll_schedule.h"
#include "end_online/sign_in_endpoints.h"
#include "end_online/sign_in_provider_answers.h"
#include "end_online/telegram_bot_links.h"

#include <chrono>
#include <set>

using namespace end_online;

TEST_CASE("Telegram links: the app's tg:// link and the t.me fallback carry the nonce as the start parameter") {
    const TelegramBotLinks telegramBotLinks;
    CHECK(telegramBotLinks.appLink("endrts_bot", "AbC_12-x") == "tg://resolve?domain=endrts_bot&start=AbC_12-x");
    CHECK(telegramBotLinks.webLink("endrts_bot", "AbC_12-x") == "https://t.me/endrts_bot?start=AbC_12-x");
    // Telegram's rules: 1..64 of [A-Za-z0-9_-]; anything else gives no link.
    CHECK(telegramBotLinks.isStartParameter(std::string(64, 'a')));
    CHECK_FALSE(telegramBotLinks.isStartParameter(std::string(65, 'a')));
    CHECK_FALSE(telegramBotLinks.isStartParameter(""));
    CHECK_FALSE(telegramBotLinks.isStartParameter("a.b"));
    CHECK_FALSE(telegramBotLinks.isStartParameter("a&domain=evil"));
    CHECK(telegramBotLinks.appLink("endrts_bot", "a b").empty());
    CHECK(telegramBotLinks.webLink("evil.example/x", "abc").empty());
    CHECK_FALSE(telegramBotLinks.isBotUsername("bot"));
    CHECK(telegramBotLinks.isBotUsername("endrts_bot"));
}

TEST_CASE("PKCE for the bot login: a fresh verifier each time, its challenge is the RFC's S256") {
    const PkceGenerator pkceGenerator;
    std::set<std::string> verifiers;
    for (int index = 0; index < 8; ++index) {
        const PkcePair pkcePair = pkceGenerator.make();
        CHECK(pkcePair.verifier.size() == 43);
        CHECK(pkcePair.challenge.size() == 43);
        CHECK(pkceGenerator.challengeOf(pkcePair.verifier) == pkcePair.challenge);
        verifiers.insert(pkcePair.verifier);
    }
    CHECK(verifiers.size() == 8);
}

TEST_CASE("the server's answer to the bot login's start") {
    const BotSignInAnswers botSignInAnswers;
    const auto start =
        botSignInAnswers.start(R"({"nonce":"Nn_-123","bot_username":"endrts_bot","expires_in":600,"poll_interval":2})");
    REQUIRE(start.has_value());
    CHECK(start->nonce == "Nn_-123");
    CHECK(start->botUsername == "endrts_bot");
    CHECK(start->expiresIn == 600);
    CHECK(start->pollInterval == 2);
    CHECK_FALSE(botSignInAnswers.start(
        R"({"nonce":"bad nonce","bot_username":"endrts_bot","expires_in":600,"poll_interval":2})"));
    CHECK_FALSE(botSignInAnswers.start(R"({"nonce":"ok","bot_username":"x","expires_in":600,"poll_interval":2})"));
    CHECK_FALSE(
        botSignInAnswers.start(R"({"nonce":"ok","bot_username":"endrts_bot","expires_in":0,"poll_interval":2})"));
    CHECK_FALSE(botSignInAnswers.start("not json"));
}

TEST_CASE("the poll's answers: pending, the tokens, slow down, failed") {
    const BotSignInAnswers botSignInAnswers;
    CHECK(botSignInAnswers.poll(202, R"({"status":"pending"})").result == BotPollResult::pending);
    const BotPollOutcome signedIn = botSignInAnswers.poll(
        200,
        R"({"access_token":"ea_a","access_token_expires_in":900,"refresh_token":"er_r","refresh_token_expires_in":2592000,"account":{"id":7,"display_name":"Ann"}})");
    REQUIRE(signedIn.result == BotPollResult::signedIn);
    CHECK(signedIn.tokens->accessToken == "ea_a");
    CHECK(signedIn.tokens->refreshToken == "er_r");
    CHECK(signedIn.tokens->displayName == "Ann");
    CHECK(botSignInAnswers.poll(200, "{}").result == BotPollResult::failed);
    CHECK(botSignInAnswers.poll(429, "").result == BotPollResult::slowDown);
    CHECK(botSignInAnswers.poll(503, "").result == BotPollResult::slowDown);
    CHECK(botSignInAnswers.poll(0, "").result == BotPollResult::slowDown);
    const BotPollOutcome expired =
        botSignInAnswers.poll(400, R"({"error":"The sign-in has expired. Please sign in again."})");
    CHECK(expired.result == BotPollResult::failed);
    CHECK(expired.failureText == "The sign-in has expired. Please sign in again.");
    CHECK(botSignInAnswers.poll(404, "").failureText == "The sign-in failed (server answer 404).");
}

TEST_CASE("the poll's timing: every interval, slower when busy, back after an answer, over at the deadline") {
    using namespace std::chrono_literals;
    PollSchedule pollSchedule;
    const PollSchedule::Clock::time_point start{};
    pollSchedule.start(start, 2s, 600s);
    CHECK_FALSE(pollSchedule.due(start));
    CHECK_FALSE(pollSchedule.due(start + 1s));
    CHECK(pollSchedule.due(start + 2s));
    pollSchedule.asked(start + 2s);
    CHECK_FALSE(pollSchedule.due(start + 3s));
    CHECK(pollSchedule.due(start + 4s));
    pollSchedule.slowDown();
    pollSchedule.slowDown();
    pollSchedule.slowDown();
    pollSchedule.slowDown();
    CHECK(pollSchedule.interval() == PollSchedule::maximumInterval);
    pollSchedule.answered();
    CHECK(pollSchedule.interval() == 2s);
    CHECK_FALSE(pollSchedule.expired(start + 599s));
    CHECK(pollSchedule.expired(start + 600s));
    CHECK_FALSE(pollSchedule.due(start + 601s));
    // A server that says 0 still gets a second between questions.
    pollSchedule.start(start, 0s, 600s);
    CHECK(pollSchedule.interval() == 1s);
}

TEST_CASE("the bot login's addresses on the server, and the short browser link") {
    const SignInEndpoints production("wss://lobby.endrts.com/relay");
    CHECK(production.telegramStartUrl() == "https://lobby.endrts.com/auth/telegram/start");
    CHECK(production.telegramPollUrl() == "https://lobby.endrts.com/auth/telegram/poll");
    CHECK(production.shortLoginUrl("Nn_-123") == "https://lobby.endrts.com/login?n=Nn_-123");
    const SignInEndpoints test("ws://127.0.0.1:8791/relay");
    CHECK(test.shortLoginUrl("abc") == "http://127.0.0.1:8791/login?n=abc");
}

// GeneralsX @feature fnc12 12/12/2026 Apple and Google: the server's provider list, the browser login's start, its addresses.
TEST_CASE("the server's providers: known names in its order, unknown and repeated ones left out") {
    const SignInProviderAnswers answers;
    const auto providers =
        answers.providers(R"({"providers": ["apple", "google", "telegram", "facebook", "apple", 7]})");
    REQUIRE(providers.has_value());
    CHECK(*providers == std::vector<std::string>{"apple", "google", "telegram"});
    CHECK(answers.providers(R"({"providers": []})")->empty());
    CHECK_FALSE(answers.providers(R"({"error": "Not found."})").has_value());
    CHECK_FALSE(answers.providers("not json").has_value());
}

TEST_CASE("the browser login's start: a nonce fit for the link and the poll's timing, no bot name") {
    const SignInProviderAnswers answers;
    const auto start =
        answers.browserStart(R"({"nonce": "Nn_-1234567890abcdefABCDEF012345", "expires_in": 600, "poll_interval": 2})");
    REQUIRE(start.has_value());
    CHECK(start->nonce == "Nn_-1234567890abcdefABCDEF012345");
    CHECK(start->botUsername.empty());
    CHECK(start->expiresIn == 600);
    CHECK(start->pollInterval == 2);
    CHECK_FALSE(answers.browserStart(R"({"nonce": "has space", "expires_in": 600, "poll_interval": 2})").has_value());
    CHECK_FALSE(answers.browserStart(R"({"nonce": "abc", "expires_in": 0, "poll_interval": 2})").has_value());
    CHECK_FALSE(answers.browserStart(R"({"nonce": "abc", "expires_in": 600})").has_value());
}

TEST_CASE("the browser login's addresses on the server") {
    const SignInEndpoints production("wss://lobby.endrts.com/relay");
    CHECK(production.providersUrl() == "https://lobby.endrts.com/auth/providers");
    CHECK(production.startUrl("apple") == "https://lobby.endrts.com/auth/apple/start");
    CHECK(production.startUrl("google") == "https://lobby.endrts.com/auth/google/start");
    CHECK(production.pollUrl() == "https://lobby.endrts.com/auth/poll");
}
