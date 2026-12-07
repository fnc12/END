#!/usr/bin/env python3
"""Sprays malformed LAN lobby and game packets at every player of a relay room, as a stranger could.

  online_garbage.py <ws://host:port/relay> <game version> [seconds] [seed]

The packets are valid for the game's Transport (game_packet.py) so they reach the lobby's message
handling (port 8086) and the game's packet parsing (port 8088): random bytes, real LAN messages
with random fields, every message type with strings missing their terminators, oversized and
truncated messages. The games must keep running (the end-to-end test checks they finish with equal
CRCs). Prints how many packets it sent.
"""
import random
import struct
import sys
import time

from game_packet import transport_packet
from relay_client import RelayClient

# sizeof(LANMessage) (Core/GameEngine/Include/GameNetwork/LANAPI.h); the sanitizer accepts only this size.
LAN_MESSAGE_SIZE = 471
LAN_MESSAGE_TYPES = 16


def random_lan_message(generator):
    kind = generator.randrange(6)
    if kind == 0:
        return bytes(generator.randrange(256) for _ in range(generator.randrange(1, 480)))
    message = bytearray(generator.randrange(256) for _ in range(LAN_MESSAGE_SIZE))
    struct.pack_into("<i", message, 0, generator.randrange(-2, LAN_MESSAGE_TYPES + 3))
    if kind == 1:
        # Nothing terminated: every string field runs into the next.
        for index in range(4, LAN_MESSAGE_SIZE):
            if message[index] == 0:
                message[index] = 0x41
    elif kind == 2:
        return bytes(message[:generator.randrange(4, LAN_MESSAGE_SIZE)])
    elif kind == 3:
        # Plausible enums and indexes out of range in the union.
        for offset in range(30, 120, 4):
            struct.pack_into("<i", message, offset, generator.choice([-1, 8, 9, 255, 0x7FFFFFFF, -0x80000000]))
    return bytes(message)


def main():
    url = sys.argv[1]
    game_version = sys.argv[2]
    seconds = float(sys.argv[3]) if len(sys.argv) > 3 else 20
    generator = random.Random(int(sys.argv[4]) if len(sys.argv) > 4 else 1)
    client = RelayClient(url, "Garbage%04d" % generator.randrange(10000), game_version)
    client.bind(8086)
    client.bind(8088)
    room_base = client.address & client.netmask
    sent = 0
    end = time.time() + seconds
    while time.time() < end:
        for host in range(1, 9):
            destination = room_base | host
            if destination == client.address:
                continue
            client.datagram(8086, destination, 8086, transport_packet(random_lan_message(generator))[:1100])
            payload = bytes(generator.randrange(256) for _ in range(generator.randrange(1, 470)))
            client.datagram(8088, destination, 8088, transport_packet(payload)[:1100])
            sent += 2
        client.datagram(8086, client.broadcast_address(), 8086, transport_packet(random_lan_message(generator)))
        sent += 1
        time.sleep(0.05)
    client.close()
    print(f"online_garbage: sent {sent} packets")


if __name__ == "__main__":
    main()
