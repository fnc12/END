#!/usr/bin/env python3
"""Tests of build_site.py: python3 -I website/test_build_site.py"""

import html
import html.parser
import importlib.util
import json
import os
import sqlite3
import struct
import subprocess
import sys
import tempfile
import re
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

    def build_maps(self, *map_names):
        arguments = []
        for map_name in map_names:
            map_path = os.path.join(self.folder.name, map_name)
            write_endmap(map_path)
            arguments += ["--map", map_path]
        return subprocess.run([sys.executable, "-I", BUILD_SITE, "--version", "0.1.0", "--out", self.out,
                               "--no-avatars"] + arguments, capture_output=True, text=True)

    def page(self, *parts):
        with open(os.path.join(self.out, *parts), encoding="utf-8") as stream:
            return stream.read()

    def test_pripyat_has_its_download_card_and_its_map_page_with_its_author(self):
        result = self.build_maps(MAP_SOURCE, "Pripyat V3.endmap", "Bay of Pigs.endmap")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("map      ready  Straight to Hormuz.endmap", result.stdout)
        self.assertIn("pripyat  ready  Pripyat V3.endmap", result.stdout)
        self.assertIn("page     ready  map/fnc12/pripyat-v3/", result.stdout)
        sums = self.page("download", "files", "END-0.1.0-SHA256SUMS.txt")
        self.assertIn("  Straight to Hormuz.endmap\n", sums)
        self.assertIn("  Pripyat V3.endmap\n", sums)
        folder = os.path.join(self.out, "map", "fnc12", "pripyat-v3")
        with open(os.path.join(folder, "map.json"), encoding="utf-8") as stream:
            manifest = json.load(stream)
        self.assertEqual((manifest["file"], manifest["install_name"]), ("pripyat-v3.endmap", "Pripyat V3"))
        self.assertTrue(os.path.isfile(os.path.join(folder, "pripyat-v3.endmap")))
        for page, author, hormuz_author in ((("map", "fnc12", "pripyat-v3", "index.html"), "Map by belzebubukas", "Map by fnc12"),
                                            (("ru", "map", "fnc12", "pripyat-v3", "index.html"), "Автор карты: belzebubukas",
                                             "Автор карты: fnc12")):
            text = self.page(*page)
            self.assertIn(author, text)
            self.assertIn('href="endrts://map/fnc12/pripyat-v3"', text)
            self.assertIn("data-open-fallback hidden", text)
            self.assertIn('src="/map-open.js', text)
            hormuz = self.page(*(page[:-2] + ("hormuz", "index.html")))
            self.assertIn(hormuz_author, hormuz)
        for page, prefix in (("download/index.html", ""), ("ru/download/index.html", "/ru")):
            text = self.page(page)
            self.assertIn('href="/download/files/Pripyat%20V3.endmap"', text, page)
            self.assertIn('href="/download/files/Straight%20to%20Hormuz.endmap"', text, page)
            self.assertIn('href="%s/map/fnc12/hormuz/"' % prefix, text, page)
            self.assertIn('href="%s/map/fnc12/pripyat-v3/"' % prefix, text, page)
            self.assertIn('class="card map-card ready"', text, page)
            self.assertNotIn('class="card map-card soon"', text, page)

    def test_bay_of_pigs_has_its_download_card_and_its_map_page(self):
        # 20/12/2026: Bay of Pigs shipped with END 0.1.6 without a page or a card on the download page.
        result = self.build_maps(MAP_SOURCE, "Pripyat V3.endmap", "Bay of Pigs.endmap")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("bay_of_pigs ready  Bay of Pigs.endmap", result.stdout)
        self.assertIn("page     ready  map/fnc12/bay-of-pigs/", result.stdout)
        self.assertIn("  Bay of Pigs.endmap\n", self.page("download", "files", "END-0.1.0-SHA256SUMS.txt"))
        folder = os.path.join(self.out, "map", "fnc12", "bay-of-pigs")
        with open(os.path.join(folder, "map.json"), encoding="utf-8") as stream:
            manifest = json.load(stream)
        self.assertEqual((manifest["file"], manifest["install_name"]), ("bay-of-pigs.endmap", "Bay of Pigs"))
        self.assertTrue(os.path.isfile(os.path.join(folder, "bay-of-pigs.endmap")))
        for page, author in ((("map", "fnc12", "bay-of-pigs", "index.html"), "Map by fnc12"),
                             (("ru", "map", "fnc12", "bay-of-pigs", "index.html"), "Автор карты: fnc12")):
            text = self.page(*page)
            self.assertIn(author, text)
            self.assertIn('href="endrts://map/fnc12/bay-of-pigs"', text)
        for page, prefix in (("download/index.html", ""), ("ru/download/index.html", "/ru")):
            text = self.page(page)
            self.assertIn('href="/download/files/Bay%20of%20Pigs.endmap"', text, page)
            self.assertIn('href="%s/map/fnc12/bay-of-pigs/"' % prefix, text, page)
        # The whole map is square (600 x 600 playable samples); the main picture is the map's middle, 1600 x 900.
        self.assertEqual(build_site.image_size(os.path.join(build_site.SOURCE, "img", "bay-of-pigs-whole-map.jpg")),
                         (1024, 1024))
        self.assertEqual(build_site.image_size(os.path.join(build_site.SOURCE, "img", "bay-of-pigs-centre.jpg")),
                         (1600, 900))

    def test_every_map_picture_has_the_width_and_height_of_its_file(self):
        # 16/12/2026: Pripyat V3, wider than tall, was shown squashed into a square (a 128 x 128 box for its preview).
        result = self.build_maps(MAP_SOURCE, "Pripyat V3.endmap")
        self.assertEqual(result.returncode, 0, result.stderr)
        picture = re.compile(r'<img src="(/img/[^"?]+)(?:\?v=[0-9a-f]+)?" width="(\d+)" height="(\d+)"')
        for page in (("map", "fnc12", "pripyat-v3", "index.html"), ("ru", "map", "fnc12", "pripyat-v3", "index.html"),
                     ("map", "fnc12", "hormuz", "index.html"), ("ru", "map", "fnc12", "hormuz", "index.html"),
                     ("map", "fnc12", "bay-of-pigs", "index.html"), ("ru", "map", "fnc12", "bay-of-pigs", "index.html")):
            text = self.page(*page)
            figures = text[text.index('<div class="map-pictures">'):text.index('<div class="map-actions">')]
            found = picture.findall(figures)
            self.assertEqual(len(found), 2, page)
            self.assertEqual(len(re.findall(r"<img ", figures)), 2, page)
            for link, width, height in found:
                path = os.path.join(build_site.SOURCE, link.lstrip("/"))
                self.assertEqual(build_site.image_size(path), (int(width), int(height)), (page, link))
        # Pripyat V3's whole map is wider than tall, as in the game (260 x 200 playable samples); its main picture is
        # a screenshot of the game.
        whole_map = os.path.join(build_site.SOURCE, "img", "pripyat-whole-map.jpg")
        width, height = build_site.image_size(whole_map)
        self.assertEqual((width, round(width * 200 / 260)), (width, height))
        self.assertGreaterEqual(width, 1024)
        self.assertEqual(build_site.image_size(os.path.join(build_site.SOURCE, "img", "pripyat-city.jpg")), (1600, 900))

    def test_the_map_pictures_keep_their_shape_in_the_stylesheet(self):
        with open(os.path.join(build_site.SOURCE, "style.css"), encoding="utf-8") as stream:
            css = stream.read()
        rules = re.findall(r"\.map-pictures[^{]*\{[^}]*\}", css)
        self.assertTrue(any("object-fit: contain" in rule and "height: auto" in rule for rule in rules), rules)
        for rule in rules:
            self.assertNotIn("aspect-ratio", rule)
            self.assertNotIn("pixelated", rule)

    def test_without_pripyat_its_card_says_coming_soon(self):
        result = self.build_maps(MAP_SOURCE)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("pripyat  soon   Pripyat V3.endmap", result.stdout)
        self.assertIn("bay_of_pigs soon   Bay of Pigs.endmap", result.stdout)
        self.assertIn("page     soon   map/fnc12/bay-of-pigs/", result.stdout)
        self.assertIn("page     soon   map/fnc12/pripyat-v3/", result.stdout)
        self.assertNotIn("Pripyat V3.endmap", self.page("download", "files", "END-0.1.0-SHA256SUMS.txt"))
        self.assertIn('class="card map-card soon"', self.page("download", "index.html"))


