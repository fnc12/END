// GeneralsX @feature fnc12 07/12/2026 END online: the LAN lobby and game through the END relay server.

#pragma once

#include "Lib/BaseType.h"

class UnicodeString;

// The engine defines min and max as macros (BaseType.h), which break <chrono> when it comes after them
// (libstdc++ uses std::numeric_limits<...>::min() there): set them aside for these headers.
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#include <chrono>
#include <map>
#include <optional>
#include <string>
#include <string_view>

#if END_ONLINE_RELAY
#include "end_online/game_report_builder.h"
#include "end_online/relay_connection.h"
#endif
#pragma pop_macro("max")
#pragma pop_macro("min")

// END's online play (phase 1): the stock LAN lobby and LAN game, with their UDP carried over one
// WebSocket to the END relay server instead of the local network. The server puts the game in a
// room of players with the same build and gives it a virtual address there (10.R.R.x); the game
// sees a LAN in which it has that one address. While the relay is active, the UDP class
// (GameNetwork/udp.cpp) sends and receives through it, the LAN interface functions
// (LANInterfaceDevice) and IPEnumeration report the virtual address, and nothing touches the real
// network. Everything above UDP (LANAPI, Transport, ConnectionManager, the file transfer of maps)
// is unchanged.
//
// Active from connect() until disconnect(): the main menu's Online button connects, returning to
// the main menu disconnects. A connection lost on the way does not fall back to the real network;
// the game sees silent players (the lobby times them out, a game shows its disconnect screen).
//
// Server address: -onlineServer <url> on the command line, else EndOnlineServer in Options.ini,
// else wss://lobby.endrts.com/relay. Sign-in: the menu signs the player in first (Telegram in the
// browser, end_online::SignInFlow, OnlineConnectDialog) and connects with the server's access token;
// the player's name is then the account's (accountName()). The headless LAN test (-lanTest with
// -onlineServer) uses the development login with its LAN name, which only a test server accepts. The
// protocol is the END server's docs/protocol.md.
//
// Builds without libcurl's WebSocket support (iOS, the browser build) have no relay: available()
// is FALSE there and the rest does nothing.
class OnlineRelay {
  public:
    // The server this game uses (see above).
    std::string serverUrl() const;

    void setServerOverride(std::string_view url);

    // -onlineServer was given (the headless LAN test then plays online).
    Bool hasServerOverride() const;

    // The build's key for the server's rooms: "END-<12 digits of the commit>-<INI checksum>", the
    // same on every platform, so games that would not stay in sync never meet.
    std::string gameVersion() const;

    Bool available() const;

    // Starts connecting with the development login (a test server only); `nickname` is the player's LAN
    // name (UTF-16 as the game keeps it).
    void connect(std::string_view url, const UnicodeString& nickname);

    // Starts connecting as a signed-in account: `accessToken` from the sign-in, `displayName` (UTF-8) the
    // account's name, which the server uses for the player and the lobby shows.
    void connectSignedIn(std::string_view url, std::string_view accessToken, std::string_view displayName);

    // The signed-in account's name while connected that way; empty for the development login.
    UnicodeString accountName() const;

    // Advances the connection without waiting (UDP reads and writes call it too).
    void update();

    void disconnect();

    // The relay carries the game's UDP (from connect() until disconnect()).
    Bool isActive() const;

    Bool isConnecting() const;

    Bool isReady() const;

    Bool hasFailed() const;

    // Why it failed, for the player (UTF-8).
    std::string failureText() const;

    // The same text for the screen.
    UnicodeString failureMessage() const;

    // `utf8` as the game's UTF-16 text (invalid sequences are skipped).
    UnicodeString toUnicode(std::string_view utf8) const;

    UnsignedInt virtualAddress() const;

    UnsignedInt broadcastAddress() const;

    // The last round trip to the relay server (nothing before the first one is measured).
    std::optional<std::chrono::milliseconds> roundTrip() const;

    // GeneralsX @feature fnc12 13/12/2026 The match's game report for the server's anonymous statistics (client message
    // 0x06: the map's name and CRC, the computer players; end_online::GameReportBuilder keeps it within the server's
    // limits). Sent only to a server that announced it takes reports; TRUE when sent. LANAPI::OnGameStart calls it
    // once the game port is open.
    Bool reportGame(std::string_view mapName, UnsignedInt mapCrc, Int computerPlayers);

    // The last report as the LAN test prints it ("map='...' crc=... computers=... sent=yes|no"); empty before one.
    const std::string& lastGameReport() const;

    // The UDP class's side (all addresses and ports in host byte order).
    void openPort(UnsignedShort port);

    void closePort(UnsignedShort port);

    // The datagram's length, or -1 when it cannot be sent now (as a full socket buffer).
    Int send(UnsignedShort sourcePort,
             const unsigned char* message,
             UnsignedInt length,
             UnsignedInt destinationIP,
             UnsignedShort destinationPort);

    // One datagram for `port` into `buffer`: its length, 0 when none is waiting. After 128 datagrams in a
    // row it reports 0 once, so a caller that reads until 0 (Transport::doRecv, 256 slots) stops before
    // its buffer is full; the rest waits for its next read instead of being lost.
    Int receive(UnsignedShort port,
                unsigned char* buffer,
                UnsignedInt capacity,
                UnsignedInt& sourceIP,
                UnsignedShort& sourcePort);

    // The virtual address as LANInterfaceDevice::getLocalHostAddresses reports it.
    Int localHostAddresses(UnsignedInt* addresses, Int maximum) const;

  private:
    std::string utf8Nickname(const UnicodeString& nickname) const;

    void connectAs(std::string_view url,
                   std::string_view authenticationMethod,
                   std::string_view credential,
                   std::string nickname);

    std::string serverOverride;
    std::string signedInName;
    std::string gameReportText;
    Bool active = FALSE;
    std::map<UnsignedShort, Int> readsInRow;
#if END_ONLINE_RELAY
    end_online::RelayConnection relayConnection;
#endif
};

extern OnlineRelay TheOnlineRelay;
