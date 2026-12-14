#!/usr/bin/env python3
"""Builds the static site of endrts.com from website/src into a folder that is the site's root.

    build_site.py --version 0.1.0 --out <dir> [--release <dist>] [--map <Straight to Hormuz.endmap>]... [--no-files]

--release is the folder scripts/release/package_release.py wrote: END-<version>-windows-x86.zip,
END-<version>-macos-arm64.dmg, END-<version>-linux-x86_64.tar.gz, the END Editor's END-Editor-<version>-windows-x64.zip,
END-Editor-<version>-macos-arm64.dmg and END-Editor-<version>-linux-x86_64.tar.gz (the editor pages' downloads: fields
editor_windows.*, editor_macos.*, editor_linux.*; the flag editor.packages is "yes" when at least one is there), and
SHA256SUMS.txt. The macOS package is the disk
image; a release that has END-<version>-macos-arm64.zip instead (END 0.1.0 as first uploaded, signed ad hoc only)
publishes that zip, and the flag macos.dmg ("yes" or "no") tells the download pages which install steps
to show. Each package found there is
checked against SHA256SUMS.txt (a package without a line, or with another sum, stops the build), copied to
<out>/download/files/ and its download card gets the size and the SHA-256. A package that is not there yet keeps its
card as "Coming soon". The same for --map. <out>/download/files/END-<version>-SHA256SUMS.txt lists every file
copied, in sha256sum's format, so the server can check the upload (publish.sh does).

--no-files fills the pages in the same way but does not copy the files (a preview of the pages only).

Map pages, GitHub style (endrts.com/map/<owner>/<map>/ and /ru/map/<owner>/<map>/): every website/maps/<owner>/<map>/
page.json (title, version, install_name, source, screenshot, the English and Russian texts) is rendered with
templates/map.html and templates/map.ru.html. The --map file whose name is the page's "source" becomes
map/<owner>/<map>/<map>.endmap, with map.json next to it (format 1: owner, map, title, version, file, install_name, size,
sha256: what the game reads to open endrts://map/<owner>/<map>, end_links::MapManifestParser) and minimap.png (the map's
own preview from inside the .endmap). A page without its file says "Coming soon" and has no map.json. A --map file
whose name is no page's "source" stops the build (a renamed copy would otherwise empty the map page on the site).
Owner and map names are those the game accepts in a link (end_links::MapNameRules): 1..64 of a-z, 0-9, '-' and '_'.

The pages in src are HTML with {{name}} fields (version, windows.url, windows.size, windows.sha256, windows.file,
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
import hashlib
import html
import json
import os
import re
import shutil
import sqlite3
import struct
import sys
import urllib.parse
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(HERE, "src")
FILES_PATH = "download/files"
FILES_URL = "/" + FILES_PATH + "/"
MAP_NAME = "Straight to Hormuz.endmap"
# Each system's package names, the first the current form: a release folder may hold an older form (0.1.0 shipped the
# macOS app as a zip, later releases as a disk image).
PACKAGES = (
    ("windows", ("END-%s-windows-x86.zip",)),
    ("macos", ("END-%s-macos-arm64.dmg", "END-%s-macos-arm64.zip")),
    ("linux", ("END-%s-linux-x86_64.tar.gz",)),
    # GeneralsX @feature fnc12 14/12/2026 The END Editor's packages, on the editor pages.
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
    fields = {"version": version}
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
    fields["map.file"] = MAP_NAME
    download_map = args.map[0] if args.map else None
    if download_map:
        if not os.path.isfile(download_map):
            fail("no map file %s" % download_map)
        digest = sha256_of(download_map)
        ready(fields, "map", MAP_NAME, download_map, digest)
        files.append((MAP_NAME, download_map, digest))
    else:
        soon(fields, "map")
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


def png_of_tga(data):
    """An uncompressed true colour TGA (the game's map preview, preview.tga) as a PNG, without alpha."""
    if len(data) < 18:
        fail("preview.tga is too short")
    id_length, colour_map_type, image_type = data[0], data[1], data[2]
    width, height, bits, descriptor = struct.unpack_from("<HHBB", data, 12)
    if colour_map_type != 0 or image_type != 2 or bits not in (24, 32) or not 0 < width <= 1024 or not 0 < height <= 1024:
        fail("preview.tga is not an uncompressed 24 or 32 bit image")
    pixel_bytes = bits // 8
    stride = width * pixel_bytes
    pixels = data[18 + id_length:]
    if len(pixels) < stride * height:
        fail("preview.tga is cut short")
    rows = bytearray()
    for y in range(height):
        source_row = y if descriptor & 0x20 else height - 1 - y
        row = pixels[source_row * stride:(source_row + 1) * stride]
        rows.append(0)
        for x in range(width):
            blue, green, red = row[x * pixel_bytes:x * pixel_bytes + 3]
            rows += bytes((red, green, blue))

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xFFFFFFFF)

    header = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(bytes(rows), 9)) + chunk(b"IEND", b"")


def preview_of(endmap):
    """preview.tga from inside an .endmap (an SQLite file: the map_files table)."""
    uri = "file:" + urllib.parse.quote(os.path.abspath(endmap)) + "?mode=ro&immutable=1"
    connection = sqlite3.connect(uri, uri=True)
    try:
        row = connection.execute("SELECT bytes FROM map_files WHERE name = 'preview.tga'").fetchone()
    except sqlite3.DatabaseError as error:
        fail("%s is not an END map file: %s" % (endmap, error))
    finally:
        connection.close()
    if row is None:
        fail("%s has no preview.tga" % endmap)
    return png_of_tga(bytes(row[0]))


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
        width, height = page["screenshot_size"]
        page_fields.update({
            "page.owner": owner,
            "page.name": name,
            "page.title": html.escape(page["title"]),
            "page.version": html.escape(page["version"]),
            "page.install_name": html.escape(install_name_of(page)),
            "page.file": file_name,
            "page.link": "endrts://map/%s/%s" % (owner, name),
            "page.screenshot": page["screenshot"],
            "page.screenshot_width": str(width),
            "page.screenshot_height": str(height),
        })
        if source:
            digest = sha256_of(source)
            size = os.path.getsize(source)
            if not 0 < size <= MAP_MAXIMUM_SIZE:
                fail("%s: %d bytes" % (source, size))
            page_fields.update({"page.state": "ready", "page.size": size_text(source), "page.sha256": digest})
            with open(os.path.join(folder, "minimap.png"), "wb") as stream:
                stream.write(preview_of(source))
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
            # A map page's minimap before its map is published: nothing to version yet.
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
    build_map_pages(args, fields, out)
    version_assets(out)
    for key in ("windows", "macos", "linux", "map") + EDITOR_PACKAGE_KEYS:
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
                        help="a map file to publish: the first is the download page's Straight to Hormuz.endmap; each also "
                             "goes on the map page whose page.json names it as its source")
    parser.add_argument("--no-files", action="store_true", help="fill in the pages but do not copy the files")
    args = parser.parse_args()
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+([-+][0-9A-Za-z.-]+)?", args.version):
        fail("the version %r is not like 0.1.0" % args.version)
    build(args)


if __name__ == "__main__":
    main()