sys.path.insert(0, HERE)
import build_site  # noqa: E402


class BuildSiteReleaseTest(unittest.TestCase):
    """The packages of a release folder on the download pages."""

    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.release = os.path.join(self.folder.name, "dist")
        os.makedirs(self.release)
        self.out = os.path.join(self.folder.name, "site")

    def tearDown(self):
        self.folder.cleanup()

    def release_with(self, *names):
        lines = []
        for name in names:
            path = os.path.join(self.release, name)
            with open(path, "wb") as stream:
                stream.write(name.encode() * 1000)
            lines.append("%s  %s\n" % (build_site.sha256_of(path), name))
        with open(os.path.join(self.release, "SHA256SUMS.txt"), "w", encoding="utf-8") as stream:
            stream.writelines(lines)

    def build(self):
        return subprocess.run([sys.executable, "-I", BUILD_SITE, "--version", "0.1.0", "--out", self.out, "--no-avatars",
                               "--release", self.release], capture_output=True, text=True)

    def page(self, name):
        with open(os.path.join(self.out, name), encoding="utf-8") as stream:
            return stream.read()

    def test_a_release_with_the_macos_zip_publishes_the_zip(self):
        # 10/12/2026: END 0.1.0 shipped END-0.1.0-macos-arm64.zip; the site, built for the disk image only, showed
        # macOS as "Coming soon" and publish.sh refused to publish over the zip already on the server.
        self.release_with("END-0.1.0-windows-x86.zip", "END-0.1.0-macos-arm64.zip", "END-0.1.0-linux-x86_64.tar.gz")
        result = self.build()
        self.assertEqual(result.returncode, 0, result.stderr)
        for line in ("windows  ready  END-0.1.0-windows-x86.zip", "macos    ready  END-0.1.0-macos-arm64.zip",
                     "linux    ready  END-0.1.0-linux-x86_64.tar.gz"):
            self.assertIn(line, result.stdout)
        self.assertTrue(os.path.isfile(os.path.join(self.out, "download", "files", "END-0.1.0-macos-arm64.zip")))
        self.assertIn("END-0.1.0-macos-arm64.zip", self.page(os.path.join("download", "files", "END-0.1.0-SHA256SUMS.txt")))
        for page, unsigned in (("download/index.html", "not signed with an Apple Developer ID"),
                               ("ru/download/index.html", "не подписан Apple Developer ID")):
            text = self.page(page)
            self.assertIn('href="/download/files/END-0.1.0-macos-arm64.zip"', text, page)
            self.assertIn(unsigned, text, page)
            self.assertNotIn(".dmg", text, page)

    def test_a_release_with_the_macos_disk_image_publishes_the_disk_image(self):
        self.release_with("END-0.1.0-macos-arm64.dmg")
        result = self.build()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("macos    ready  END-0.1.0-macos-arm64.dmg", result.stdout)
        self.assertIn("windows  soon", result.stdout)
        for page, disk_image in (("download/index.html", "eject the END disk image"),
                                 ("ru/download/index.html", "извлеките образ диска END")):
            text = self.page(page)
            self.assertIn('href="/download/files/END-0.1.0-macos-arm64.dmg"', text, page)
            self.assertIn(disk_image, text, page)
            self.assertNotIn("macos-arm64.zip", text, page)

    def test_the_editor_packages_are_on_the_editor_pages_and_in_the_sums(self):
        editor = ("END-Editor-0.1.0-windows-x64.zip", "END-Editor-0.1.0-macos-arm64.dmg",
                  "END-Editor-0.1.0-linux-x86_64.tar.gz")
        self.release_with("END-0.1.0-windows-x86.zip", *editor)
        result = self.build()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertNotIn("other versions", result.stdout)
        for key, name in zip(("editor_windows", "editor_macos", "editor_linux"), editor):
            self.assertIn("%-8s ready  %s" % (key, name), result.stdout)
            self.assertTrue(os.path.isfile(os.path.join(self.out, "download", "files", name)))
            self.assertIn(name, self.page(os.path.join("download", "files", "END-0.1.0-SHA256SUMS.txt")))
        for page in ("editor/index.html", "ru/editor/index.html"):
            text = self.page(page)
            for name in editor:
                self.assertIn('href="/download/files/%s"' % name, text, page)
            self.assertIn('href="/download/files/END-0.1.0-SHA256SUMS.txt"', text, page)
            self.assertNotIn("build-the-editor\">build the editor from source", text, page)

    def test_without_editor_packages_the_editor_pages_say_coming_soon_and_how_to_build(self):
        self.release_with("END-0.1.0-windows-x86.zip")
        result = self.build()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("editor_windows soon", result.stdout)
        for page, build in (("editor/index.html", "build the editor from source"),
                            ("ru/editor/index.html", "собрать из исходников")):
            text = self.page(page)
            self.assertIn('class="card soon"', text, page)
            self.assertNotIn('class="card ready"', text, page)
            self.assertIn(build, text, page)

    def test_a_release_with_both_macos_packages_stops_the_build(self):
        self.release_with("END-0.1.0-macos-arm64.dmg", "END-0.1.0-macos-arm64.zip")
        result = self.build()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("a release has one macos package", result.stderr)




