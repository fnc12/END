// GeneralsX @feature fnc12 09/12/2026 END online: the sign-in windows' flow (GameClient/OnlineSignInWindows.h), Esc in each
// of them (through EscapeRouting), and their words in English and Russian (GameClient/OnlineSignInTexts.h).
#include <catch2/catch_all.hpp>

#include "GameClient/OnlineSignInTexts.h"
#include "GameClient/OnlineSignInWindows.h"

#include <cwctype>
#include <string>

namespace {
    // The windows up to OPEN TELEGRAM / COPY LINK, as the dialog drives them.
    OnlineSignInWindows atTelegramWays() {
        OnlineSignInWindows windows;
        windows.showProgress();
        windows.showProviders({OnlineSignInProvider::Telegram});
        windows.chooseProvider(OnlineSignInProvider::Telegram);
        windows.showTelegramWays();
        return windows;
    }
}

TEST_CASE("sign-in windows: no stored sign-in asks how, Telegram gives two ways, Open Telegram waits") {
    OnlineSignInWindows windows;
    CHECK(windows.window() == OnlineSignInWindow::None);
    windows.showProgress();
    CHECK(windows.window() == OnlineSignInWindow::Progress);
    windows.showProviders({OnlineSignInProvider::Telegram});
    CHECK(windows.window() == OnlineSignInWindow::Providers);
    REQUIRE(windows.providers().size() == 1);
    CHECK(windows.providers().front() == OnlineSignInProvider::Telegram);
    windows.chooseProvider(OnlineSignInProvider::Telegram);
    CHECK(windows.chosenProvider() == OnlineSignInProvider::Telegram);
    CHECK(windows.window() == OnlineSignInWindow::Progress);
    windows.showTelegramWays();
    CHECK(windows.window() == OnlineSignInWindow::TelegramWays);
    windows.openTelegram(true);
    CHECK(windows.window() == OnlineSignInWindow::TelegramWaiting);
    windows.close();
    CHECK(windows.window() == OnlineSignInWindow::None);
    CHECK_FALSE(windows.cancelled());
}

TEST_CASE("sign-in windows: a stored sign-in goes straight on, no window asks anything") {
    OnlineSignInWindows windows;
    windows.showProgress();
    windows.close();
    CHECK(windows.window() == OnlineSignInWindow::None);
    CHECK_FALSE(windows.cancelled());
}

TEST_CASE("sign-in windows: Copy link stays with the link and says it is copied; Telegram that did not open says so") {
    OnlineSignInWindows windows = atTelegramWays();
    const int before = windows.revision();
    windows.copyLink(true);
    CHECK(windows.window() == OnlineSignInWindow::TelegramWays);
    CHECK(windows.linkCopied());
    CHECK(windows.revision() > before);
    windows.copyLink(false);
    CHECK(windows.copyFailed());
    CHECK_FALSE(windows.linkCopied());
    windows.openTelegram(false);
    CHECK(windows.window() == OnlineSignInWindow::TelegramWays);
    CHECK(windows.telegramNotOpened());
    windows.openTelegram(true);
    CHECK(windows.window() == OnlineSignInWindow::TelegramWaiting);
    // Buttons of other windows do nothing here.
    windows.copyLink(true);
    CHECK(windows.window() == OnlineSignInWindow::TelegramWaiting);
    windows.chooseProvider(OnlineSignInProvider::Telegram);
    CHECK(windows.window() == OnlineSignInWindow::TelegramWaiting);
}

TEST_CASE("sign-in windows: Esc presses Cancel in every window (the topmost window, as EscapeRouting picks it)") {
    OnlineSignInWindows progress;
    progress.showProgress();
    CHECK(progress.escapeTarget() == EscapeTarget::OnlineSignInProgress);

    OnlineSignInWindows providers;
    providers.showProviders({OnlineSignInProvider::Telegram});
    CHECK(providers.escapeTarget() == EscapeTarget::OnlineSignInProviders);

    OnlineSignInWindows ways = atTelegramWays();
    CHECK(ways.escapeTarget() == EscapeTarget::OnlineTelegramWays);

    OnlineSignInWindows waiting = atTelegramWays();
    waiting.openTelegram(true);
    CHECK(waiting.escapeTarget() == EscapeTarget::OnlineTelegramWaiting);

    // Cancel ends the sign-in from any of them; with no window Esc has nothing of the sign-in to act on.
    for (OnlineSignInWindows* windows: {&progress, &providers, &ways, &waiting}) {
        windows->cancel();
        CHECK(windows->window() == OnlineSignInWindow::None);
        CHECK(windows->cancelled());
        CHECK(windows->escapeTarget() == EscapeTarget::PauseMenu);
    }
}

