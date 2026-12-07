#!/usr/bin/env python3
"""Builds packets the game's Transport accepts (Core/GameEngine/Source/GameNetwork/Transport.cpp):
a CRC over the magic number and the payload, the magic 0xF00D, then everything XOR-ed with a running
mask word by word. A stranger on the relay can make these as easily as we do; the payloads are where
the game's own parsers have to hold."""
import struct

GENERALS_MAGIC_NUMBER = 0xF00D


def crc(data):
    value = 0
    for byte in data:
        high = 1 if value & 0x80000000 else 0
        value = ((value << 1) + byte + high) & 0xFFFFFFFF
    return value


def encrypt(buffer):
    out = bytearray(buffer)
    mask = 0x0000FADE
    for index in range(len(out) // 4):
        word = struct.unpack_from("<I", out, index * 4)[0] ^ mask
        struct.pack_into(">I", out, index * 4, word)
        mask = (mask + 0x321) & 0xFFFFFFFF
    return bytes(out)


def decrypt(buffer):
    out = bytearray(buffer)
    mask = 0x0000FADE
    for index in range(len(out) // 4):
        word = struct.unpack_from(">I", out, index * 4)[0] ^ mask
        struct.pack_into("<I", out, index * 4, word)
        mask = (mask + 0x321) & 0xFFFFFFFF
    return bytes(out)


def transport_packet(payload):
    magic = struct.pack("<H", GENERALS_MAGIC_NUMBER)
    return encrypt(struct.pack("<I", crc(magic + payload)) + magic + payload)