class BuildSiteEditorShotsTest(unittest.TestCase):
    def test_if_blocks_take_the_part_their_flag_says(self):
        fields = {"editor.linux.ready": "yes", "editor.macos.ready": "no"}
        text = "{{if editor.linux.ready}}L{{else}}soon{{end}} {{if editor.macos.ready}}M{{else}}soon{{end}} " \
               "{{if editor.macos.ready}}only{{end}}."
        self.assertEqual(build_site.render(text, fields, "test"), "L soon .")

    def test_an_unknown_flag_stops_the_build(self):
        with self.assertRaises(SystemExit):
            build_site.render("{{if editor.amiga.ready}}A{{end}}", {}, "test")

    def test_the_screenshots_in_the_repository_have_the_pictures_size(self):
        fields = {}
        build_site.editor_shots(fields)
        for system in build_site.EDITOR_SYSTEMS:
            self.assertIn(fields["editor.%s.ready" % system], ("yes", "no"))
        for name in os.listdir(os.path.join(build_site.SOURCE, build_site.EDITOR_SHOTS)):
            path = os.path.join(build_site.SOURCE, build_site.EDITOR_SHOTS, name)
            if name.startswith("triggers-"):
                continue
            self.assertEqual(build_site.webp_size(path), build_site.EDITOR_SHOT_SIZE, name)

    def test_the_trigger_slideshow_has_its_four_pictures_of_one_size(self):
        fields = {}
        build_site.editor_shots(fields)
        size = (int(fields["editor.triggers.width"]), int(fields["editor.triggers.height"]))
        self.assertEqual(size[0], build_site.EDITOR_TRIGGER_WIDTH)
        for view in build_site.EDITOR_TRIGGER_VIEWS:
            for theme in build_site.EDITOR_THEMES:
                path = os.path.join(build_site.SOURCE, build_site.EDITOR_SHOTS, "%s-%s.webp" % (view, theme))
                self.assertEqual(build_site.webp_size(path), size, path)



def mean_luma(path):
    """The mean luma (0..255) of a WebP picture: its Y plane, decoded by dwebp (libwebp) or else by Pillow."""
    import shutil as shell_tools
    dwebp = shell_tools.which("dwebp")
    if dwebp:
        data = subprocess.run([dwebp, "-quiet", "-pgm", path, "-o", "-"], check=True, capture_output=True).stdout
        # dwebp's -pgm: "P5 <width> <height + chroma rows> 255", then the Y plane (width x height) and U, V.
        header = data.split(b"\n", 3)
        width = int(header[1].split()[0])
        luma = data[len(b"\n".join(header[:3])) + 1:]
        size = build_site.webp_size(path)
        plane = luma[:width * size[1]]
        return sum(plane) / len(plane)
    try:
        from PIL import Image
    except ImportError:
        raise AssertionError("decoding WebP needs dwebp (apt install webp, brew install webp) or Pillow")
    with Image.open(path) as image:
        histogram = image.convert("L").histogram()
    return sum(level * count for level, count in enumerate(histogram)) / sum(histogram)


