#!/usr/bin/env python3
"""Make END's player packages (the first player release, docs/HOWTO/END-RELEASE.md).

    package_release.py windows --game <folder> --end-maps <EndMaps.big> --editor-package <END-Editor zip> --out <dist>
    package_release.py macos   --app <game .app> --end-maps <EndMaps.big> --out <dist>
    package_release.py linux   --flatpak <END.flatpak> --out <dist>
    package_release.py macos-sign <app> [<app> ...]
    package_release.py editor-windows --editor <folder> --out <dist>
    package_release.py editor-macos   --app <END Editor.app> --out <dist>
    package_release.py editor-linux   --flatpak <END-Editor.flatpak> --out <dist>
    package_release.py sums    <dist>
    package_release.py check   <package archive>

windows: --game is the Windows build's runtime folder (END.exe, its DLLs, fonts/, generalsx.big: what
build-windows.yml collects). The package is END-<version>-windows-x86.zip with one folder END-<version>/: END.exe
(the game, as the build names it), the DLLs, fonts/, generalsx.big, EndMaps.big, README.txt, VERSION.txt, LICENSE.txt.
macos: --app is the bundle of scripts/build/macos/bundle-macos-zh.sh (GX_BUNDLE_APP_OUTPUT). The package is
END-<version>-macos-arm64.dmg, a disk image whose window shows END.app (named, versioned, EndMaps.big in its
Resources), a link to /Applications to drag it onto and README.txt (make_dmg). The game asks the player where Zero
Hour is when it finds none, so nothing else is in it. With a Developer ID certificate in the keychain (see
DEVELOPER_ID_TEAM) the app is signed with it (with the hardened runtime), notarized and stapled, then the disk image
signed, notarized and stapled; without
one, the app is signed ad hoc so it runs on Apple Silicon, and the README tells the player how to allow it.
macos-sign: signs and notarizes app bundles in place the same way (the END Editor's).
linux: --flatpak is the bundle of scripts/build/linux/build-linux-flatpak.sh <preset> END (flatpak/studio.fnc.END.yml,
EndMaps.big built in from release-input/). A Flatpak, because it brings its own runtime: a plain build needs the glibc
of the Ubuntu it was built on. The package is END-<version>-linux-x86_64.tar.gz with one folder END-<version>/:
END-<version>.flatpak, install.sh, README.txt. The game asks where Zero Hour is when it finds none.
editor-windows: --editor is the folder Editor/windows/build.ps1 publishes (END Editor.exe, self-contained .NET 8,
the core's end_editor_core_c.dll and the pinned end_sqlite3.dll). The package is END-Editor-<version>-windows-x64.zip
with one folder END-Editor-<version>/: the editor, README.txt, VERSION.txt, LICENSE.txt. Not signed yet (SignPath
signs END.exe only).
editor-macos: --app is the bundle of Editor/macos/build.sh. The package is END-Editor-<version>-macos-arm64.dmg, like
the game's: "END Editor.app" (versioned), a link to /Applications and README.txt; signed with the Developer ID,
notarized and stapled like END.app (ad hoc without the certificate).
editor-linux: --flatpak is the bundle of scripts/build/linux/build-editor-flatpak.sh (studio.fnc.END.Editor). The
package is END-Editor-<version>-linux-x86_64.tar.gz with one folder END-Editor-<version>/:
END-Editor-<version>.flatpak, install.sh, README.txt, VERSION.txt, LICENSE.txt.
The editor packages hold no game data either: the editor opens the folder it used last, else the one END remembers in
its Settings.ini, else the ones it finds, else it asks where Zero Hour is.
sums: SHA256SUMS.txt over the packages in <dist> (the game's and the editor's).
check: opens a package and checks what a player needs is in it (the game, END's archives with the map, the
README, the version), and for Windows that END.exe carries the UTF-8 code page manifest, the version resource with
ProductName "END" and ProductVersion end-version.txt (what SignPath's signing requires, .signpath/), END's icon
(GeneralsMD/Code/Main/end-game.ico), that it is the only program in it, and no EA DLL; for macOS that END.app's icon
is END's (assets/end-game/end-game.icns).
exe-icon: checks that a built END.exe carries END's icon (the Windows build checks it before it uploads the game).

The version is end-version.txt and the commit (its first 9 hex digits, as the game shows it: "END 0.1.0
(1a2b3c4d5)"); --commit overrides the commit (default: git rev-parse HEAD). Nothing is uploaded anywhere.
"""
import argparse
import hashlib
import json
import os
import plistlib
import shutil
import stat
import struct
import subprocess
import sys
import tarfile
import tempfile
import zipfile
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
README_DIR = os.path.join(HERE, "readme")
MAP_NAME = "Straight to Hormuz"
MAP_ENTRY = "Maps\\%s\\%s.endmap" % (MAP_NAME, MAP_NAME)
BUNDLE_ID = "studio.fnc.end"
# END's own icon "A1" (the graphite shield): END.exe carries GAME_ICON_WINDOWS
# (GeneralsMD/Code/Main/RTS.RC), END.app carries GAME_ICON_MACOS (scripts/build/macos/bundle-macos-zh.sh).
GAME_ICON_WINDOWS = os.path.join(ROOT, "GeneralsMD", "Code", "Main", "end-game.ico")
GAME_ICON_MACOS = os.path.join(ROOT, "assets", "end-game", "end-game.icns")
# The END Editor's packages next to the game's (docs/HOWTO/END-RELEASE.md).
EDITOR_NAME = "END Editor"
EDITOR_APP = "END Editor.app"
EDITOR_EXE = "END Editor.exe"
EDITOR_BUNDLE_ID = "studio.fnc.end-editor"
# The one download of Windows and Linux: END-<version>/Game and END-<version>/Editor side by side, so the editor finds
# that END (Editor/windows GameFolders.EndNextToEditor, Editor/linux GameFolders::endNextToEditor).
BUNDLE_GAME = "Game"
BUNDLE_EDITOR = "Editor"
EDITOR_FLATPAK_ID = "studio.fnc.END.Editor"
EDITOR_ICON_WINDOWS = os.path.join(ROOT, "Editor", "icons", "end-editor.ico")
EDITOR_ICON_MACOS = os.path.join(ROOT, "Editor", "icons", "end-editor.icns")
# The Windows editor's own files besides .NET's: the core and the pinned SQLite (Editor/windows/build.ps1).
EDITOR_WINDOWS_FILES = (EDITOR_EXE, "end_editor_core_c.dll", "end_sqlite3.dll")


def end_version():
    with open(os.path.join(ROOT, "end-version.txt"), encoding="utf-8") as stream:
        version = stream.readline().strip()
    parts = version.split(".")
    if len(parts) != 3 or not all(part.isdigit() for part in parts):
        sys.exit("end-version.txt must hold MAJOR.MINOR.PATCH, not %r" % version)
    return version


def commit_of(args):
    commit = args.commit or subprocess.check_output(["git", "-C", ROOT, "rev-parse", "HEAD"], text=True).strip()
    return commit[:9]


def version_text(version, commit, product="END"):
    return "%s %s (%s)" % (product, version, commit)


def is_editor_package(archive):
    return os.path.basename(archive).startswith("END-Editor-")


def readme_text(platform, version, commit, extra=None, product="END"):
    """README-<platform>.txt filled in; platform "editor-windows" and so on for the editor's."""
    with open(os.path.join(README_DIR, "README-%s.txt" % platform), encoding="utf-8") as stream:
        text = stream.read()
    text = text.replace("{VERSION}", version).replace("{VERSION_TEXT}", version_text(version, commit, product))
    for key, value in (extra or {}).items():
        text = text.replace("{%s}" % key, value)
    for dash in ("—", "–"):
        if dash in text:
            sys.exit("README-%s.txt has a long dash; write '-'" % platform)
    return text


def write_text(path, text, newline="\n"):
    with open(path, "w", encoding="utf-8", newline=newline) as stream:
        stream.write(text)


