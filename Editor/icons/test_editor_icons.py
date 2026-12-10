#!/usr/bin/env python3
"""The END Editor's icon (Editor/icons: the blueprint with the END shield and the yellow pencil) on its three systems.

    python3 -I Editor/icons/test_editor_icons.py                 # the repository's files
    python3 -I Editor/icons/test_editor_icons.py --exe <END Editor.exe> [--extract <out.ico>]

The first form checks that every client takes the editor's icon from here: the macOS app (build.sh puts
end-editor.icns in the bundle and names it in Info.plist), the Windows app (EndEditor.csproj's ApplicationIcon and the
window's Icon) and the Linux Flatpak (the desktop file's Icon, the hicolor PNGs the manifest installs, the window's
default icon name). The second reads the icon out of a built END Editor.exe and checks it is end-editor.ico, image for
image; --extract also writes it as an .ico to look at.
"""
import os
import re
import struct
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
APP_ID = "studio.fnc.END.Editor"
ICO = os.path.join(HERE, "end-editor.ico")
ICNS = os.path.join(HERE, "end-editor.icns")
HICOLOR_SIZES = (16, 24, 32, 48, 64, 128, 256, 512)


def read(path, mode="r"):
    with open(os.path.join(ROOT, path), mode) as file:
        return file.read()


def ico_images(data):
    """{(width, height): image bytes} of an .ico file (a width or height of 0 in the directory is 256)."""
    reserved, kind, count = struct.unpack_from("<HHH", data, 0)
    if reserved != 0 or kind != 1:
        raise ValueError("not an .ico file")
    images = {}
    for index in range(count):
        width, height, _, _, _, _, size, offset = struct.unpack_from("<BBBBHHII", data, 6 + 16 * index)
        images[(width or 256, height or 256)] = data[offset:offset + size]
    return images


def icns_types(data):
    """The element types of an .icns file."""
    if data[:4] != b"icns" or struct.unpack_from(">I", data, 4)[0] != len(data):
        raise ValueError("not an .icns file")
    types, at = [], 8
    while at < len(data):
        kind, size = struct.unpack_from(">4sI", data, at)
        types.append(kind.decode("ascii"))
        at += size
    return types


def png_size(data):
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("not a PNG file")
    return struct.unpack_from(">II", data, 16)


def exe_icon(data):
    """The first icon group (RT_GROUP_ICON) of a Windows executable, as the bytes of an .ico file."""
    if data[:2] != b"MZ":
        raise ValueError("not a Windows executable")
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe:pe + 4] != b"PE\0\0":
        raise ValueError("not a PE file")
    sections, optional_size = struct.unpack_from("<H", data, pe + 6)[0], struct.unpack_from("<H", data, pe + 20)[0]
    optional = pe + 24
    directories = optional + (96 if struct.unpack_from("<H", data, optional)[0] == 0x10B else 112)
    resource_rva = struct.unpack_from("<I", data, directories + 8 * 2)[0]
    if resource_rva == 0:
        raise ValueError("the executable has no resources")
    table = []
    for index in range(sections):
        _, virtual_address, raw_size, raw_pointer = struct.unpack_from("<IIII", data, optional + optional_size + 40 * index + 8)
        table.append((virtual_address, raw_size, raw_pointer))

    def offset_of(rva):
        for virtual_address, raw_size, raw_pointer in table:
            if virtual_address <= rva < virtual_address + raw_size:
                return rva - virtual_address + raw_pointer
        raise ValueError("RVA 0x%x is in no section" % rva)

    base = offset_of(resource_rva)

    def entries(directory):
        named, ids = struct.unpack_from("<HH", data, base + directory + 12)
        for index in range(named + ids):
            name, target = struct.unpack_from("<II", data, base + directory + 16 + 8 * index)
            yield name, target

    def leaf(target):
        # A type's entry leads to its names, a name's to its languages: the first language's data.
        while target & 0x80000000:
            target = next(entries(target & 0x7FFFFFFF))[1]
        rva, size = struct.unpack_from("<II", data, base + target)
        start = offset_of(rva)
        return data[start:start + size]

    by_type = {name: target for name, target in entries(0)}
    if 14 not in by_type or 3 not in by_type:
        raise ValueError("the executable has no icon")
    icons = {name: target for name, target in entries(by_type[14] & 0x7FFFFFFF)}
    group = leaf(next(iter(icons.values())))
    images = {name: target for name, target in entries(by_type[3] & 0x7FFFFFFF)}
    count = struct.unpack_from("<H", group, 4)[0]
    header, bodies = struct.pack("<HHH", 0, 1, count), []
    offset = 6 + 16 * count
    for index in range(count):
        width, height, colors, reserved, planes, bits, size, identifier = struct.unpack_from("<BBBBHHIH", group, 6 + 14 * index)
        body = leaf(images[identifier])
        header += struct.pack("<BBBBHHII", width, height, colors, reserved, planes, bits, len(body), offset)
        bodies.append(body)
        offset += len(body)
    return header + b"".join(bodies)


