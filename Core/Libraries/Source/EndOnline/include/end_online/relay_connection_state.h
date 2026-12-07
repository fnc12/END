#pragma once

namespace end_online {

    enum class RelayConnectionState {
        idle,
        // Opening the WebSocket (and TLS) to the relay.
        connecting,
        // Connected; the hello is sent, the welcome not yet here.
        waitingForWelcome,
        // In a room with a virtual address: datagrams flow.
        ready,
        // Could not connect, was refused, or lost the connection (failureText() says which).
        failed,
    };

}
