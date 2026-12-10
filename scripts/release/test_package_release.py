#!/usr/bin/env python3
"""Tests of package_release.py's Windows package: python3 -I scripts/release/test_package_release.py"""

import contextlib
import io
import os
import subprocess
import sys
import tempfile
import unittest
import zipfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import package_release  # noqa: E402


def big_archive(names):
    """A BIG archive (BIGF) with empty files of these names: what package_release.big_entries reads."""
    header = b""
    for name in names:
        header += (0).to_bytes(4, "big") + (0).to_bytes(4, "big") + name.encode("latin-1") + b"\0"
    size = 16 + len(header)
    return b"BIGF" + size.to_bytes(4, "little") + len(names).to_bytes(4, "big") + size.to_bytes(4, "big") + header


def version_string(key, value):
    """One String entry of a version resource, 4-byte aligned: wLength, wValueLength, wType 1, key, padding, value."""
    entry = (0).to_bytes(2, "little") + (len(value) + 1).to_bytes(2, "little") + (1).to_bytes(2, "little")
    entry += (key + "\0").encode("utf-16-le")
    entry += b"\0" * ((4 - len(entry) % 4) % 4)
    entry += (value + "\0").encode("utf-16-le")
    return entry + b"\0" * ((4 - len(entry) % 4) % 4)


def fake_game_exe():
    """Enough of END.exe for the package check: the UTF-8 manifest and the version resource END's build writes."""
    binary = b"MZ" + b"\0" * 62 + b'<activeCodePage xmlns="x">UTF-8</activeCodePage>'
    binary += b"\0" * ((4 - len(binary) % 4) % 4)
    binary += version_string("ProductName", "END") + version_string("ProductVersion", package_release.end_version())
    return binary


class WindowsPackageTest(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.folder = self.temporary.name
        self.game = os.path.join(self.folder, "game")
        os.makedirs(os.path.join(self.game, "fonts"))
        with open(os.path.join(self.game, "fonts", "font.ttf"), "wb") as stream:
            stream.write(b"font")
        with open(os.path.join(self.game, "generalsx.big"), "wb") as stream:
            stream.write(big_archive(["Data\\INI\\GameData.ini"]))
        for name in ("zlib1.dll", "END.pdb", "INSTALL.txt", "binkw32.dll", "mss32.dll"):
            with open(os.path.join(self.game, name), "wb") as stream:
                stream.write(b"x")
        self.end_maps = os.path.join(self.folder, "EndMaps.big")
        with open(self.end_maps, "wb") as stream:
            stream.write(big_archive([package_release.MAP_ENTRY]))
        self.out = os.path.join(self.folder, "dist")

    def tearDown(self):
        self.temporary.cleanup()

    def write_game(self, name):
        with open(os.path.join(self.game, name), "wb") as stream:
            stream.write(fake_game_exe())

    def package(self):
        return subprocess.run(
            [sys.executable, "-I", os.path.join(package_release.HERE, "package_release.py"), "--commit", "0123456789abcdef",
             "windows", "--game", self.game, "--end-maps", self.end_maps, "--out", self.out],
            capture_output=True, text=True)

    def test_the_build_folder_has_end_exe_and_the_package_keeps_it(self):
        self.write_game("END.exe")
        result = self.package()
        self.assertEqual(result.returncode, 0, result.stderr + result.stdout)
        name = "END-%s" % package_release.end_version()
        with zipfile.ZipFile(os.path.join(self.out, "%s-windows-x86.zip" % name)) as archive:
            names = set(archive.namelist())
        self.assertIn("%s/END.exe" % name, names)
        self.assertIn("%s/zlib1.dll" % name, names)
        self.assertIn("%s/fonts/font.ttf" % name, names)
        self.assertIn("%s/EndMaps.big" % name, names)
        for left_out in ("END.pdb", "INSTALL.txt", "binkw32.dll", "mss32.dll"):
            self.assertNotIn("%s/%s" % (name, left_out), names)
        self.assertEqual([entry for entry in names if entry.lower().endswith(".exe")], ["%s/END.exe" % name])

    def test_a_build_folder_with_the_old_name_only_is_refused(self):
        self.write_game("GeneralsXZH.exe")
        result = self.package()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("no END.exe in", result.stderr)

    def test_copy_keeps_every_name(self):
        self.write_game("END.exe")
        target = os.path.join(self.folder, "package")
        os.makedirs(target)
        package_release.copy_windows_game(self.game, target)
        self.assertEqual(sorted(os.listdir(target)), ["END.exe", "fonts", "generalsx.big", "zlib1.dll"])

    def test_the_check_refuses_a_second_program(self):
        self.write_game("END.exe")
        self.assertEqual(self.package().returncode, 0)
        name = "END-%s" % package_release.end_version()
        archive = os.path.join(self.out, "%s-windows-x86.zip" % name)
        with zipfile.ZipFile(archive, "a") as stream:
            stream.writestr("%s/GeneralsXZH.exe" % name, fake_game_exe())
        with self.assertRaises(SystemExit) as raised, contextlib.redirect_stdout(io.StringIO()):
            package_release.check_package(archive)
        self.assertIn("programs besides END.exe", str(raised.exception.code))


if __name__ == "__main__":
    unittest.main()
