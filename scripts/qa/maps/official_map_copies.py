#!/usr/bin/env python3
"""END's official maps (the Maps\\<name>\\<name>.endmap of EndMaps.big) and the user's copies of them.

One map is one copy: a map that ships in EndMaps.big is not also a user map, or the game and the editor list it
twice. The map delivery (deliver_maps.sh, deliver_maps_to_pc.ps1) puts no such copy into a user Maps folder and
removes the old ones.

    official_map_copies.py names <EndMaps.big>                   the official maps' names, one a line
    official_map_copies.py remove <EndMaps.big> <Maps folder>...  removes <Maps>/<name>/<name>.endmap of each
"""
import os
import struct
import sys


def official_names(big_path):
    """The names of the maps in an EndMaps.big: the <name> of each Maps\\<name>\\<name>.endmap, as written."""
    with open(big_path, "rb") as stream:
        data = stream.read()
    if data[:4] not in (b"BIGF", b"BIG4"):
        raise ValueError("%s is no BIG archive" % big_path)
    count = struct.unpack(">I", data[8:12])[0]
    position = 16
    names = []
    for _ in range(count):
        end = data.index(b"\0", position + 8)
        path = data[position + 8:end].decode("latin1").replace("\\", "/")
        position = end + 1
        parts = path.split("/")
        if (len(parts) == 3 and parts[0].lower() == "maps" and parts[2].lower().endswith(".endmap")
                and parts[2][:-len(".endmap")].lower() == parts[1].lower()):
            names.append(parts[1])
    return names


def remove_copies(names, maps_folders):
    """Removes each <Maps>/<name>/<name>.endmap (the folder's name in any case) and the folder when it is empty
    then; the user's other maps stay. Returns the files removed."""
    wanted = {name.lower() for name in names}
    removed = []
    for maps in maps_folders:
        if not os.path.isdir(maps):
            continue
        for folder in sorted(os.listdir(maps)):
            if folder.lower() not in wanted or not os.path.isdir(os.path.join(maps, folder)):
                continue
            for entry in sorted(os.listdir(os.path.join(maps, folder))):
                if entry.lower() == folder.lower() + ".endmap":
                    copy = os.path.join(maps, folder, entry)
                    os.remove(copy)
                    removed.append(copy)
            if not os.listdir(os.path.join(maps, folder)):
                os.rmdir(os.path.join(maps, folder))
    return removed


def main():
    if len(sys.argv) >= 3 and sys.argv[1] == "names":
        print("\n".join(official_names(sys.argv[2])))
    elif len(sys.argv) >= 3 and sys.argv[1] == "remove":
        for copy in remove_copies(official_names(sys.argv[2]), sys.argv[3:]):
            print("removed the user map copy %s (the map is in EndMaps.big)" % copy)
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