class IconFilesTest(unittest.TestCase):
    def test_the_ico_has_every_windows_size(self):
        images = ico_images(read(ICO, "rb"))
        for size in (16, 24, 32, 48, 64, 128, 256):
            self.assertIn((size, size), images)

    def test_the_icns_has_the_retina_sizes(self):
        types = icns_types(read(ICNS, "rb"))
        for kind in ("ic04", "ic05", "ic07", "ic08", "ic09", "ic10", "ic11", "ic12", "ic13", "ic14"):  # 16 to 512 at 1x and 2x
            self.assertIn(kind, types)

    def test_the_hicolor_pngs_are_their_sizes(self):
        for size in HICOLOR_SIZES:
            self.assertEqual(png_size(read(os.path.join(HERE, "hicolor", "end-editor-%d.png" % size), "rb")), (size, size))


class MacosTest(unittest.TestCase):
    def test_the_app_bundle_carries_the_icns_and_names_it(self):
        build = read("Editor/macos/build.sh")
        self.assertIn('"$HERE/../icons/end-editor.icns" "$APP/Contents/Resources/end-editor.icns"', build)
        self.assertIn("<key>CFBundleIconFile</key><string>end-editor</string>", build)


class WindowsTest(unittest.TestCase):
    def test_the_exe_icon_is_the_editors_ico(self):
        project = read("Editor/windows/EndEditor/EndEditor.csproj")
        icon = re.search(r"<ApplicationIcon>(.*?)</ApplicationIcon>", project)
        self.assertIsNotNone(icon)
        path = os.path.normpath(os.path.join(ROOT, "Editor/windows/EndEditor", icon.group(1).replace("\\", "/")))
        self.assertEqual(path, ICO)

    def test_the_window_shows_the_ico(self):
        project = read("Editor/windows/EndEditor/EndEditor.csproj")
        self.assertIn('<Resource Include="..\\..\\icons\\end-editor.ico" Link="end-editor.ico" />', project)
        self.assertIn('Icon = System.Windows.Media.Imaging.BitmapFrame.Create(new Uri("pack://application:,,,/end-editor.ico"));',
                      read("Editor/windows/EndEditor/MainWindow.cs"))


class LinuxTest(unittest.TestCase):
    def test_the_desktop_file_names_the_app_id_icon(self):
        self.assertIn("\nIcon=%s\n" % APP_ID, read("flatpak/%s.desktop" % APP_ID))

    def test_the_flatpak_installs_every_hicolor_size(self):
        manifest = read("flatpak/%s.yml" % APP_ID)
        for size in HICOLOR_SIZES:
            self.assertIn("install -Dm644 Editor/icons/hicolor/end-editor-%d.png /app/share/icons/hicolor/%dx%d/apps/%s.png"
                          % (size, size, size, APP_ID), manifest)
        # Not the game's icon any more.
        self.assertNotIn("generalsx", manifest)

    def test_the_window_icon_is_the_app_id(self):
        main = read("Editor/linux/src/main.cpp")
        self.assertIn('Gtk::Window::set_default_icon_name("%s");' % APP_ID, main)


def check_exe(exe, extract):
    with open(exe, "rb") as file:
        icon = exe_icon(file.read())
    if extract:
        with open(extract, "wb") as file:
            file.write(icon)
    expected = ico_images(read(ICO, "rb"))
    if ico_images(icon) != expected:
        sys.exit("%s: its icon is not Editor/icons/end-editor.ico" % exe)
    print("%s: end-editor.ico, %d images" % (exe, len(expected)))


if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "--exe":
        check_exe(sys.argv[2], sys.argv[4] if len(sys.argv) > 4 and sys.argv[3] == "--extract" else None)
    else:
        unittest.main()