def big_entries(path):
    """The file names in a BIG archive (EA's format: BIGF, little endian size, big endian count and offsets)."""
    with open(path, "rb") as stream:
        data = stream.read()
    if data[:4] not in (b"BIGF", b"BIG4"):
        raise ValueError("%s is not a BIG archive" % path)
    count = int.from_bytes(data[8:12], "big")
    names = []
    position = 16
    for _ in range(count):
        position += 8
        end = data.index(b"\0", position)
        names.append(data[position:end].decode("latin-1"))
        position = end + 1
    return names


def check_end_maps(path):
    names = big_entries(path)
    if MAP_ENTRY not in names:
        sys.exit("%s does not hold %s (it holds %s)" % (path, MAP_ENTRY, names))


def copy_tree(source, destination):
    shutil.copytree(source, destination, symlinks=True)


def make_zip(folder, name, archive):
    """A zip of folder/name, keeping symbolic links and the executable bit."""
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as zip_file:
        top = os.path.join(folder, name)
        for directory, subdirectories, files in os.walk(top):
            subdirectories.sort()
            entries = sorted(files) + [entry for entry in subdirectories if os.path.islink(os.path.join(directory, entry))]
            for entry in entries:
                path = os.path.join(directory, entry)
                relative = os.path.relpath(path, folder).replace(os.sep, "/")
                info = zipfile.ZipInfo(relative)
                mode = os.lstat(path).st_mode
                info.external_attr = (mode & 0xFFFF) << 16
                info.compress_type = zipfile.ZIP_DEFLATED
                if os.path.islink(path):
                    zip_file.writestr(info, os.readlink(path))
                else:
                    with open(path, "rb") as stream:
                        zip_file.writestr(info, stream.read())


MACOS_NAMES = {(10, 15): "Catalina", (11, 0): "Big Sur", (12, 0): "Monterey", (13, 0): "Ventura", (14, 0): "Sonoma",
               (15, 0): "Sequoia", (26, 0): "Tahoe"}

# END @build fnc12 01/01/2027 The floor of the minimum macOS the package reports: 10.15 Catalina, the oldest the Intel
# build (macos-vulkan-x64) could aim at. An Apple Silicon Mach-O says 11.0 or newer by itself.
MACOS_OLDEST = (10, 15)


# The oldest macOS END's macOS package runs on: every Mach-O in END.app must be built for it or older (the triplet
# cmake/triplets/arm64-osx.cmake, CMAKE_OSX_DEPLOYMENT_TARGET in CMakePresets.json, DXVK in cmake/dx8.cmake).
MACOS_DEPLOYMENT_TARGET = (14, 0)


def macos_minimums(folder):
    """{path: (major, minor)}: the minimum macOS (LC_BUILD_VERSION minos, or LC_VERSION_MIN_MACOSX) of every Mach-O
    file under folder."""
    minimums = {}
    for directory, _, files in os.walk(folder):
        for entry in files:
            path = os.path.join(directory, entry)
            if os.path.islink(path):
                continue
            with open(path, "rb") as stream:
                magic = stream.read(4)
            if magic not in (b"\xcf\xfa\xed\xfe", b"\xce\xfa\xed\xfe", b"\xca\xfe\xba\xbe"):
                continue
            output = subprocess.run(["otool", "-l", path], capture_output=True, text=True).stdout.split("\n")
            newest = None
            for index, line in enumerate(output):
                if line.strip() not in ("cmd LC_BUILD_VERSION", "cmd LC_VERSION_MIN_MACOSX"):
                    continue
                for following in output[index:index + 6]:
                    parts = following.split()
                    if len(parts) == 2 and parts[0] in ("minos", "version"):
                        numbers = tuple(int(part) for part in parts[1].split(".")[:2])
                        numbers = numbers + (0,) * (2 - len(numbers))
                        newest = numbers if newest is None else max(newest, numbers)
                        break
            if newest is None:
                newest = (99, 0)  # no minimum at all: nothing says it runs on the oldest macOS
            minimums[path] = newest
    return minimums


def macos_minimum(app):
    """The newest minimum macOS of the bundle's Mach-O files: the app's real minimum."""
    return max([MACOS_OLDEST] + list(macos_minimums(app).values()))


def macos_name(minimum):
    """The player's name of a minimum macOS: "macOS 14 Sonoma", "macOS 10.15 Catalina", "macOS 14.4"."""
    # END @build fnc12 01/01/2027 Before macOS 11 the minor number was the release (10.15), after it the major.
    number = "%d.%d" % minimum if minimum[1] != 0 or minimum[0] == 10 else "%d" % minimum[0]
    name = MACOS_NAMES.get(minimum)
    return "macOS %s %s" % (number, name) if name else "macOS " + number


def macos_too_new(folder):
    """The Mach-O files under folder that need a macOS newer than MACOS_DEPLOYMENT_TARGET, as "path (minos)" lines."""
    return ["%s (%d.%d)" % ((os.path.relpath(path, folder),) + minimum)
            for path, minimum in sorted(macos_minimums(folder).items()) if minimum > MACOS_DEPLOYMENT_TARGET]


# Developer ID signing and notarization of the macOS package. The certificate ("Developer ID Application: <name>
# (<team>)") and the notarytool profile live in the login keychain of the Mac that packages (the mac-laptop runner):
#   security find-identity -v -p codesigning
#   xcrun notarytool store-credentials end-notary --key AuthKey_<id>.p8 --key-id <id> --issuer <issuer id>
# Without the certificate the package is signed ad hoc as before (any other machine), and says so. Overrides:
# END_SIGN_IDENTITY (a certificate name or SHA-1), END_NOTARY_PROFILE (default end-notary), END_SIGNING=adhoc (no
# Developer ID even when there is one), END_NOTARIZE=0 (sign with the Developer ID but do not notarize).
DEVELOPER_ID_TEAM = "QDTPG5DB79"
NOTARY_PROFILE = "end-notary"
MACH_O_MAGICS = (b"\xcf\xfa\xed\xfe", b"\xce\xfa\xed\xfe", b"\xca\xfe\xba\xbe", b"\xbe\xba\xfe\xca")
# run.sh hands the game its libraries in DYLD_LIBRARY_PATH and SagePatch in DYLD_INSERT_LIBRARIES; the hardened runtime
# drops both for an executable without this entitlement. Library validation stays on: every dylib in the bundle carries
# the same team's signature. No JIT entitlement: MoltenVK and DXVK compile shaders through Metal, not into executable
# memory of the process.
EXECUTABLE_ENTITLEMENTS = {"com.apple.security.cs.allow-dyld-environment-variables": True}


# The "FIRST START" part of README-macos.txt ({MACOS_FIRST_START}).
MACOS_FIRST_START_SIGNED = """END is signed with its Developer ID and checked by Apple (notarized).
Double-click END.app in Applications. The first time macOS asks whether to
open an app downloaded from the internet: click Open."""
MACOS_FIRST_START_ADHOC = """This build of END is not notarized by Apple, so macOS blocks
the first start.
- Double-click END.app. macOS says it cannot check it. Click Done.
- Open System Settings > Privacy & Security, scroll down, click "Open Anyway"
  next to END, and confirm.
Or, in Terminal, remove the download quarantine once:
    xattr -dr com.apple.quarantine /Applications/END.app
After that END starts like any app."""


def developer_id_identity():
    """The Developer ID Application certificate to sign with, or None (then: ad hoc)."""
    if os.environ.get("END_SIGNING") == "adhoc":
        return None
    wanted = os.environ.get("END_SIGN_IDENTITY")
    output = subprocess.run(["security", "find-identity", "-v", "-p", "codesigning"], capture_output=True,
                            text=True).stdout
    for line in output.splitlines():
        parts = line.strip().split(None, 2)
        if len(parts) < 3 or not parts[2].startswith('"Developer ID Application:'):
            continue
        sha1, name = parts[1], parts[2].strip('"')
        if wanted:
            if wanted in (sha1, name):
                return name
        elif name.endswith("(%s)" % DEVELOPER_ID_TEAM):
            return name
    if wanted:
        sys.exit("END_SIGN_IDENTITY=%s is not a valid Developer ID Application certificate in the keychain" % wanted)
    return None


def is_mach_o(path):
    if os.path.islink(path) or not os.path.isfile(path):
        return False
    with open(path, "rb") as stream:
        return stream.read(4) in MACH_O_MAGICS


