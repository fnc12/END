#!/usr/bin/env python3
"""Builds the static site of endrts.com from website/src into a folder that is the site's root.

    build_site.py --version 0.1.0 --out <dir> [--release <dist>] [--map <Straight to Hormuz.endmap>]... [--no-files]

--release is the folder scripts/release/package_release.py wrote: END-<version>-windows.zip (the game and the editor),
END-<version>-macos-arm64.dmg, END-<version>-linux-x86_64.tar.gz, the END Editor's END-Editor-<version>-windows-x64.zip,
END-Editor-<version>-macos-arm64.dmg and END-Editor-<version>-linux-x86_64.tar.gz (the editor pages' downloads: fields
editor_windows.*, editor_macos.*, editor_linux.*; the flag editor.packages is "yes" when at least one is there), and
SHA256SUMS.txt. The macOS package is the disk
image; a release that has END-<version>-macos-arm64.zip instead (END 0.1.0 as first uploaded, signed ad hoc only)
publishes that zip, and the flag macos.dmg ("yes" or "no") tells the download pages which install steps
to show. Each package found there is
checked against SHA256SUMS.txt (a package without a line, or with another sum, stops the build), copied to
<out>/download/files/ and its download card gets the size and the SHA-256. A package that is not there yet keeps its
card as "Coming soon". The same for the maps of the download pages (DOWNLOAD_MAPS: a --map file of that name gets
the card's fields <key>.url, .size, .sha256, .file and .state). <out>/download/files/END-<version>-SHA256SUMS.txt lists every file
copied, in sha256sum's format, so the server can check the upload (publish.sh does).

--no-files fills the pages in the same way but does not copy the files (a preview of the pages only).

Map pages, GitHub style (endrts.com/map/<owner>/<map>/ and /ru/map/<owner>/<map>/): every website/maps/<owner>/<map>/
page.json (title, version, install_name, source, screenshot, whole_map, the author when not the owner, the English and
Russian texts) is rendered with
templates/map.html and templates/map.ru.html. The --map file whose name is the page's "source" becomes
map/<owner>/<map>/<map>.endmap, with map.json next to it (format 1: owner, map, title, version, file, install_name, size,
sha256: what the game reads to open endrts://map/<owner>/<map>, end_links::MapManifestParser). "screenshot" is a picture
of the map in the game, "whole_map" the map from above with its own shape (end-editor-cli --render-map-preview; not the
.endmap's preview.tga, which is square for the game's map dialog and looked squashed on a wide map's page, 16/12/2026):
two files under src/img/. The pages take each picture's width and height from its file (image_size), never from
page.json, so a picture is shown with its own shape. A page without its file says "Coming soon" and has no map.json. A --map file
whose name is no page's "source" stops the build (a renamed copy would otherwise empty the map page on the site).
Owner and map names are those the game accepts in a link (end_links::MapNameRules): 1..64 of a-z, 0-9, '-' and '_'.

The changelog, GitHub Releases style: each <section class="release" id="v<version>"> of changelog/index.html and
ru/changelog/index.html (both must list the same versions) also becomes a page of its own, changelog/<version>/ and
ru/changelog/<version>/, with only that release, links to all releases and to the previous and next one, and the download
button when it is the --version being built; on the list each release's title links to its page (ChangelogPages).

The game's update check (the engine's Common/UpdateCheck.h) reads download/latest.json, written on every build:
{"version": <--version>, "commit": <the release commit>, "url": "https://endrts.com/download/", "date": <YYYY-MM-DD>}.
The commit and the date come from the version's section of changelog/index.html (its date, and the last commit of its
"Commits of" link); a version without a section (a preview build) gets neither (LatestJson).

Notes of the next release, written before it is out, wait in the changelog pages between "<!-- unreleased" and "-->"
lines: the build leaves such blocks out of every page (after its checks, so a long dash there still stops it).

Trigger code in a page, <pre class="etg"><code>...</code></pre> (HTML-escaped as any text), is colored at build time
like the END Editor's text view: the same tokens as etg::Highlighter, read with the keywords, type names and function
table of Core/Libraries/Source/EndTriggers, each a <span class="etg-<kind>"> that style.css colors.

The pages in src are HTML with {{name}} fields (version, socials (SOCIAL_LINKS), windows.url, windows.size, windows.sha256, windows.file,
windows.state, the same for macos, linux and map, and sums.url, sums.file) and {{if <flag>}}...{{else}}...{{end}}
blocks (not nested; the else part may be left out). An unknown field or flag, a field left over or a long dash in a
page stops the build.

The editor's screenshots on the home pages, one pair per system: src/img/editor/<system>-light.webp and
<system>-dark.webp (windows, macos, linux), each 1600x1064 (website/editor_shots.py makes them from the screenshots).
The flag editor.<system>.ready is set when both are there; a page shows "coming soon" without them. Only one of the
two, or another size, stops the build. The home pages' trigger slideshow: src/img/editor/triggers-lines-<theme>.webp
and triggers-code-<theme>.webp, all four 1600 wide and the same size (editor_shots.py makes them too), which the
fields editor.triggers.width and editor.triggers.height give; one missing stops the build.
"""

