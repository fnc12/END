#include "end_online/client_frame_writer.h"

#include "big_endian_writer.h"
#include "end_online/relay_protocol_version.h"

namespace end_online {

    namespace {

        constexpr std::uint8_t helloType = 0x01;
        constexpr std::uint8_t portBindingType = 0x02;
        constexpr std::uint8_t portUnbindingType = 0x03;
        constexpr std::uint8_t datagramType = 0x04;
        constexpr std::uint8_t pingType = 0x05;
        constexpr std::uint8_t gameReportType = 0x06;

    }

    std::string ClientFrameWriter::hello(const ClientHello& clientHello) const {
        return BigEndianWriter(8 + clientHello.gameVersion.size() + clientHello.authenticationMethod.size() +
                               clientHello.credential.size() + clientHello.nickname.size())
            .writeUint8(helloType)
            .writeUint16(relayProtocolVersion)
            .writeShortString(clientHello.gameVersion)
            .writeShortString(clientHello.authenticationMethod)
            .writeLongString(clientHello.credential)
            .writeShortString(clientHello.nickname)
            .take();
    }

    std::string ClientFrameWriter::portBinding(std::uint16_t port) const {
        return BigEndianWriter(3).writeUint8(portBindingType).writeUint16(port).take();
    }

    std::string ClientFrameWriter::portUnbinding(std::uint16_t port) const {
        return BigEndianWriter(3).writeUint8(portUnbindingType).writeUint16(port).take();
    }

    std::string ClientFrameWriter::datagram(std::uint16_t sourcePort, std::uint32_t destinationAddress,
                                            std::uint16_t destinationPort, std::string_view payload) const {
        return BigEndianWriter(9 + payload.size())
            .writeUint8(datagramType)
            .writeUint16(sourcePort)
            .writeUint32(destinationAddress)
            .writeUint16(destinationPort)
            .writeBytes(payload)
            .take();
    }

    std::string ClientFrameWriter::ping(std::string_view token) const {
        return BigEndianWriter(1 + token.size()).writeUint8(pingType).writeBytes(token).take();
    }

    std::string ClientFrameWriter::gameReport(const GameReport& gameReport) const {
        return BigEndianWriter(7 + gameReport.mapName.size())
            .writeUint8(gameReportType)
            .writeShortString(gameReport.mapName)
            .writeUint32(gameReport.mapCrc)
            .writeUint8(gameReport.computerPlayers)
            .take();
    }

}
