#!/usr/bin/env python3
"""Tests of package_release.py's Windows package, the END Editor's Windows and Linux packages, END's icon and the macOS
apps it signs:
python3 -I scripts/release/test_package_release.py"""

import contextlib
import io
import json
import os
import plistlib
import re
import shutil
import struct
import subprocess
import sys
import tarfile
import tempfile
import unittest
import unittest.mock
import zipfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import package_release  # noqa: E402

EDITOR_ICNS = os.path.join(package_release.ROOT, "Editor", "icons", "end-editor.icns")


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


def resource_section(resources, rva):
    """A PE resource tree (type, name, language 0x409) with these {(type, name): data}, placed at this RVA."""
    keys = sorted(resources)
    types = sorted({kind for kind, _ in keys})
    offset = 16 + 8 * len(types)
    type_tables = {}
    for kind in types:
        names = [name for key_kind, name in keys if key_kind == kind]
        type_tables[kind] = (offset, names)
        offset += 16 + 8 * len(names)
    language_tables = {}
    for key in keys:
        language_tables[key] = offset
        offset += 16 + 8
    data_entries = {}
    for key in keys:
        data_entries[key] = offset
        offset += 16
    data_offsets = {}
    for key in keys:
        data_offsets[key] = offset
        offset += len(resources[key])
        offset += (4 - offset % 4) % 4
    section = bytearray(offset)

    def table(at, children):
        struct.pack_into("<IIHHHH", section, at, 0, 0, 0, 0, 0, len(children))
        for index, (name, target) in enumerate(children):
            struct.pack_into("<II", section, at + 16 + 8 * index, name, target)

    table(0, [(kind, 0x80000000 | type_tables[kind][0]) for kind in types])
    for kind, (at, names) in type_tables.items():
        table(at, [(name, 0x80000000 | language_tables[(kind, name)]) for name in names])
    for key, at in language_tables.items():
        table(at, [(0x409, data_entries[key])])
    for key, at in data_entries.items():
        struct.pack_into("<IIII", section, at, rva + data_offsets[key], len(resources[key]), 0, 0)
        section[data_offsets[key]:data_offsets[key] + len(resources[key])] = resources[key]
    return bytes(section)


def portable_executable(resources):
    """A PE32 file of one section, .rsrc, holding these resources: what package_release.windows_resources reads."""
    rva = 0x1000
    raw_offset = 0x200
    section = resource_section(resources, rva)
    binary = bytearray(raw_offset)
    binary[0:2] = b"MZ"
    struct.pack_into("<I", binary, 0x3C, 0x40)
    binary[0x40:0x44] = b"PE\0\0"
    struct.pack_into("<HHIIIHH", binary, 0x44, 0x14C, 1, 0, 0, 0, 224, 0x102)
    optional = 0x58
    struct.pack_into("<H", binary, optional, 0x10B)
    struct.pack_into("<II", binary, optional + 96 + 2 * 8, rva, len(section))
    section_header = optional + 224
    binary[section_header:section_header + 8] = b".rsrc\0\0\0"
    struct.pack_into("<IIII", binary, section_header + 8, len(section), rva, len(section), raw_offset)
    return bytes(binary) + section


def icon_resources(ico):
    """The RT_GROUP_ICON 102 (IDI_ApplicationIcon) and RT_ICON resources rc.exe makes of an .ico file."""
    _, _, count = struct.unpack_from("<HHH", ico, 0)
    group = struct.pack("<HHH", 0, 1, count)
    resources = {}
    for index in range(count):
        width, height, colors, reserved, planes, bit_count, size, offset = struct.unpack_from("<BBBBHHII", ico, 6 + index * 16)
        group += struct.pack("<BBBBHHIH", width, height, colors, reserved, planes, bit_count, size, index + 1)
        resources[(package_release.RT_ICON, index + 1)] = ico[offset:offset + size]
    resources[(package_release.RT_GROUP_ICON, 102)] = group
    return resources


def end_icon():
    with open(package_release.GAME_ICON_WINDOWS, "rb") as stream:
        return stream.read()


