"""END's house colour flag (docs/WORKDIR/planning/END-SHIPYARD-DESIGN.md 12): a small mast with a band and a
swallow-tailed pennant in the owner's colour, for ships whose own model shows no house colour. Made from scratch for
END (no part of it comes from the game's data); packed into generalsx.big as Art/W3D/EndHouseFlag.w3d by
scripts/tooling/build_big.py, which calls build().

Model space: the mast stands at the origin on z = 0, the pennant flies towards -x (behind a ship that sails to +x). A
ship's Draw module places it (Offset) and sizes it (ModelScale) on its deck. Sizes are for a ship drawn at scale 1.
"""

import math

import w3d_writer

MAST_HEIGHT = 18.0
MAST_RADIUS = 0.45
BAND_RADIUS = 1.5
BAND_BOTTOM = 9.0
BAND_TOP = 11.5
FLAG_LENGTH = 12.0
FLAG_MIDDLE = 15.0  # the pennant's centre line at the mast
FLAG_HALF_HEIGHT = 2.8  # at the mast; it narrows towards the tail
TAIL_HALF_HEIGHT = 1.7
NOTCH_DEPTH = 2.6
WAVE = (0.0, 0.7, -0.5, 0.45, 0.0)  # the cloth's sideways ripple at each column, towards the tail

STEEL = (88, 90, 96)
WHITE = (255, 255, 255)  # the house colour meshes: the game replaces it with the owner's colour


def prism(mesh, radius, bottom, top, sides, caps):
    corners = [(radius * math.cos(2 * math.pi * k / sides), radius * math.sin(2 * math.pi * k / sides))
               for k in range(sides)]
    for k in range(sides):
        (x0, y0), (x1, y1) = corners[k], corners[(k + 1) % sides]
        mesh.quad((x0, y0, bottom), (x1, y1, bottom), (x1, y1, top), (x0, y0, top))
    if caps:
        for k in range(1, sides - 1):
            mesh.triangle((*corners[0], top), (*corners[k], top), (*corners[k + 1], top))
            mesh.triangle((*corners[0], bottom), (*corners[k + 1], bottom), (*corners[k], bottom))


def pennant(mesh):
    columns = len(WAVE) - 1  # the last column is the tail
    edges = []
    for column in range(columns):
        t = column / columns
        x = -FLAG_LENGTH * t
        half = FLAG_HALF_HEIGHT + (TAIL_HALF_HEIGHT - FLAG_HALF_HEIGHT) * t
        droop = -0.8 * t * t  # the tail hangs a little
        edges.append(((x, WAVE[column], FLAG_MIDDLE + droop + half), (x, WAVE[column], FLAG_MIDDLE + droop - half)))
    for (top0, bottom0), (top1, bottom1) in zip(edges, edges[1:]):
        mesh.quad(top0, bottom0, bottom1, top1, two_sided=True)
    top, bottom = edges[-1]
    droop = -0.8
    y = WAVE[-1]
    top_tip = (-FLAG_LENGTH, y, FLAG_MIDDLE + droop + TAIL_HALF_HEIGHT)
    bottom_tip = (-FLAG_LENGTH, y, FLAG_MIDDLE + droop - TAIL_HALF_HEIGHT)
    notch = (-FLAG_LENGTH + NOTCH_DEPTH, y, FLAG_MIDDLE + droop)
    mesh.triangle(top, bottom, notch, two_sided=True)
    mesh.triangle(top, notch, top_tip, two_sided=True)
    mesh.triangle(bottom, bottom_tip, notch, two_sided=True)


def build():
    mast = w3d_writer.Mesh("MAST", STEEL)
    prism(mast, MAST_RADIUS, 0.0, MAST_HEIGHT, 6, caps=True)
    band = w3d_writer.Mesh("HOUSECOLOR02", WHITE)
    prism(band, BAND_RADIUS, BAND_BOTTOM, BAND_TOP, 10, caps=True)
    flag = w3d_writer.Mesh("HOUSECOLOR01", WHITE)
    pennant(flag)
    return w3d_writer.model_file("EndHouseFlag", [mast, band, flag])