import argparse
import datetime
import hashlib
import html
import json
import os
import re
import shutil
import struct
import sys
import urllib.parse

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(HERE, "src")
FILES_PATH = "download/files"
FILES_URL = "/" + FILES_PATH + "/"
# END @feature fnc12 16/12/2026 The maps of the download pages, each a card of its own: (field key, file name).
# Since END 0.1.5 also Pripyat V3, the community map shipped with the game; since 0.1.6 Bay of Pigs.
DOWNLOAD_MAPS = (
    ("map", "Straight to Hormuz.endmap"),
    ("pripyat", "Pripyat V3.endmap"),
    ("bay_of_pigs", "Bay of Pigs.endmap"),
)
DOWNLOAD_MAP_KEYS = tuple(key for key, _ in DOWNLOAD_MAPS)
# Each system's package names, the first the current form: a release folder may hold an older form (0.1.0 shipped the
# macOS app as a zip, later releases as a disk image).
PACKAGES = (
    # Since 0.1.6 the Windows download holds the game and the editor (END-<v>/Game, END-<v>/Editor).
    ("windows", ("END-%s-windows.zip", "END-%s-windows-x86.zip")),
    ("macos", ("END-%s-macos-arm64.dmg", "END-%s-macos-arm64.zip")),
    ("linux", ("END-%s-linux-x86_64.tar.gz",)),
    # END @feature fnc12 14/12/2026 The END Editor's packages, on the editor pages.
    ("editor_windows", ("END-Editor-%s-windows-x64.zip",)),
    ("editor_macos", ("END-Editor-%s-macos-arm64.dmg",)),
    ("editor_linux", ("END-Editor-%s-linux-x86_64.tar.gz",)),
)
EDITOR_PACKAGE_KEYS = ("editor_windows", "editor_macos", "editor_linux")
FIELD = re.compile(r"\{\{([a-z0-9_.]+)\}\}")
MAPS_SOURCE = os.path.join(HERE, "maps")
TEMPLATES = os.path.join(HERE, "templates")
MAP_TEMPLATES = (("map.html", "map"), ("map.ru.html", "ru/map"))
# end_links::MapNameRules: the game opens only these names.
LINK_NAME = re.compile(r"[a-z0-9][a-z0-9_-]{0,63}")
INSTALL_NAME = re.compile(r"[A-Za-z0-9][A-Za-z0-9 _'().-]{0,63}")
# end_links::MapManifestParser::maximumSize.
MAP_MAXIMUM_SIZE = 256 * 1024 * 1024
LONG_DASHES = ("\u2014", "\u2013")
IF_BLOCK = re.compile(r"\{\{if ([a-z0-9_.]+)\}\}(.*?)(?:\{\{else\}\}(.*?))?\{\{end\}\}", re.S)
EDITOR_SHOTS = "img/editor"
EDITOR_SYSTEMS = ("windows", "macos", "linux")
EDITOR_THEMES = ("light", "dark")
EDITOR_SHOT_SIZE = (1600, 1064)
EDITOR_TRIGGER_VIEWS = ("triggers-lines", "triggers-code")
EDITOR_TRIGGER_WIDTH = 1600


# The END trigger language's text form in a page: <pre class="etg"><code>...</code></pre> is colored at build time
# like the END Editor's text view, with the same tokens (TriggerHighlighter below) and the Visual Studio dark palette
# of the Windows and Linux editors (style.css, .etg-*).
REPOSITORY = os.path.dirname(HERE)
END_TRIGGERS = os.path.join(REPOSITORY, "Core", "Libraries", "Source", "EndTriggers")
TRIGGER_CODE = re.compile(r'<pre class="etg"><code>(.*?)</code></pre>', re.S)


