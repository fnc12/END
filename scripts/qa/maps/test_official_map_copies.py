#!/usr/bin/env python3
"""Tests of official_map_copies.py: python3 -I scripts/qa/maps/test_official_map_copies.py"""
import os
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import official_map_copies  # noqa: E402


def big_archive(paths):
    """A BIGF archive of empty files at those paths."""
    table = b"".join(struct.pack(">II", 0, 0) + path.encode("latin1") + b"\0" for path in paths)
    header_size = 16 + len(table)
    return b"BIGF" + struct.pack("<I", header_size) + struct.pack(">II", len(paths), header_size) + table


class OfficialMapCopiesTest(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.folder = self.temporary.name
        self.big = os.path.join(self.folder, "EndMaps.big")
        with open(self.big, "wb") as stream:
            stream.write(big_archive(["Maps\\Straight to Hormuz\\Straight to Hormuz.endmap",
                                      "Maps\\Pripyat V3\\Pripyat V3.endmap", "Maps\\Pripyat V3\\map.ini",
                                      "Data\\INI\\Object\\boat.ini"]))

    def tearDown(self):
        self.temporary.cleanup()

    def write(self, *parts):
        path = os.path.join(self.folder, *parts)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as stream:
            stream.write(b"map")
        return path

    def test_the_names_are_the_maps_of_the_archive(self):
        self.assertEqual(official_map_copies.official_names(self.big), ["Straight to Hormuz", "Pripyat V3"])

    def test_the_user_copies_of_official_maps_go_and_the_users_own_maps_stay(self):
        hormuz = self.write("Documents", "Maps", "straight to hormuz", "Straight to Hormuz.endmap")
        pripyat = self.write("UserData", "Maps", "Pripyat V3", "Pripyat V3.endmap")
        pripyat_note = self.write("UserData", "Maps", "Pripyat V3", "notes.txt")
        mine = self.write("Documents", "Maps", "Straight to Hormuz (my edit)", "Straight to Hormuz (my edit).endmap")
        other = self.write("Documents", "Maps", "Alpine", "Alpine.map")
        removed = official_map_copies.remove_copies(
            official_map_copies.official_names(self.big),
            [os.path.join(self.folder, "Documents", "Maps"), os.path.join(self.folder, "UserData", "Maps"),
             os.path.join(self.folder, "missing")])
        self.assertEqual(sorted(removed), sorted([hormuz, pripyat]))
        self.assertFalse(os.path.exists(os.path.dirname(hormuz)))
        self.assertTrue(os.path.exists(pripyat_note))
        self.assertTrue(os.path.exists(mine))
        self.assertTrue(os.path.exists(other))


if __name__ == "__main__":
    unittest.main()
