// GeneralsX @bugfix fnc12 07/12/2026 The LAN lobby's messages come from strangers once the lobby runs over the
// END relay (GameNetwork/OnlineRelay.h); they are checked before anything reads them.

#pragma once

#include "Lib/BaseType.h"

struct LANMessage;

// Checks one LAN lobby message as it came off the network, before LANAPI reads it. EA wrote the lobby for a
// trusted local network: it casts the bytes to LANMessage and reads its strings as C strings, its enums and
// booleans as they are, and an index from it as a slot number. A message from another player may be
// anything, so sanitize():
// - refuses a message that is not exactly sizeof(LANMessage) bytes (every build sends exactly that);
// - refuses an unknown message type, chat type, a slot position outside the game, a start timer outside
//   0..3600 seconds;
// - cuts every string the message type uses at its last character (a string without a terminator would
//   be read past its field, even past the message);
// - turns every boolean the type uses into 0 or 1 and an unknown join refusal reason into RET_UNKNOWN.
// What it passes is safe to read with the lobby's own code. The messages' own sense (who may say what)
// is LANAPI's business, as before.
class LANMessageSanitizer {
  public:
    Bool sanitize(LANMessage& message, Int length) const;
};
