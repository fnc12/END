// GeneralsX @feature fnc12 07/12/2026 END online: the LAN lobby and game through the END relay server
// (GameNetwork/OnlineRelay.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameNetwork/OnlineRelay.h"

#include "Common/GlobalData.h"
#include "Common/OptionPreferences.h"
#include "Common/version.h"
#include "gitinfo.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>

OnlineRelay TheOnlineRelay;

namespace {
    constexpr std::string_view defaultServerUrl = "wss://lobby.endrts.com/relay";
    constexpr Int datagramsPerRead = 128;
    // The server's limit of a game version (its docs/protocol.md).
    constexpr std::size_t maximumGameVersionLength = 64;
}

std::string OnlineRelay::serverUrl() const {
    if (!serverOverride.empty()) {
        return serverOverride;
    }
    OptionPreferences optionPreferences;
    const AsciiString configured = optionPreferences.getAsciiString("EndOnlineServer", AsciiString::TheEmptyString);
    if (configured.isNotEmpty()) {
        return std::string(configured.str());
    }
    return std::string(defaultServerUrl);
}

void OnlineRelay::setServerOverride(std::string_view url) {
    serverOverride = std::string(url);
}

Bool OnlineRelay::hasServerOverride() const {
    return !serverOverride.empty();
}

std::string OnlineRelay::gameVersion() const {
    // The commit as the first 12 digits of its full hash: git's short hash has a length that depends on the
    // clone (9 digits on one machine, 10 on another), which put the same build of two platforms in different rooms.
    // No mark for uncommitted changes: the CI's own Windows build counts as modified (its checkout holds generated
    // files), which put it in a room of its own. The players' CRC check still catches a build that differs.
    std::string version = "END-";
    version += std::string_view(GitSHA1).substr(0, 12);
    if (TheGlobalData != nullptr) {
        std::array<char, 16> iniChecksum{};
        std::snprintf(iniChecksum.data(), iniChecksum.size(), "-%08X", TheGlobalData->m_iniCRC);
        version += iniChecksum.data();
    }
    // The server takes printable ASCII without spaces only.
    std::replace_if(
        version.begin(),
        version.end(),
        [](char character) {
            return character < 0x21 || character > 0x7E;
        },
        '_');
    return version.substr(0, maximumGameVersionLength);
}

Bool OnlineRelay::available() const {
#if END_ONLINE_RELAY
    return TRUE;
#else
    return FALSE;
#endif
}

void OnlineRelay::connect(std::string_view url, const UnicodeString& nickname) {
    signedInName.clear();
    connectAs(url, "development", std::string_view(), utf8Nickname(nickname));
}

void OnlineRelay::connectSignedIn(std::string_view url, std::string_view accessToken, std::string_view displayName) {
    signedInName = std::string(displayName);
    // The server names the player after the account; the hello's nickname is only a fallback for its log.
    connectAs(url, "session", accessToken, signedInName.empty() ? std::string("Player") : signedInName);
}

UnicodeString OnlineRelay::accountName() const {
    return active ? toUnicode(signedInName) : UnicodeString::TheEmptyString;
}

void OnlineRelay::connectAs(std::string_view url,
                            std::string_view authenticationMethod,
                            std::string_view credential,
                            std::string nickname) {
    readsInRow.clear();
#if END_ONLINE_RELAY
    end_online::ClientHello clientHello;
    clientHello.gameVersion = gameVersion();
    clientHello.authenticationMethod = std::string(authenticationMethod);
    clientHello.credential = std::string(credential);
    clientHello.nickname = std::move(nickname);
    relayConnection.connect(url, std::move(clientHello));
    active = TRUE;
#else
    (void)url;
    (void)authenticationMethod;
    (void)credential;
    (void)nickname;
#endif
}

void OnlineRelay::update() {
#if END_ONLINE_RELAY
    if (active) {
        relayConnection.update();
    }
#endif
}

void OnlineRelay::disconnect() {
#if END_ONLINE_RELAY
    relayConnection.close();
#endif
    active = FALSE;
    signedInName.clear();
    readsInRow.clear();
}

Bool OnlineRelay::isActive() const {
    return active;
}