def other_icon():
    """A one-image .ico that is not END's (as GeneralsX's was)."""
    image = b"\x89PNG\r\n\x1a\n" + b"GeneralsX" * 8
    return struct.pack("<HHH", 0, 1, 1) + struct.pack("<BBBBHHII", 16, 16, 0, 0, 1, 32, len(image), 22) + image


def fake_game_exe(icon=None, resources=None):
    """Enough of END.exe for the package check: the icon, the UTF-8 manifest and the version resource END's build
    writes."""
    if resources is None:
        resources = icon_resources(end_icon() if icon is None else icon)
    binary = portable_executable(resources) + b'<activeCodePage xmlns="x">UTF-8</activeCodePage>'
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
        # The editor-windows package, the one download's Editor folder.
        editor = make_editor_folder(os.path.join(self.folder, "END Editor"))
        editor_out = os.path.join(self.folder, "editor-dist")
        result = subprocess.run(
            [sys.executable, "-I", os.path.join(package_release.HERE, "package_release.py"), "--commit", "0123456789abcdef",
             "editor-windows", "--editor", editor, "--out", editor_out], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr + result.stdout)
        self.editor_package = os.path.join(editor_out, "END-Editor-%s-windows-x64.zip" % package_release.end_version())
        self.name = "END-%s" % package_release.end_version()
        self.archive = os.path.join(self.out, "%s-windows.zip" % self.name)

    def tearDown(self):
        self.temporary.cleanup()

    def write_game(self, name):
        with open(os.path.join(self.game, name), "wb") as stream:
            stream.write(fake_game_exe())

    def package(self):
        return subprocess.run(
            [sys.executable, "-I", os.path.join(package_release.HERE, "package_release.py"), "--commit", "0123456789abcdef",
             "windows", "--game", self.game, "--end-maps", self.end_maps, "--editor-package", self.editor_package,
             "--out", self.out],
            capture_output=True, text=True)

    def test_the_build_folder_has_end_exe_and_the_package_keeps_it(self):
        self.write_game("END.exe")
        result = self.package()
        self.assertEqual(result.returncode, 0, result.stderr + result.stdout)
        name = self.name
        with zipfile.ZipFile(self.archive) as archive:
            names = set(archive.namelist())
        self.assertIn("%s/Game/END.exe" % name, names)
        self.assertIn("%s/Game/zlib1.dll" % name, names)
        self.assertIn("%s/Game/fonts/font.ttf" % name, names)
        self.assertIn("%s/Game/EndMaps.big" % name, names)
        self.assertIn("%s/Game/VERSION.txt" % name, names)
        self.assertIn("%s/README.txt" % name, names)
        for left_out in ("END.pdb", "INSTALL.txt", "binkw32.dll", "mss32.dll"):
            self.assertNotIn("%s/Game/%s" % (name, left_out), names)
        self.assertEqual(sorted(entry for entry in names if entry.lower().endswith(".exe")),
                         ["%s/Editor/END Editor.exe" % name, "%s/Game/END.exe" % name])

    def test_the_one_download_has_the_editor_beside_the_game_without_its_own_maps(self):
        # The owner's bug of 19/12/2026: the editor finds END's official maps in the game next to it (Editor\..\Game),
        # it has no copy of EndMaps.big of its own.
        self.write_game("END.exe")
        result = self.package()
        self.assertEqual(result.returncode, 0, result.stderr + result.stdout)
        with zipfile.ZipFile(self.archive) as archive:
            names = set(archive.namelist())
            editor_version = archive.read("%s/Editor/VERSION.txt" % self.name).decode()
        for entry in ("END Editor.exe", "end_editor_core_c.dll", "README.txt", "LICENSE.txt"):
            self.assertIn("%s/Editor/%s" % (self.name, entry), names)
        self.assertTrue(editor_version.startswith("END Editor %s (" % package_release.end_version()))
        self.assertEqual([entry for entry in names if entry.lower().endswith(".big") and "/Editor/" in entry], [])

    def test_the_check_refuses_a_package_without_the_editor_or_with_its_own_maps(self):
        self.write_game("END.exe")
        self.assertEqual(self.package().returncode, 0)
        with zipfile.ZipFile(self.archive) as stream:
            entries = {entry: stream.read(entry) for entry in stream.namelist()}

        def problems(changed):
            with zipfile.ZipFile(self.archive, "w") as stream:
                for entry, data in changed.items():
                    stream.writestr(entry, data)
            with self.assertRaises(SystemExit) as raised, contextlib.redirect_stdout(io.StringIO()):
                package_release.check_package(self.archive)
            return str(raised.exception.code)

        self.assertIn("EndMaps.big is game data",
                      problems(dict(entries, **{"%s/Editor/EndMaps.big" % self.name: b"x"})))
        self.assertIn("no Game and Editor folders",
                      problems({entry: data for entry, data in entries.items() if "/Editor/" not in entry}))

    def check_problems(self, binary):
        self.write_game("END.exe")
        self.assertEqual(self.package().returncode, 0)
        name = self.name
        archive = self.archive
        # The same package with this END.exe in place of the built one.
        with zipfile.ZipFile(archive) as stream:
            entries = [(entry, stream.read(entry)) for entry in stream.namelist()]
        with zipfile.ZipFile(archive, "w") as stream:
            for entry, data in entries:
                stream.writestr(entry, binary if entry == "%s/Game/END.exe" % name else data)
        with self.assertRaises(SystemExit) as raised, contextlib.redirect_stdout(io.StringIO()), \
                contextlib.redirect_stderr(io.StringIO()):
            package_release.check_package(archive)
        return str(raised.exception.code)

    def test_the_check_refuses_an_exe_with_another_icon(self):
        self.assertIn("END.exe's icon is not END's", self.check_problems(fake_game_exe(icon=other_icon())))

    def test_the_check_refuses_an_exe_without_an_icon(self):
        self.assertIn("END.exe has no icon", self.check_problems(fake_game_exe(resources={(16, 1): b"version"})))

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
        archive = self.archive
        with zipfile.ZipFile(archive, "a") as stream:
            stream.writestr("%s/Game/GeneralsXZH.exe" % self.name, fake_game_exe())
        with self.assertRaises(SystemExit) as raised, contextlib.redirect_stdout(io.StringIO()):
            package_release.check_package(archive)
        self.assertIn("programs besides END.exe", str(raised.exception.code))


