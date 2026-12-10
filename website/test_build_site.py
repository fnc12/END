#!/usr/bin/env python3
"""Tests of build_site.py: python3 -I website/test_build_site.py"""

import html.parser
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


sys.path.insert(0, HERE)
import build_site  # noqa: E402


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
                self.assertTrue(os.path.isfile(os.path.join(self.out, source.lstrip("/"))), "%s: %s" % (page, source))

    def test_every_page_shows_the_shield_icon(self):
        # Browsers, Google and YouTube's link cards take the icon from these links; the files must be on the site.
        for page, text in self.pages.items():
            links = [attributes for tag, attributes in Tags(text).tags
                     if tag == "link" and attributes.get("rel") in ("icon", "apple-touch-icon")]
            self.assertEqual(sorted(link["href"] for link in links),
                             ["/apple-touch-icon.png", "/favicon-96.png", "/favicon.ico"], page)
            for link in links:
                self.assertTrue(os.path.isfile(os.path.join(self.out, link["href"].lstrip("/"))), "%s: %s" % (page, link))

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
                self.assertTrue(os.path.isfile(os.path.join(self.out, href.lstrip("/"))), "%s: %s" % (page, href))
                following = [name for name, _ in parsed.tags[index + 1:index + 4]]
                self.assertIn("img", following, "%s: %s holds no picture" % (page, href))
            if 'data-zoom' in text:
                self.assertIn('<script src="/gallery.js" defer></script>', text, page)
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

    def test_the_language_switcher_leads_to_the_same_page_in_the_other_language(self):
        twins = {"index.html": "ru/index.html", "editor/index.html": "ru/editor/index.html",
                 "download/index.html": "ru/download/index.html"}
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


if __name__ == "__main__":
    unittest.main()