Bool OnlineRelay::isConnecting() const {
#if END_ONLINE_RELAY
    const end_online::RelayConnectionState state = relayConnection.state();
    return active && (state == end_online::RelayConnectionState::connecting ||
                      state == end_online::RelayConnectionState::waitingForWelcome);
#else
    return FALSE;
#endif
}

Bool OnlineRelay::isReady() const {
#if END_ONLINE_RELAY
    return active && relayConnection.state() == end_online::RelayConnectionState::ready;
#else
    return FALSE;
#endif
}

Bool OnlineRelay::hasFailed() const {
#if END_ONLINE_RELAY
    return active && relayConnection.state() == end_online::RelayConnectionState::failed;
#else
    return FALSE;
#endif
}

std::string OnlineRelay::failureText() const {
#if END_ONLINE_RELAY
    return relayConnection.failureText();
#else
    return "This build of the game cannot play online.";
#endif
}

UnicodeString OnlineRelay::failureMessage() const {
    return toUnicode(failureText());
}

UnicodeString OnlineRelay::toUnicode(std::string_view utf8) const {
    UnicodeString text;
    std::size_t index = 0;
    while (index < utf8.size()) {
        const UnsignedByte lead = static_cast<UnsignedByte>(utf8.at(index));
        std::size_t continuationCount = 0;
        UnsignedInt codePoint = lead;
        if (lead >= 0xF0 && lead < 0xF8) {
            continuationCount = 3;
            codePoint = lead & 0x07;
        } else if (lead >= 0xE0) {
            continuationCount = 2;
            codePoint = lead & 0x0F;
        } else if (lead >= 0xC0) {
            continuationCount = 1;
            codePoint = lead & 0x1F;
        } else if (lead >= 0x80) {
            ++index;
            continue;
        }
        if (continuationCount > 0 && index + continuationCount >= utf8.size()) {
            break;
        }
        Bool valid = TRUE;
        for (std::size_t offset = 1; offset <= continuationCount; ++offset) {
            const UnsignedByte continuation = static_cast<UnsignedByte>(utf8.at(index + offset));
            if ((continuation & 0xC0) != 0x80) {
                valid = FALSE;
                break;
            }
            codePoint = (codePoint << 6) | (continuation & 0x3F);
        }
        index += valid ? continuationCount + 1 : 1;
        if (!valid) {
            continue;
        }
        if (codePoint >= 0x10000) {
            codePoint -= 0x10000;
            text.concat(static_cast<WideChar>(0xD800 + (codePoint >> 10)));
            text.concat(static_cast<WideChar>(0xDC00 + (codePoint & 0x3FF)));
        } else {
            text.concat(static_cast<WideChar>(codePoint));
        }
    }
    return text;
}

UnsignedInt OnlineRelay::virtualAddress() const {
#if END_ONLINE_RELAY
    return relayConnection.welcome().virtualAddress;
#else
    return 0;
#endif
}

UnsignedInt OnlineRelay::broadcastAddress() const {
#if END_ONLINE_RELAY
    const end_online::RelayWelcome& welcome = relayConnection.welcome();
    return welcome.virtualAddress | ~welcome.netmask;
#else
    return 0;
#endif
}

Bool OnlineRelay::reportGame(std::string_view mapName, UnsignedInt mapCrc, Int computerPlayers) {
#if END_ONLINE_RELAY
    const end_online::GameReport gameReport = end_online::GameReportBuilder().make(mapName, mapCrc, computerPlayers);
    const Bool sent = active && relayConnection.sendGameReport(gameReport);
    std::array<char, 64> numbers{};
    std::snprintf(numbers.data(),
                  numbers.size(),
                  "' crc=%08X computers=%u sent=",
                  gameReport.mapCrc,
                  unsigned(gameReport.computerPlayers));
    gameReportText = "map='" + gameReport.mapName + numbers.data() + (sent ? "yes" : "no");
    return sent;
#else
    (void)mapName;
    (void)mapCrc;
    (void)computerPlayers;
    return FALSE;
#endif
}

const std::string& OnlineRelay::lastGameReport() const {
    return gameReportText;
}

std::optional<std::chrono::milliseconds> OnlineRelay::roundTrip() const {
#if END_ONLINE_RELAY
    return relayConnection.roundTrip();
#else
    return std::nullopt;
#endif
}