class TriggerHighlighter:
    """etg::Highlighter (EndTriggers/src/highlighter.cpp) in Python: the lexer's tokens of each line, an unreadable
    piece as an error and the reading going on after it, names told apart by the keywords, the type names and the
    function table, all read from the C++ sources so the site colors what the editor colors."""

    OPERATORS = ("==", "!=", "<=", ">=", "&+", "&-", "&*", "=", "<", ">", "+", "-", "*", "/", "%")
    PUNCTUATION = "()[]{},;"
    NAME_START = re.compile(r"[A-Za-z_]")
    NAME = re.compile(r"[A-Za-z_][A-Za-z0-9_]*(?:\.[A-Za-z_][A-Za-z0-9_]*)*")
    NUMBER = re.compile(r"[0-9]+")
    # A kind's look comes from its CSS class; operators and punctuation keep the text's color.
    PLAIN = ("operator", "punctuation")

    def __init__(self, sources=END_TRIGGERS):
        self.keywords = set(self.strings_of(os.path.join(sources, "src", "keywords.cpp"), "keywords"))
        self.type_names = set(self.strings_of(os.path.join(sources, "include", "end_triggers", "value_type.h"),
                                              "valueTypeNames"))
        self.functions, self.predefined_variables = self.function_table(
            os.path.join(sources, "src", "function_table.cpp"))

    @staticmethod
    def read(path):
        if not os.path.isfile(path):
            fail("no %s: the trigger code on the pages is colored from it" % path)
        with open(path, encoding="utf-8") as stream:
            return stream.read()

    @classmethod
    def strings_of(cls, path, array):
        """The string literals of `constexpr std::array<std::string_view, N> <array>{...}`, checked against N."""
        match = re.search(r"std::array<std::string_view, (\d+)> %s\{(.*?)\};" % array, cls.read(path), re.S)
        if not match:
            fail("%s: no array %s" % (path, array))
        strings = re.findall(r'"([^"]*)"', match.group(2))
        if len(strings) != int(match.group(1)):
            fail("%s: %s has %d names, not %s" % (path, array, len(strings), match.group(1)))
        return strings

    @staticmethod
    def call_end(text, start):
        """The end of the parenthesized arguments that open at text[start] (a '('), string literals skipped."""
        depth = 0
        position = start
        while position < len(text):
            character = text[position]
            if character == '"':
                position += 1
                while text[position] != '"':
                    position += 2 if text[position] == "\\" else 1
            elif character == "(":
                depth += 1
            elif character == ")":
                depth -= 1
                if depth == 0:
                    return position + 1
            position += 1
        fail("function_table.cpp: an unclosed call at %d" % start)

    @classmethod
    def function_table(cls, path):
        """{function id: kind} (event, action, condition: a call that gives a boolean, function: any other call) and
        the predefined variables' names, checked against the sizes of the table's arrays."""
        text = cls.read(path)
        functions = {}
        for match in re.finditer(r'\b(event|action|call)\(\s*"([^"]+)"', text):
            kind, name = match.groups()
            if kind == "call":
                arguments = text[match.end(1):cls.call_end(text, match.end(1))]
                returned = re.findall(r"ValueType::(\w+)", arguments)
                if not returned:
                    fail("%s: the call %s has no return type" % (path, name))
                kind = "condition" if returned[-1] == "boolean" else "function"
            functions[name] = kind
        size = re.search(r"std::array<FunctionEntry, (\d+)> functionEntries", text)
        if not size or int(size.group(1)) != len(functions):
            fail("%s: read %d functions, the table has %s" % (path, len(functions), size and size.group(1)))
        predefined = re.findall(r'PredefinedVariableEntry\{\.name = "([^"]+)"', text)
        size = re.search(r"std::array<PredefinedVariableEntry, (\d+)> predefinedVariableEntries", text)
        if not size or int(size.group(1)) != len(predefined):
            fail("%s: read %d predefined variables, the table has %s" % (path, len(predefined), size and size.group(1)))
        return functions, set(predefined)

    def tokens(self, text):
        """[(text, kind)] of the whole text, in order; the kinds are highlightKindName's (highlight_kind.h)."""
        lexemes = []
        for line_number, line in enumerate(text.split("\n")):
            if line.endswith("\r"):
                line = line[:-1]
            for start, end, kind in self.read_line(line):
                lexemes.append((line_number, line[start:end], kind))
        result = []
        for index, (line_number, piece, kind) in enumerate(lexemes):
            if kind == "name":
                following = lexemes[index + 1] if index + 1 < len(lexemes) else None
                previous = lexemes[index - 1] if index > 0 else None
                before_parenthesis = following is not None and following[0] == line_number and following[1] == "("
                after_variable = (previous is not None and previous[0] == line_number and previous[2] == "name"
                                  and previous[1] == "variable")
                kind = self.name_kind(piece, before_parenthesis, after_variable)
            result.append((piece, kind))
        return result

    def read_line(self, line):
        """(start, end, lexer kind) of a line's pieces: name, number, text, comment, operator, punctuation, error."""
        position = 0
        while True:
            while position < len(line) and line[position] in " \t":
                position += 1
            if position >= len(line):
                return
            start = position
            character = line[position]
            if line.startswith("//", position):
                kind, position = "comment", len(line)
                if "\r" in line[start:]:
                    kind = "error"
            elif character == '"':
                kind, position = self.read_text(line, position)
            elif self.NAME_START.match(character):
                kind, position = "name", self.NAME.match(line, position).end()
            elif character.isascii() and character.isdigit():
                kind, position = "number", self.NUMBER.match(line, position).end()
            elif character in self.PUNCTUATION:
                kind, position = "punctuation", position + 1
            else:
                operator = next((operator for operator in self.OPERATORS if line.startswith(operator, position)), None)
                if operator:
                    kind, position = "operator", position + len(operator)
                else:
                    kind, position = "error", position + 1
            yield start, position, kind

    @staticmethod
    def read_text(line, start):
        """A text to its closing quote; an unclosed one or a bad escape is an error to its closing quote (or the
        line's end), as Highlighter::unreadableEnd reads it."""
        position = start + 1
        bad = False
        while position < len(line):
            character = line[position]
            if character == '"':
                return ("error" if bad else "text"), position + 1
            if character == "\\":
                if position + 1 >= len(line) or line[position + 1] not in '"\\':
                    bad = True
                position += 2
                continue
            if character == "\r":
                bad = True
            position += 1
        return "error", len(line)

    def name_kind(self, name, before_parenthesis, after_variable):
        keyword = name in self.keywords
        # A keyword is a call only when the table has a function of that name: trigger("T"), not (x).
        if keyword and not before_parenthesis:
            return "keyword"
        if after_variable and not before_parenthesis and name in self.type_names:
            return "type"
        if name in self.functions:
            return self.functions[name]
        if keyword:
            return "keyword"
        if before_parenthesis or "." in name:
            return "error"
        if name in self.predefined_variables:
            return "predefined_variable"
        return "variable"

    def markup(self, text):
        """The text as HTML: each colored token a <span class="etg-<kind>">, everything escaped."""
        pieces = []
        position = 0
        for piece, kind in self.tokens(text):
            found = text.index(piece, position)
            pieces.append(html.escape(text[position:found], quote=False))
            escaped = html.escape(piece, quote=False)
            if kind in self.PLAIN:
                pieces.append(escaped)
            else:
                pieces.append('<span class="etg-%s">%s</span>' % (kind.replace("_", "-"), escaped))
            position = found + len(piece)
        pieces.append(html.escape(text[position:], quote=False))
        return "".join(pieces)


def highlight_trigger_code(text, highlighter):
    """Every <pre class="etg"> block of a page colored; its source is the code HTML-escaped as usual."""
    return TRIGGER_CODE.sub(
        lambda match: '<pre class="etg"><code>%s</code></pre>' % highlighter.markup(html.unescape(match.group(1))),
        text)


SITE_URL = "https://endrts.com"


class Release:
    """One version's section of the changelog page: its version, date and the HTML of its changes."""

    def __init__(self, version, date, changes):
        self.version = version
        self.date = date
        self.changes = changes