def is_executable_mach_o(path):
    """A Mach-O main program (MH_EXECUTE), not a dylib or bundle: it gets the entitlements."""
    output = subprocess.run(["otool", "-hv", path], capture_output=True, text=True).stdout
    return " EXECUTE " in output


def codesign(path, identity, entitlements=None):
    command = ["codesign", "--force", "--sign", identity, "--options", "runtime", "--timestamp"]
    if entitlements:
        command += ["--entitlements", entitlements]
    subprocess.check_call(command + [path])


def sign_app_developer_id(app, identity, executable_entitlements=EXECUTABLE_ENTITLEMENTS):
    """Every Mach-O inside the bundle first (the deepest first), then the bundle: hardened runtime, a secure timestamp,
    the entitlements only on main programs (none when executable_entitlements is empty: the END Editor needs none). No
    --deep: it would sign the nested code without its entitlements."""
    with tempfile.TemporaryDirectory() as work:
        entitlements = None
        if executable_entitlements:
            entitlements = os.path.join(work, "entitlements.plist")
            with open(entitlements, "wb") as stream:
                plistlib.dump(executable_entitlements, stream)
        nested = []
        for directory, _, files in os.walk(app):
            nested += [os.path.join(directory, entry) for entry in files if is_mach_o(os.path.join(directory, entry))]
        nested.sort(key=lambda path: (-path.count(os.sep), path))
        for path in nested:
            codesign(path, identity, entitlements if is_executable_mach_o(path) else None)
        with open(os.path.join(app, "Contents", "Info.plist"), "rb") as stream:
            main = plistlib.load(stream).get("CFBundleExecutable", "")
        main_path = os.path.join(app, "Contents", "MacOS", main)
        codesign(app, identity, entitlements if is_mach_o(main_path) and is_executable_mach_o(main_path) else None)
    subprocess.check_call(["codesign", "--verify", "--deep", "--strict", "--verbose=2", app])


def notarize(path, profile):
    """Sends path (a zip, dmg or pkg) to Apple's notary service and waits; exits with Apple's log when it is not
    accepted. The credentials stay in the keychain profile: nothing secret is on a command line."""
    print("notarizing %s (notarytool profile %s), this takes a few minutes" % (os.path.basename(path), profile))
    result = subprocess.run(["xcrun", "notarytool", "submit", path, "--keychain-profile", profile, "--wait",
                             "--timeout", "2h", "--output-format", "json"], capture_output=True, text=True)
    try:
        answer = json.loads(result.stdout)
    except ValueError:
        sys.exit("notarytool failed (%d): %s%s" % (result.returncode, result.stdout, result.stderr))
    submission = answer.get("id", "")
    print("notary submission %s: %s" % (submission, answer.get("status")))
    if answer.get("status") != "Accepted":
        if submission:
            subprocess.run(["xcrun", "notarytool", "log", submission, "--keychain-profile", profile])
        sys.exit("notarization of %s: %s" % (path, answer.get("status") or answer.get("message") or result.stderr))


def sign_and_notarize_app(app, executable_entitlements=EXECUTABLE_ENTITLEMENTS):
    """Signs app with the Developer ID and notarizes and staples it, or signs it ad hoc when this Mac has no Developer
    ID. Returns "notarized", "signed" (Developer ID, END_NOTARIZE=0) or "adhoc"."""
    identity = developer_id_identity()
    if identity is None:
        print("no Developer ID Application certificate of team %s in the keychain (or END_SIGNING=adhoc): %s is "
              "signed ad hoc, players must allow it in Privacy & Security" % (DEVELOPER_ID_TEAM, os.path.basename(app)))
        subprocess.check_call(["codesign", "--force", "--deep", "--sign", "-", app])
        subprocess.check_call(["codesign", "--verify", "--deep", "--strict", app])
        return "adhoc"
    print("signing %s with %s" % (os.path.basename(app), identity))
    sign_app_developer_id(app, identity, executable_entitlements)
    if os.environ.get("END_NOTARIZE", "1") == "0":
        print("END_NOTARIZE=0: %s is signed, not notarized" % os.path.basename(app))
        return "signed"
    profile = os.environ.get("END_NOTARY_PROFILE", NOTARY_PROFILE)
    with tempfile.TemporaryDirectory() as work:
        upload = os.path.join(work, os.path.splitext(os.path.basename(app))[0] + ".zip")
        subprocess.check_call(["ditto", "-c", "-k", "--keepParent", app, upload])
        notarize(upload, profile)
    subprocess.check_call(["xcrun", "stapler", "staple", app])
    subprocess.check_call(["xcrun", "stapler", "validate", app])
    subprocess.check_call(["spctl", "--assess", "--type", "execute", "-vv", app])
    return "notarized"

# The macOS package is a disk image: a Finder window with END.app, a link to /Applications to drag it onto and
# README.txt. dmgbuild (a pinned PyPI release, installed by hash into a virtual environment of
# its own) writes the window's .DS_Store and the /Applications link itself: no Finder and no AppleScript are involved.
DMGBUILD_REQUIREMENTS = """\
dmgbuild==1.6.7 --hash=sha256:37ee5771c377beb3203d9164aae8046ffed8531c06edf9227f5788b3c599b1bf
ds_store==1.3.3 --hash=sha256:b92a371efbf1b4ccce2a04d1ed13fceacc4736c81ba09cf5aefb74c088160a35
mac_alias==2.2.3 --hash=sha256:7362b521d2132ef92f606a37abfed5fcd849ceb2f28b6f9743e014b02af92f0d
"""
# The window: 640 x 480 points with its title bar (which takes 28 to 32 of them, more on newer macOS), the
# background as big, two rows of 112-point icons within the top 400 so no row ever needs a scroll bar. The arrow of the
# background points from END.app to Applications; the README sits below, in the middle.
DMG_WINDOW = (640, 480)
DMG_ICON_SIZE = 112
DMG_APP_PLACE = (160, 130)
DMG_APPLICATIONS_PLACE = (480, 130)
DMG_README_PLACE = (320, 295)
DMG_BACKGROUND_COLOR = (247, 247, 249)
DMG_ARROW_COLOR = (154, 163, 178)
# dmgbuild's options are a dict of plain values; tuples where it unpacks them.
DMGBUILD_RUNNER = """
import json, sys
from dmgbuild import build_dmg
options = json.load(open(sys.argv[3]))
options["window_rect"] = tuple(tuple(part) for part in options["window_rect"])
options["icon_locations"] = {name: tuple(place) for name, place in options["icon_locations"].items()}
build_dmg(sys.argv[1], sys.argv[2], settings=options)
"""


def dmgbuild_python():
    """The Python of a virtual environment with dmgbuild, made once per dmgbuild version (END_TOOLS_CACHE, default
    ~/Library/Caches/END/release-tools)."""
    cache = os.environ.get("END_TOOLS_CACHE", os.path.expanduser("~/Library/Caches/END/release-tools"))
    environment = os.path.join(cache, "dmgbuild-1.6.7")
    python = os.path.join(environment, "bin", "python3")
    if not os.path.isfile(os.path.join(environment, "ready")):
        shutil.rmtree(environment, ignore_errors=True)
        subprocess.check_call([sys.executable, "-m", "venv", environment])
        requirements = os.path.join(environment, "requirements.txt")
        write_text(requirements, DMGBUILD_REQUIREMENTS)
        subprocess.check_call([python, "-m", "pip", "install", "--quiet", "--disable-pip-version-check",
                               "--require-hashes", "--no-deps", "--only-binary", ":all:", "-r", requirements])
        write_text(os.path.join(environment, "ready"), "")
    return python


def write_png(path, width, height, pixel):
    """An RGB PNG of pixel(x, y) -> (r, g, b) (zlib and struct, no imaging library)."""
    rows = bytearray()
    for y in range(height):
        rows.append(0)
        for x in range(width):
            rows.extend(pixel(x, y))

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)
    with open(path, "wb") as stream:
        stream.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
                     + chunk(b"IDAT", zlib.compress(bytes(rows), 9)) + chunk(b"IEND", b""))


