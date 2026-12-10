#!/usr/bin/env python3
"""Makes the home pages' editor screenshots (src/img/editor/<system>-<theme>.webp) from window screenshots.

    editor_shots.py <folder> [windows|macos|linux ...]

<folder> holds PNG screenshots of the whole END Editor window named <system>-light.png and <system>-dark.png, the same
view on every system: Straight to Hormuz open in the Map tab, the camera as the map opens (framed). Each pair becomes
two 1600x1064 WebP files (cwebp, from libwebp) in src/img/editor/; build_site.py shows a system's button with its
pictures once both are there. Without systems named, every pair found in <folder> is made. A screenshot must have
the pictures' shape (1600:1064, within 2%): take it from a window of that shape instead of cropping it here.
"""

import os
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TARGET = os.path.join(HERE, "src", "img", "editor")
SYSTEMS = ("windows", "macos", "linux")
THEMES = ("light", "dark")
WIDTH, HEIGHT = 1600, 1064


def fail(message):
    sys.exit("editor_shots.py: " + message)


def png_size(path):
    with open(path, "rb") as stream:
        head = stream.read(24)
    if head[:8] != b"\x89PNG\r\n\x1a\n" or head[12:16] != b"IHDR":
        fail("%s is not a PNG" % path)
    return struct.unpack(">II", head[16:24])


def main():
    if len(sys.argv) < 2 or sys.argv[1] in ("-h", "--help"):
        sys.exit(__doc__)
    folder = sys.argv[1]
    systems = sys.argv[2:] or [system for system in SYSTEMS
                               if all(os.path.isfile(os.path.join(folder, "%s-%s.png" % (system, theme)))
                                      for theme in THEMES)]
    if not systems:
        fail("no <system>-light.png and <system>-dark.png pair in %s" % folder)
    os.makedirs(TARGET, exist_ok=True)
    for system in systems:
        if system not in SYSTEMS:
            fail("unknown system %r (windows, macos, linux)" % system)
        for theme in THEMES:
            source = os.path.join(folder, "%s-%s.png" % (system, theme))
            if not os.path.isfile(source):
                fail("no %s" % source)
            width, height = png_size(source)
            if abs((width / height) / (WIDTH / HEIGHT) - 1) > 0.02:
                fail("%s is %dx%d, not the shape of %dx%d" % (source, width, height, WIDTH, HEIGHT))
            target = os.path.join(TARGET, "%s-%s.webp" % (system, theme))
            subprocess.run(["cwebp", "-quiet", "-q", "82", "-m", "6", "-sharp_yuv", "-metadata", "none",
                            "-resize", str(WIDTH), str(HEIGHT), source, "-o", target], check=True)
            print("%s  %d KB" % (os.path.relpath(target, HERE), os.path.getsize(target) // 1024))


if __name__ == "__main__":
    main()