class ChangelogPages:
    """A page per release, GitHub Releases style: changelog/<version>/ and ru/changelog/<version>/, made at build time
    from the sections of changelog/index.html (the only place the release notes are written). On the list each
    release's title links to its page; a page shows that release only, with links to all releases, the previous
    (older) and next (newer) release, and the download page for the version the site is built for."""

    SECTION = re.compile(r'<section class="release" id="v([^"]+)">\n\t<div class="wrap">\n'
                         r'\t\t<h2>END ([^ <]+) <span class="release-date">([^<]+)</span></h2>\n'
                         r'(.*?)\n\t</div>\n</section>\n', re.S)
    LANGUAGES = {
        "en": {"prefix": "", "other": "ru", "list": "Changelog", "all": "All releases",
               "previous": "Previous release", "next": "Next release", "download": "Download END %s",
               "description": "What is new in END %s, released on %s: the changes for players and mappers."},
        "ru": {"prefix": "/ru", "other": "en", "list": "Что нового", "all": "Все версии",
               "previous": "Предыдущая версия", "next": "Следующая версия", "download": "Скачать END %s",
               "description": "Что нового в END %s, вышла %s: изменения для игроков и картоделов."},
    }

    def __init__(self, out, version):
        self.out = out
        self.version = version

    @staticmethod
    def list_url(language):
        return ChangelogPages.LANGUAGES[language]["prefix"] + "/changelog/"

    @staticmethod
    def page_url(language, version):
        return ChangelogPages.list_url(language) + version + "/"

    def list_path(self, language):
        return os.path.join(self.out, self.list_url(language).strip("/"), "index.html")

    @staticmethod
    def replace_once(text, old, new, where):
        if text.count(old) != 1:
            fail("%s: expected %r once, found it %d times" % (where, old, text.count(old)))
        return text.replace(old, new)

    def releases_of(self, text, where):
        releases = []
        for match in self.SECTION.finditer(text):
            anchor, version, date, changes = match.groups()
            if anchor != version:
                fail("%s: the section v%s is titled END %s" % (where, anchor, version))
            if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version):
                fail("%s: END %s is not a version like 0.1.0" % (where, version))
            releases.append(Release(version, date, changes))
        if len(releases) != text.count('<section class="release"'):
            fail("%s: a release section is not like the others (<section class=\"release\" id=\"v<version>\">, "
                 "<div class=\"wrap\">, <h2>END <version> <span class=\"release-date\">...)" % where)
        if not releases:
            fail("%s: no release sections" % where)
        versions = [release.version for release in releases]
        if len(set(versions)) != len(versions):
            fail("%s: a version is there twice: %s" % (where, ", ".join(versions)))
        return releases

    def link_titles(self, text, language):
        """The list page with each release's title a link to its page."""
        return self.SECTION.sub(lambda match: match.group(0).replace(
            "<h2>END %s " % match.group(2),
            '<h2><a href="%s">END %s</a> ' % (self.page_url(language, match.group(2)), match.group(2)), 1), text)

    def head_of(self, text, language, release, where):
        words = self.LANGUAGES[language]
        other = words["other"]
        head = text[:text.index("<main>\n")]
        head = re.sub(r"<title>[^<]*</title>", "<title>END %s - %s</title>" % (release.version, words["list"]), head, 1)
        head = re.sub(r'<meta name="description" content="[^"]*">',
                      '<meta name="description" content="%s">' % (words["description"] % (release.version, release.date)),
                      head, 1)
        head = self.replace_once(head, '<link rel="alternate" hreflang="%s" href="%s%s">' % (other, SITE_URL, self.list_url(other)),
                                 '<link rel="alternate" hreflang="%s" href="%s%s">' % (other, SITE_URL, self.page_url(other, release.version)), where)
        head = self.replace_once(head, '<a class="lang" href="%s"' % self.list_url(other),
                                 '<a class="lang" href="%s"' % self.page_url(other, release.version), where)
        return head

    @staticmethod
    def with_canonical(head, url):
        return head.replace("</head>", '<link rel="canonical" href="%s%s">\n</head>' % (SITE_URL, url), 1)

    def release_page(self, text, language, releases, index, where):
        words = self.LANGUAGES[language]
        release = releases[index]
        url = self.page_url(language, release.version)
        head = self.with_canonical(self.head_of(text, language, release, where), url)
        download = ""
        if release.version == self.version:
            download = ('\t<div class="buttons">\n\t\t<a class="btn" href="%s/download/">%s</a>\n\t</div>\n'
                        % (words["prefix"], words["download"] % release.version))
        links = []
        if index + 1 < len(releases):
            older = releases[index + 1].version
            links.append('\t\t\t<a class="release-previous" href="%s">%s: END %s</a>'
                         % (self.page_url(language, older), words["previous"], older))
        if index > 0:
            newer = releases[index - 1].version
            links.append('\t\t\t<a class="release-next" href="%s">%s: END %s</a>'
                         % (self.page_url(language, newer), words["next"], newer))
        navigation = ""
        if links:
            navigation = '\n\n\t\t<nav class="release-nav">\n%s\n\t\t</nav>' % "\n".join(links)
        main = ('<main>\n'
                '<div class="wrap hero release-hero">\n'
                '\t<p class="release-back"><a href="%s">&larr; %s</a></p>\n'
                '\t<h1 class="page-title">END %s</h1>\n'
                '\t<p class="release-date">%s</p>\n'
                '%s'
                '</div>\n\n'
                '<section class="release" id="v%s">\n'
                '\t<div class="wrap">\n'
                '%s%s\n'
                '\t</div>\n'
                '</section>\n'
                % (self.list_url(language), words["all"], release.version, release.date, download,
                   release.version, release.changes.strip("\n"), navigation))
        return head + main + text[text.index("</main>"):]

    def build(self):
        texts = {}
        versions = {}
        for language in self.LANGUAGES:
            path = self.list_path(language)
            where = os.path.relpath(path, self.out)
            with open(path, encoding="utf-8") as stream:
                texts[language] = stream.read()
            versions[language] = [release.version for release in self.releases_of(texts[language], where)]
        if versions["en"] != versions["ru"]:
            fail("changelog/index.html has %s, ru/changelog/index.html %s: both list the same releases"
                 % (", ".join(versions["en"]), ", ".join(versions["ru"])))
        for language, text in texts.items():
            where = os.path.relpath(self.list_path(language), self.out)
            releases = self.releases_of(text, where)
            for index, release in enumerate(releases):
                folder = os.path.join(self.out, self.page_url(language, release.version).strip("/"))
                os.makedirs(folder, exist_ok=True)
                with open(os.path.join(folder, "index.html"), "w", encoding="utf-8") as stream:
                    stream.write(self.release_page(text, language, releases, index, where))
            listed = self.with_canonical(self.link_titles(text, language), self.list_url(language))
            with open(self.list_path(language), "w", encoding="utf-8") as stream:
                stream.write(listed)
        print("changelog %d release pages: %s" % (len(versions["en"]), ", ".join(versions["en"])))


