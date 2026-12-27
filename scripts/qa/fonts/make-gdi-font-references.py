#!/usr/bin/env python3
# Turns the glyph dumps of dump-gdi-glyphs.ps1 (GDI on Windows) into the references of Tests/Engine/data/gdi-fonts,
# which gdi_style_font_rasterizer_tests.cpp compares the FreeType glyphs against.
#
#   scripts/qa/fonts/make-gdi-font-references.py <dump folder> <out folder>
#
# For each "<font>_<point size>_<0|1>.txt" of the dump folder: "<font>-<regular|bold>-<point size>.png", the glyph
# cells side by side in a strip one cell high (grey, the GDI coverage), and ".txt" beside it with the font's metrics
# ("pixelsPerEm", "ascent", "height", "pixelOverlap") and per glyph "glyph <code> <cell width> <advance>" in the
# strip's order. Needs Pillow.
import os
import re
import sys

from PIL import Image


def read_dump(path):
    lines = open(path, encoding="utf-8").read().splitlines()
    header = lines[0].split(" ", 1)[1].split("|")
    metrics = {}
    for field in header[4:]:
        key, value = field.split("=", 1)
        metrics[key] = value
    glyphs = []
    for line in lines[1:]:
        parts = line.split(" ")
        coverage = bytes.fromhex(parts[3]) if len(parts) > 3 else b""
        glyphs.append((int(parts[0]), int(parts[1]), int(parts[2]), coverage))
    return metrics, glyphs


def write_reference(dump_path, out_folder):
    match = re.fullmatch(r"(.+)_(\d+)_([01])\.txt", os.path.basename(dump_path))
    if match is None:
        return False
    font, point_size, bold = match.group(1), int(match.group(2)), match.group(3) == "1"
    metrics, glyphs = read_dump(dump_path)
    height = int(metrics["charHeight"])
    strip = Image.new("L", (max(1, sum(width for _, width, _, _ in glyphs)), height))
    lines = [
        # CreateFont gets the height -MulDiv(point size, 96, 72), so GDI draws at that many pixels per em.
        f"pixelsPerEm {(point_size * 96 + 36) // 72}",
        f"ascent {metrics['tmAscent']}",
        f"height {height}",
        f"pixelOverlap {metrics['overlap']}",
    ]
    x = 0
    for code, width, advance, coverage in glyphs:
        for row in range(height):
            for column in range(width):
                strip.putpixel((x + column, row), coverage[row * width + column])
        lines.append(f"glyph {code} {width} {advance}")
        x += width
    base = f"{font}-{'bold' if bold else 'regular'}-{point_size}"
    strip.save(os.path.join(out_folder, base + ".png"), optimize=True)
    with open(os.path.join(out_folder, base + ".txt"), "w", encoding="utf-8") as reference:
        reference.write("\n".join(lines) + "\n")
    return True


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: make-gdi-font-references.py <dump folder> <out folder>")
    dump_folder, out_folder = sys.argv[1], sys.argv[2]
    os.makedirs(out_folder, exist_ok=True)
    count = sum(write_reference(os.path.join(dump_folder, name), out_folder) for name in sorted(os.listdir(dump_folder)))
    print(f"{count} references in {out_folder}")


if __name__ == "__main__":
    main()
