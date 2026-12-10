#!/usr/bin/env python3
"""Make END's player packages (the first player release, docs/HOWTO/END-RELEASE.md).

    package_release.py windows --game <folder> --end-maps <EndMaps.big> --out <dist>
    package_release.py macos   --app <GeneralsXZH.app> --end-maps <EndMaps.big> --out <dist>
    package_release.py linux   --flatpak <END.flatpak> --out <dist>
    package_release.py macos-sign <app> [<app> ...]
    package_release.py sums    <dist>
    package_release.py check   <package archive>

windows: --game is the Windows build's runtime folder (GeneralsXZH.exe, its DLLs, fonts/, generalsx.big: what
build-windows.yml collects). The package is END-<version>-windows-x86.zip with one folder END-<version>/: END.exe
(the game, renamed), the DLLs, fonts/, generalsx.big, EndMaps.big, README.txt, VERSION.txt, LICENSE.txt.
macos: --app is the bundle of scripts/build/macos/bundle-macos-zh.sh (GX_BUNDLE_APP_OUTPUT). The package is
END-<version>-macos-arm64.zip with END.app (named, versioned, EndMaps.big in its Resources), "Get Zero Hour
data.command" and README.txt. With a Developer ID certificate in the keychain (see DEVELOPER_ID_TEAM) the app is signed
with it (hardened runtime), notarized by Apple and stapled; without one, signed ad hoc so it runs on Apple Silicon,
and the README tells the player how to allow it.
macos-sign: signs and notarizes app bundles in place the same way (the END Editor's).
linux: --flatpak is the bundle of scripts/build/linux/build-linux-flatpak.sh <preset> END (flatpak/studio.fnc.END.yml,
EndMaps.big built in from release-input/). A Flatpak, because it brings its own runtime: a plain build needs the glibc
of the Ubuntu it was built on. The package is END-<version>-linux-x86_64.tar.gz with one folder END-<version>/:
END-<version>.flatpak, install.sh, get-zero-hour-data.sh, README.txt.
sums: SHA256SUMS.txt over the packages in <dist>.
check: opens a package and checks what a player needs is in it (the game, END's archives with the map, the
README, the version), and for Windows that END.exe carries the UTF-8 code page manifest, the version resource with
ProductName "END" and ProductVersion end-version.txt (what SignPath's signing requires, .signpath/), and no EA DLL.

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
import subprocess
import sys
import tarfile
import tempfile
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
README_DIR = os.path.join(HERE, "readme")
MAP_NAME = "Straight to Hormuz"
MAP_ENTRY = "Maps\\%s\\%s.endmap" % (MAP_NAME, MAP_NAME)
BUNDLE_ID = "studio.fnc.end"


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


def version_text(version, commit):
    return "END %s (%s)" % (version, commit)


def readme_text(platform, version, commit, extra=None):
    with open(os.path.join(README_DIR, "README-%s.txt" % platform), encoding="utf-8") as stream:
        text = stream.read()
    text = text.replace("{VERSION}", version).replace("{VERSION_TEXT}", version_text(version, commit))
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


MACOS_NAMES = {11: "Big Sur", 12: "Monterey", 13: "Ventura", 14: "Sonoma", 15: "Sequoia", 26: "Tahoe"}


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
    return max([(11, 0)] + list(macos_minimums(app).values()))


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
Double-click END.app. The first time macOS asks whether to open an app
downloaded from the internet: click Open."""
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


def sign_app_developer_id(app, identity):
    """Every Mach-O inside the bundle first (the deepest first), then the bundle: hardened runtime, a secure timestamp,
    the entitlements only on main programs. No --deep: it would sign the nested code without its entitlements."""
    with tempfile.TemporaryDirectory() as work:
        entitlements = os.path.join(work, "entitlements.plist")
        with open(entitlements, "wb") as stream:
            plistlib.dump(EXECUTABLE_ENTITLEMENTS, stream)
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


def sign_and_notarize_app(app):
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
    sign_app_developer_id(app, identity)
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


def sign_macos_app(args):
    """macos-sign: an app built elsewhere (the END Editor's bundle), signed and notarized in place like END.app."""
    for app in args.app:
        if not os.path.isfile(os.path.join(app, "Contents", "Info.plist")):
            sys.exit("%s is not an app bundle" % app)
        print("%s: %s" % (app, sign_and_notarize_app(app)))