class LatestJson:
    """download/latest.json, what the game's update check reads (the engine's Common/UpdateCheck.h,
    end_online::LatestReleaseParser): the version the site is built for, its download page, and its release commit and
    date from its changelog section."""

    URL = SITE_URL + "/download/"
    PATH = os.path.join("download", "latest.json")
    COMMIT = re.compile(r'<p class="commits"><a href="https://github\.com/fnc12/END/compare/[0-9a-f]+\.\.\.([0-9a-f]+)">')

    def __init__(self, out, version):
        self.out = out
        self.version = version

    def release(self):
        """This version's section of the English changelog source, or None."""
        path = os.path.join(SOURCE, "changelog", "index.html")
        with open(path, encoding="utf-8") as stream:
            text = stream.read()
        for release in ChangelogPages(self.out, self.version).releases_of(text, os.path.relpath(path, HERE)):
            if release.version == self.version:
                return release
        return None

    def fields(self):
        fields = {"version": self.version, "url": self.URL}
        release = self.release()
        if release:
            commit = self.COMMIT.search(release.changes)
            if commit:
                fields["commit"] = commit.group(1)
            try:
                fields["date"] = datetime.datetime.strptime(release.date, "%d %B %Y").date().isoformat()
            except ValueError:
                fail("changelog/index.html: END %s's date %r is not like 15 December 2026" % (self.version, release.date))
        return fields

    def build(self):
        fields = self.fields()
        with open(os.path.join(self.out, self.PATH), "w", encoding="utf-8") as stream:
            json.dump(fields, stream, indent=2)
            stream.write("\n")
        print("latest   %s" % json.dumps(fields))


# Notes of the next release in a changelog page, kept out of the built page.
UNRELEASED = re.compile(r"[ \t]*<!-- unreleased\n.*?\n[ \t]*-->\n", re.S)


def fail(message):
    sys.exit("build_site.py: " + message)


