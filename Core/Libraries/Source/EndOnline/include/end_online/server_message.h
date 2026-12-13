#pragma once

#include "end_online/relay_datagram.h"
#include "end_online/relay_features.h"
#include "end_online/relay_pong.h"
#include "end_online/relay_refusal.h"
#include "end_online/relay_welcome.h"

#include <variant>

namespace end_online {

    using ServerMessage = std::variant<RelayWelcome, RelayRefusal, RelayDatagram, RelayPong, RelayFeatures>;

}
