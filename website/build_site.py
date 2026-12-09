#!/usr/bin/env python3
"""Builds the static site of endrts.com from website/src into a folder that is the site's root.

    build_site.py --version 0.1.0 --out <dir> [--release <dist>] [--map <Straight to Hormuz.endmap>] [--no-files]

--release is the folder scripts/release/package_release.py wrote: END-<version>-windows-x86.zip,
END-<version>-macos-arm64.zip, END-<version>-linux-x86_64.tar.gz and SHA256SUMS.txt. Each package found there is
checked against SHA256SUMS.txt (a package without a line, or with another sum, stops the build), copied to
<out>/download/files/ and its download card gets the size and the SHA-256. A package that is not there yet keeps its
card as "Coming soon". The same for --map. <out>/download/files/END-<version>-SHA256SUMS.txt lists every file
copied, in sha256sum's format, so the server can check the upload (publish.sh does).

--no-files fills the pages in the same way but does not copy the files (a preview of the pages only).

The pages in src are HTML with {{name}} fields (version, windows.url, windows.size, windows.sha256, windows.file,
windows.state, the same for macos, linux and map, and sums.url, sums.file). An unknown field, a field left over or
a long dash in a page stops the build.
"""

import argparse
import hashlib
import os
import re
import shutil
import sys
import urllib.parse

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(HERE, "src")
FILES_PATH = "download/files"
FILES_URL = "/" + FILES_PATH + "/"
MAP_NAME = "Straight to Hormuz.endmap"
PACKAGES = (
    ("windows", "END-%s-windows-x86.zip"),
    ("macos", "END-%s-macos-arm64.zip"),
    ("linux", "END-%s-linux-x86_64.tar.gz"),
)
FIELD = re.compile(r"\{\{([a-z0-9_.]+)\}\}")
LONG_DASHES = ("\u2014", "\u2013")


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
                  if entry.startswith("END-") and not entry.startswith("END-%s-" % version)]
        if others:
            print("note: %s also holds other versions, not published: %s" % (args.release, ", ".join(sorted(others))))
    for key, pattern in PACKAGES:
        name = pattern % version
        fields[key + ".file"] = name
        path = os.path.join(args.release, name) if args.release else None
        if path and os.path.isfile(path):
            digest = sha256_of(path)
            if name not in sums:
                fail("%s is not in %s/SHA256SUMS.txt" % (name, args.release))
            if sums[name] != digest:
                fail("%s: SHA-256 %s, SHA256SUMS.txt says %s" % (name, digest, sums[name]))
            ready(fields, key, name, path, digest)
            files.append((name, path, digest))
        else:
            soon(fields, key)
    fields["map.file"] = MAP_NAME
    if args.map:
        if not os.path.isfile(args.map):
            fail("no map file %s" % args.map)
        digest = sha256_of(args.map)
        ready(fields, "map", MAP_NAME, args.map, digest)
        files.append((MAP_NAME, args.map, digest))
    else:
        soon(fields, "map")
    sums_name = "END-%s-SHA256SUMS.txt" % version
    fields["sums.file"] = sums_name
    fields["sums.url"] = FILES_URL + urllib.parse.quote(sums_name) if files else "#"
    return fields, files, sums_name


def render(text, fields, where):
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


def build(args):
    fields, files, sums_name = collect(args)
    out = os.path.abspath(args.out)
    if os.path.exists(out) and os.listdir(out):
        fail("%s is not empty" % out)
    fetch_avatars(out, fields, args.no_avatars)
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
    for key in ("windows", "macos", "linux", "map"):
        print("%-8s %-6s %s" % (key, fields[key + ".state"], fields[key + ".file"]))
    print("built %s" % out)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--no-avatars", action="store_true",
                        help="do not download the credits' GitHub avatars; circles with initials instead")
    parser.add_argument("--version", required=True, help="the release's version, e.g. 0.1.0")
    parser.add_argument("--out", required=True, help="an empty or new folder for the site")
    parser.add_argument("--release", help="the folder with the packages and SHA256SUMS.txt")
    parser.add_argument("--map", help="Straight to Hormuz.endmap to publish")
    parser.add_argument("--no-files", action="store_true", help="fill in the pages but do not copy the files")
    args = parser.parse_args()
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+([-+][0-9A-Za-z.-]+)?", args.version):
        fail("the version %r is not like 0.1.0" % args.version)
    build(args)


if __name__ == "__main__":
    main()