void OnlineRelay::openPort(UnsignedShort port) {
#if END_ONLINE_RELAY
    relayConnection.bindPort(port);
#else
    (void)port;
#endif
}

void OnlineRelay::closePort(UnsignedShort port) {
#if END_ONLINE_RELAY
    relayConnection.unbindPort(port);
#else
    (void)port;
#endif
    readsInRow.erase(port);
}

Int OnlineRelay::send(UnsignedShort sourcePort,
                      const unsigned char* message,
                      UnsignedInt length,
                      UnsignedInt destinationIP,
                      UnsignedShort destinationPort) {
#if END_ONLINE_RELAY
    relayConnection.update();
    const std::string_view payload(reinterpret_cast<const char*>(message), length);
    if (!relayConnection.sendDatagram(sourcePort, destinationIP, destinationPort, payload)) {
        return -1;
    }
    return static_cast<Int>(length);
#else
    (void)sourcePort;
    (void)message;
    (void)length;
    (void)destinationIP;
    (void)destinationPort;
    return -1;
#endif
}

Int OnlineRelay::receive(UnsignedShort port,
                         unsigned char* buffer,
                         UnsignedInt capacity,
                         UnsignedInt& sourceIP,
                         UnsignedShort& sourcePort) {
#if END_ONLINE_RELAY
    Int& inRow = readsInRow[port];
    if (inRow == 0) {
        relayConnection.update();
    }
    if (inRow >= datagramsPerRead) {
        inRow = 0;
        return 0;
    }
    std::optional<end_online::RelayDatagram> relayDatagram = relayConnection.receive(port);
    if (!relayDatagram) {
        inRow = 0;
        return 0;
    }
    ++inRow;
    const UnsignedInt length = std::min<UnsignedInt>(capacity, static_cast<UnsignedInt>(relayDatagram->payload.size()));
    std::memcpy(buffer, relayDatagram->payload.data(), length);
    sourceIP = relayDatagram->sourceAddress;
    sourcePort = relayDatagram->sourcePort;
    return static_cast<Int>(length);
#else
    (void)port;
    (void)buffer;
    (void)capacity;
    (void)sourceIP;
    (void)sourcePort;
    return 0;
#endif
}

Int OnlineRelay::localHostAddresses(UnsignedInt* addresses, Int maximum) const {
    const UnsignedInt address = virtualAddress();
    if (addresses == nullptr || maximum <= 0 || address == 0) {
        return 0;
    }
    addresses[0] = address;
    return 1;
}

std::string OnlineRelay::utf8Nickname(const UnicodeString& nickname) const {
    std::string text;
    const Int length = nickname.getLength();
    for (Int index = 0; index < length; ++index) {
        UnsignedInt codePoint = static_cast<UnsignedShort>(nickname.getCharAt(index));
        if (codePoint >= 0xD800 && codePoint <= 0xDBFF && index + 1 < length) {
            const UnsignedInt low = static_cast<UnsignedShort>(nickname.getCharAt(index + 1));
            if (low >= 0xDC00 && low <= 0xDFFF) {
                codePoint = 0x10000 + ((codePoint - 0xD800) << 10) + (low - 0xDC00);
                ++index;
            }
        }
        if (codePoint < 0x20 || (codePoint >= 0x7F && codePoint < 0xA0) ||
            (codePoint >= 0xD800 && codePoint <= 0xDFFF)) {
            continue;
        }
        if (codePoint < 0x80) {
            text.push_back(static_cast<char>(codePoint));
        } else if (codePoint < 0x800) {
            text.push_back(static_cast<char>(0xC0 | (codePoint >> 6)));
            text.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
        } else if (codePoint < 0x10000) {
            text.push_back(static_cast<char>(0xE0 | (codePoint >> 12)));
            text.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
            text.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
        } else {
            text.push_back(static_cast<char>(0xF0 | (codePoint >> 18)));
            text.push_back(static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F)));
            text.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
            text.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
        }
    }
    if (text.empty()) {
        text = "Player";
    }
    // The server's limit is 48 bytes; cut at a character boundary.
    if (text.size() > 48) {
        std::size_t cut = 48;
        while (cut > 0 && (static_cast<unsigned char>(text.at(cut)) & 0xC0) == 0x80) {
            --cut;
        }
        text.resize(cut);
    }
    return text;
}
