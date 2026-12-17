// GeneralsX @bugfix fnc12 07/12/2026 Game packets are checked before NetPacket reads them
// (GameNetwork/NetPacketValidator.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameNetwork/NetPacketValidator.h"

#include "Common/MessageStream.h"
#include "GameNetwork/NetPacketStructs.h"
#include "GameNetwork/NetworkDefs.h"

#include <cstring>

namespace {
    // The largest wrapped command: an .endmap of up to 16 MB with its headers, with room to spare.
    constexpr UnsignedInt largestWrappedCommand = 32u * 1024u * 1024u;

    // A cursor over the packet that never reads past its end; once a read fails it stays failed.
    class PacketCursor {
      public:
        PacketCursor(const UnsignedByte* packet, Int length) : packet(packet), length(length) {}

        Bool skip(Int count) {
            if (count < 0 || count > remaining()) {
                failed = TRUE;
                return FALSE;
            }
            position += count;
            return TRUE;
        }

        template<class Value>
        Bool read(Value& value) {
            if (static_cast<Int>(sizeof(Value)) > remaining()) {
                failed = TRUE;
                return FALSE;
            }
            std::memcpy(&value, packet + position, sizeof(Value));
            position += static_cast<Int>(sizeof(Value));
            return TRUE;
        }

        // A string that ends with a zero byte within the packet; FALSE when it has none or is too long.
        Bool skipTerminatedString(Int capacity) {
            for (Int index = 0; index < remaining() && index < capacity; ++index) {
                if (packet[position + index] == 0) {
                    position += index + 1;
                    return TRUE;
                }
            }
            failed = TRUE;
            return FALSE;
        }

        Int remaining() const {
            return failed ? 0 : length - position;
        }

        Bool atEnd() const {
            return !failed && position >= length;
        }

        Bool hasFailed() const {
            return failed;
        }

      private:
        const UnsignedByte* packet;
        Int length;
        Int position = 0;
        Bool failed = FALSE;
    };

    Bool isSlot(UnsignedInt slot) {
        return slot < static_cast<UnsignedInt>(MAX_SLOTS);
    }

    Int argumentSize(UnsignedByte argumentType) {
        switch (static_cast<GameMessageArgumentDataType>(argumentType)) {
            case ARGUMENTDATATYPE_INTEGER:
                return sizeof(Int);
            case ARGUMENTDATATYPE_REAL:
                return sizeof(Real);
            case ARGUMENTDATATYPE_BOOLEAN:
                return sizeof(Bool);
            case ARGUMENTDATATYPE_OBJECTID:
                return sizeof(ObjectID);
            case ARGUMENTDATATYPE_DRAWABLEID:
                return sizeof(DrawableID);
            case ARGUMENTDATATYPE_TEAMID:
                return sizeof(UnsignedInt);
            case ARGUMENTDATATYPE_LOCATION:
                return sizeof(Coord3D);
            case ARGUMENTDATATYPE_PIXEL:
                return sizeof(ICoord2D);
            case ARGUMENTDATATYPE_PIXELREGION:
                return sizeof(IRegion2D);
            case ARGUMENTDATATYPE_TIMESTAMP:
                return sizeof(UnsignedInt);
            case ARGUMENTDATATYPE_WIDECHAR:
                return sizeof(network::NetworkWideChar);
            default:
                return -1;
        }
    }

    Bool readGameCommand(PacketCursor& cursor) {
        Int gameMessageType = 0;
        UnsignedByte argumentTypeCount = 0;
        if (!cursor.read(gameMessageType) || !cursor.read(argumentTypeCount)) {
            return FALSE;
        }
        if (gameMessageType <= GameMessage::MSG_BEGIN_NETWORK_MESSAGES ||
            gameMessageType >= GameMessage::MSG_END_NETWORK_MESSAGES) {
            return FALSE;
        }
        Int argumentBytes = 0;
        for (Int index = 0; index < argumentTypeCount; ++index) {
            UnsignedByte argumentType = 0;
            UnsignedByte argumentCount = 0;
            if (!cursor.read(argumentType) || !cursor.read(argumentCount)) {
                return FALSE;
            }
            const Int size = argumentSize(argumentType);
            if (size < 0) {
                return FALSE;
            }
            argumentBytes += size * argumentCount;
            if (argumentBytes > cursor.remaining()) {
                return FALSE;
            }
        }
        return cursor.skip(argumentBytes);
    }

    Bool readChat(PacketCursor& cursor) {
        UnsignedByte characterCount = 0;
        return cursor.read(characterCount) &&
               cursor.skip(characterCount * static_cast<Int>(sizeof(network::NetworkWideChar)));
    }

    Bool readWrapper(PacketCursor& cursor) {
        UnsignedShort wrappedCommandID = 0;
        UnsignedInt chunkNumber = 0;
        UnsignedInt chunkCount = 0;
        UnsignedInt totalDataLength = 0;
        UnsignedInt dataLength = 0;
        UnsignedInt dataOffset = 0;
        if (!cursor.read(wrappedCommandID) || !cursor.read(chunkNumber) || !cursor.read(chunkCount) ||
            !cursor.read(totalDataLength) || !cursor.read(dataLength) || !cursor.read(dataOffset)) {
            return FALSE;
        }
        if (totalDataLength == 0 || totalDataLength > largestWrappedCommand) {
            return FALSE;
        }
        if (chunkCount == 0 || chunkCount > totalDataLength || chunkNumber >= chunkCount) {
            return FALSE;
        }
        if (dataLength > static_cast<UnsignedInt>(cursor.remaining()) || dataOffset > totalDataLength ||
            dataLength > totalDataLength - dataOffset) {
            return FALSE;
        }
        return cursor.skip(static_cast<Int>(dataLength));
    }

