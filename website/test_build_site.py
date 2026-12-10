#!/usr/bin/env python3
"""Tests of build_site.py: python3 -I website/test_build_site.py"""

import json
import os
import sqlite3
import struct
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
BUILD_SITE = os.path.join(HERE, "build_site.py")
# website/maps/fnc12/hormuz/page.json names this as its "source".
MAP_SOURCE = "Straight to Hormuz.endmap"


def write_endmap(path):
    """A minimal .endmap: an SQLite file whose map_files table holds a 2x2 uncompressed 24 bit preview.tga."""
    header = bytes((0, 0, 2)) + bytes(9) + struct.pack("<HHBB", 2, 2, 24, 0)
    preview = header + bytes((40, 80, 120)) * 4
    connection = sqlite3.connect(path)
    try:
        connection.execute("CREATE TABLE map_files (name TEXT PRIMARY KEY, bytes BLOB)")
        connection.execute("INSERT INTO map_files VALUES ('preview.tga', ?)", (preview,))
        connection.commit()
    finally:
        connection.close()


class BuildSiteMapTest(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.out = os.path.join(self.folder.name, "site")

    def tearDown(self):
        self.folder.cleanup()

    def build(self, map_name):
        map_path = os.path.join(self.folder.name, map_name)
        write_endmap(map_path)
        return subprocess.run([sys.executable, "-I", BUILD_SITE, "--version", "0.1.0", "--out", self.out,
                               "--no-avatars", "--map", map_path], capture_output=True, text=True)

    def test_a_map_named_as_its_page_source_is_published_on_the_page(self):
        result = self.build(MAP_SOURCE)
        self.assertEqual(result.returncode, 0, result.stderr)
        folder = os.path.join(self.out, "map", "fnc12", "hormuz")
        with open(os.path.join(folder, "map.json"), encoding="utf-8") as stream:
            self.assertEqual(json.load(stream)["file"], "hormuz.endmap")
        self.assertTrue(os.path.isfile(os.path.join(folder, "hormuz.endmap")))
        self.assertIn("page     ready  map/fnc12/hormuz/", result.stdout)

    def test_a_map_named_as_no_page_source_stops_the_build(self):
        # 10/12/2026: published as "Straight-to-Hormuz.endmap", the map page turned "Coming soon" and the live site
        # lost map.json and the .endmap.
        result = self.build("Straight-to-Hormuz.endmap")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Straight-to-Hormuz.endmap", result.stderr)
        self.assertIn("no map page has the source", result.stderr)
        self.assertIn(repr(MAP_SOURCE), result.stderr)
        # Nothing is written, so publish.sh (set -e) uploads nothing.
        self.assertFalse(os.path.exists(self.out) and os.listdir(self.out))


if __name__ == "__main__":
    unittest.main()
