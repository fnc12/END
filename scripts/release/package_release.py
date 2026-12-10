#!/usr/bin/env python3
"""Make END's player packages (the first player release, docs/HOWTO/END-RELEASE.md).

    package_release.py windows --game <folder> --end-maps <EndMaps.big> --out <dist>
    package_release.py macos   --app <GeneralsXZH.app> --end-maps <EndMaps.big> --out <dist>
    package_release.py linux   --flatpak <END.flatpak> --out <dist>
    package_release.py sums    <dist>
    package_release.py check   <package archive>

windows: --game is the Windows build's runtime folder (GeneralsXZH.exe, its DLLs, fonts/, generalsx.big: what
build-windows.yml collects). The package is END-<version>-windows-x86.zip with one folder END-<version>/: END.exe
(the game, renamed), the DLLs, fonts/, generalsx.big, EndMaps.big, README.txt, VERSION.txt, LICENSE.txt.
macos: --app is the bundle of scripts/build/macos/bundle-macos-zh.sh (GX_BUNDLE_APP_OUTPUT). The package is
END-<version>-macos-arm64.zip with END.app (named, versioned, EndMaps.big in its Resources, signed ad hoc so it runs
on Apple Silicon without a Developer ID), "Get Zero Hour data.command" and README.txt.
linux: --flatpak is the bundle of scripts/build/linux/build-linux-flatpak.sh <preset> END (flatpak/studio.fnc.END.yml,
EndMaps.big built in from release-input/). A Flatpak, because it brings its own runtime: a plain build needs the glibc
of the Ubuntu it was built on. The package is END-<version>-linux-x86_64.tar.gz with one folder END-<version>/:
END-<version>.flatpak, install.sh, get-zero-hour-data.sh, README.txt.
sums: SHA256SUMS.txt over the packages in <dist>.
check: opens a package and checks what a player needs is in it (the game, END's archives with the map, the
README, the version), and for Windows that END.exe carries the UTF-8 code page manifest and no EA DLL.

The version is end-version.txt and the commit (its first 9 hex digits, as the game shows it: "END 0.1.0
(1a2b3c4d5)"); --commit overrides the commit (default: git rev-parse HEAD). Nothing is uploaded anywhere.
"""
import argparse
import hashlib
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
        # No Developer ID: an ad hoc signature over the whole bundle, which Apple Silicon needs to run it at all.
        subprocess.check_call(["codesign", "--force", "--deep", "--sign", "-", app])
        subprocess.check_call(["codesign", "--verify", "--deep", "--strict", app])
        helper = os.path.join(stage, "Get Zero Hour data.command")
        shutil.copy2(os.path.join(HERE, "get-zero-hour-data.sh"), helper)
        os.chmod(helper, 0o755)
        write_text(os.path.join(stage, "README.txt"), readme_text("macos", version, commit, {"MACOS_MINIMUM": minimum_name.strip()}))
        os.makedirs(args.out, exist_ok=True)
        archive = os.path.abspath(os.path.join(args.out, "%s-macos-arm64.zip" % name))
        if os.path.exists(archive):
            os.remove(archive)
        # ditto keeps the bundle's signature, links and modes as Finder's Archive Utility expects them.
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
    elif args.command == "sums":
        sums(args)
    else:
        check_package(args.archive)


if __name__ == "__main__":
    main()