def package_windows(args):
    version = end_version()
    commit = commit_of(args)
    game = args.game
    exe = os.path.join(game, "GeneralsXZH.exe")
    if not os.path.isfile(exe):
        sys.exit("no GeneralsXZH.exe in %s" % game)
    check_end_maps(args.end_maps)
    name = "END-%s" % version
    stage = tempfile.mkdtemp()
    try:
        folder = os.path.join(stage, name)
        os.makedirs(folder)
        for entry in sorted(os.listdir(game)):
            source = os.path.join(game, entry)
            if entry.lower() in ("install.txt", "binkw32.dll", "mss32.dll") or entry.lower().endswith(".pdb"):
                continue  # EA's DLLs come with the player's game; the debug symbols stay with the CI
            target = os.path.join(folder, "END.exe" if entry == "GeneralsXZH.exe" else entry)
            if os.path.isdir(source):
                copy_tree(source, target)
            else:
                shutil.copy2(source, target)
        shutil.copy2(args.end_maps, os.path.join(folder, "EndMaps.big"))
        write_text(os.path.join(folder, "README.txt"), readme_text("windows", version, commit), "\r\n")
        write_text(os.path.join(folder, "VERSION.txt"), version_text(version, commit) + "\n", "\r\n")
        shutil.copy2(os.path.join(ROOT, "LICENSE.md"), os.path.join(folder, "LICENSE.txt"))
        os.makedirs(args.out, exist_ok=True)
        archive = os.path.join(args.out, "%s-windows-x86.zip" % name)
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
        minimum_name = "macOS %d %s" % (minimum[0], MACOS_NAMES.get(minimum[0], "")) if minimum[1] == 0 else "macOS " + minimum_text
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
        helper = os.path.join(stage, "Get Zero Hour data.command")
        shutil.copy2(os.path.join(HERE, "get-zero-hour-data.sh"), helper)
        os.chmod(helper, 0o755)
        # Developer ID, notarized and stapled when this Mac has the certificate; otherwise ad hoc, which Apple Silicon
        # needs to run it at all.
        # (The script next to it stays unsigned: Apple notarizes a loose script only inside a dmg or pkg, so a
        # signature would not spare the player Gatekeeper's question; README-macos.txt says how to run it anyway.)
        signing = sign_and_notarize_app(app)
        write_text(os.path.join(stage, "README.txt"), readme_text("macos", version, commit, {
            "MACOS_MINIMUM": minimum_name.strip(),
            "MACOS_FIRST_START": MACOS_FIRST_START_SIGNED if signing == "notarized" else MACOS_FIRST_START_ADHOC}))
        os.makedirs(args.out, exist_ok=True)
        archive = os.path.abspath(os.path.join(args.out, "%s-macos-arm64.zip" % name))
        if os.path.exists(archive):
            os.remove(archive)
        # ditto keeps the bundle's signature, stapled ticket, links and modes as Finder's Archive Utility expects them.
        listing = os.path.join(stage, "package")
        os.makedirs(listing)
        for entry in ("END.app", "Get Zero Hour data.command", "README.txt"):
            shutil.move(os.path.join(stage, entry), os.path.join(listing, entry))
        subprocess.check_call(["ditto", "-c", "-k", "--norsrc", listing, archive])
    finally:
        shutil.rmtree(stage)
    check_package(archive)
    print(archive)


LINUX_INSTALL = """#!/usr/bin/env bash
# Install END ({VERSION_TEXT}) for this user, from the .flatpak next to this script. Flatpak fetches the runtime it
# needs (org.freedesktop.Platform 25.08) from Flathub. Start END from your applications menu, or: flatpak run studio.fnc.END
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
if ! command -v flatpak >/dev/null 2>&1; then
    echo "Flatpak is not installed. Ubuntu/Debian: sudo apt install flatpak   Fedora: it is installed already."
    exit 1
fi
flatpak --user remote-add --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo
flatpak --user install -y "${HERE}/{FLATPAK}"
echo "Installed. Start END from your applications menu, or: flatpak run studio.fnc.END"
"""


def package_linux(args):
    version = end_version()
    commit = commit_of(args)
    if not os.path.isfile(args.flatpak):
        sys.exit("no Flatpak bundle at %s" % args.flatpak)
    name = "END-%s" % version
    flatpak_name = "%s.flatpak" % name
    stage = tempfile.mkdtemp()
    try:
        folder = os.path.join(stage, name)
        os.makedirs(folder)
        shutil.copy2(args.flatpak, os.path.join(folder, flatpak_name))
        install = os.path.join(folder, "install.sh")
        write_text(install, LINUX_INSTALL.replace("{VERSION_TEXT}", version_text(version, commit)).replace("{FLATPAK}", flatpak_name))
        os.chmod(install, 0o755)
        helper = os.path.join(folder, "get-zero-hour-data.sh")
        shutil.copy2(os.path.join(HERE, "get-zero-hour-data.sh"), helper)
        os.chmod(helper, 0o755)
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


def check_package(archive):
    """What a player needs is in the package; exits with the problems found."""
    problems = []
    with tempfile.TemporaryDirectory() as unpacked:
        if archive.endswith(".zip"):
            with zipfile.ZipFile(archive) as zip_file:
                names = zip_file.namelist()
                zip_file.extractall(unpacked, [name for name in names if not name.endswith("/")])
        else:
            with tarfile.open(archive) as tar_file:
                names = tar_file.getnames()
                tar_file.extractall(unpacked, filter="data")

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
            for banned in ("binkw32.dll", "mss32.dll"):
                if find(banned) is not None:
                    problems.append("%s is EA's, it comes with the player's game" % banned)
        if "macos" in archive:
            if not any(name.startswith("END.app/Contents/MacOS/") for name in names):
                problems.append("no END.app")
            too_new = macos_too_new(unpacked)
            if too_new:
                problems.append("%d Mach-O files need a macOS newer than %d.%d: %s" % (
                    (len(too_new),) + MACOS_DEPLOYMENT_TARGET + (", ".join(too_new),)))
        if "linux" in archive:
            if find("END-%s.flatpak" % version) is None or find("install.sh") is None:
                problems.append("no END Flatpak or install.sh")
    if problems:
        sys.exit("%s: %s" % (archive, "; ".join(problems)))
    print("checked %s" % archive)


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
    for command in (windows, macos, linux):
        command.add_argument("--out", required=True)
    macos_sign = commands.add_parser("macos-sign")
    macos_sign.add_argument("app", nargs="+")
    sums_command = commands.add_parser("sums")
    sums_command.add_argument("dist")
    check_command = commands.add_parser("check")
    check_command.add_argument("archive")
    args = parser.parse_args()
    if args.command == "windows":
        package_windows(args)
    elif args.command == "macos":
        package_macos(args)
    elif args.command == "linux":
        package_linux(args)
    elif args.command == "macos-sign":
        sign_macos_app(args)
    elif args.command == "sums":
        sums(args)
    else:
        check_package(args.archive)


if __name__ == "__main__":
    main()
