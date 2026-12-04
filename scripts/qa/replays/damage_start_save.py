#!/usr/bin/env python3
"""Make a replay that starts from a save whose save cannot be loaded (a regression test).

    damage_start_save.py <replay.rep> <damaged.rep>

The replay is a GENSAV replay (GeneralsMD/Code/GameEngine/Include/Common/ReplayStart.h): its header is
followed by the save's size and CRC (two little endian 32 bit words) and the save's bytes. The save is cut
in the middle of its GameLogic block, where the objects are, and its size and CRC are written for the
shorter save, so the replay itself is intact and the game loads the save until the cut: the objects before
it exist, then the load fails. The game must leave that half loaded game and report that the save did not
load (exit code 1), not crash (docs/WORKLOG/2026-12-DIARY.md 04/12/2026). Everything else of the replay
is kept as it is. Exit code 0 when the damaged replay was written.
"""

import struct
import sys


def save_crc(data):
    """The engine's CRC (Common/crc.h, CRC::computeCRC)."""
    crc = 0
    for byte in data:
        high_bit = 1 if crc & 0x80000000 else 0
        crc = ((crc << 1) + byte + high_bit) & 0xFFFFFFFF
    return crc


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    replay = open(sys.argv[1], "rb").read()
    if replay[:6] != b"GENSAV":
        sys.exit(f"{sys.argv[1]}: not a replay that starts from a save")
    # A save starts with its first block's name, an AsciiString of one length byte and its characters.
    first_block = b"\x0fCHUNK_GameState"
    save_start = replay.find(first_block)
    if save_start < 8:
        sys.exit(f"{sys.argv[1]}: no save found")
    save_size, crc = struct.unpack_from("<II", replay, save_start - 8)
    save = replay[save_start:save_start + save_size]
    if len(save) != save_size or save_crc(save) != crc:
        sys.exit(f"{sys.argv[1]}: the save's size or CRC does not match")
    game_logic = save.find(b"CHUNK_GameLogic")
    next_block = save.find(b"CHUNK_", game_logic + 1)
    if game_logic < 0 or next_block < 0:
        sys.exit(f"{sys.argv[1]}: no GameLogic block in the save")
    damaged_save = save[:(game_logic + next_block) // 2]
    damaged = bytearray(replay[:save_start - 8])
    damaged += struct.pack("<II", len(damaged_save), save_crc(damaged_save))
    damaged += damaged_save
    damaged += replay[save_start + save_size:]
    open(sys.argv[2], "wb").write(damaged)
    print(f"save of {save_size} bytes cut to {len(damaged_save)} bytes, in its GameLogic block")


if __name__ == "__main__":
    main()
