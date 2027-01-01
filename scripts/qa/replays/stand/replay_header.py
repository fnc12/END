#!/usr/bin/env python3
"""Read the header of a Zero Hour / END replay: which build recorded it, the map, the players, how long it is.

    replay_header.py <file.rep> [...]      one JSON object per replay, one per line

The replay stand (scripts/qa/replays/stand/) plays a replay with the build that recorded it, so it needs the
commit: END writes "<build time> END <version> (<commit>)" into the header's build time field
(Version::getUnicodeReplayBuildString, EndVersionText: "~" before the commit = uncommitted changes). EA's and older END replays have no commit there ("commit": null).

Layout: RecorderClass::readReplayHeader (GeneralsMD/Code/GameEngine/Source/Common/Recorder.cpp): the tag
(GENREP, GENMAP = carries its map, GENSAV = starts from a save), start and end time (int32), frame count,
desync and quit-early flags, 8 disconnect flags, the replay name (wide string), SYSTEMTIME, the version and
build strings (wide), version number, exe CRC, ini CRC, the game options (the slot list, ASCII) and the local
slot (ASCII). Wide strings are UTF-16, or UTF-32 in old macOS/Linux replays (the game probes it the same way).
"""
import json
import re
import struct
import sys

TAGS = {b"GENREP": "newGame", b"GENMAP": "newGameWithMap", b"GENSAV": "saveGame"}
MAX_SLOTS = 8
LOGIC_FRAMES_PER_SECOND = 30
END_VERSION = re.compile(r"END (\S+) \((~?)([0-9a-f]{7,40})\)")
SLOT_KINDS = {"H": "human", "C": "computer", "O": "open", "X": "closed"}
COMPUTER_LEVELS = {"E": "easy", "M": "medium", "H": "hard"}


class ReplayHeaderError(ValueError):
    pass


class ReplayReader:
    def __init__(self, data):
        self.data = data
        self.position = 0
        self.wide_char_bytes = 2

    def take(self, size):
        if self.position + size > len(self.data):
            raise ReplayHeaderError("the header ends early")
        chunk = self.data[self.position:self.position + size]
        self.position += size
        return chunk

    def unpack(self, fmt):
        return struct.unpack(fmt, self.take(struct.calcsize(fmt)))

    def probe_wide_chars(self):
        probe = self.data[self.position:self.position + 4]
        if len(probe) == 4 and struct.unpack("<I", probe)[0] & 0xFFFF0000 == 0:
            self.wide_char_bytes = 4

    def wide_string(self):
        characters = []
        while True:
            character = int.from_bytes(self.take(self.wide_char_bytes), "little")
            if character == 0:
                return "".join(characters)
            characters.append(chr(character) if character < 0x110000 else "?")

    def ascii_string(self):
        end = self.data.find(b"\0", self.position)
        if end < 0:
            raise ReplayHeaderError("the header ends early")
        text = self.data[self.position:end].decode("latin-1")
        self.position = end + 1
        return text


def parse_options(options):
    """The game options string: "M=<map>;MC=..;SD=<seed>;S=<slot>:<slot>:...;" (GameInfoToAsciiString)."""
    fields = {}
    for field in options.split(";"):
        key, separator, value = field.partition("=")
        if separator:
            fields[key] = value
    return fields


def parse_slots(slot_list):
    """A slot "H<name>,<ip>,<port>,<accepted><pinged>,<color>,<faction>,<start>,<team>,..." or "C<level>,..."."""
    slots = []
    for index, slot in enumerate(slot_list.split(":")):
        if not slot:
            continue
        kind = SLOT_KINDS.get(slot[0])
        if kind is None:
            continue
        parts = slot[1:].split(",")
        entry = {"slot": index, "kind": kind}
        if kind == "human":
            entry["name"] = parts[0]
            tail = parts[4:]
        elif kind == "computer":
            entry["name"] = COMPUTER_LEVELS.get(parts[0], parts[0])
            tail = parts[1:]
        else:
            slots.append(entry)
            continue
        numbers = []
        for part in tail[:4]:
            try:
                numbers.append(int(part))
            except ValueError:
                numbers.append(None)
        numbers += [None] * (4 - len(numbers))
        entry["color"], entry["faction"], entry["start"], entry["team"] = numbers
        slots.append(entry)
    return slots


def read_header(data):
    tag = data[:6]
    if tag not in TAGS:
        raise ReplayHeaderError("not a replay: no GENREP/GENMAP/GENSAV at the start")
    reader = ReplayReader(data)
    reader.take(6)
    start_time, end_time, frame_count = reader.unpack("<iiI")
    desync_game, quit_early = reader.unpack("<BB")
    disconnected = list(reader.take(MAX_SLOTS))
    reader.probe_wide_chars()
    replay_name = reader.wide_string()
    year, month, _weekday, day, hour, minute, second, _milliseconds = reader.unpack("<8H")
    version_string = reader.wide_string()
    build_string = reader.wide_string()
    version_number, exe_crc, ini_crc = reader.unpack("<III")
    options = reader.ascii_string()
    local_slot = int(reader.ascii_string() or "-1")
    fields = parse_options(options)
    if "M" not in fields:
        # The game refuses such a replay too (ParseAsciiStringToGameInfo).
        raise ReplayHeaderError("no game options (M=<map>) in the header")
    end_version = END_VERSION.search(build_string)
    return {
        "start": TAGS[tag],
        "replayName": replay_name,
        "recordedAt": f"{year:04}-{month:02}-{day:02} {hour:02}:{minute:02}:{second:02}",
        "startTime": start_time,
        "endTime": end_time,
        "frameCount": frame_count,
        "durationSeconds": frame_count // LOGIC_FRAMES_PER_SECOND,
        "desyncGame": bool(desync_game),
        "quitEarly": bool(quit_early),
        "disconnectedSlots": [slot for slot, flag in enumerate(disconnected) if flag],
        "versionString": version_string,
        "buildString": build_string,
        "endVersion": end_version.group(1) if end_version else None,
        "commit": end_version.group(3) if end_version else None,
        # "~" before the commit: the build had uncommitted changes, so the commit's build may differ from it.
        "uncommittedChanges": bool(end_version and end_version.group(2)),
        "versionNumber": version_number,
        "exeCRC": f"{exe_crc:08X}",
        "iniCRC": f"{ini_crc:08X}",
        "map": fields.get("M"),
        "seed": fields.get("SD"),
        "slots": parse_slots(fields.get("S", "")),
        "localSlot": local_slot,
        "wideCharBytes": reader.wide_char_bytes,
    }


def read_header_file(path):
    with open(path, "rb") as stream:
        # The header is small; a GENMAP/GENSAV section after it is not needed.
        return read_header(stream.read(64 * 1024))


def main(arguments):
    if not arguments:
        print(__doc__.strip(), file=sys.stderr)
        return 2
    failed = 0
    for path in arguments:
        try:
            header = read_header_file(path)
        except (OSError, ReplayHeaderError) as error:
            failed += 1
            print(json.dumps({"file": path, "error": str(error)}, ensure_ascii=False))
            continue
        print(json.dumps({"file": path, **header}, ensure_ascii=False))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