def write_dmg_background(folder):
    """background.png and background@2x.png: a plain light window with a grey arrow from END.app to Applications."""
    left, right = DMG_APP_PLACE[0] + 100, DMG_APPLICATIONS_PLACE[0] - 100
    middle = DMG_APP_PLACE[1]
    head_length, head_half, shaft_half = 34.0, 24.0, 7.0

    def inside(x, y):
        if left <= x <= right - head_length and abs(y - middle) <= shaft_half:
            return True
        return right - head_length <= x <= right and abs(y - middle) <= head_half * (right - x) / head_length

    def blend(coverage):
        return bytes(round(background + (arrow - background) * coverage)
                     for background, arrow in zip(DMG_BACKGROUND_COLOR, DMG_ARROW_COLOR))
    plain = bytes(DMG_BACKGROUND_COLOR)
    paths = []
    for scale, suffix in ((1, ""), (2, "@2x")):
        def pixel(x, y):
            if not (left - 1 <= x / scale <= right + 1 and abs(y / scale - middle) <= head_half + 1):
                return plain
            samples = 4
            hits = sum(inside((x + (i + 0.5) / samples) / scale, (y + (j + 0.5) / samples) / scale)
                       for i in range(samples) for j in range(samples))
            return blend(hits / float(samples * samples)) if hits else plain
        path = os.path.join(folder, "background%s.png" % suffix)
        write_png(path, DMG_WINDOW[0] * scale, DMG_WINDOW[1] * scale, pixel)
        paths.append(path)
    return paths[0]


def make_dmg(app, readme, volume_name, image):
    """A compressed (LZFSE) disk image of the app and the README with the /Applications link (DMG_*_PLACE)."""
    with tempfile.TemporaryDirectory() as work:
        options = {
            "format": "ULFO",
            "filesystem": "HFS+",
            "files": [app, readme],
            "symlinks": {"Applications": "/Applications"},
            "background": write_dmg_background(work),
            "window_rect": [[200, 120], list(DMG_WINDOW)],
            "icon_size": DMG_ICON_SIZE,
            "text_size": 13,
            "icon_locations": {os.path.basename(app): list(DMG_APP_PLACE), "Applications": list(DMG_APPLICATIONS_PLACE),
                               os.path.basename(readme): list(DMG_README_PLACE)},
        }
        settings = os.path.join(work, "settings.json")
        write_text(settings, json.dumps(options))
        runner = os.path.join(work, "runner.py")
        write_text(runner, DMGBUILD_RUNNER)
        if os.path.exists(image):
            os.remove(image)
        subprocess.check_call([dmgbuild_python(), "-I", runner, image, volume_name, settings])


def sign_and_notarize_dmg(image, identity):
    """The disk image signed with the Developer ID, notarized (which covers what is in it) and
    stapled, so Gatekeeper accepts it offline."""
    subprocess.check_call(["codesign", "--force", "--sign", identity, "--timestamp", image])
    if os.environ.get("END_NOTARIZE", "1") == "0":
        return "signed"
    notarize(image, os.environ.get("END_NOTARY_PROFILE", NOTARY_PROFILE))
    subprocess.check_call(["xcrun", "stapler", "staple", image])
    subprocess.check_call(["xcrun", "stapler", "validate", image])
    subprocess.check_call(["spctl", "--assess", "--type", "open", "--context", "context:primary-signature", "-vv",
                           image])
    return "notarized"


class MountedImage:
    """with MountedImage(image) as folder: the disk image attached read only, without Finder, detached at the end."""

    def __init__(self, image):
        self.image = image
        self.folder = None

    def __enter__(self):
        self.folder = tempfile.mkdtemp()
        subprocess.check_call(["hdiutil", "attach", "-quiet", "-nobrowse", "-readonly", "-noautoopen",
                               "-mountpoint", self.folder, self.image])
        return self.folder

    def __exit__(self, *_):
        subprocess.call(["hdiutil", "detach", "-quiet", "-force", self.folder])
        shutil.rmtree(self.folder, ignore_errors=True)


def check_app_icon(app):
    """The bundle's icon (Info.plist CFBundleIconFile) is an .icns in Contents/Resources: an app without one shows
    the blank generic icon in Finder and the Dock (the END Editor's is Editor/icons/end-editor.icns)."""
    with open(os.path.join(app, "Contents", "Info.plist"), "rb") as stream:
        name = plistlib.load(stream).get("CFBundleIconFile", "")
    if not name:
        sys.exit("%s has no icon (no CFBundleIconFile in its Info.plist)" % app)
    if not name.endswith(".icns"):
        name += ".icns"
    icon = os.path.join(app, "Contents", "Resources", name)
    if not os.path.isfile(icon):
        sys.exit("%s has no icon: Contents/Resources/%s is missing" % (app, name))
    with open(icon, "rb") as stream:
        if stream.read(4) != b"icns":
            sys.exit("%s has no icon: Contents/Resources/%s is not an .icns file" % (app, name))


def sign_macos_app(args):
    """macos-sign: an app built elsewhere (the END Editor's bundle), signed and notarized in place like END.app."""
    for app in args.app:
        if not os.path.isfile(os.path.join(app, "Contents", "Info.plist")):
            sys.exit("%s is not an app bundle" % app)
        check_app_icon(app)
        print("%s: %s" % (app, sign_and_notarize_app(app)))


def check_windows_game(game):
    """The Windows build's runtime folder has the game, END.exe (the build names it so: GeneralsMD/Code/Main)."""
    if not os.path.isfile(os.path.join(game, "END.exe")):
        sys.exit("no END.exe in %s" % game)


def copy_windows_game(game, folder):
    """The runtime folder into the package's folder, every name as it is, without what a player must not get."""
    for entry in sorted(os.listdir(game)):
        source = os.path.join(game, entry)
        if entry.lower() in ("install.txt", "binkw32.dll", "mss32.dll") or entry.lower().endswith(".pdb"):
            continue  # EA's DLLs come with the player's game; the debug symbols stay with the CI
        target = os.path.join(folder, entry)
        if os.path.isdir(source):
            copy_tree(source, target)
        else:
            shutil.copy2(source, target)


def unpack_editor_package(package, folder):
    """The editor package's own folder (END-Editor-<version>/) unpacked into folder."""
    version = end_version()
    inside = "END-Editor-%s/" % version
    with zipfile.ZipFile(package) as zip_file:
        for entry in zip_file.namelist():
            if not entry.startswith(inside):
                sys.exit("%s: %s is not inside %s" % (package, entry, inside))
            if entry.endswith("/"):
                continue
            target = os.path.join(folder, *entry[len(inside):].split("/"))
            os.makedirs(os.path.dirname(target), exist_ok=True)
            with zip_file.open(entry) as source, open(target, "wb") as stream:
                shutil.copyfileobj(source, stream)


def package_windows(args):
    """windows: END-<version>-windows.zip, one END-<version> folder with the game in Game and, from --editor-package
    (the editor-windows package), the END Editor in Editor beside it: the editor finds that END (its Play, END's
    official maps)."""
    version = end_version()
    commit = commit_of(args)
    game = args.game
    check_windows_game(game)
    check_end_maps(args.end_maps)
    name = "END-%s" % version
    stage = tempfile.mkdtemp()
    try:
        folder = os.path.join(stage, name)
        os.makedirs(folder)
        game_folder = os.path.join(folder, BUNDLE_GAME)
        os.makedirs(game_folder)
        copy_windows_game(game, game_folder)
        shutil.copy2(args.end_maps, os.path.join(game_folder, "EndMaps.big"))
        write_text(os.path.join(folder, "README.txt"), readme_text("windows", version, commit), "\r\n")
        write_text(os.path.join(game_folder, "VERSION.txt"), version_text(version, commit) + "\n", "\r\n")
        shutil.copy2(os.path.join(ROOT, "LICENSE.md"), os.path.join(folder, "LICENSE.txt"))
        unpack_editor_package(args.editor_package, os.path.join(folder, BUNDLE_EDITOR))
        os.makedirs(args.out, exist_ok=True)
        archive = os.path.join(args.out, "%s-windows.zip" % name)
        if os.path.exists(archive):
            os.remove(archive)
        make_zip(stage, name, archive)
    finally:
        shutil.rmtree(stage)
    check_package(archive)
    print(archive)