    Bool readCommandBody(PacketCursor& cursor, UnsignedByte commandType) {
        UnsignedByte byte = 0;
        UnsignedShort shortValue = 0;
        UnsignedInt intValue = 0;
        switch (static_cast<NetCommandType>(commandType)) {
            case NETCOMMANDTYPE_GAMECOMMAND:
                return readGameCommand(cursor);
            case NETCOMMANDTYPE_ACKBOTH:
            case NETCOMMANDTYPE_ACKSTAGE1:
            case NETCOMMANDTYPE_ACKSTAGE2:
                return cursor.read(shortValue) && cursor.read(byte) && isSlot(byte);
            case NETCOMMANDTYPE_FRAMEINFO:
                return cursor.read(shortValue);
            case NETCOMMANDTYPE_PLAYERLEAVE:
                return cursor.read(byte) && isSlot(byte);
            case NETCOMMANDTYPE_RUNAHEADMETRICS:
                return cursor.skip(sizeof(Real)) && cursor.read(shortValue);
            case NETCOMMANDTYPE_RUNAHEAD:
                return cursor.read(shortValue) && cursor.read(byte);
            case NETCOMMANDTYPE_DESTROYPLAYER:
                return cursor.read(intValue) && isSlot(intValue);
            case NETCOMMANDTYPE_KEEPALIVE:
            case NETCOMMANDTYPE_DISCONNECTKEEPALIVE:
            case NETCOMMANDTYPE_PACKETROUTERQUERY:
            case NETCOMMANDTYPE_PACKETROUTERACK:
            case NETCOMMANDTYPE_LOADCOMPLETE:
            case NETCOMMANDTYPE_TIMEOUTSTART:
                return TRUE;
            case NETCOMMANDTYPE_DISCONNECTPLAYER:
            case NETCOMMANDTYPE_DISCONNECTVOTE:
                return cursor.read(byte) && isSlot(byte) && cursor.read(intValue);
            case NETCOMMANDTYPE_DISCONNECTCHAT:
                return readChat(cursor);
            case NETCOMMANDTYPE_CHAT:
                return readChat(cursor) && cursor.read(intValue);
            case NETCOMMANDTYPE_PROGRESS:
                return cursor.read(byte);
            case NETCOMMANDTYPE_WRAPPER:
                return readWrapper(cursor);
            case NETCOMMANDTYPE_FILE:
                return cursor.skipTerminatedString(_MAX_PATH) && cursor.read(intValue) &&
                       intValue <= static_cast<UnsignedInt>(cursor.remaining()) &&
                       cursor.skip(static_cast<Int>(intValue));
            case NETCOMMANDTYPE_FILEANNOUNCE:
                return cursor.skipTerminatedString(_MAX_PATH) && cursor.read(shortValue) && cursor.read(byte);
            case NETCOMMANDTYPE_FILEPROGRESS:
                return cursor.read(shortValue) && cursor.read(intValue);
            case NETCOMMANDTYPE_DISCONNECTFRAME:
            case NETCOMMANDTYPE_DISCONNECTSCREENOFF:
            case NETCOMMANDTYPE_FRAMERESENDREQUEST:
                return cursor.read(intValue);
            default:
                return FALSE;
        }
    }

    Bool isRepeatable(UnsignedByte commandType) {
        return commandType == NETCOMMANDTYPE_ACKSTAGE1 || commandType == NETCOMMANDTYPE_ACKSTAGE2 ||
               commandType == NETCOMMANDTYPE_ACKBOTH || commandType == NETCOMMANDTYPE_FRAMEINFO;
    }
}

Bool NetPacketValidator::isValid(const UnsignedByte* packet, Int length, UnsignedByte commandType) const {
    static_assert(sizeof(GameMessage::Type) == sizeof(Int), "the game message type is read as an Int");
    if (packet == nullptr || length < 0) {
        return FALSE;
    }
    PacketCursor cursor(packet, length);
    Bool hasCommand = FALSE;
    while (!cursor.atEnd()) {
        UnsignedByte field = 0;
        UnsignedByte byte = 0;
        UnsignedShort shortValue = 0;
        UnsignedInt intValue = 0;
        if (!cursor.read(field)) {
            return FALSE;
        }
        switch (field) {
            case NetPacketFieldTypes::CommandType:
                if (!cursor.read(commandType)) {
                    return FALSE;
                }
                break;
            case NetPacketFieldTypes::Frame:
                if (!cursor.read(intValue)) {
                    return FALSE;
                }
                break;
            case NetPacketFieldTypes::PlayerId:
                if (!cursor.read(byte) || !isSlot(byte)) {
                    return FALSE;
                }
                break;
            case NetPacketFieldTypes::Relay:
                if (!cursor.read(byte)) {
                    return FALSE;
                }
                break;
            case NetPacketFieldTypes::CommandId:
                if (!cursor.read(shortValue)) {
                    return FALSE;
                }
                break;
            case NetPacketFieldTypes::Data:
                if (!readCommandBody(cursor, commandType)) {
                    return FALSE;
                }
                hasCommand = TRUE;
                break;
            case NetPacketFieldTypes::Repeat:
                if (!hasCommand || !isRepeatable(commandType)) {
                    return FALSE;
                }
                break;
            default:
                return FALSE;
        }
    }
    return !cursor.hasFailed();
}
