/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// GeneralsX @feature fnc12 09/12/2026 END online: the sign-in windows' words (GameClient/OnlineSignInTexts.h). The Russian
// texts are \x escapes, so the file stays ASCII for every compiler.

#include "GameClient/OnlineSignInTexts.h"

OnlineSignInTexts::OnlineSignInTexts(bool useRussian) : russian(useRussian) {}

const wchar_t* OnlineSignInTexts::text(OnlineSignInTextKey key) const {
    switch (key) {
        case OnlineSignInTextKey::SignInTitle:
            return this->russian ? L"\x0412\x0425\x041E\x0414" : L"SIGN IN";
        case OnlineSignInTextKey::ProvidersBody:
            return this->russian ? L"\x0412\x043E\x0439\x0434\x0438\x0442\x0435, \x0447\x0442\x043E\x0431\x044B "
                                   L"\x0438\x0433\x0440\x0430\x0442\x044C \x043E\x043D\x043B\x0430\x0439\x043D."
                                 : L"Sign in to play online.";
        case OnlineSignInTextKey::SignInWithTelegramButton:
            return this->russian ? L"\x0412\x041E\x0419\x0422\x0418 \x0427\x0415\x0420\x0415\x0417 TELEGRAM"
                                 : L"SIGN IN WITH TELEGRAM";
        case OnlineSignInTextKey::CancelButton:
            return this->russian ? L"\x041E\x0422\x041C\x0415\x041D\x0410" : L"CANCEL";
        case OnlineSignInTextKey::TelegramTitle:
            return this->russian ? L"\x0412\x0425\x041E\x0414 \x0427\x0415\x0420\x0415\x0417 TELEGRAM"
                                 : L"SIGN IN WITH TELEGRAM";
        case OnlineSignInTextKey::TelegramWaysBody:
            return this->russian ? L"\x041E\x0442\x043A\x0440\x043E\x0439\x0442\x0435 "
                                   L"\x043F\x0440\x0438\x043B\x043E\x0436\x0435\x043D\x0438\x0435 Telegram \x0438 "
                                   L"\x043D\x0430\x0436\x043C\x0438\x0442\x0435 "
                                   L"\"\x0417\x0430\x043F\x0443\x0441\x0442\x0438\x0442\x044C\" \x0432 "
                                   L"\x0447\x0430\x0442\x0435 \x0441 \x0431\x043E\x0442\x043E\x043C "
                                   L"END.\n\n\x0418\x043B\x0438 \x043E\x0442\x043A\x0440\x043E\x0439\x0442\x0435 "
                                   L"\x044D\x0442\x0443 \x0441\x0441\x044B\x043B\x043A\x0443 \x0432 "
                                   L"\x0431\x0440\x0430\x0443\x0437\x0435\x0440\x0435:\n"
                                 : L"Open the Telegram app and press Start in the chat with the END bot.\n\nOr open "
                                   L"this link in your browser:\n";
        case OnlineSignInTextKey::LinkCopiedNote:
            return this->russian ? L"\x0421\x0441\x044B\x043B\x043A\x0430 "
                                   L"\x0441\x043A\x043E\x043F\x0438\x0440\x043E\x0432\x0430\x043D\x0430. "
                                   L"\x0412\x0441\x0442\x0430\x0432\x044C\x0442\x0435 \x0435\x0451 \x0432 "
                                   L"\x0431\x0440\x0430\x0443\x0437\x0435\x0440:\n"
                                 : L"The link is copied. Paste it into your browser:\n";
        case OnlineSignInTextKey::CopyFailedNote:
            return this->russian
                       ? L"\x041D\x0435 \x0443\x0434\x0430\x043B\x043E\x0441\x044C "
                         L"\x0441\x043A\x043E\x043F\x0438\x0440\x043E\x0432\x0430\x0442\x044C "
                         L"\x0441\x0441\x044B\x043B\x043A\x0443. \x041D\x0430\x0431\x0435\x0440\x0438\x0442\x0435 "
                         L"\x0435\x0451 \x0432 \x0431\x0440\x0430\x0443\x0437\x0435\x0440\x0435:\n"
                       : L"Could not copy the link. Type it into your browser:\n";
        case OnlineSignInTextKey::TelegramNotOpenedNote:
            return this->russian ? L"Telegram \x043D\x0435 \x043E\x0442\x043A\x0440\x044B\x043B\x0441\x044F. "
                                   L"\x041E\x0442\x043A\x0440\x043E\x0439\x0442\x0435 \x044D\x0442\x0443 "
                                   L"\x0441\x0441\x044B\x043B\x043A\x0443 \x0432 "
                                   L"\x0431\x0440\x0430\x0443\x0437\x0435\x0440\x0435:\n"
                                 : L"Telegram did not open. Open this link in your browser instead:\n";
        case OnlineSignInTextKey::NoBrowserLinkNote:
            return this->russian ? L"\x041E\x0442\x043A\x0440\x043E\x0439\x0442\x0435 "
                                   L"\x043F\x0440\x0438\x043B\x043E\x0436\x0435\x043D\x0438\x0435 Telegram \x0438 "
                                   L"\x043D\x0430\x0436\x043C\x0438\x0442\x0435 "
                                   L"\"\x0417\x0430\x043F\x0443\x0441\x0442\x0438\x0442\x044C\" \x0432 "
                                   L"\x0447\x0430\x0442\x0435 \x0441 \x0431\x043E\x0442\x043E\x043C END."
                                 : L"Open the Telegram app and press Start in the chat with the END bot.";
        case OnlineSignInTextKey::OpenTelegramButton:
            return this->russian ? L"\x041E\x0422\x041A\x0420\x042B\x0422\x042C TELEGRAM" : L"OPEN TELEGRAM";
        case OnlineSignInTextKey::CopyLinkButton:
            // "Copy", short enough for the button row; the link is right above it.
            return this->russian ? L"\x0421\x041A\x041E\x041F\x0418\x0420\x041E\x0412\x0410\x0422\x042C" : L"COPY LINK";
        case OnlineSignInTextKey::SignInWithAppleButton:
            return this->russian ? L"\x0412\x041E\x0419\x0422\x0418 \x0427\x0415\x0420\x0415\x0417 APPLE"
                                 : L"SIGN IN WITH APPLE";
        case OnlineSignInTextKey::SignInWithGoogleButton:
            return this->russian ? L"\x0412\x041E\x0419\x0422\x0418 \x0427\x0415\x0420\x0415\x0417 GOOGLE"
                                 : L"SIGN IN WITH GOOGLE";
        case OnlineSignInTextKey::AppleTitle:
            return this->russian ? L"\x0412\x0425\x041E\x0414 \x0427\x0415\x0420\x0415\x0417 APPLE"
                                 : L"SIGN IN WITH APPLE";
        case OnlineSignInTextKey::GoogleTitle:
            return this->russian ? L"\x0412\x0425\x041E\x0414 \x0427\x0415\x0420\x0415\x0417 GOOGLE"
                                 : L"SIGN IN WITH GOOGLE";
        case OnlineSignInTextKey::BrowserWaysBody:
            return this->russian
                       ? L"\x0412\x043E\x0439\x0434\x0438\x0442\x0435 \x0432 "
                         L"\x0431\x0440\x0430\x0443\x0437\x0435\x0440\x0435 \x0438 "
                         L"\x0432\x0435\x0440\x043D\x0438\x0442\x0435\x0441\x044C \x0432 "
                         L"\x0438\x0433\x0440\x0443.\n\n\"\x041E\x0442\x043A\x0440\x044B\x0442\x044C "
                         L"\x0431\x0440\x0430\x0443\x0437\x0435\x0440\" \x043E\x0442\x043A\x0440\x043E\x0435\x0442 "
                         L"\x044D\x0442\x0443 \x0441\x0441\x044B\x043B\x043A\x0443. \x0415\x0451 "
                         L"\x043C\x043E\x0436\x043D\x043E \x0438 "
                         L"\x0441\x043A\x043E\x043F\x0438\x0440\x043E\x0432\x0430\x0442\x044C \x0432 "
                         L"\x043B\x044E\x0431\x043E\x0439 \x0431\x0440\x0430\x0443\x0437\x0435\x0440, "
                         L"\x0434\x0430\x0436\x0435 \x043D\x0430 \x0442\x0435\x043B\x0435\x0444\x043E\x043D\x0435:\n"
                       : L"Sign in in your browser, then come back to the game.\n\nOPEN BROWSER opens this link. You "
                         L"can also copy it into any browser, even on your phone:\n";
        case OnlineSignInTextKey::BrowserNotOpenedNote:
            return this->russian
                       ? L"\x0411\x0440\x0430\x0443\x0437\x0435\x0440 \x043D\x0435 "
                         L"\x043E\x0442\x043A\x0440\x044B\x043B\x0441\x044F. "
                         L"\x0421\x043A\x043E\x043F\x0438\x0440\x0443\x0439\x0442\x0435 \x044D\x0442\x0443 "
                         L"\x0441\x0441\x044B\x043B\x043A\x0443 \x0432 \x0431\x0440\x0430\x0443\x0437\x0435\x0440:\n"
                       : L"The browser did not open. Copy this link into your browser instead:\n";
        case OnlineSignInTextKey::BrowserWaitingBody:
            return this->russian
                       ? L"\x0416\x0434\x0451\x043C \x0432\x0445\x043E\x0434\x0430 \x0432 "
                         L"\x0431\x0440\x0430\x0443\x0437\x0435\x0440\x0435...\n\n\x041A\x043E\x0433\x0434\x0430 "
                         L"\x0432\x044B \x0432\x043E\x0439\x0434\x0451\x0442\x0435, \x0438\x0433\x0440\x0430 "
                         L"\x043F\x0440\x043E\x0434\x043E\x043B\x0436\x0438\x0442 \x0441\x0430\x043C\x0430. "
                         L"\x0421\x0441\x044B\x043B\x043A\x0430 \x0435\x0449\x0451 \x0440\x0430\x0437:\n"
                       : L"Waiting for you to sign in in the browser...\n\nOnce you are signed in, the game goes on by "
                         L"itself. The link again:\n";
        case OnlineSignInTextKey::OpenBrowserButton:
            return this->russian
                       ? L"\x041E\x0422\x041A\x0420\x042B\x0422\x042C \x0411\x0420\x0410\x0423\x0417\x0415\x0420"
                       : L"OPEN BROWSER";
        case OnlineSignInTextKey::WaitingBody:
            return this->russian
                       ? L"\x0416\x0434\x0451\x043C "
                         L"\x043F\x043E\x0434\x0442\x0432\x0435\x0440\x0436\x0434\x0435\x043D\x0438\x044F \x0432 "
                         L"Telegram...\n\n\x041D\x0430\x0436\x043C\x0438\x0442\x0435 "
                         L"\"\x0417\x0430\x043F\x0443\x0441\x0442\x0438\x0442\x044C\" \x0432 \x0447\x0430\x0442\x0435 "
                         L"\x0441 \x0431\x043E\x0442\x043E\x043C END."
                       : L"Waiting for confirmation in Telegram...\n\nPress Start in the chat with the END bot.";
        case OnlineSignInTextKey::SigningInBody:
            return this->russian ? L"\x0412\x0445\x043E\x0434..." : L"Signing in...";
        case OnlineSignInTextKey::SignedInAs:
            return this->russian ? L"\x0412\x044B \x0432\x043E\x0448\x043B\x0438 \x043A\x0430\x043A "
                                 : L"Signed in as ";
        case OnlineSignInTextKey::ConnectingTo:
            return this->russian ? L"\x041F\x043E\x0434\x043A\x043B\x044E\x0447\x0435\x043D\x0438\x0435 \x043A "
                                 : L"Connecting to ";
        case OnlineSignInTextKey::CouldNotSignIn:
            return this->russian
                       ? L"\x041D\x0435 \x0443\x0434\x0430\x043B\x043E\x0441\x044C \x0432\x043E\x0439\x0442\x0438.\n\n"
                       : L"Could not sign in.\n\n";
        case OnlineSignInTextKey::CouldNotJoin:
            return this->russian
                       ? L"\x041D\x0435 \x0443\x0434\x0430\x043B\x043E\x0441\x044C \x0432\x043E\x0439\x0442\x0438 "
                         L"\x0432 \x043E\x043D\x043B\x0430\x0439\x043D \x043B\x043E\x0431\x0431\x0438.\n\n"
                       : L"Could not join the online lobby.\n\n";
        case OnlineSignInTextKey::NotAvailable:
            return this->russian ? L"\x042D\x0442\x0430 \x0441\x0431\x043E\x0440\x043A\x0430 \x0438\x0433\x0440\x044B "
                                   L"\x043D\x0435 \x043C\x043E\x0436\x0435\x0442 \x0438\x0433\x0440\x0430\x0442\x044C "
                                   L"\x043E\x043D\x043B\x0430\x0439\x043D."
                                 : L"This build of the game cannot play online.";
        case OnlineSignInTextKey::SignOutButton:
            return this->russian ? L"\x0412\x042B\x0419\x0422\x0418" : L"SIGN OUT";
        case OnlineSignInTextKey::SignOutTooltip:
            // In place of EA's tooltip of the Clear button the SIGN OUT button is ("Clear out the player name text box").
            return this->russian ? L"\x0412\x044B\x0439\x0442\x0438 \x0438\x0437 "
                                   L"\x0430\x043A\x043A\x0430\x0443\x043D\x0442\x0430 \x0438 "
                                   L"\x0432\x0435\x0440\x043D\x0443\x0442\x044C\x0441\x044F \x0432 "
                                   L"\x0433\x043B\x0430\x0432\x043D\x043E\x0435 \x043C\x0435\x043D\x044E."
                                 : L"Sign out and go back to the main menu.";
    }
    return L"";
}