def package_macos(args):
    version = end_version()
    commit = commit_of(args)
    if not os.path.isfile(os.path.join(args.app, "Contents", "MacOS", "run.sh")):
        sys.exit("%s is not the bundle of bundle-macos-zh.sh" % args.app)
    check_end_maps(args.end_maps)
    name = "END-%s" % version
    stage = tempfile.mkdtemp()
    try:
        app = os.path.join(stage, "END.app")
        subprocess.check_call(["ditto", args.app, app])
        resources = os.path.join(app, "Contents", "Resources")
        shutil.copy2(args.end_maps, os.path.join(resources, "EndMaps.big"))
        # Homebrew's dylibs come read only: a player's "xattr -dr com.apple.quarantine" could not clear them.
        for directory, _, files in os.walk(app):
            for entry in files + [directory]:
                path = os.path.join(directory, entry)
                if not os.path.islink(path):
                    os.chmod(path, os.stat(path).st_mode | stat.S_IWUSR)
        too_new = macos_too_new(app)
        if too_new:
            sys.exit("%d Mach-O files of %s need a macOS newer than %d.%d:\n  %s" % (
                (len(too_new), args.app) + MACOS_DEPLOYMENT_TARGET + ("\n  ".join(too_new),)))
        minimum = macos_minimum(app)
        minimum_text = "%d.%d" % minimum
        minimum_name = macos_name(minimum)
        write_text(os.path.join(resources, "VERSION.txt"), version_text(version, commit) + "\n")
        plist_path = os.path.join(app, "Contents", "Info.plist")
        with open(plist_path, "rb") as stream:
            plist = plistlib.load(stream)
        plist.update({
            "CFBundleName": "END",
            "CFBundleDisplayName": "END",
            "CFBundleIdentifier": BUNDLE_ID,
            "CFBundleShortVersionString": version,
            "CFBundleVersion": version,
            "CFBundleGetInfoString": version_text(version, commit),
            "ENDCommit": commit,
            "LSMinimumSystemVersion": minimum_text,
        })
        with open(plist_path, "wb") as stream:
            plistlib.dump(plist, stream)
        icon_problem = macos_icon_problem(app)
        if icon_problem:
            sys.exit("%s: %s" % (args.app, icon_problem))
        # Developer ID, notarized and stapled when this Mac has the certificate; otherwise ad hoc, which Apple Silicon
        # needs to run it at all.
        signing = sign_and_notarize_app(app)
        identity = developer_id_identity() if signing != "adhoc" else None
        readme = os.path.join(stage, "README.txt")
        write_text(readme, readme_text("macos", version, commit, {
            "MACOS_MINIMUM": minimum_name.strip(),
            "MACOS_FIRST_START": MACOS_FIRST_START_SIGNED if signing == "notarized" else MACOS_FIRST_START_ADHOC}))
        os.makedirs(args.out, exist_ok=True)
        archive = os.path.abspath(os.path.join(args.out, "%s-macos-arm64.dmg" % name))
        make_dmg(app, readme, "END %s" % version, archive)
        if identity:
            print("disk image: %s" % sign_and_notarize_dmg(archive, identity))
    finally:
        shutil.rmtree(stage)
    check_package(archive)
    print(archive)


LINUX_INSTALL = """#!/usr/bin/env bash
# Install END and the END Editor ({VERSION_TEXT}) for this user, from the .flatpak files in Game and Editor next to this
# script. Flatpak fetches the runtimes they need from Flathub. Start them from your applications menu, or:
# flatpak run studio.fnc.END   /   flatpak run studio.fnc.END.Editor
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
if ! command -v flatpak >/dev/null 2>&1; then
    echo "Flatpak is not installed. Ubuntu/Debian: sudo apt install flatpak   Fedora: it is installed already."
    exit 1
fi
flatpak --user remote-add --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo
flatpak --user install -y "${HERE}/{FLATPAK}"
flatpak --user install -y "${HERE}/{EDITOR_FLATPAK}"
echo "Installed. Start END and the END Editor from your applications menu, or: flatpak run studio.fnc.END"
"""


def package_linux(args):
    """linux: END-<version>-linux-x86_64.tar.gz with END's Flatpak in Game/ and the END Editor's in Editor/, and one
    install.sh for both: the editor finds the END Flatpak installed with it (its Play, END's official maps)."""
    version = end_version()
    commit = commit_of(args)
    for flatpak in (args.flatpak, args.editor_flatpak):
        if not os.path.isfile(flatpak):
            sys.exit("no Flatpak bundle at %s" % flatpak)
    name = "END-%s" % version
    flatpak_name = "%s.flatpak" % name
    stage = tempfile.mkdtemp()
    try:
        folder = os.path.join(stage, name)
        os.makedirs(folder)
        install = os.path.join(folder, "install.sh")
        editor_flatpak_name = "END-Editor-%s.flatpak" % version
        os.makedirs(os.path.join(folder, BUNDLE_GAME))
        os.makedirs(os.path.join(folder, BUNDLE_EDITOR))
        shutil.copy2(args.flatpak, os.path.join(folder, BUNDLE_GAME, flatpak_name))
        shutil.copy2(args.editor_flatpak, os.path.join(folder, BUNDLE_EDITOR, editor_flatpak_name))
        write_text(install, LINUX_INSTALL.replace("{VERSION_TEXT}", version_text(version, commit))
                   .replace("{FLATPAK}", BUNDLE_GAME + "/" + flatpak_name)
                   .replace("{EDITOR_FLATPAK}", BUNDLE_EDITOR + "/" + editor_flatpak_name))
        os.chmod(install, 0o755)
        write_text(os.path.join(folder, "README.txt"), readme_text("linux", version, commit))
        write_text(os.path.join(folder, "VERSION.txt"), version_text(version, commit) + "\n")
        shutil.copy2(os.path.join(ROOT, "LICENSE.md"), os.path.join(folder, "LICENSE.txt"))
        os.makedirs(args.out, exist_ok=True)
        archive = os.path.join(args.out, "%s-linux-x86_64.tar.gz" % name)
        with tarfile.open(archive, "w:gz") as tar_file:
            tar_file.add(folder, arcname=name)
    finally:
        shutil.rmtree(stage)
    check_package(archive)
    print(archive)


# The "FIRST START" part of README-editor-macos.txt ({MACOS_FIRST_START}).
EDITOR_MACOS_FIRST_START_SIGNED = """The editor is signed with END's Developer ID and checked by Apple (notarized).
Double-click "END Editor" in Applications. The first time macOS asks whether
to open an app downloaded from the internet: click Open."""
EDITOR_MACOS_FIRST_START_ADHOC = """This build of the editor is not notarized by Apple, so macOS blocks the
first start.
- Double-click "END Editor". macOS says it cannot check it. Click Done.
- Open System Settings > Privacy & Security, scroll down, click "Open Anyway"
  next to END Editor, and confirm.
Or, in Terminal, remove the download quarantine once:
    xattr -dr com.apple.quarantine "/Applications/END Editor.app"
After that the editor starts like any app."""


def editor_files(folder, version, commit, platform, newline="\n"):
    """README.txt, VERSION.txt and LICENSE.txt of an editor package in folder."""
    write_text(os.path.join(folder, "README.txt"), readme_text("editor-" + platform, version, commit, product=EDITOR_NAME),
               newline)
    write_text(os.path.join(folder, "VERSION.txt"), version_text(version, commit, EDITOR_NAME) + "\n", newline)
    shutil.copy2(os.path.join(ROOT, "LICENSE.md"), os.path.join(folder, "LICENSE.txt"))


def package_editor_windows(args):
    """editor-windows: the published editor folder as END-Editor-<version>-windows-x64.zip."""
    version = end_version()
    commit = commit_of(args)
    for entry in EDITOR_WINDOWS_FILES:
        if not os.path.isfile(os.path.join(args.editor, entry)):
            sys.exit("no %s in %s (Editor/windows/build.ps1 publishes the editor)" % (entry, args.editor))
    name = "END-Editor-%s" % version
    stage = tempfile.mkdtemp()
    try:
        folder = os.path.join(stage, name)
        os.makedirs(folder)
        for entry in sorted(os.listdir(args.editor)):
            source = os.path.join(args.editor, entry)
            if entry.lower().endswith(".pdb"):
                continue  # the debug symbols stay with the CI
            if os.path.isdir(source):
                copy_tree(source, os.path.join(folder, entry))
            else:
                shutil.copy2(source, os.path.join(folder, entry))
        editor_files(folder, version, commit, "windows", "\r\n")
        os.makedirs(args.out, exist_ok=True)
        archive = os.path.join(args.out, "%s-windows-x64.zip" % name)
        if os.path.exists(archive):
            os.remove(archive)
        make_zip(stage, name, archive)
    finally:
        shutil.rmtree(stage)
    check_package(archive)
    print(archive)


