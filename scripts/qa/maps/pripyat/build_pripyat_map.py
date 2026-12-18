#!/usr/bin/env python3
"""Make the END map file of the community map "Pripyat V3" (1v1) by belzebubukas, for END's official maps (EndMaps.big).

    build_pripyat_map.py <end-editor-cli> <Zero Hour data> <Generals data> <Maps folder>

The map is not made here: it is the author's own EA map, kept in this folder byte for byte as he shared it ("Pripyat
V3/": Pripyat V3.map, map.ini, Pripyat V3.tga; CREDITS.md, "Community maps", has the source and his permission). The
END Editor's agent server (`end-editor-cli --serve`, a throwaway store) opens it with its map.ini and the readme.txt
below (the credit, inside the map file) and saves it as <Maps folder>/Pripyat V3/Pripyat V3.endmap, the way END saves
every map (Editor/README.md, "Save always writes an END map"). One thing is added: the author's map has no mapName, so
the game listed it by its file name ("pripyat v3.endmap (2)"); the WorldInfo gets mapName MAP:PripyatV3 and the map's
strings (map.str, inside the END map) "Pripyat V3", so the list shows "Pripyat V3 (2)" (as WorldBuilder's Map Settings
would). (16/12/2026) Its strings also get MAP:Author and MAP:Description (end_map::MapStringLabels), what the map
dialog shows under the preview. The rest of the map's chunks are the author's, and the map.ini in the END map file is checked to begin with his,
byte for byte. (17/12/2026) After it comes END's crawl (crawl.py): the clips of the lying infantry in art/w3d, made from
this machine's game data, the map.ini section that adds the "Crawl Drill" upgrade and the "Go Prone" button, and their
strings. Exit code 0 when saved and checked.
"""
import os
import shutil
import sqlite3
import subprocess
import sys
import tempfile
import time
import urllib.error

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "hormuz"))
sys.path.insert(0, HERE)
import build_hormuz_map as hormuz  # noqa: E402  (the agent client)
import crawl  # noqa: E402  (17/12/2026: the crawl, map content on the engine's ProneStanceUpdate)

NAME = "Pripyat V3"
NAME_LABEL = "MAP:PripyatV3"
# (16/12/2026) What the map dialog shows under the preview (end_map::MapStringLabels).
AUTHOR = "belzebubukas"
DESCRIPTION = "1v1 map by belzebubukas.\nAn abandoned Soviet city with overgrown streets and a river along its southern edge."
SOURCE = os.path.join(HERE, NAME)
README = """Pripyat V3 (1v1)
Map by belzebubukas.
Shared on The Command Center Discord, #map-sharing, 15/12/2026:
https://discord.com/channels/442392603338735619/728989644871434343/1582710143727173775
Shipped with END (Empires Never Die) with the author's permission (16/12/2026: "Go for it, gl with the mod").
"""


def build(agent, maps, work, crawl_content):
    # The author's files and the credit in a folder of the map's own name: map.open reads the map.ini and readme.txt
    # next to the .map.
    folder = os.path.join(work, NAME)
    shutil.copytree(SOURCE, folder)
    # END @feature fnc12 17/12/2026 The crawl: its clips in art/w3d (map.open reads them as the map's own) and its
    # section after the author's map.ini.
    crawl_content.write_clips(folder)
    with open(os.path.join(folder, "map.ini"), "ab") as map_ini:
        map_ini.write(crawl_content.map_ini().encode("latin-1"))
    with open(os.path.join(folder, "readme.txt"), "w", encoding="utf-8", newline="\r\n") as readme:
        readme.write(README)
    agent.command("map.open", os.path.join(folder, NAME + ".map"))
    agent.command("map.world_info.set", "mapName", "string", NAME_LABEL)
    agent.command("map.str.set", NAME_LABEL, NAME)
    agent.command("map.str.set", "MAP:Author", AUTHOR)
    agent.command("map.str.set", "MAP:Description", DESCRIPTION)
    for label, text in crawl.STRINGS.items():
        agent.command("map.str.set", label, text)
    path = os.path.join(maps, NAME, NAME + ".endmap")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    agent.command("map.save", path)
    return path


def check(path):
    with open(os.path.join(SOURCE, "map.ini"), "rb") as source:
        map_ini = source.read()
    database = sqlite3.connect("file:" + path + "?mode=ro", uri=True)
    tables = {row[0] for row in database.execute("select name from sqlite_master where type = 'table'")}
    problems = []
    ini_rows = [bytes(row[-1]) if isinstance(row[-1], (bytes, memoryview)) else row[-1].encode("utf-8")
                for row in database.execute("select * from map_ini")] if "map_ini" in tables else []
    if not any(row.startswith(map_ini) and crawl.UPGRADE.encode("latin-1") in row[len(map_ini):] for row in ini_rows):
        problems.append("the END map's map.ini is not the author's followed by the crawl")
    files = {row[0]: bytes(row[1]) for row in database.execute("select name, bytes from map_files")} \
        if "map_files" in tables else {}
    if b"belzebubukas" not in files.get("readme.txt", b""):
        problems.append("no credit in the END map's readme.txt")
    map_strings = {row[0]: row[1] for row in database.execute("select label, text from map_strings")} \
        if "map_strings" in tables else {}
    if map_strings.get("MAP:Author") != AUTHOR:
        problems.append("the END map's strings have no MAP:Author " + AUTHOR)
    if map_strings.get("MAP:Description") != DESCRIPTION:
        problems.append("the END map's strings have not the description")
    for label, text in crawl.STRINGS.items():
        if map_strings.get(label) != text:
            problems.append("the END map's strings have not " + label)
    clips = [name for name in files if name.lower().startswith("art/w3d/") and name.lower().endswith(".w3d")]
    if len(clips) != 6 * crawl.SKELETON_COUNT:
        problems.append("the END map has %d crawl clips, not %d" % (len(clips), 6 * crawl.SKELETON_COUNT))
    database.close()
    return problems


def main(argv):
    if len(argv) != 5:
        sys.stderr.write(__doc__)
        return 2
    cli, zh_data, generals_data, maps = argv[1], argv[2], argv[3], os.path.abspath(argv[4])
    crawl_content = crawl.CrawlContent(zh_data, generals_data)
    work = tempfile.mkdtemp(prefix="pripyat-map-")
    port = hormuz.free_port()
    server = subprocess.Popen([cli, zh_data, "--base", generals_data, "--db", os.path.join(work, "store.sqlite"),
                               "--serve", str(port)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        agent = hormuz.AgentServer("http://127.0.0.1:%d" % port)
        for _ in range(600):
            try:
                agent.get("/wait?until=work&timeout=600000")
                break
            except (urllib.error.URLError, ConnectionError):
                time.sleep(0.2)
        path = build(agent, maps, work, crawl_content)
    finally:
        server.terminate()
        server.wait()
        shutil.rmtree(work, ignore_errors=True)
    problems = check(path)
    for problem in problems:
        print("FAIL " + problem)
    if problems:
        return 1
    print("saved %s" % path)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
