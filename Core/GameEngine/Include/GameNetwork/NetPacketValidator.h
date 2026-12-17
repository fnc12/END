// GeneralsX @bugfix fnc12 07/12/2026 Game packets from the network are checked before NetPacket reads them: over
// the END relay (GameNetwork/OnlineRelay.h) anybody in the room can send them.

#pragma once

#include "Lib/BaseType.h"

// Walks a game packet (or a reassembled wrapped command) the way NetPacket::getCommandList reads it, with
// every read checked against the packet's length: EA's reader takes every length and index from the packet as
// it is (a wrapped chunk's length went straight into memcpy, a disconnect vote's slot into an array of 8, an
// argument count could walk the reader through all memory). isValid() is FALSE for anything the reader could
// not take safely, and then the packet is dropped whole, as a corrupted UDP packet would be:
// - a field marker or command type it does not know, a field or message body cut short, bytes left over;
// - a player, slot or player index outside the game's 8 slots (header, acks, leave, destroy, disconnect, vote);
// - a game command whose type is not a network message or whose arguments are of an unknown type;
// - a chat longer than its 255 characters, a file name without its end or longer than a path;
// - a wrapped chunk whose numbers do not add up (offset and length inside the total, the chunk inside the
//   count) or whose total is beyond what a map transfer needs (32 MB).
// A packet the game itself made is always valid, so valid games read exactly what they read before.
class NetPacketValidator {
  public:
    // `commandType` is the command type before the packet names one (NetPacket::getCommandList starts with 0,
    // ConstructNetCommandMsgFromRawData with NETCOMMANDTYPE_GAMECOMMAND).
    Bool isValid(const UnsignedByte* packet, Int length, UnsignedByte commandType) const;
};