def package_editor_macos(args):
    """editor-macos: END Editor.app (Editor/macos/build.sh) versioned, signed and notarized in a disk image."""
    version = end_version()
    commit = commit_of(args)
    if not os.path.isfile(os.path.join(args.app, "Contents", "MacOS", EDITOR_NAME)):
        sys.exit("%s is not the bundle of Editor/macos/build.sh (no Contents/MacOS/%s)" % (args.app, EDITOR_NAME))
    name = "END-Editor-%s" % version
    stage = tempfile.mkdtemp()
    try:
        app = os.path.join(stage, EDITOR_APP)
        subprocess.check_call(["ditto", args.app, app])
        for directory, _, files in os.walk(app):
            for entry in files + [directory]:
                path = os.path.join(directory, entry)
                if not os.path.islink(path):
                    os.chmod(path, os.stat(path).st_mode | stat.S_IWUSR)
        too_new = macos_too_new(app)
        if too_new:
            sys.exit("%d Mach-O files of %s need a macOS newer than %d.%d:\n  %s" % (
                (len(too_new), args.app) + MACOS_DEPLOYMENT_TARGET + ("\n  ".join(too_new),)))
        minimum = macos_minimum(app)
        minimum_text = "%d.%d" % minimum
        minimum_name = macos_name(minimum)
        resources = os.path.join(app, "Contents", "Resources")
        write_text(os.path.join(resources, "VERSION.txt"), version_text(version, commit, EDITOR_NAME) + "\n")
        plist_path = os.path.join(app, "Contents", "Info.plist")
        with open(plist_path, "rb") as stream:
            plist = plistlib.load(stream)
        plist.update({
            "CFBundleName": EDITOR_NAME,
            "CFBundleDisplayName": EDITOR_NAME,
            "CFBundleIdentifier": EDITOR_BUNDLE_ID,
            "CFBundleShortVersionString": version,
            "CFBundleVersion": version,
            "CFBundleGetInfoString": version_text(version, commit, EDITOR_NAME),
            "ENDCommit": commit,
            "LSMinimumSystemVersion": minimum_text,
        })
        with open(plist_path, "wb") as stream:
            plistlib.dump(plist, stream)
        icon_problem = editor_macos_icon_problem(app)
        if icon_problem:
            sys.exit("%s: %s" % (args.app, icon_problem))
        # The editor's program needs no entitlement: it loads no library through DYLD_* variables.
        signing = sign_and_notarize_app(app, executable_entitlements={})
        identity = developer_id_identity() if signing != "adhoc" else None
        readme = os.path.join(stage, "README.txt")
        write_text(readme, readme_text("editor-macos", version, commit, {
            "MACOS_MINIMUM": minimum_name.strip(),
            "MACOS_FIRST_START": EDITOR_MACOS_FIRST_START_SIGNED if signing == "notarized" else EDITOR_MACOS_FIRST_START_ADHOC},
            product=EDITOR_NAME))
        os.makedirs(args.out, exist_ok=True)
        archive = os.path.abspath(os.path.join(args.out, "%s-macos-arm64.dmg" % name))
        make_dmg(app, readme, "END Editor %s" % version, archive)
        if identity:
            print("disk image: %s" % sign_and_notarize_dmg(archive, identity))
    finally:
        shutil.rmtree(stage)
    check_package(archive)
    print(archive)


EDITOR_LINUX_INSTALL = """#!/usr/bin/env bash
# Install the END Editor ({VERSION_TEXT}) for this user, from the .flatpak next to this script. Flatpak fetches the
# runtime it needs (org.gnome.Platform 51) from Flathub. Start it from your applications menu, or:
# flatpak run studio.fnc.END.Editor
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
if ! command -v flatpak >/dev/null 2>&1; then
    echo "Flatpak is not installed. Ubuntu/Debian: sudo apt install flatpak   Fedora: it is installed already."
    exit 1
fi
flatpak --user remote-add --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo
flatpak --user install -y "${HERE}/{FLATPAK}"
echo "Installed. Start the END Editor from your applications menu, or: flatpak run studio.fnc.END.Editor"
"""


def package_editor_linux(args):
    """editor-linux: the editor's Flatpak with install.sh as END-Editor-<version>-linux-x86_64.tar.gz."""
    version = end_version()
    commit = commit_of(args)
    if not os.path.isfile(args.flatpak):
        sys.exit("no Flatpak bundle at %s" % args.flatpak)
    name = "END-Editor-%s" % version
    flatpak_name = "%s.flatpak" % name
    stage = tempfile.mkdtemp()
    try:
        folder = os.path.join(stage, name)
        os.makedirs(folder)
        shutil.copy2(args.flatpak, os.path.join(folder, flatpak_name))
        install = os.path.join(folder, "install.sh")
        write_text(install, EDITOR_LINUX_INSTALL.replace("{VERSION_TEXT}", version_text(version, commit, EDITOR_NAME))
                   .replace("{FLATPAK}", flatpak_name))
        os.chmod(install, 0o755)
        editor_files(folder, version, commit, "linux")
        os.makedirs(args.out, exist_ok=True)
        archive = os.path.join(args.out, "%s-linux-x86_64.tar.gz" % name)
        with tarfile.open(archive, "w:gz") as tar_file:
            tar_file.add(folder, arcname=name)
    finally:
        shutil.rmtree(stage)
    check_package(archive)
    print(archive)


def sums(args):
    lines = []
    for entry in sorted(os.listdir(args.dist)):
        path = os.path.join(args.dist, entry)
        if entry == "SHA256SUMS.txt" or not os.path.isfile(path):
            continue
        digest = hashlib.sha256()
        with open(path, "rb") as stream:
            for block in iter(lambda: stream.read(1 << 20), b""):
                digest.update(block)
        lines.append("%s  %s\n" % (digest.hexdigest(), entry))
    write_text(os.path.join(args.dist, "SHA256SUMS.txt"), "".join(lines))
    sys.stdout.write("".join(lines))


def windows_version_string(binary, key):
    """The value of <key> in a PE file's version resource (StringFileInfo), or None.

    A String entry is wLength, wValueLength, wType (2 bytes each), the key in UTF-16LE ending in a zero, padding to 4
    bytes, then the value in UTF-16LE ending in a zero."""
    needle = (key + "\0").encode("utf-16-le")
    start = binary.find(needle)
    while start != -1:
        header = start - 6
        if header >= 0 and header % 4 == 0 and int.from_bytes(binary[header + 4:header + 6], "little") == 1:
            value = start + len(needle)
            value += (4 - (value - header) % 4) % 4
            end = value
            while end + 1 < len(binary) and binary[end:end + 2] != b"\0\0":
                end += 2
            return binary[value:end].decode("utf-16-le", errors="replace")
        start = binary.find(needle, start + 2)
    return None