class BuildSiteScreenshotThemesTest(unittest.TestCase):
    def test_every_dark_picture_is_dark_and_its_light_pair_light(self):
        # 10/12/2026: endrts.com served a light screenshot as windows-dark.webp (mean luma 159, the light one's), so
        # the pictures switched between light and dark while a visitor went through the systems.
        pairs = 0
        for directory, _, names in os.walk(os.path.join(build_site.SOURCE, "img")):
            for name in sorted(names):
                if not name.endswith("-dark.webp"):
                    continue
                dark = os.path.join(directory, name)
                light = os.path.join(directory, name[:-len("-dark.webp")] + "-light.webp")
                self.assertTrue(os.path.isfile(light), "%s has no light pair" % dark)
                dark_luma, light_luma = mean_luma(dark), mean_luma(light)
                self.assertLess(dark_luma, 100, "%s is not dark: mean luma %.0f" % (name, dark_luma))
                self.assertGreater(light_luma, 100, "%s is not light: mean luma %.0f" % (os.path.basename(light), light_luma))
                self.assertGreater(light_luma - dark_luma, 40, "%s: %.0f, its light pair %.0f" % (name, dark_luma, light_luma))
                pairs += 1
        self.assertGreaterEqual(pairs, 5)
        for directory, _, names in os.walk(os.path.join(build_site.SOURCE, "img")):
            for name in names:
                if name.endswith("-light.webp"):
                    self.assertTrue(os.path.isfile(os.path.join(directory, name[:-len("-light.webp")] + "-dark.webp")), name)


class Tags(html.parser.HTMLParser):
    """Every start tag of a page as (tag, {attribute: value}), with the text of <script> elements."""

    def __init__(self, text):
        super().__init__(convert_charrefs=True)
        self.tags = []
        self.script_text = []
        self._in_script = False
        self.feed(text)

    def handle_starttag(self, tag, attributes):
        self.tags.append((tag, dict(attributes)))
        self._in_script = tag == "script"

    def handle_startendtag(self, tag, attributes):
        self.tags.append((tag, dict(attributes)))

    def handle_endtag(self, tag):
        if tag == "script":
            self._in_script = False

    def handle_data(self, data):
        if self._in_script and data.strip():
            self.script_text.append(data)

    def all(self, tag):
        return [attributes for name, attributes in self.tags if name == tag]


class Tree(html.parser.HTMLParser):
    """Every start tag of a page as (tag, {attribute: value}, [its open ancestors' (tag, attributes)])."""

    VOID = {"area", "base", "br", "col", "embed", "hr", "img", "input", "link", "meta", "source", "track", "wbr"}

    def __init__(self, text):
        super().__init__(convert_charrefs=True)
        self.elements = []
        self.stack = []
        self.feed(text)

    def handle_starttag(self, tag, attributes):
        element = (tag, dict(attributes), list(self.stack))
        self.elements.append(element)
        if tag not in self.VOID:
            self.stack.append(element)

    def handle_startendtag(self, tag, attributes):
        self.elements.append((tag, dict(attributes), list(self.stack)))

    def handle_endtag(self, tag):
        for index in range(len(self.stack) - 1, -1, -1):
            if self.stack[index][0] == tag:
                del self.stack[index:]
                break

    def inside(self, block):
        """The elements inside `block` (an element of self.elements)."""
        return [element for element in self.elements if any(ancestor is block for ancestor in element[2])]