def fake_editor_exe(version=None, icon=None):
    """Enough of END Editor.exe (.NET's apphost) for the package check: the editor's icon and the version resource
    (.NET writes ProductVersion as <version>+<commit>)."""
    if icon is None:
        with open(package_release.EDITOR_ICON_WINDOWS, "rb") as stream:
            icon = stream.read()
    binary = portable_executable(icon_resources(icon))
    binary += b"\0" * ((4 - len(binary) % 4) % 4)
    return binary + version_string("ProductVersion", (version or package_release.end_version()) + "+0123456789abcdef")


def make_editor_folder(editor):
    """The editor's Windows build folder (build.ps1 -Out), enough for the packages."""
    os.makedirs(os.path.join(editor, "runtimes"))
    for name, data in (("END Editor.exe", fake_editor_exe()), ("END Editor.dll", b"x"), ("END Editor.pdb", b"x"),
                       ("end_editor_core_c.dll", b"x"), ("end_sqlite3.dll", b"x"), ("coreclr.dll", b"x"),
                       ("runtimes/x.dll", b"x")):
        with open(os.path.join(editor, name), "wb") as stream:
            stream.write(data)
    return editor


class EditorPackageTest(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.folder = self.temporary.name
        self.editor = make_editor_folder(os.path.join(self.folder, "END Editor"))
        self.out = os.path.join(self.folder, "dist")
        self.name = "END-Editor-%s" % package_release.end_version()

    def tearDown(self):
        self.temporary.cleanup()

    def run_script(self, *arguments):
        return subprocess.run([sys.executable, "-I", os.path.join(package_release.HERE, "package_release.py"), "--commit",
                               "0123456789abcdef"] + list(arguments), capture_output=True, text=True)

    def windows_package(self):
        return os.path.join(self.out, "%s-windows-x64.zip" % self.name)

    def test_the_windows_package_has_the_published_editor_and_its_texts(self):
        result = self.run_script("editor-windows", "--editor", self.editor, "--out", self.out)
        self.assertEqual(result.returncode, 0, result.stderr + result.stdout)
        with zipfile.ZipFile(self.windows_package()) as archive:
            names = set(archive.namelist())
            version = archive.read("%s/VERSION.txt" % self.name).decode()
            readme = archive.read("%s/README.txt" % self.name).decode()
        for entry in ("END Editor.exe", "END Editor.dll", "end_editor_core_c.dll", "end_sqlite3.dll", "coreclr.dll",
                      "runtimes/x.dll", "README.txt", "VERSION.txt", "LICENSE.txt"):
            self.assertIn("%s/%s" % (self.name, entry), names)
        self.assertNotIn("%s/END Editor.pdb" % self.name, names)
        self.assertEqual(version, "END Editor %s (012345678)\r\n" % package_release.end_version())
        self.assertIn("END Editor %s (012345678) for Windows" % package_release.end_version(), readme)
        self.assertNotIn("{", readme)

    def test_the_windows_package_needs_the_core(self):
        os.remove(os.path.join(self.editor, "end_editor_core_c.dll"))
        result = self.run_script("editor-windows", "--editor", self.editor, "--out", self.out)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("end_editor_core_c.dll", result.stderr)

    def check_windows(self, replace):
        """The check's problems with the package's entries changed by replace({name: data})."""
        self.assertEqual(self.run_script("editor-windows", "--editor", self.editor, "--out", self.out).returncode, 0)
        with zipfile.ZipFile(self.windows_package()) as stream:
            entries = {entry: stream.read(entry) for entry in stream.namelist()}
        replace(entries)
        with zipfile.ZipFile(self.windows_package(), "w") as stream:
            for entry, data in entries.items():
                stream.writestr(entry, data)
        with self.assertRaises(SystemExit) as raised, contextlib.redirect_stdout(io.StringIO()), \
                contextlib.redirect_stderr(io.StringIO()):
            package_release.check_package(self.windows_package())
        return str(raised.exception.code)

    def test_the_check_refuses_another_version_icon_game_data_and_a_framework_dependent_editor(self):
        exe = "%s/END Editor.exe" % self.name
        self.assertIn("ProductVersion is '0.0.1+0123456789abcdef'",
                      self.check_windows(lambda entries: entries.update({exe: fake_editor_exe(version="0.0.1")})))
        self.assertIn("icon is not the editor's",
                      self.check_windows(lambda entries: entries.update({exe: fake_editor_exe(icon=end_icon())})))
        self.assertIn("INIZH.big is game data",
                      self.check_windows(lambda entries: entries.update({"%s/INIZH.big" % self.name: b"x"})))
        self.assertIn("not self-contained",
                      self.check_windows(lambda entries: entries.pop("%s/coreclr.dll" % self.name)))
        self.assertIn("e_sqlite3",
                      self.check_windows(lambda entries: entries.update({"%s/e_sqlite3.dll" % self.name: b"x"})))

    def test_the_linux_package_has_the_flatpak_and_install_sh(self):
        flatpak = os.path.join(self.folder, "linux-x86_64-END-Editor.flatpak")
        with open(flatpak, "wb") as stream:
            stream.write(b"flatpak")
        result = self.run_script("editor-linux", "--flatpak", flatpak, "--out", self.out)
        self.assertEqual(result.returncode, 0, result.stderr + result.stdout)
        with tarfile.open(os.path.join(self.out, "%s-linux-x86_64.tar.gz" % self.name)) as archive:
            names = set(archive.getnames())
            install = archive.extractfile("%s/install.sh" % self.name).read().decode()
            mode = archive.getmember("%s/install.sh" % self.name).mode
        for entry in ("%s.flatpak" % self.name, "install.sh", "README.txt", "VERSION.txt", "LICENSE.txt"):
            self.assertIn("%s/%s" % (self.name, entry), names)
        self.assertIn('flatpak --user install -y "${HERE}/%s.flatpak"' % self.name, install)
        self.assertTrue(mode & 0o100)

    def test_the_linux_download_has_both_flatpaks_and_one_install_sh(self):
        version = package_release.end_version()
        flatpaks = []
        for name in ("linux-x86_64-END.flatpak", "linux-x86_64-END-Editor.flatpak"):
            flatpaks.append(os.path.join(self.folder, name))
            with open(flatpaks[-1], "wb") as stream:
                stream.write(b"flatpak")
        result = self.run_script("linux", "--flatpak", flatpaks[0], "--editor-flatpak", flatpaks[1], "--out", self.out)
        self.assertEqual(result.returncode, 0, result.stderr + result.stdout)
        name = "END-%s" % version
        with tarfile.open(os.path.join(self.out, "%s-linux-x86_64.tar.gz" % name)) as archive:
            names = set(archive.getnames())
            install = archive.extractfile("%s/install.sh" % name).read().decode()
        for entry in ("Game/END-%s.flatpak" % version, "Editor/END-Editor-%s.flatpak" % version, "install.sh",
                      "README.txt", "VERSION.txt", "LICENSE.txt"):
            self.assertIn("%s/%s" % (name, entry), names)
        self.assertIn('flatpak --user install -y "${HERE}/Game/END-%s.flatpak"' % version, install)
        self.assertIn('flatpak --user install -y "${HERE}/Editor/END-Editor-%s.flatpak"' % version, install)

    def test_the_site_and_the_sums_take_editor_names(self):
        self.assertTrue(package_release.is_editor_package("dist/END-Editor-0.1.3-windows-x64.zip"))
        self.assertFalse(package_release.is_editor_package("dist/END-0.1.3-windows-x86.zip"))


class WindowsIconTest(unittest.TestCase):
    def test_the_resources_come_back_as_they_went_in(self):
        resources = {(3, 1): b"one", (3, 2): b"two!", (14, 102): b"group", (24, 1): b"<manifest/>"}
        self.assertEqual(package_release.windows_resources(portable_executable(resources)), resources)

    def test_the_icon_is_the_ico_image_for_image(self):
        images = package_release.windows_icon_images(fake_game_exe())
        self.assertEqual(images, package_release.ico_images(end_icon()))
        self.assertIsNone(package_release.windows_icon_problem(fake_game_exe()))

    def test_end_ico_has_every_size_windows_asks_for(self):
        sizes = {(width or 256, height or 256) for width, height, _, _ in package_release.ico_images(end_icon())}
        for size in (16, 24, 32, 48, 64, 128, 256):
            self.assertIn((size, size), sizes)

    def test_the_rc_file_takes_end_ico(self):
        with open(os.path.join(package_release.ROOT, "GeneralsMD", "Code", "Main", "RTS.RC"), encoding="latin-1") as stream:
            text = stream.read()
        self.assertRegex(text, r'IDI_ApplicationIcon\s+ICON\s+DISCARDABLE\s+"end-game.ico"')

    def test_exe_icon_command(self):
        with tempfile.TemporaryDirectory() as folder:
            exe = os.path.join(folder, "END.exe")
            for binary, code in ((fake_game_exe(), 0), (fake_game_exe(icon=other_icon()), 1)):
                with open(exe, "wb") as stream:
                    stream.write(binary)
                result = subprocess.run([sys.executable, "-I", os.path.join(package_release.HERE, "package_release.py"),
                                         "exe-icon", exe], capture_output=True, text=True)
                self.assertEqual(result.returncode, code, result.stderr + result.stdout)


class MacosIconTest(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.app = os.path.join(self.temporary.name, "END.app")
        os.makedirs(os.path.join(self.app, "Contents", "Resources"))

    def tearDown(self):
        self.temporary.cleanup()

    def write_app(self, icon_name, icon_bytes=None):
        with open(os.path.join(self.app, "Contents", "Info.plist"), "wb") as stream:
            plistlib.dump({"CFBundleIconFile": icon_name} if icon_name else {}, stream)
        if icon_bytes is not None:
            with open(os.path.join(self.app, "Contents", "Resources", icon_bytes[0]), "wb") as stream:
                stream.write(icon_bytes[1])

    def test_end_icns(self):
        self.write_app("end-game.icns")
        shutil.copy2(package_release.GAME_ICON_MACOS, os.path.join(self.app, "Contents", "Resources"))
        self.assertIsNone(package_release.macos_icon_problem(self.app))

    def test_the_name_without_extension_is_the_icns(self):
        self.write_app("end-game")
        shutil.copy2(package_release.GAME_ICON_MACOS, os.path.join(self.app, "Contents", "Resources"))
        self.assertIsNone(package_release.macos_icon_problem(self.app))

    def test_the_generalsx_icon_is_refused(self):
        self.write_app("generalsx-zh_icon.png", ("generalsx-zh_icon.png", b"\x89PNG GeneralsX"))
        self.assertIn("is not END's", package_release.macos_icon_problem(self.app))

    def test_a_missing_icon_is_refused(self):
        self.write_app("end-game.icns")
        self.assertIn("has no end-game.icns", package_release.macos_icon_problem(self.app))
        self.write_app(None)
        self.assertIn("names no icon", package_release.macos_icon_problem(self.app))

    def test_the_bundle_script_installs_end_icns(self):
        with open(os.path.join(package_release.ROOT, "scripts", "build", "macos", "bundle-macos-zh.sh"), encoding="utf-8") as stream:
            script = stream.read()
        self.assertIn("<key>CFBundleIconFile</key>\n    <string>end-game.icns</string>", script)
        self.assertIn('cp "${PROJECT_ROOT}/assets/end-game/end-game.icns" "${RESOURCES_DIR}/"', script)
        self.assertNotIn("generalsx-zh_icon", script)


class MacosMinimumTest(unittest.TestCase):
    """The oldest macOS of END.app: each macOS preset and its vcpkg triplet aim at the same macOS."""

    def read(self, *path):
        with open(os.path.join(package_release.ROOT, *path), encoding="utf-8") as stream:
            return stream.read()

    def preset_target(self, name):
        """CMAKE_OSX_DEPLOYMENT_TARGET of a configure preset, from itself or the presets it inherits."""
        presets = {preset["name"]: preset for preset in json.loads(self.read("CMakePresets.json"))["configurePresets"]}
        preset = presets[name]
        while "CMAKE_OSX_DEPLOYMENT_TARGET" not in preset.get("cacheVariables", {}):
            preset = presets[preset["inherits"]]
        return preset["cacheVariables"]["CMAKE_OSX_DEPLOYMENT_TARGET"]

    def triplet_target(self, triplet):
        script = self.read("cmake", "triplets", triplet + ".cmake")
        return re.search(r'set\(VCPKG_OSX_DEPLOYMENT_TARGET "([0-9.]+)"\)', script).group(1)

    def test_the_names(self):
        self.assertEqual(package_release.macos_name((10, 15)), "macOS 10.15 Catalina")
        self.assertEqual(package_release.macos_name((14, 0)), "macOS 14 Sonoma")
        self.assertEqual(package_release.macos_name((14, 4)), "macOS 14.4")
        self.assertEqual(package_release.macos_name((16, 0)), "macOS 16")

    def test_an_intel_app_built_for_catalina_says_catalina(self):
        with unittest.mock.patch.object(package_release, "macos_minimums", return_value={"END": (10, 15), "libz": (10, 13)}):
            self.assertEqual(package_release.macos_minimum("END.app"), (10, 15))
        with unittest.mock.patch.object(package_release, "macos_minimums", return_value={"END": (10, 15), "libMoltenVK": (12, 0)}):
            self.assertEqual(package_release.macos_minimum("END.app"), (12, 0))

    def test_the_presets_and_triplets_agree(self):
        self.assertEqual(self.preset_target("macos-vulkan-x64"), self.triplet_target("x64-osx"))
        self.assertEqual(self.preset_target("macos-vulkan"), self.triplet_target("arm64-osx"))

    def test_the_bundle_takes_the_minimum_from_the_build_folder(self):
        script = self.read("scripts", "build", "macos", "bundle-macos-zh.sh")
        self.assertIn("sed -n 's/^CMAKE_OSX_DEPLOYMENT_TARGET:[A-Z]*=//p' \"${BUILD_DIR}/CMakeCache.txt\"", script)
        self.assertIn("<key>LSMinimumSystemVersion</key>\n    <string>${MACOS_MINIMUM}</string>", script)


class LinuxIconTest(unittest.TestCase):
    def test_the_flatpak_installs_every_size_of_end_icon(self):
        with open(os.path.join(package_release.ROOT, "flatpak", "studio.fnc.END.yml"), encoding="utf-8") as stream:
            manifest = stream.read()
        with open(os.path.join(package_release.ROOT, "flatpak", "studio.fnc.END.desktop"), encoding="utf-8") as stream:
            self.assertIn("\nIcon=studio.fnc.END\n", stream.read())
        hicolor = os.path.join(package_release.ROOT, "assets", "end-game", "hicolor")
        sizes = sorted(int(name[len("end-game-"):-len(".png")]) for name in os.listdir(hicolor))
        self.assertEqual(sizes, [16, 24, 32, 48, 64, 128, 256, 512])
        for size in sizes:
            with open(os.path.join(hicolor, "end-game-%d.png" % size), "rb") as stream:
                header = stream.read(24)
            self.assertEqual(header[:8], b"\x89PNG\r\n\x1a\n")
            self.assertEqual(struct.unpack(">II", header[16:24]), (size, size))
        self.assertIn("assets/end-game/hicolor/end-game-${size}.png", manifest)
        self.assertIn("/app/share/icons/hicolor/${size}x${size}/apps/studio.fnc.END.png", manifest)
        self.assertNotIn("generalsx-zh_icon_512.png /app/share/icons/hicolor/512x512/apps/studio.fnc.END.png", manifest)


class MacosAppIconTest(unittest.TestCase):
    """macos-sign refuses an app without its icon: END Editor.app carries Editor/icons/end-editor.icns."""

    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.app = os.path.join(self.temporary.name, "END Editor.app")
        os.makedirs(os.path.join(self.app, "Contents", "Resources"))

    def tearDown(self):
        self.temporary.cleanup()

    def bundle(self, plist, icon=None):
        with open(os.path.join(self.app, "Contents", "Info.plist"), "wb") as stream:
            plistlib.dump(plist, stream)
        if icon is not None:
            with open(os.path.join(self.app, "Contents", "Resources", "end-editor.icns"), "wb") as stream:
                stream.write(icon)

    def refusal(self):
        with self.assertRaises(SystemExit) as refused:
            package_release.check_app_icon(self.app)
        return str(refused.exception.code)

    def test_the_editor_bundle_as_build_sh_makes_it_has_its_icon(self):
        # Editor/macos/build.sh copies end-editor.icns into Contents/Resources and names it in Info.plist.
        with open(EDITOR_ICNS, "rb") as stream:
            self.bundle({"CFBundleExecutable": "END Editor", "CFBundleIconFile": "end-editor"}, stream.read())
        package_release.check_app_icon(self.app)

    def test_the_icon_named_with_its_extension_is_found(self):
        self.bundle({"CFBundleIconFile": "end-editor.icns"}, b"icns\0\0\0\x08")
        package_release.check_app_icon(self.app)

    def test_no_icon_named_is_refused(self):
        self.bundle({"CFBundleExecutable": "END Editor"}, b"icns\0\0\0\x08")
        self.assertIn("no CFBundleIconFile", self.refusal())

    def test_a_missing_icon_file_is_refused(self):
        self.bundle({"CFBundleIconFile": "end-editor"})
        self.assertIn("is missing", self.refusal())

    def test_a_file_that_is_no_icns_is_refused(self):
        self.bundle({"CFBundleIconFile": "end-editor"}, b"\x89PNG")
        self.assertIn("not an .icns file", self.refusal())

    def test_macos_sign_refuses_before_signing(self):
        self.bundle({"CFBundleExecutable": "END Editor"})
        result = subprocess.run([sys.executable, "-I", os.path.join(package_release.HERE, "package_release.py"),
                                 "macos-sign", self.app], capture_output=True, text=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("has no icon", result.stderr)


if __name__ == "__main__":
    unittest.main()
