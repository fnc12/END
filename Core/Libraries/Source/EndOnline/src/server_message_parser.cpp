#include "end_online/server_message_parser.h"

#include "big_endian_reader.h"
#include "end_online/relay_protocol_version.h"

namespace end_online {

    namespace {

        constexpr std::uint8_t welcomeType = 0x81;
        constexpr std::uint8_t refusalType = 0x82;
        constexpr std::uint8_t datagramType = 0x84;
        constexpr std::uint8_t pongType = 0x85;

    }

    std::optional<ServerMessage> ServerMessageParser::parse(std::string_view frame) const {
        BigEndianReader reader(frame);
        const auto type = reader.readUint8();
        if (!type) {
            return std::nullopt;
        }
        switch (*type) {
            case welcomeType: {
                const auto virtualAddress = reader.readUint32();
                const auto netmask = reader.readUint32();
                const auto roomNumber = reader.readUint32();
                const auto messageOfTheDay = reader.readLongString();
                if (!messageOfTheDay || reader.remaining() != 0 || *virtualAddress == 0) {
                    return std::nullopt;
                }
                return RelayWelcome{*virtualAddress, *netmask, *roomNumber, std::string(*messageOfTheDay)};
            }
            case refusalType: {
                const auto reason = reader.readUint8();
                const auto text = reader.readLongString();
                if (!text || reader.remaining() != 0) {
                    return std::nullopt;
                }
                RelayRefusalReason relayRefusalReason = RelayRefusalReason::unknown;
                if (*reason >= 1 && *reason <= static_cast<std::uint8_t>(RelayRefusalReason::shuttingDown)) {
                    relayRefusalReason = static_cast<RelayRefusalReason>(*reason);
                }
                return RelayRefusal{relayRefusalReason, std::string(*text)};
            }
            case datagramType: {
                const auto sourceAddress = reader.readUint32();
                const auto sourcePort = reader.readUint16();
                const auto destinationPort = reader.readUint16();
                if (!destinationPort) {
                    return std::nullopt;
                }
                const std::string_view payload = reader.rest();
                if (payload.empty() || payload.size() > maximumRelayPayloadSize || *sourcePort == 0 ||
                    *destinationPort == 0) {
                    return std::nullopt;
                }
                return RelayDatagram{*sourceAddress, *sourcePort, *destinationPort, std::string(payload)};
            }
            case pongType:
                return RelayPong{std::string(reader.rest())};
            default:
                return std::nullopt;
        }
    }

}