def windows_resources(binary):
    """The resources of a PE file: {(type, name): data}, the first language of each, or {} without any.

    The resource directory (data directory 2) is a tree of IMAGE_RESOURCE_DIRECTORY tables: type, name, language.
    Its offsets are relative to the start of the tree; the data entries hold RVAs."""
    if binary[:2] != b"MZ":
        return {}
    header = int.from_bytes(binary[0x3C:0x40], "little")
    if binary[header:header + 4] != b"PE\0\0":
        return {}
    section_count = int.from_bytes(binary[header + 6:header + 8], "little")
    optional_size = int.from_bytes(binary[header + 20:header + 22], "little")
    optional = header + 24
    magic = int.from_bytes(binary[optional:optional + 2], "little")
    directories = optional + (96 if magic == 0x10B else 112)
    resource_rva = int.from_bytes(binary[directories + 16:directories + 20], "little")
    if resource_rva == 0:
        return {}
    sections = []
    for index in range(section_count):
        section = optional + optional_size + index * 40
        virtual_size, virtual_address, raw_size, raw_offset = struct.unpack_from("<IIII", binary, section + 8)
        sections.append((virtual_address, max(virtual_size, raw_size), raw_offset))

    def offset_of(rva):
        for virtual_address, size, raw_offset in sections:
            if virtual_address <= rva < virtual_address + size:
                return raw_offset + rva - virtual_address
        raise ValueError("RVA 0x%x is in no section" % rva)

    root = offset_of(resource_rva)

    def entries(table):
        named, numbered = struct.unpack_from("<HH", binary, root + table + 12)
        for index in range(named + numbered):
            name, target = struct.unpack_from("<II", binary, root + table + 16 + index * 8)
            yield name, target

    resources = {}
    for type_id, names in entries(0):
        if not names & 0x80000000:
            continue
        for name, languages in entries(names & 0x7FFFFFFF):
            if not languages & 0x80000000:
                continue
            for _, data_entry in entries(languages & 0x7FFFFFFF):
                rva, size = struct.unpack_from("<II", binary, root + data_entry)
                start = offset_of(rva)
                resources.setdefault((type_id, name), binary[start:start + size])
    return resources


def ico_images(data):
    """The images of an .ico file, in its order: (width, height, bit count, image bytes)."""
    reserved, kind, count = struct.unpack_from("<HHH", data, 0)
    if reserved != 0 or kind != 1:
        raise ValueError("not an .ico file")
    images = []
    for index in range(count):
        width, height, _, _, _, bit_count, size, offset = struct.unpack_from("<BBBBHHII", data, 6 + index * 16)
        images.append((width, height, bit_count, data[offset:offset + size]))
    return images


RT_ICON = 3
RT_GROUP_ICON = 14


def windows_icon_images(binary):
    """The images of a PE file's application icon (its first RT_GROUP_ICON, what Explorer shows), as ico_images."""
    resources = windows_resources(binary)
    groups = sorted(name for kind, name in resources if kind == RT_GROUP_ICON)
    if not groups:
        return []
    group = resources[(RT_GROUP_ICON, groups[0])]
    _, _, count = struct.unpack_from("<HHH", group, 0)
    images = []
    for index in range(count):
        width, height, _, _, _, bit_count, _, icon_id = struct.unpack_from("<BBBBHHIH", group, 6 + index * 14)
        images.append((width, height, bit_count, resources.get((RT_ICON, icon_id), b"")))
    return images


def windows_icon_problem(binary):
    """None when the PE file's application icon is END's (GAME_ICON_WINDOWS, image for image), else what is wrong."""
    with open(GAME_ICON_WINDOWS, "rb") as stream:
        expected = ico_images(stream.read())
    found = windows_icon_images(binary)
    if not found:
        return "END.exe has no icon"
    if found != expected:
        return "END.exe's icon is not END's (%s)" % os.path.relpath(GAME_ICON_WINDOWS, ROOT)
    return None


def macos_icon_problem(app):
    """None when the app's Info.plist names END's icon (GAME_ICON_MACOS) and Resources holds it, else what is wrong."""
    with open(os.path.join(app, "Contents", "Info.plist"), "rb") as stream:
        icon = plistlib.load(stream).get("CFBundleIconFile", "")
    if not icon:
        return "END.app's Info.plist names no icon"
    if not os.path.splitext(icon)[1]:
        icon += ".icns"
    path = os.path.join(app, "Contents", "Resources", icon)
    if not os.path.isfile(path):
        return "END.app has no %s" % icon
    with open(path, "rb") as stream, open(GAME_ICON_MACOS, "rb") as expected:
        if stream.read() != expected.read():
            return "END.app's icon %s is not END's (%s)" % (icon, os.path.relpath(GAME_ICON_MACOS, ROOT))
    return None


def editor_macos_icon_problem(app):
    """None when the editor app's Info.plist names the editor's icon (EDITOR_ICON_MACOS) and Resources holds it."""
    with open(os.path.join(app, "Contents", "Info.plist"), "rb") as stream:
        icon = plistlib.load(stream).get("CFBundleIconFile", "")
    if not icon:
        return "%s's Info.plist names no icon" % EDITOR_APP
    if not os.path.splitext(icon)[1]:
        icon += ".icns"
    path = os.path.join(app, "Contents", "Resources", icon)
    if not os.path.isfile(path):
        return "%s has no %s" % (EDITOR_APP, icon)
    with open(path, "rb") as stream, open(EDITOR_ICON_MACOS, "rb") as expected:
        if stream.read() != expected.read():
            return "%s's icon %s is not the editor's (%s)" % (EDITOR_APP, icon, os.path.relpath(EDITOR_ICON_MACOS, ROOT))
    return None


def check_editor_unpacked(archive, unpacked, names, problems):
    """check_package's checks of an editor package: the editor, its version, the README, no game data, nothing of
    EA's, and for Windows the program's icon and version, for macOS the app's icon and the macOS minimum."""
    def find(name):
        for directory, _, files in os.walk(unpacked):
            if name in files:
                return os.path.join(directory, name)
        return None

    version = end_version()
    version_file = find("VERSION.txt")
    if version_file is None:
        problems.append("no VERSION.txt")
    else:
        with open(version_file, encoding="utf-8") as stream:
            text = stream.read()
        if not text.startswith("%s %s (" % (EDITOR_NAME, version)):
            problems.append("VERSION.txt says %r" % text)
    if find("README.txt") is None:
        problems.append("no README.txt")
    for name in names:
        lower = name.lower()
        if lower.endswith(".big") or lower.endswith(".map") or os.path.basename(lower) in ("binkw32.dll", "mss32.dll"):
            problems.append("%s is game data, the player's own game has it" % name)
    if "windows" in archive:
        exe = find(EDITOR_EXE)
        for entry in EDITOR_WINDOWS_FILES:
            if find(entry) is None:
                problems.append("no %s" % entry)
        if any(os.path.basename(name).lower().startswith("e_sqlite3") for name in names):
            problems.append("a NuGet e_sqlite3 is in it: the editor reads its store with the pinned end_sqlite3.dll")
        if exe is not None:
            with open(exe, "rb") as stream:
                binary = stream.read()
            found = windows_version_string(binary, "ProductVersion") or ""
            if found.split("+")[0] != version:
                problems.append("%s's ProductVersion is %r, not %r" % (EDITOR_EXE, found, version))
            with open(EDITOR_ICON_WINDOWS, "rb") as stream:
                expected_icon = ico_images(stream.read())
            images = windows_icon_images(binary)
            if not images:
                problems.append("%s has no icon" % EDITOR_EXE)
            elif images != expected_icon:
                problems.append("%s's icon is not the editor's (%s)" % (EDITOR_EXE, os.path.relpath(EDITOR_ICON_WINDOWS, ROOT)))
        if not any(os.path.basename(name) == "coreclr.dll" for name in names):
            problems.append("no coreclr.dll: the editor is not self-contained (players would need .NET 8)")
    if "macos" in archive:
        if not any(name.startswith(EDITOR_APP + "/Contents/MacOS/") for name in names):
            problems.append("no %s" % EDITOR_APP)
        else:
            icon_problem = editor_macos_icon_problem(os.path.join(unpacked, EDITOR_APP))
            if icon_problem:
                problems.append(icon_problem)
        too_new = macos_too_new(unpacked)
        if too_new:
            problems.append("%d Mach-O files need a macOS newer than %d.%d: %s" % (
                (len(too_new),) + MACOS_DEPLOYMENT_TARGET + (", ".join(too_new),)))
    if "linux" in archive:
        if find("END-Editor-%s.flatpak" % version) is None or find("install.sh") is None:
            problems.append("no END Editor Flatpak or install.sh")


