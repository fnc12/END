// GeneralsX @bugfix fnc12 07/12/2026 Checks LAN lobby messages from the network (GameNetwork/LANMessageSanitizer.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameNetwork/LANMessageSanitizer.h"

#include "GameNetwork/LANAPI.h"

#include <cstddef>
#include <cstring>

namespace {
    // Enums and booleans are read as raw bytes: a value outside an enum's or a bool's range must never be
    // loaded as that type.
    Int readInteger(const LANMessage& message, std::size_t offset) {
        Int value = 0;
        std::memcpy(&value, reinterpret_cast<const unsigned char*>(&message) + offset, sizeof(value));
        return value;
    }

    void writeInteger(LANMessage& message, std::size_t offset, Int value) {
        std::memcpy(reinterpret_cast<unsigned char*>(&message) + offset, &value, sizeof(value));
    }

    void normalizeBool(LANMessage& message, std::size_t offset) {
        unsigned char& byte = reinterpret_cast<unsigned char*>(&message)[offset];
        byte = byte != 0 ? 1 : 0;
    }

    template<class Character, std::size_t Size>
    void terminate(Character (&text)[Size]) {
        text[Size - 1] = 0;
    }
}

Bool LANMessageSanitizer::sanitize(LANMessage& message, Int length) const {
    static_assert(sizeof(Bool) == 1, "booleans are normalized as single bytes");
    static_assert(sizeof(LANMessage::Type) == sizeof(Int), "the message type is read as an Int");
    static_assert(sizeof(LANAPIInterface::ChatType) == sizeof(Int), "the chat type is read as an Int");
    static_assert(sizeof(LANAPIInterface::ReturnType) == sizeof(Int), "the refusal reason is read as an Int");

    if (length != static_cast<Int>(sizeof(LANMessage))) {
        return FALSE;
    }

    const Int messageType = readInteger(message, offsetof(LANMessage, messageType));
    if (messageType < LANMessage::MSG_REQUEST_LOCATIONS || messageType > LANMessage::MSG_REQUEST_GAME_INFO) {
        return FALSE;
    }

    terminate(message.name);
    terminate(message.userName);
    terminate(message.hostName);

    switch (static_cast<LANMessage::Type>(messageType)) {
        case LANMessage::MSG_REQUEST_LOCATIONS:
        case LANMessage::MSG_LOBBY_ANNOUNCE:
        case LANMessage::MSG_REQUEST_LOBBY_LEAVE:
        case LANMessage::MSG_GAME_START:
        case LANMessage::MSG_INACTIVE:
            return TRUE;
        case LANMessage::MSG_GAME_ANNOUNCE:
            terminate(message.GameInfo.gameName);
            terminate(message.GameInfo.options);
            normalizeBool(message, offsetof(LANMessage, GameInfo.inProgress));
            normalizeBool(message, offsetof(LANMessage, GameInfo.isDirectConnect));
            return TRUE;
        case LANMessage::MSG_REQUEST_GAME_INFO:
            terminate(message.PlayerInfo.playerName);
            return TRUE;
        case LANMessage::MSG_REQUEST_JOIN:
            terminate(message.GameToJoin.serial);
            return TRUE;
        case LANMessage::MSG_JOIN_ACCEPT: {
            terminate(message.GameJoined.gameName);
            const Int slotPosition = readInteger(message, offsetof(LANMessage, GameJoined.slotPosition));
            return slotPosition >= 0 && slotPosition < MAX_SLOTS;
        }
        case LANMessage::MSG_JOIN_DENY: {
            terminate(message.GameNotJoined.gameName);
            const Int reason = readInteger(message, offsetof(LANMessage, GameNotJoined.reason));
            if (reason < LANAPIInterface::RET_OK || reason > LANAPIInterface::RET_UNKNOWN) {
                writeInteger(message, offsetof(LANMessage, GameNotJoined.reason), LANAPIInterface::RET_UNKNOWN);
            }
            return TRUE;
        }
        case LANMessage::MSG_REQUEST_GAME_LEAVE:
            terminate(message.GameToLeave.gameName);
            return TRUE;
        case LANMessage::MSG_SET_ACCEPT:
            terminate(message.Accept.gameName);
            normalizeBool(message, offsetof(LANMessage, Accept.isAccepted));
            return TRUE;
        case LANMessage::MSG_MAP_AVAILABILITY:
            terminate(message.MapStatus.gameName);
            normalizeBool(message, offsetof(LANMessage, MapStatus.hasMap));
            return TRUE;
        case LANMessage::MSG_CHAT: {
            terminate(message.Chat.gameName);
            terminate(message.Chat.message);
            const Int chatType = readInteger(message, offsetof(LANMessage, Chat.chatType));
            return chatType >= LANAPIInterface::LANCHAT_NORMAL && chatType <= LANAPIInterface::LANCHAT_SYSTEM;
        }
        case LANMessage::MSG_GAME_START_TIMER: {
            const Int seconds = readInteger(message, offsetof(LANMessage, StartTimer.seconds));
            return seconds >= 0 && seconds <= 3600;
        }
        case LANMessage::MSG_GAME_OPTIONS:
            terminate(message.GameOptions.options);
            return TRUE;
    }
    return FALSE;
}
