#!/usr/bin/env python3
"""A minimal END relay client (standard library only), for tests.

The relay protocol is the END server's docs/protocol.md; the game's side is
Core/Libraries/Source/EndOnline. This client joins a room like the game does and can
send datagrams to the game's ports, e.g. to check that the game survives malformed
packets from a stranger (online_garbage.py).
"""
import base64
import os
import socket
import struct
from urllib.parse import urlparse


class RelayRefused(Exception):
    pass


class RelayClient:
    def __init__(self, url, nickname, game_version, method="development", credential=b""):
        parsed = urlparse(url)
        if parsed.scheme != "ws":
            raise ValueError("tests use ws:// (no TLS)")
        self.sock = socket.create_connection((parsed.hostname, parsed.port or 80), timeout=10)
        self.sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        key = base64.b64encode(os.urandom(16)).decode()
        request = (f"GET {parsed.path or '/'} HTTP/1.1\r\nHost: {parsed.hostname}\r\nUpgrade: websocket\r\n"
                   f"Connection: Upgrade\r\nSec-WebSocket-Key: {key}\r\nSec-WebSocket-Version: 13\r\n\r\n")
        self.sock.sendall(request.encode())
        response = b""
        while b"\r\n\r\n" not in response:
            chunk = self.sock.recv(4096)
            if not chunk:
                raise ConnectionError("closed during the handshake")
            response += chunk
        head, self.buffer = response.split(b"\r\n\r\n", 1)
        if b" 101 " not in head.split(b"\r\n")[0]:
            raise ConnectionError("handshake refused: " + head.decode(errors="replace"))
        game = game_version.encode()
        method_bytes = method.encode()
        name = nickname.encode()
        self.send_frame(bytes([1]) + struct.pack("!H", 1) + bytes([len(game)]) + game + bytes([len(method_bytes)]) +
                        method_bytes + struct.pack("!H", len(credential)) + credential + bytes([len(name)]) + name)
        frame = self.receive_frame()
        if frame[0] == 0x82:
            raise RelayRefused(f"{frame[1]}: {frame[4:].decode(errors='replace')}")
        if frame[0] != 0x81:
            raise ConnectionError(f"unexpected answer {frame[:1].hex()}")
        self.address, self.netmask, self.room = struct.unpack("!III", frame[1:13])

    def send_frame(self, payload, opcode=2):
        header = bytes([0x80 | opcode])
        length = len(payload)
        if length < 126:
            header += bytes([0x80 | length])
        elif length < 65536:
            header += bytes([0x80 | 126]) + struct.pack("!H", length)
        else:
            header += bytes([0x80 | 127]) + struct.pack("!Q", length)
        mask = os.urandom(4)
        self.sock.sendall(header + mask + bytes(b ^ mask[i % 4] for i, b in enumerate(payload)))

    def _read(self, count):
        while len(self.buffer) < count:
            chunk = self.sock.recv(65536)
            if not chunk:
                raise EOFError("connection closed")
            self.buffer += chunk
        data, self.buffer = self.buffer[:count], self.buffer[count:]
        return data

    def receive_frame(self):
        while True:
            first, second = self._read(2)
            opcode = first & 0x0F
            length = second & 0x7F
            if length == 126:
                length = struct.unpack("!H", self._read(2))[0]
            elif length == 127:
                length = struct.unpack("!Q", self._read(8))[0]
            payload = self._read(length)
            if opcode == 8:
                raise EOFError("close frame")
            if opcode == 9:
                self.send_frame(payload, 10)
                continue
            if opcode == 2:
                return payload

    def bind(self, port):
        self.send_frame(bytes([2]) + struct.pack("!H", port))

    def datagram(self, source_port, destination, destination_port, payload):
        self.send_frame(bytes([4]) + struct.pack("!HIH", source_port, destination, destination_port) + payload)

    def broadcast_address(self):
        return self.address | (~self.netmask & 0xFFFFFFFF)

    def close(self):
        try:
            self.sock.close()
        except OSError:
            pass