def check_unpacked(archive, unpacked, names, problems):
    """check_package's checks of the unpacked (or mounted) package: names are its paths, relative, with "/". The
    Windows and Linux packages hold the game in END-<version>/Game and the editor in END-<version>/Editor: the editor
    part is checked as an editor package of its own."""
    version = end_version()
    bundle = os.path.join(unpacked, "END-%s" % version)
    editor_prefix = "END-%s/%s/" % (version, BUNDLE_EDITOR)
    if "macos" not in archive:
        if not os.path.isdir(os.path.join(bundle, BUNDLE_GAME)) or not os.path.isdir(os.path.join(bundle, BUNDLE_EDITOR)):
            problems.append("no %s and %s folders side by side in END-%s" % (BUNDLE_GAME, BUNDLE_EDITOR, version))
        else:
            editor_names = [name[len(editor_prefix):] for name in names if name.startswith(editor_prefix)]
            if "windows" in archive:
                check_editor_unpacked(archive, os.path.join(bundle, BUNDLE_EDITOR), editor_names, problems)
            elif "END-Editor-%s.flatpak" % version not in editor_names:
                problems.append("no END Editor Flatpak in %s" % BUNDLE_EDITOR)
        names = [name for name in names if not name.startswith(editor_prefix)]

    def find(name):
        for directory, folders, files in os.walk(unpacked):
            if os.path.normpath(directory) == os.path.normpath(bundle) and BUNDLE_EDITOR in folders:
                folders.remove(BUNDLE_EDITOR)  # the editor's own README and VERSION
            if name in files:
                return os.path.join(directory, name)
        return None

    version_file = find("VERSION.txt")
    if version_file is None:
        problems.append("no VERSION.txt")
    else:
        with open(version_file, encoding="utf-8") as stream:
            text = stream.read()
        if not text.startswith("END %s (" % version):
            problems.append("VERSION.txt says %r" % text)
    if find("README.txt") is None:
        problems.append("no README.txt")
    if "linux" not in archive:
        # (In the Linux package both are inside the Flatpak: the workflow checks EndMaps.big before it builds.)
        end_maps = find("EndMaps.big")
        if end_maps is None or MAP_ENTRY not in big_entries(end_maps):
            problems.append("no EndMaps.big with %s" % MAP_ENTRY)
        if find("generalsx.big") is None:
            problems.append("no generalsx.big")
    if "windows" in archive:
        exe = find("END.exe")
        if exe is None:
            problems.append("no END.exe")
        else:
            with open(exe, "rb") as stream:
                binary = stream.read()
            # The manifest (GeneralsMD/Code/Main/app.manifest) is a resource in the exe: the process code page
            # must be UTF-8, or a Documents folder outside ASCII is another folder.
            if b"activeCodePage" not in binary or b">UTF-8<" not in binary:
                problems.append("END.exe has no UTF-8 activeCodePage manifest")
            # resources/endversion/endversion.rc.in; SignPath signs only files whose metadata says so.
            for key, expected in (("ProductName", "END"), ("ProductVersion", version)):
                found = windows_version_string(binary, key)
                if found != expected:
                    problems.append("END.exe's %s is %r, not %r" % (key, found, expected))
            icon_problem = windows_icon_problem(binary)
            if icon_problem:
                problems.append(icon_problem)
        # The game is END.exe from the build itself (GeneralsMD/Code/Main): no other program beside it.
        others = sorted(name for name in names if name.lower().endswith(".exe") and os.path.basename(name) != "END.exe")
        if others:
            problems.append("programs besides END.exe: %s" % ", ".join(others))
        for banned in ("binkw32.dll", "mss32.dll"):
            if find(banned) is not None:
                problems.append("%s is EA's, it comes with the player's game" % banned)
    if "macos" in archive:
        if not any(name.startswith("END.app/Contents/MacOS/") for name in names):
            problems.append("no END.app")
        else:
            icon_problem = macos_icon_problem(os.path.join(unpacked, "END.app"))
            if icon_problem:
                problems.append(icon_problem)
        too_new = macos_too_new(unpacked)
        if too_new:
            problems.append("%d Mach-O files need a macOS newer than %d.%d: %s" % (
                (len(too_new),) + MACOS_DEPLOYMENT_TARGET + (", ".join(too_new),)))
    if "linux" in archive:
        if find("END-%s.flatpak" % version) is None or find("install.sh") is None:
            problems.append("no END Flatpak or install.sh")


def check_package(archive):
    """What a player needs is in the package; exits with the problems found."""
    problems = []
    if archive.endswith(".dmg"):
        with MountedImage(archive) as unpacked:
            names = []
            for directory, _, files in os.walk(unpacked):
                names += [os.path.relpath(os.path.join(directory, entry), unpacked) for entry in files]
            applications = os.path.join(unpacked, "Applications")
            if not os.path.islink(applications) or os.readlink(applications) != "/Applications":
                problems.append("no Applications link in the disk image")
            # The game itself asks where Zero Hour is: no helper in the image.
            if os.path.exists(os.path.join(unpacked, "Get Zero Hour data.command")):
                problems.append("Get Zero Hour data.command is back in the disk image")
            (check_editor_unpacked if is_editor_package(archive) else check_unpacked)(archive, unpacked, names, problems)
    else:
        with tempfile.TemporaryDirectory() as unpacked:
            if archive.endswith(".zip"):
                with zipfile.ZipFile(archive) as zip_file:
                    names = zip_file.namelist()
                    zip_file.extractall(unpacked, [name for name in names if not name.endswith("/")])
            else:
                with tarfile.open(archive) as tar_file:
                    names = tar_file.getnames()
                    tar_file.extractall(unpacked, filter="data")
            (check_editor_unpacked if is_editor_package(archive) else check_unpacked)(archive, unpacked, names, problems)
    if problems:
        sys.exit("%s: %s" % (archive, "; ".join(problems)))
    print("checked %s" % archive)


def check_exe_icon(exe):
    """exe-icon: exits with the problem when the program's icon is not END's."""
    with open(exe, "rb") as stream:
        binary = stream.read()
    problem = windows_icon_problem(binary)
    if problem:
        sys.exit("%s: %s" % (exe, problem))
    sizes = ", ".join("%dx%d" % (width or 256, height or 256) for width, height, _, _ in windows_icon_images(binary))
    print("%s: END's icon (%s)" % (exe, sizes))


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--commit", help="the commit the packages were built from (default: HEAD)")
    commands = parser.add_subparsers(dest="command", required=True)
    windows = commands.add_parser("windows")
    windows.add_argument("--game", required=True)
    macos = commands.add_parser("macos")
    macos.add_argument("--app", required=True)
    linux = commands.add_parser("linux")
    linux.add_argument("--flatpak", required=True)
    for command in (windows, macos):
        command.add_argument("--end-maps", required=True)
    windows.add_argument("--editor-package", required=True, help="the editor-windows package: it goes into Editor/")
    linux.add_argument("--editor-flatpak", required=True, help="the END Editor's Flatpak: it goes into Editor/")
    for command in (windows, macos, linux):
        command.add_argument("--out", required=True)
    editor_windows = commands.add_parser("editor-windows")
    editor_windows.add_argument("--editor", required=True)
    editor_macos = commands.add_parser("editor-macos")
    editor_macos.add_argument("--app", required=True)
    editor_linux = commands.add_parser("editor-linux")
    editor_linux.add_argument("--flatpak", required=True)
    for command in (editor_windows, editor_macos, editor_linux):
        command.add_argument("--out", required=True)
    macos_sign = commands.add_parser("macos-sign")
    macos_sign.add_argument("app", nargs="+")
    sums_command = commands.add_parser("sums")
    sums_command.add_argument("dist")
    check_command = commands.add_parser("check")
    check_command.add_argument("archive")
    exe_icon_command = commands.add_parser("exe-icon")
    exe_icon_command.add_argument("exe")
    args = parser.parse_args()
    if args.command == "windows":
        package_windows(args)
    elif args.command == "macos":
        package_macos(args)
    elif args.command == "linux":
        package_linux(args)
    elif args.command == "editor-windows":
        package_editor_windows(args)
    elif args.command == "editor-macos":
        package_editor_macos(args)
    elif args.command == "editor-linux":
        package_editor_linux(args)
    elif args.command == "macos-sign":
        sign_macos_app(args)
    elif args.command == "sums":
        sums(args)
    elif args.command == "exe-icon":
        check_exe_icon(args.exe)
    else:
        check_package(args.archive)


if __name__ == "__main__":
    main()