class BuildSiteLatestJsonTest(unittest.TestCase):
    """download/latest.json, which the game's update check reads (the engine's Common/UpdateCheck.h)."""

    def latest(self, version):
        with tempfile.TemporaryDirectory() as folder:
            out = os.path.join(folder, "site")
            result = subprocess.run([sys.executable, "-I", BUILD_SITE, "--version", version, "--out", out,
                                     "--no-avatars"], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            with open(os.path.join(out, "download", "latest.json"), encoding="utf-8") as stream:
                return json.load(stream)

    def test_a_release_gets_its_commit_and_date_from_its_changelog_section(self):
        self.assertEqual(self.latest("0.1.4"), {"version": "0.1.4", "url": "https://endrts.com/download/",
                                                "commit": "48c101a16", "date": "2026-12-15"})

    def test_a_release_without_a_commits_link_has_only_its_date(self):
        self.assertEqual(self.latest("0.1.0"), {"version": "0.1.0", "url": "https://endrts.com/download/",
                                                "date": "2026-12-10"})

    def test_a_version_without_a_changelog_section_has_only_its_version_and_link(self):
        self.assertEqual(self.latest("9.9.9"), {"version": "9.9.9", "url": "https://endrts.com/download/"})


class BuiltSiteTest(unittest.TestCase):
    """The pages as build_site.py writes them (without files or avatars)."""

    @classmethod
    def setUpClass(cls):
        cls.folder = tempfile.TemporaryDirectory()
        cls.out = os.path.join(cls.folder.name, "site")
        result = subprocess.run([sys.executable, "-I", BUILD_SITE, "--version", "0.1.0", "--out", cls.out,
                                 "--no-avatars"], capture_output=True, text=True)
        if result.returncode != 0:
            raise AssertionError(result.stderr)
        cls.pages = {}
        for directory, _, names in os.walk(cls.out):
            for name in names:
                if name.endswith(".html"):
                    path = os.path.join(directory, name)
                    with open(path, encoding="utf-8") as stream:
                        cls.pages[os.path.relpath(path, cls.out)] = stream.read()

    @classmethod
    def tearDownClass(cls):
        cls.folder.cleanup()

    def test_the_pages_keep_to_the_content_security_policy(self):
        # The server sends default-src 'none' with script-src 'self' and style-src 'self': no inline scripts, styles
        # or event handlers, scripts only as files of the site itself.
        self.assertIn("index.html", self.pages)
        for page, text in self.pages.items():
            parsed = Tags(text)
            self.assertEqual(parsed.script_text, [], page)
            self.assertEqual(parsed.all("style"), [], page)
            for tag, attributes in parsed.tags:
                self.assertNotIn("style", attributes, "%s: <%s style>" % (page, tag))
                handlers = [name for name in attributes if name.startswith("on")]
                self.assertEqual(handlers, [], "%s: <%s %s>" % (page, tag, handlers))
            for script in parsed.all("script"):
                source = script.get("src", "")
                self.assertTrue(source.startswith("/") and not source.startswith("//"), "%s: %s" % (page, source))
                self.assertTrue(os.path.isfile(os.path.join(self.out, source.split("?")[0].lstrip("/"))), "%s: %s" % (page, source))

    def test_outbound_links_go_through_the_counted_go_addresses(self):
        # The server answers /go/<name> with a 302 and counts the click (end-server deploy/Caddyfile); deeper
        # GitHub links (a file, a compare) stay direct.
        go_links = set()
        for page, text in self.pages.items():
            for anchor in Tags(text).all("a"):
                href = anchor.get("href", "")
                self.assertFalse(href.startswith("https://www.patreon.com"), "%s: %s" % (page, href))
                self.assertFalse(href.startswith("https://discord.gg"), "%s: %s" % (page, href))
                self.assertNotIn(href.rstrip("/"), ("https://github.com/fnc12/END", "http://github.com/fnc12/END"),
                                 page)
                if href.startswith("/go/"):
                    go_links.add(href)
        self.assertEqual(go_links, {"/go/" + name for name, _ in load_build_site().SOCIAL_LINKS})

    def test_every_page_links_every_social_page_with_its_icon(self):
        # The row of {{socials}}: every page (the 404 page and the map pages too) links all of them, each with
        # its own icon from the site.
        expected = [("/go/" + name, "/img/social/%s.svg" % name, label) for name, label in load_build_site().SOCIAL_LINKS]
        for page, text in self.pages.items():
            row = text[text.index('<ul class="socials">'):]
            row = row[:row.index("</ul>")]
            found = []
            for item in row.split("<li>")[1:]:
                anchor = Tags(item).all("a")[0]
                image = Tags(item).all("img")[0]
                label = item[item.index(">", item.index("<img")) + 1:item.index("</a>")]
                found.append((anchor["href"], image["src"].split("?")[0], label))
                self.assertTrue(os.path.isfile(os.path.join(self.out, image["src"].split("?")[0].lstrip("/"))),
                                "%s: %s" % (page, image["src"]))
            self.assertEqual(found, expected, page)

    def test_every_page_shows_the_shield_icon(self):
        # Browsers, Google and YouTube's link cards take the icon from these links; the files must be on the site.
        for page, text in self.pages.items():
            links = [attributes for tag, attributes in Tags(text).tags
                     if tag == "link" and attributes.get("rel") in ("icon", "apple-touch-icon")]
            self.assertEqual(sorted(link["href"].split("?")[0] for link in links),
                             ["/apple-touch-icon.png", "/favicon-96.png", "/favicon.ico"], page)
            for link in links:
                self.assertTrue(os.path.isfile(os.path.join(self.out, link["href"].split("?")[0].lstrip("/"))), "%s: %s" % (page, link))

    def test_stylesheets_scripts_and_pictures_carry_the_hash_of_their_file(self):
        # A browser that kept an old style.css showed the new page unstyled, and one that kept the old light
        # windows-dark.webp showed it under Dark (Brave, 10.12): every link to a stylesheet, script or picture names
        # the file's content, so a changed file is a new address.
        import hashlib
        import re
        linked = 0
        for page, text in self.pages.items():
            for path in re.findall(r'(?:href|src|srcset)="/([^"?]+\.(?:css|js|webp|png|jpg|jpeg|svg|ico|gif))"', text):
                self.assertFalse(os.path.isfile(os.path.join(self.out, path)), "%s: /%s has no ?v=" % (page, path))
            for path, version in re.findall(r'(?:href|src|srcset)="/([^"?]+\.(?:css|js|webp|png|jpg|jpeg|svg|ico|gif))'
                                            r'\?v=([0-9a-f]+)"', text):
                with open(os.path.join(self.out, path), "rb") as stream:
                    self.assertEqual(version, hashlib.sha256(stream.read()).hexdigest()[:10], "%s: %s" % (page, path))
                linked += 1
        self.assertGreater(linked, 10)

    def test_every_zoomable_screenshot_links_to_its_picture(self):
        # Without the script the link itself opens the picture.
        zoomable = 0
        for page, text in self.pages.items():
            parsed = Tags(text)
            for index, (tag, attributes) in enumerate(parsed.tags):
                if tag != "a" or "data-zoom" not in attributes:
                    continue
                zoomable += 1
                href = attributes["href"]
                self.assertTrue(os.path.isfile(os.path.join(self.out, href.split("?")[0].lstrip("/"))), "%s: %s" % (page, href))
                following = [name for name, _ in parsed.tags[index + 1:index + 4]]
                self.assertIn("img", following, "%s: %s holds no picture" % (page, href))
            if 'data-zoom' in text:
                self.assertRegex(text, r'<script src="/gallery\.js\?v=[0-9a-f]{10}" defer></script>', page)
        self.assertGreater(zoomable, 10)

    def test_the_trigger_slideshow_on_both_home_pages(self):
        fields = {}
        build_site.editor_shots(fields)
        for page in ("index.html", os.path.join("ru", "index.html")):
            text = self.pages[page]
            self.assertIn("data-slides", text, page)
            for view in ("lines", "code"):
                self.assertIn('id="trigger-%s"' % view, text, page)
                self.assertIn('href="#trigger-%s"' % view, text, page)
                for theme in ("light", "dark"):
                    self.assertIn("/img/editor/triggers-%s-%s.webp" % (view, theme), text, page)
            self.assertEqual(text.count('width="%s" height="%s"' % (fields["editor.triggers.width"],
                                                                    fields["editor.triggers.height"])), 2, page)
            # The editor's Play button is drawn in the steps.
            self.assertIn('class="play-key"', text, page)

    def test_every_themed_screenshot_block_has_the_theme_switch(self):
        # The owner, 10/12/2026: a Light / Dark switch at the bottom right of every screenshot block that has themes,
        # the systems' (bottom left) on the same row; shot-theme.js shows it and switches the page's pictures.
        blocks_seen = 0
        for page, text in sorted(self.pages.items()):
            tree = Tree(text)
            themed_sources = [element for element in tree.elements
                              if element[0] == "source" and "prefers-color-scheme" in element[1].get("media", "")]
            blocks = [element for element in tree.elements if "data-theme-shots" in element[1]]
            for tag, attributes, ancestors in themed_sources:
                self.assertIn("data-shot-dark", attributes, "%s: %s" % (page, attributes))
                self.assertTrue(any("data-theme-shots" in ancestor[1] for ancestor in ancestors),
                                "%s: %s is in no data-theme-shots block" % (page, attributes["srcset"]))
            for block in blocks:
                blocks_seen += 1
                inside = tree.inside(block)
                sources = [element for element in inside if element[0] == "source" and "data-shot-dark" in element[1]]
                self.assertTrue(sources, "%s: a themed block without themed pictures" % page)
                for source in sources:
                    dark = source[1]["srcset"].split("?")[0]
                    self.assertTrue(dark.endswith("-dark.webp"), "%s: %s" % (page, dark))
                    picture = source[2][-1]
                    self.assertEqual(picture[0], "picture", "%s: %s" % (page, dark))
                    images = [element for element in tree.inside(picture) if element[0] == "img"]
                    self.assertEqual(len(images), 1, "%s: %s" % (page, dark))
                    light = images[0][1]["src"].split("?")[0]
                    self.assertEqual(light, dark[:-len("-dark.webp")] + "-light.webp", page)
                    for path in (dark, light):
                        self.assertTrue(os.path.isfile(os.path.join(self.out, path.split("?")[0].lstrip("/"))), "%s: %s" % (page, path))
                    link = picture[2][-1]
                    self.assertEqual(link[0], "a", "%s: %s" % (page, dark))
                    self.assertEqual(link[1]["href"], images[0][1]["src"], "%s: without the script the link opens the light picture" % page)
                switches = [element for element in inside if "data-theme-switch" in element[1]]
                self.assertEqual(len(switches), 1, page)
                switch = switches[0]
                self.assertIn("hidden", switch[1], "%s: without the script the switch is hidden" % page)
                self.assertIn("theme-tabs", switch[1].get("class", "").split(), page)
                bar = switch[2][-1]
                self.assertIn("shot-bar", bar[1].get("class", "").split(), "%s: the switch is not in the row" % page)
                row = [element for element in tree.inside(bar) if element[2][-1] is bar]
                self.assertEqual(row[-1], switch, "%s: the switch is not the row's last (right) part" % page)
                self.assertTrue(set(row[0][1].get("class", "").split()) & {"os-tabs", "slides-tabs"}, page)
                buttons = [element for element in tree.inside(switch) if element[0] == "button"]
                self.assertEqual([button[1].get("data-theme") for button in buttons], ["light", "dark"], page)
                for button in buttons:
                    self.assertEqual(button[1].get("type"), "button", page)
            if blocks:
                self.assertRegex(text, r'<script src="/shot-theme\.js\?v=[0-9a-f]{10}" defer></script>', page)
                russian = page.startswith("ru" + os.sep)
                for words in (("Светлая", "Тёмная") if russian else (">Light<", ">Dark<")):
                    self.assertIn(words, text, page)
                # The captions say the switch is there, not "like your system" only.
                self.assertNotIn("like your system.", text, page)
                self.assertNotIn("как у вас в системе.", text, page)
        # The home pages, English and Russian: the systems' block and the trigger slideshow.
        self.assertEqual(blocks_seen, 4)

    def test_the_editor_pages_show_the_trigger_code_colored_like_the_editor(self):
        with open(os.path.join(self.out, "style.css"), encoding="utf-8") as stream:
            css = stream.read()
        for page in ("editor/index.html", "ru/editor/index.html"):
            text = self.pages[page.replace("/", os.sep)]
            blocks = re.findall(r'<pre class="etg"><code>(.*?)</code></pre>', text, re.S)
            self.assertEqual(len(blocks), 1, page)
            kinds = re.findall(r'<span class="etg-([a-z-]+)">([^<]*)</span>', blocks[0])
            self.assertIn(("keyword", "trigger"), kinds, page)
            self.assertIn(("event", "object.did_die"), kinds, page)
            self.assertIn(("condition", "object.is_kind_of"), kinds, page)
            self.assertIn(("function", "event.object"), kinds, page)
            self.assertIn(("variable", "TensionPoints"), kinds, page)
            self.assertIn(("text", '"Units lost"'), kinds, page)
            self.assertIn(("number", "1000"), kinds, page)
            self.assertNotIn("error", [kind for kind, _ in kinds], page)
            # Only spans inside: the code reads the same as before the coloring.
            self.assertNotIn("<", re.sub(r'</?span[^>]*>', "", blocks[0]))
            for kind, _ in kinds:
                self.assertIn(".etg-%s" % kind, css, kind)

    def releases_listed(self, language):
        """The versions on a changelog list page, newest first, as (version, href of its title's link)."""
        page = os.path.join(*([] if language == "en" else ["ru"]) + ["changelog", "index.html"])
        return re.findall(r'<section class="release" id="v([0-9.]+)">\n\t<div class="wrap">\n'
                          r'\t\t<h2><a href="([^"]+)">END \1</a> ', self.pages[page])

    def test_every_release_on_the_changelog_has_its_own_page(self):
        # The owner, 15/12/2026: like GitHub Releases, each release's title on the changelog links to a page of
        # that release only.
        english = self.releases_listed("en")
        self.assertGreaterEqual(len(english), 5)
        self.assertEqual([version for version, _ in english], [version for version, _ in self.releases_listed("ru")])
        for language, prefix in (("en", ""), ("ru", "/ru")):
            listed = self.releases_listed(language)
            list_text = self.pages[os.path.join(*([] if language == "en" else ["ru"]) + ["changelog", "index.html"])]
            self.assertEqual(list_text.count('<section class="release"'), len(listed), language)
            self.assertIn('<link rel="canonical" href="https://endrts.com%s/changelog/">' % prefix, list_text)
            for index, (version, href) in enumerate(listed):
                self.assertEqual(href, "%s/changelog/%s/" % (prefix, version))
                page = os.path.join(href.strip("/"), "index.html").replace("/", os.sep)
                self.assertIn(page, self.pages)
                text = self.pages[page]
                # Only this release: its own section, its title, its changes as on the list.
                self.assertEqual(re.findall(r'<section class="release" id="v([0-9.]+)">', text), [version], page)
                self.assertIn('<h1 class="page-title">END %s</h1>' % version, text, page)
                self.assertRegex(text, r"<title>END %s - [^<]+</title>" % re.escape(version))
                self.assertIn('<link rel="canonical" href="https://endrts.com%s">' % href, text, page)
                changes = re.search(r'id="v%s">\n\t<div class="wrap">\n\t\t<h2>.*?</h2>\n(.*?)\n\t</div>\n</section>'
                                    % re.escape(version), list_text, re.S).group(1).strip("\n")
                self.assertIn(changes, text, page)
                self.assertIn("Commits" if language == "en" else "Коммиты", changes, page)
                anchors = Tags(text).all("a")
                links = {anchor.get("class"): anchor["href"] for anchor in anchors if anchor.get("class")}
                self.assertIn({"href": "%s/changelog/" % prefix}, anchors, page)
                older = listed[index + 1][1] if index + 1 < len(listed) else None
                newer = listed[index - 1][1] if index > 0 else None
                self.assertEqual(links.get("release-previous"), older, page)
                self.assertEqual(links.get("release-next"), newer, page)
                # The site is built as 0.1.0 here: only that release's page leads to the download page.
                downloads = [anchor for anchor in anchors if anchor.get("href") == "%s/download/" % prefix
                             and anchor.get("class") == "btn"]
                self.assertEqual(len(downloads), 1 if version == "0.1.0" else 0, page)
                # Nothing of another release below it.
                self.assertNotIn('<section class="release" id="v%s"' % (older and older.split("/")[-2]), text, page)

    def test_the_next_release_notes_stay_off_the_site(self):
        # The notes of a release not out yet wait in the changelog sources between "<!-- unreleased" and "-->".
        sources = [os.path.join(HERE, "src", "changelog", "index.html"), os.path.join(HERE, "src", "ru", "changelog", "index.html")]
        # The block's own lines, whatever it holds now (a fixed sentence went stale once its release was out: 16/12/2026,
        # the update notice's note of 0.1.5).
        waiting = []
        for source in sources:
            with open(source, encoding="utf-8") as stream:
                text = stream.read()
            self.assertLessEqual(text.count("<!-- unreleased"), 1, source)
            block = re.search(r"<!-- unreleased\n(.*?)\n-->", text, re.S)
            if block:
                waiting += [line.strip() for line in block.group(1).split("\n") if len(line.strip()) > 20]
        for page, text in self.pages.items():
            self.assertNotIn("<!-- unreleased", text, page)
            for line in waiting:
                self.assertNotIn(line, text, page)

    def test_the_language_switcher_leads_to_the_same_page_in_the_other_language(self):
        twins = {"index.html": "ru/index.html", "editor/index.html": "ru/editor/index.html",
                 "download/index.html": "ru/download/index.html",
                 "changelog/index.html": "ru/changelog/index.html"}
        for version, _ in self.releases_listed("en"):
            twins["changelog/%s/index.html" % version] = "ru/changelog/%s/index.html" % version
        for english, russian in twins.items():
            english, russian = english.replace("/", os.sep), russian.replace("/", os.sep)
            self.assertIn(russian, self.pages)
            for page, other in ((english, russian), (russian, english)):
                links = [attributes for attributes in Tags(self.pages[page]).all("a")
                         if "lang" in attributes.get("class", "").split()]
                self.assertEqual(len(links), 1, page)
                url = "/" + os.path.dirname(other).replace(os.sep, "/")
                self.assertEqual(links[0]["href"], url.rstrip("/") + "/", page)
        # The Russian pages' menus lead to the Russian editor page.
        for page, text in self.pages.items():
            if page.startswith("ru" + os.sep):
                editor_links = [attributes["href"] for attributes in Tags(text).all("a")
                                if attributes.get("href", "").endswith("editor/") and "lang" not in attributes.get("class", "")]
                self.assertTrue(editor_links, page)
                self.assertTrue(all(href == "/ru/editor/" for href in editor_links), "%s: %s" % (page, editor_links))


def load_build_site():
    specification = importlib.util.spec_from_file_location("build_site", BUILD_SITE)
    module = importlib.util.module_from_spec(specification)
    specification.loader.exec_module(module)
    return module


class TriggerHighlighterTest(unittest.TestCase):
    """build_site.TriggerHighlighter against the editor core's own expectations (end_triggers_highlight_tests.cpp)."""

    CORE_TESTS = os.path.join(os.path.dirname(HERE), "Editor", "core", "tests", "end_triggers_highlight_tests.cpp")

    @classmethod
    def setUpClass(cls):
        cls.highlighter = load_build_site().TriggerHighlighter()

    def described(self, text):
        return ["%s:%s" % (piece, kind) for piece, kind in self.highlighter.tokens(text)]

    def test_a_whole_trigger_has_the_kinds_the_core_test_expects(self):
        with open(self.CORE_TESTS, encoding="utf-8") as stream:
            source = stream.read()
        case = source.split('TEST_CASE("Highlighter: a whole trigger, every kind of token"')[1].split("TEST_CASE(")[0]
        text = re.search(r'R"\((.*?)\)"', case, re.S).group(1)
        expected = re.search(r"Lines\{(.*?)\}\);", case, re.S).group(1)
        lines = [json.loads(literal) for literal in re.findall(r'"(?:[^"\\]|\\.)*"', expected)]
        self.assertGreater(len(lines), 50)
        self.assertEqual(self.described(text), lines)

    def test_names(self):
        # The core test "Highlighter: names" and "a half-typed text is read to its end".
        self.assertEqual(self.described('trigger("T") trigger'),
                         ["trigger:function", "(:punctuation", '"T":text', "):punctuation", "trigger:keyword"])
        self.assertEqual(self.described("variable boolean integer"), ["variable:keyword", "boolean:type", "integer:variable"])
        self.assertEqual(self.described("x_1 _t DepositAmount"),
                         ["x_1:variable", "_t:variable", "DepositAmount:predefined_variable"])
        self.assertEqual(self.described("nothing(1)"), ["nothing:error", "(:punctuation", "1:number", "):punctuation"])
        self.assertEqual(self.described("a.b."), ["a.b:error", ".:error"])
        self.assertEqual(self.described("variable\nboolean"), ["variable:keyword", "boolean:variable"])

    def test_the_function_table_is_read_whatever_its_line_breaks(self):
        # clang-format may break an entry after its "action(": the name on the next line (sound.play).
        table = """
constexpr std::array<FunctionEntry, 3> functionEntries{
    helped(action(
        "sound.play", "Sound"), help),
    event("map.init", "Map"),
    call("player.is_alive",
         ValueType::boolean),
};
constexpr std::array<PredefinedVariableEntry, 0> predefinedVariableEntries{};
"""
        with tempfile.NamedTemporaryFile("w", suffix=".cpp", delete=False) as stream:
            stream.write(table)
        try:
            functions, _ = load_build_site().TriggerHighlighter.function_table(stream.name)
        finally:
            os.unlink(stream.name)
        self.assertEqual(functions, {"sound.play": "action", "map.init": "event", "player.is_alive": "condition"})

    def test_the_sounds_music_and_camera_are_colored_as_actions(self):
        for name in ["sound.play", "sound.play_for", "sound.play_at", "music.play", "music.restore", "camera.move_to"]:
            self.assertEqual(self.described(name + "("), [name + ":action", "(:punctuation"])

    def test_the_markup_is_escaped(self):
        markup = self.highlighter.markup('message.all("<b> & \\"x\\"") // a < b')
        self.assertEqual(markup, '<span class="etg-action">message.all</span>(<span class="etg-text">'
                                 '"&lt;b&gt; &amp; \\"x\\""</span>) <span class="etg-comment">// a &lt; b</span>')


if __name__ == "__main__":
    unittest.main()