def sha256_of(path):
    digest = hashlib.sha256()
    with open(path, "rb") as stream:
        for block in iter(lambda: stream.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def read_sums(path):
    """SHA256SUMS.txt as {file name: sum}; lines are "<64 hex>  <name>" (or " *<name>")."""
    sums = {}
    with open(path, encoding="utf-8") as stream:
        for number, line in enumerate(stream, 1):
            line = line.rstrip("\n")
            if not line.strip():
                continue
            match = re.fullmatch(r"([0-9a-fA-F]{64}) [ *](.+)", line)
            if not match:
                fail("%s:%d is not a sha256sum line: %r" % (path, number, line))
            sums[match.group(2)] = match.group(1).lower()
    return sums


def size_text(path):
    """The size in MB (2^20 bytes) with one decimal, as file managers show it."""
    return "%.1f" % (os.path.getsize(path) / 1048576.0)


# The credits' pictures: GitHub avatars of the people and projects the home pages thank, as (login, initials). They
# are downloaded while building and served from the site itself (img/credits/), so a visitor's browser loads
# nothing from GitHub. A page writes {{avatar.<login>}} (lower case, "-" as "_"): an <img>, or a circle with the
# initials when the download fails. EA and Westwood get no picture at all (their logos are trademarks).
CREDIT_AVATARS = (
    ("TheSuperHackers", "SH"),
    ("OmniBlade", "OB"),
    ("feliwir", "FE"),
    ("Fighter19", "F19"),
    ("d10sfan", "D10"),
    ("fbraz3", "FB"),
    ("ammaarreshi", "AR"),
    ("KhronosGroup", "VK"),
    ("libsdl-org", "SDL"),
    ("FFmpeg", "FF"),
    ("sqlite", "SQL"),
)
AVATAR_PATH = "img/credits"

# The project's pages elsewhere, as (name, label), in the order the pages show them. A page writes {{socials}}: a row
# of links, each /go/<name> (the server answers with a 302 and counts the click, end-server deploy/Caddyfile) with
# the icon src/img/social/<name>.svg. The icons are Simple Icons (simpleicons.org, CC0 1.0) recolored; ModDB has none
# there, so its icon is our own.
SOCIAL_LINKS = (
    ("youtube", "YouTube"),
    ("x", "X"),
    ("tiktok", "TikTok"),
    ("instagram", "Instagram"),
    ("vk", "VK"),
    ("telegram", "Telegram"),
    ("discord", "Discord"),
    ("moddb", "ModDB"),
    ("patreon", "Patreon"),
    ("boosty", "Boosty"),
    ("github", "GitHub"),
)
SOCIAL_ICONS = "img/social"


def socials_html():
    items = []
    for name, label in SOCIAL_LINKS:
        if not os.path.isfile(os.path.join(SOURCE, SOCIAL_ICONS, name + ".svg")):
            fail("no icon %s/%s.svg for the link to %s" % (SOCIAL_ICONS, name, label))
        items.append('<li><a href="/go/%s"><img src="/%s/%s.svg" width="20" height="20" alt="">%s</a></li>'
                     % (name, SOCIAL_ICONS, name, label))
    return '<ul class="socials">%s</ul>' % "".join(items)
AVATAR_TYPES = ((b"\x89PNG\r\n\x1a\n", ".png"), (b"\xff\xd8\xff", ".jpg"))


def avatar_field(login):
    return "avatar." + login.lower().replace("-", "_")


def initials_html(initials):
    return '<span class="avatar initials" aria-hidden="true">%s</span>' % initials


def fetch_avatars(out, fields, offline):
    """Downloads every CREDIT_AVATARS picture into <out>/img/credits/ and fills the avatar.* fields."""
    import urllib.request
    folder = os.path.join(out, AVATAR_PATH)
    os.makedirs(folder, exist_ok=True)
    missing = []
    for login, initials in CREDIT_AVATARS:
        field = avatar_field(login)
        fields[field] = initials_html(initials)
        if offline:
            continue
        request = urllib.request.Request("https://github.com/%s.png?size=112" % login,
                                         headers={"User-Agent": "endrts-site-build"})
        try:
            with urllib.request.urlopen(request, timeout=20) as response:
                data = response.read(1 << 20)
        except OSError as error:
            missing.append("%s (%s)" % (login, error))
            continue
        extension = next((suffix for magic, suffix in AVATAR_TYPES if data.startswith(magic)), None)
        if extension is None:
            missing.append("%s (not a PNG or JPEG)" % login)
            continue
        name = login.lower() + extension
        with open(os.path.join(folder, name), "wb") as stream:
            stream.write(data)
        fields[field] = '<img class="avatar" src="/%s/%s" width="56" height="56" alt="" loading="lazy">' % (
            AVATAR_PATH, name)
    if offline:
        print("avatars  initials only (--no-avatars)")
    elif missing:
        print("note: no avatar, initials instead: %s" % ", ".join(missing))
    else:
        print("avatars  %d downloaded" % len(CREDIT_AVATARS))


def ready(fields, key, name, path, digest):
    fields[key + ".state"] = "ready"
    fields[key + ".url"] = FILES_URL + urllib.parse.quote(name)
    fields[key + ".size"] = size_text(path)
    fields[key + ".sha256"] = digest


def soon(fields, key):
    fields[key + ".state"] = "soon"
    fields[key + ".url"] = "#"
    fields[key + ".size"] = "-"
    fields[key + ".sha256"] = "-"


def collect(args):
    """The page fields and the files to publish as [(name, path, sum)]."""
    version = args.version
    fields = {"version": version, "socials": socials_html()}
    files = []
    sums = None
    if args.release:
        if not os.path.isdir(args.release):
            fail("no release folder %s" % args.release)
        sums_path = os.path.join(args.release, "SHA256SUMS.txt")
        if not os.path.isfile(sums_path):
            fail("%s has no SHA256SUMS.txt (scripts/release/package_release.py sums writes it)" % args.release)
        sums = read_sums(sums_path)
        others = [entry for entry in os.listdir(args.release)
                  if entry.startswith("END-") and not entry.startswith("END-%s-" % version)
                  and not entry.startswith("END-Editor-%s-" % version)]
        if others:
            print("note: %s also holds other versions, not published: %s" % (args.release, ", ".join(sorted(others))))
    for key, patterns in PACKAGES:
        names = [pattern % version for pattern in patterns]
        present = [name for name in names if args.release and os.path.isfile(os.path.join(args.release, name))]
        if len(present) > 1:
            fail("%s holds both %s; a release has one %s package" % (args.release, " and ".join(present), key))
        name = present[0] if present else names[0]
        fields[key + ".file"] = name
        path = os.path.join(args.release, name) if present else None
        if path:
            digest = sha256_of(path)
            if name not in sums:
                fail("%s is not in %s/SHA256SUMS.txt" % (name, args.release))
            if sums[name] != digest:
                fail("%s: SHA-256 %s, SHA256SUMS.txt says %s" % (name, digest, sums[name]))
            ready(fields, key, name, path, digest)
            files.append((name, path, digest))
        else:
            soon(fields, key)
    fields["macos.dmg"] = "yes" if fields["macos.file"].endswith(".dmg") else "no"
    fields["editor.packages"] = "yes" if any(fields[key + ".state"] == "ready" for key in EDITOR_PACKAGE_KEYS) else "no"
    maps = {os.path.basename(path): path for path in args.map}
    for key, map_name in DOWNLOAD_MAPS:
        fields[key + ".file"] = map_name
        download_map = maps.get(map_name)
        if download_map:
            if not os.path.isfile(download_map):
                fail("no map file %s" % download_map)
            digest = sha256_of(download_map)
            ready(fields, key, map_name, download_map, digest)
            files.append((map_name, download_map, digest))
        else:
            soon(fields, key)
    sums_name = "END-%s-SHA256SUMS.txt" % version
    fields["sums.file"] = sums_name
    fields["sums.url"] = FILES_URL + urllib.parse.quote(sums_name) if files else "#"
    return fields, files, sums_name


def webp_size(path):
    """(width, height) of a WebP file (lossy VP8, lossless VP8L or extended VP8X), or None when it is not one."""
    with open(path, "rb") as stream:
        head = stream.read(30)
    if len(head) < 30 or head[0:4] != b"RIFF" or head[8:12] != b"WEBP":
        return None
    kind = head[12:16]
    if kind == b"VP8 " and head[23:26] == b"\x9d\x01\x2a":
        return struct.unpack("<H", head[26:28])[0] & 0x3FFF, struct.unpack("<H", head[28:30])[0] & 0x3FFF
    if kind == b"VP8L" and head[20] == 0x2F:
        bits = struct.unpack("<I", head[21:25])[0]
        return (bits & 0x3FFF) + 1, ((bits >> 14) & 0x3FFF) + 1
    if kind == b"VP8X":
        return 1 + int.from_bytes(head[24:27], "little"), 1 + int.from_bytes(head[27:30], "little")
    return None


def image_size(path):
    """(width, height) of a PNG, JPEG or WebP file; stops the build for anything else."""
    with open(path, "rb") as stream:
        data = stream.read()
    if data[:8] == b"\x89PNG\r\n\x1a\n" and data[12:16] == b"IHDR":
        return struct.unpack(">II", data[16:24])
    if data[:2] == b"\xff\xd8":
        at = 2
        while at + 9 < len(data):
            if data[at] != 0xFF:
                break
            marker = data[at + 1]
            if marker in (0xD8, 0x01) or 0xD0 <= marker <= 0xD7:
                at += 2
                continue
            length = struct.unpack(">H", data[at + 2:at + 4])[0]
            # The start of frame markers (SOF0..SOF15 but DHT, JPG and DAC) carry the picture's size.
            if 0xC0 <= marker <= 0xCF and marker not in (0xC4, 0xC8, 0xCC):
                height, width = struct.unpack(">HH", data[at + 5:at + 9])
                return width, height
            at += 2 + length
    size = webp_size(path)
    if size:
        return size
    fail("%s: not a PNG, JPEG or WebP picture whose size can be read" % path)


def site_picture(page_path, link):
    """The file under src/ of a page.json picture link ("/img/..."), checked to be there."""
    if not link.startswith("/img/") or ".." in link:
        fail("%s: the picture %r is not under /img/" % (page_path, link))
    path = os.path.join(SOURCE, link.lstrip("/"))
    if not os.path.isfile(path):
        fail("%s: no picture %s" % (page_path, path))
    return path


def editor_shots(fields):
    """Sets editor.<system>.ready ("yes" or "no") from the screenshot pairs in src/img/editor/."""
    for system in EDITOR_SYSTEMS:
        paths = [os.path.join(SOURCE, EDITOR_SHOTS, "%s-%s.webp" % (system, theme)) for theme in EDITOR_THEMES]
        present = [path for path in paths if os.path.isfile(path)]
        if present and len(present) != len(paths):
            fail("the editor's %s screenshots need both themes: %s" % (
                system, ", ".join(os.path.relpath(path, HERE) for path in paths)))
        for path in present:
            size = webp_size(path)
            if size != EDITOR_SHOT_SIZE:
                fail("%s is %s, not a %dx%d WebP" % (os.path.relpath(path, HERE), size, *EDITOR_SHOT_SIZE))
        fields["editor.%s.ready" % system] = "yes" if present else "no"
    sizes = {}
    for view in EDITOR_TRIGGER_VIEWS:
        for theme in EDITOR_THEMES:
            path = os.path.join(SOURCE, EDITOR_SHOTS, "%s-%s.webp" % (view, theme))
            if not os.path.isfile(path):
                fail("no %s (website/editor_shots.py makes the trigger slideshow's pictures)" % os.path.relpath(path, HERE))
            sizes[os.path.relpath(path, HERE)] = webp_size(path)
    if len(set(sizes.values())) != 1 or next(iter(sizes.values()))[0] != EDITOR_TRIGGER_WIDTH:
        fail("the trigger slideshow's pictures must be %d wide WebP files of one size: %s" % (
            EDITOR_TRIGGER_WIDTH, ", ".join("%s %s" % item for item in sorted(sizes.items()))))
    width, height = next(iter(sizes.values()))
    fields["editor.triggers.width"] = str(width)
    fields["editor.triggers.height"] = str(height)


def render(text, fields, where):
    def block(match):
        flag = match.group(1)
        if fields.get(flag) not in ("yes", "no"):
            fail("%s: unknown flag {{if %s}}" % (where, flag))
        return match.group(2) if fields[flag] == "yes" else (match.group(3) or "")

    text = IF_BLOCK.sub(block, text)

    def field(match):
        name = match.group(1)
        if name not in fields:
            fail("%s: unknown field {{%s}}" % (where, name))
        return fields[name]
    result = FIELD.sub(field, text)
    if "{{" in result or "}}" in result:
        fail("%s: a field is left after filling in" % where)
    for dash in LONG_DASHES:
        if dash in result:
            fail("%s: a long dash (U+%04X); use \"-\"" % (where, ord(dash)))
    return result


def map_pages(args):
    """[(owner, name, page.json, the .endmap or None)] for every website/maps/<owner>/<map>/page.json."""
    pages = []
    sources = {os.path.basename(path): path for path in args.map}
    if not os.path.isdir(MAPS_SOURCE):
        return pages
    for owner in sorted(os.listdir(MAPS_SOURCE)):
        owner_folder = os.path.join(MAPS_SOURCE, owner)
        if owner.startswith(".") or not os.path.isdir(owner_folder):
            continue
        for name in sorted(os.listdir(owner_folder)):
            page_path = os.path.join(owner_folder, name, "page.json")
            if name.startswith(".") or not os.path.isfile(page_path):
                continue
            if not LINK_NAME.fullmatch(owner) or not LINK_NAME.fullmatch(name):
                fail("maps/%s/%s: owner and map are 1..64 of a-z, 0-9, '-' and '_'" % (owner, name))
            with open(page_path, encoding="utf-8") as stream:
                page = json.load(stream)
            install_name = page["install_name"]
            if (not INSTALL_NAME.fullmatch(install_name) or ".." in install_name or install_name.endswith((" ", "."))):
                fail("%s: install_name %r is not one safe folder name" % (page_path, install_name))
            source = sources.get(page["source"])
            if source and not os.path.isfile(source):
                fail("no map file %s" % source)
            pages.append((owner, name, page, source))
    # A --map that is no page's source would leave every map page "Coming soon" and, once published, delete the
    # map files and map.json from the site (10/12/2026: "Straight-to-Hormuz.endmap" for "Straight to Hormuz.endmap").
    page_sources = sorted(page["source"] for _, _, page, _ in pages)
    for base_name, path in sorted(sources.items()):
        if base_name not in page_sources:
            fail("--map %s: no map page has the source %r; the file must be named as a page.json \"source\" says: %s"
                 % (path, base_name, ", ".join(repr(page_source) for page_source in page_sources) or "no map pages"))
    return pages


def build_map_pages(args, fields, out):
    for owner, name, page, source in map_pages(args):
        folder = os.path.join(out, "map", owner, name)
        os.makedirs(folder, exist_ok=True)
        file_name = name + ".endmap"
        page_fields = dict(fields)
        page_path = os.path.join(MAPS_SOURCE, owner, name, "page.json")
        width, height = image_size(site_picture(page_path, page["screenshot"]))
        whole_map_width, whole_map_height = image_size(site_picture(page_path, page["whole_map"]))
        page_fields.update({
            "page.owner": owner,
            "page.name": name,
            "page.title": html.escape(page["title"]),
            "page.author": html.escape(page.get("author", owner)),
            "page.version": html.escape(page["version"]),
            "page.install_name": html.escape(install_name_of(page)),
            "page.file": file_name,
            "page.link": "endrts://map/%s/%s" % (owner, name),
            "page.screenshot": page["screenshot"],
            "page.screenshot_width": str(width),
            "page.screenshot_height": str(height),
            "page.whole_map": page["whole_map"],
            "page.whole_map_width": str(whole_map_width),
            "page.whole_map_height": str(whole_map_height),
        })
        if source:
            digest = sha256_of(source)
            size = os.path.getsize(source)
            if not 0 < size <= MAP_MAXIMUM_SIZE:
                fail("%s: %d bytes" % (source, size))
            page_fields.update({"page.state": "ready", "page.size": size_text(source), "page.sha256": digest})
            if not args.no_files:
                shutil.copy2(source, os.path.join(folder, file_name))
                manifest = {
                    "format": 1,
                    "owner": owner,
                    "map": name,
                    "title": page["title"],
                    "version": page["version"],
                    "file": file_name,
                    "install_name": install_name_of(page),
                    "size": size,
                    "sha256": digest,
                }
                with open(os.path.join(folder, "map.json"), "w", encoding="utf-8") as stream:
                    json.dump(manifest, stream, indent=1)
                    stream.write("\n")
        else:
            page_fields.update({"page.state": "soon", "page.size": "-", "page.sha256": "-"})
        for template, prefix in MAP_TEMPLATES:
            language = "ru" if prefix.startswith("ru/") else "en"
            texts = page[language]
            language_fields = dict(page_fields)
            language_fields.update({
                "page.summary": html.escape(texts["summary"]),
                "page.screenshot_alt": html.escape(texts["screenshot_alt"]),
                # The description is HTML written in the repository.
                "page.description": texts["description"],
            })
            template_path = os.path.join(TEMPLATES, template)
            with open(template_path, encoding="utf-8") as stream:
                text = render(stream.read(), language_fields, os.path.relpath(template_path, HERE))
            target_folder = os.path.join(out, prefix, owner, name)
            os.makedirs(target_folder, exist_ok=True)
            with open(os.path.join(target_folder, "index.html"), "w", encoding="utf-8") as stream:
                stream.write(text)
        print("%-8s %-6s map/%s/%s/" % ("page", page_fields["page.state"], owner, name))


def install_name_of(page):
    return page["install_name"]


ASSET_LINK = re.compile(r'(href|src|srcset)="/([A-Za-z0-9_./-]+\.(?:css|js|webp|png|jpg|jpeg|svg|ico|gif))"')


def version_assets(out):
    """Pages link their stylesheet, scripts and pictures as /style.css?v=<hash of the file>: a browser that kept
    yesterday's style.css or screenshot (the server sends no Cache-Control) gets the new one with the new page."""
    digests = {}

    def versioned(match):
        path = match.group(2)
        if not os.path.isfile(os.path.join(out, path)):
            # A picture that is not in the build: nothing to version.
            return match.group(0)
        if path not in digests:
            with open(os.path.join(out, path), "rb") as stream:
                digests[path] = hashlib.sha256(stream.read()).hexdigest()[:10]
        return '%s="/%s?v=%s"' % (match.group(1), path, digests[path])

    for directory, _, names in os.walk(out):
        for name in names:
            if name.endswith(".html"):
                path = os.path.join(directory, name)
                with open(path, encoding="utf-8") as stream:
                    text = stream.read()
                with open(path, "w", encoding="utf-8") as stream:
                    stream.write(ASSET_LINK.sub(versioned, text))


def build(args):
    fields, files, sums_name = collect(args)
    # Every --map must belong to a map page; checked before anything is written.
    map_pages(args)
    out = os.path.abspath(args.out)
    if os.path.exists(out) and os.listdir(out):
        fail("%s is not empty" % out)
    fetch_avatars(out, fields, args.no_avatars)
    editor_shots(fields)
    trigger_highlighter = TriggerHighlighter()
    for directory, _, names in os.walk(SOURCE):
        relative = os.path.relpath(directory, SOURCE)
        target_directory = os.path.normpath(os.path.join(out, relative))
        os.makedirs(target_directory, exist_ok=True)
        for name in sorted(names):
            if name.startswith("."):
                continue
            source = os.path.join(directory, name)
            target = os.path.join(target_directory, name)
            if name.endswith(".html"):
                with open(source, encoding="utf-8") as stream:
                    text = render(stream.read(), fields, os.path.relpath(source, HERE))
                text = highlight_trigger_code(text, trigger_highlighter)
                text = UNRELEASED.sub("", text)
                with open(target, "w", encoding="utf-8") as stream:
                    stream.write(text)
            else:
                shutil.copy2(source, target)
    if files and not args.no_files:
        files_directory = os.path.join(out, FILES_PATH)
        os.makedirs(files_directory, exist_ok=True)
        for name, path, digest in files:
            # A copy, never a hard link: the map may be the player's own file that the game writes to.
            shutil.copy2(path, os.path.join(files_directory, name))
        with open(os.path.join(files_directory, sums_name), "w", encoding="utf-8") as stream:
            for name, _, digest in files:
                stream.write("%s  %s\n" % (digest, name))
    ChangelogPages(out, args.version).build()
    LatestJson(out, args.version).build()
    build_map_pages(args, fields, out)
    version_assets(out)
    for key in ("windows", "macos", "linux") + DOWNLOAD_MAP_KEYS + EDITOR_PACKAGE_KEYS:
        print("%-8s %-6s %s" % (key, fields[key + ".state"], fields[key + ".file"]))
    print("editor   %s" % ", ".join("%s %s" % (system, "ready" if fields["editor.%s.ready" % system] == "yes" else "soon")
                                    for system in EDITOR_SYSTEMS))
    print("built %s" % out)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--no-avatars", action="store_true",
                        help="do not download the credits' GitHub avatars; circles with initials instead")
    parser.add_argument("--version", required=True, help="the release's version, e.g. 0.1.0")
    parser.add_argument("--out", required=True, help="an empty or new folder for the site")
    parser.add_argument("--release", help="the folder with the packages and SHA256SUMS.txt")
    parser.add_argument("--map", action="append", default=[],
                        help="a map file to publish: one named as a DOWNLOAD_MAPS file gets its card on the download "
                             "pages; each also goes on the map page whose page.json names it as its source")
    parser.add_argument("--no-files", action="store_true", help="fill in the pages but do not copy the files")
    args = parser.parse_args()
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+([-+][0-9A-Za-z.-]+)?", args.version):
        fail("the version %r is not like 0.1.0" % args.version)
    build(args)


if __name__ == "__main__":
    main()
