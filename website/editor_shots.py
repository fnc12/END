#!/usr/bin/env python3
"""Makes the home pages' editor screenshots (src/img/editor/<name>-<theme>.webp) from window screenshots.

    editor_shots.py <folder> [windows|macos|linux|triggers ...]

<folder> holds PNG screenshots of the whole END Editor window, each in a light and a dark one:

  <system>-light.png, <system>-dark.png (windows, macos, linux): the same view on every system, Straight to Hormuz
      open in the Map tab, the camera as the map opens (framed). build_site.py shows a system's button with its
      pictures once both are there.
  triggers-lines-light.png, triggers-lines-dark.png, triggers-code-light.png, triggers-code-dark.png: the home pages'
      trigger slideshow, the trigger "First shot" of Straight to Hormuz in the Triggers tab, shown as Lines (slide 1)
      and as Text (slide 2). All four go together and must be the same size; they may have another shape than the
      systems' pictures (build_site.py reads it from the files).

Each PNG becomes a WebP file 1600 pixels wide (cwebp, from libwebp) in src/img/editor/. Without names, every pair (for
triggers: all four) found in <folder> is made, so swapping all the pictures is one command:

    python3 website/editor_shots.py <folder>

A system's screenshot must have the pictures' shape (1600:1064, within 2%): take it from a window of that shape
instead of cropping it here.
"""

import os
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TARGET = os.path.join(HERE, "src", "img", "editor")
SYSTEMS = ("windows", "macos", "linux")
# The trigger slideshow's slides, in order; "triggers" on the command line names them all.
TRIGGER_VIEWS = ("triggers-lines", "triggers-code")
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


def pictures_of(name):
    """The pictures a name stands for: a system's one, or the trigger slideshow's slides."""
    return TRIGGER_VIEWS if name == "triggers" else (name,)


def complete(folder, name):
    """Whether <folder> has every PNG of that name, in both themes."""
    return all(os.path.isfile(os.path.join(folder, "%s-%s.png" % (picture, theme)))
               for picture in pictures_of(name) for theme in THEMES)


def main():
    if len(sys.argv) < 2 or sys.argv[1] in ("-h", "--help"):
        sys.exit(__doc__)
    folder = sys.argv[1]
    names = sys.argv[2:] or [name for name in SYSTEMS + ("triggers",) if complete(folder, name)]
    if not names:
        fail("no <system>-light.png and <system>-dark.png pair and no triggers-*.png in %s" % folder)
    sources = []
    for name in names:
        if name not in SYSTEMS + ("triggers",):
            fail("unknown name %r (windows, macos, linux, triggers)" % name)
        for picture in pictures_of(name):
            for theme in THEMES:
                source = os.path.join(folder, "%s-%s.png" % (picture, theme))
                if not os.path.isfile(source):
                    fail("no %s" % source)
                sources.append((picture, theme, source))
    os.makedirs(TARGET, exist_ok=True)
    trigger_sizes = {}
    for picture, theme, source in sources:
        width, height = png_size(source)
        if picture in TRIGGER_VIEWS:
            trigger_sizes[source] = (width, height)
        elif abs((width / height) / (WIDTH / HEIGHT) - 1) > 0.02:
            fail("%s is %dx%d, not the shape of %dx%d" % (source, width, height, WIDTH, HEIGHT))
    if len(set(trigger_sizes.values())) > 1:
        fail("the trigger screenshots must be the same size: %s" % ", ".join(
            "%s %dx%d" % (os.path.basename(path), *size) for path, size in sorted(trigger_sizes.items())))
    for picture, theme, source in sources:
        target = os.path.join(TARGET, "%s-%s.webp" % (picture, theme))
        # Triggers: 1600 wide, the height of their own shape.
        height = "0" if picture in TRIGGER_VIEWS else str(HEIGHT)
        subprocess.run(["cwebp", "-quiet", "-q", "82", "-m", "6", "-sharp_yuv", "-metadata", "none",
                        "-resize", str(WIDTH), height, source, "-o", target], check=True)
        print("%s  %d KB" % (os.path.relpath(target, HERE), os.path.getsize(target) // 1024))


if __name__ == "__main__":
    main()