// GeneralsX @feature fnc12 12/12/2026 Apple and Google: their own window with OPEN BROWSER and COPY LINK, then waiting.
TEST_CASE("sign-in windows: Apple and Google go to the browser's window; Open browser waits and keeps Copy link") {
    OnlineSignInWindows windows;
    windows.showProgress();
    windows.showProviders({OnlineSignInProvider::Telegram, OnlineSignInProvider::Apple, OnlineSignInProvider::Google});
    REQUIRE(windows.providers().size() == 3);
    CHECK(windows.providers().at(1) == OnlineSignInProvider::Apple);
    windows.chooseProvider(OnlineSignInProvider::Google);
    CHECK(windows.chosenProvider() == OnlineSignInProvider::Google);
    CHECK(windows.window() == OnlineSignInWindow::Progress);
    windows.showBrowserWays();
    CHECK(windows.window() == OnlineSignInWindow::BrowserWays);
    CHECK(windows.escapeTarget() == EscapeTarget::OnlineBrowserWays);
    // Telegram's buttons do nothing here.
    windows.openTelegram(true);
    CHECK(windows.window() == OnlineSignInWindow::BrowserWays);
    windows.copyLink(true);
    CHECK(windows.window() == OnlineSignInWindow::BrowserWays);
    CHECK(windows.linkCopied());
    windows.openBrowser(false);
    CHECK(windows.window() == OnlineSignInWindow::BrowserWays);
    CHECK(windows.browserNotOpened());
    CHECK_FALSE(windows.telegramNotOpened());
    windows.openBrowser(true);
    CHECK(windows.window() == OnlineSignInWindow::BrowserWaiting);
    CHECK(windows.escapeTarget() == EscapeTarget::OnlineBrowserWaiting);
    CHECK_FALSE(windows.browserNotOpened());
    // The waiting window keeps COPY LINK (another browser, a phone).
    const int before = windows.revision();
    windows.copyLink(true);
    CHECK(windows.window() == OnlineSignInWindow::BrowserWaiting);
    CHECK(windows.linkCopied());
    CHECK(windows.revision() > before);
    windows.cancel();
    CHECK(windows.window() == OnlineSignInWindow::None);
    CHECK(windows.cancelled());
    CHECK(windows.escapeTarget() == EscapeTarget::PauseMenu);
}

TEST_CASE("sign-in texts: English and Russian, buttons in capitals, no long dashes") {
    const OnlineSignInTextKey buttons[] = {
        OnlineSignInTextKey::SignInWithTelegramButton,
        OnlineSignInTextKey::CancelButton,
        OnlineSignInTextKey::OpenTelegramButton,
        OnlineSignInTextKey::CopyLinkButton,
        OnlineSignInTextKey::SignOutButton,
        OnlineSignInTextKey::SignInTitle,
        OnlineSignInTextKey::TelegramTitle,
        OnlineSignInTextKey::SignInWithAppleButton,
        OnlineSignInTextKey::SignInWithGoogleButton,
        OnlineSignInTextKey::AppleTitle,
        OnlineSignInTextKey::GoogleTitle,
        OnlineSignInTextKey::OpenBrowserButton,
    };
    for (const bool russian: {false, true}) {
        const OnlineSignInTexts texts(russian);
        for (int key = 0; key <= static_cast<int>(OnlineSignInTextKey::SignOutTooltip); ++key) {
            const std::wstring text = texts.text(static_cast<OnlineSignInTextKey>(key));
            CHECK_FALSE(text.empty());
            CHECK(text.find(L'\x2014') == std::wstring::npos);
            CHECK(text.find(L'\x2013') == std::wstring::npos);
            CHECK(text.find(L'\x2026') == std::wstring::npos);
        }
        for (const OnlineSignInTextKey key: buttons) {
            const std::wstring text = texts.text(key);
            for (const wchar_t character: text) {
                const bool lowerLatin = character >= L'a' && character <= L'z';
                const bool lowerCyrillic = character >= L'\x0430' && character <= L'\x044F';
                CHECK_FALSE((lowerLatin || lowerCyrillic));
            }
        }
    }
    CHECK(std::wstring(OnlineSignInTexts(false).text(OnlineSignInTextKey::OpenTelegramButton)) == L"OPEN TELEGRAM");
    CHECK(std::wstring(OnlineSignInTexts(true).text(OnlineSignInTextKey::OpenTelegramButton)) ==
          L"\x041E\x0422\x041A\x0420\x042B\x0422\x042C TELEGRAM");
    CHECK(std::wstring(OnlineSignInTexts(false).text(OnlineSignInTextKey::WaitingBody))
              .rfind(L"Waiting for confirmation in Telegram...", 0) == 0);
    CHECK(std::wstring(OnlineSignInTexts(false).text(OnlineSignInTextKey::SignInWithAppleButton)) ==
          L"SIGN IN WITH APPLE");
    CHECK(std::wstring(OnlineSignInTexts(false).text(OnlineSignInTextKey::SignInWithGoogleButton)) ==
          L"SIGN IN WITH GOOGLE");
    CHECK(std::wstring(OnlineSignInTexts(false).text(OnlineSignInTextKey::OpenBrowserButton)) == L"OPEN BROWSER");
}
