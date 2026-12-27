#!/usr/bin/env python3
"""The maps END ships fit the END triggers' positions: python3 -I scripts/qa/maps/test_map_extents.py

A position of the trigger language (Core/Libraries/Source/EndTriggers/include/end_triggers/position.h) keeps x and y
in whole world units as 16-bit numbers, a real point from -32767 to 32767 (-32768 is no_position()). The game's world
of a map runs from minus its border to its size plus its border (a cell is 10 units). This test builds nothing: it
reads the sizes the map builders make the maps with (Bay of Pigs, the largest, and Straight to Hormuz) and the height
map of the one map shipped as a file (Pripyat V3).
"""
import os
import struct
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "hormuz"))
sys.path.insert(0, os.path.join(HERE, "bay_of_pigs"))
import build_bay_of_pigs_map as bay_of_pigs  # noqa: E402
import build_hormuz_map as hormuz  # noqa: E402
sys.path.insert(0, HERE)
import add_map_scripts  # noqa: E402

PRIPYAT = os.path.join(HERE, "pripyat", "Pripyat V3", "Pripyat V3.map")

CELL = 10  # world units per map cell (MAP_XY_FACTOR)
MINIMUM_COORDINATE = -32767  # etg::Position::minimumCoordinate
MAXIMUM_COORDINATE = 32767  # etg::Position::maximumCoordinate


def world_extent(builder):
    """The lowest and the highest world coordinate of a built map: its border below 0, its size plus its border."""
    border = builder.BORDER_CELLS * CELL
    return -border, builder.SIZE + border


def file_extent(path):
    """The lowest and the highest world coordinate of a map file: its HeightMapData's width, height and border
    (WorldHeightMap::ParseSizeOnlyInChunk; the width and height count the border on both sides)."""
    chunky = add_map_scripts.Chunky(add_map_scripts.load_map(path))
    _, data, _ = chunky.find("HeightMapData", 0, len(chunky.body))
    width, height, border = struct.unpack_from("<iii", chunky.body, data)
    return -border * CELL, (max(width, height) - border) * CELL


class MapExtentsTest(unittest.TestCase):
    def test_every_shipped_map_fits_the_positions(self):
        for name, builder in (("Bay of Pigs", bay_of_pigs), ("Straight to Hormuz", hormuz)):
            with self.subTest(map=name):
                low, high = world_extent(builder)
                self.assertGreaterEqual(low, MINIMUM_COORDINATE)
                self.assertLessEqual(high, MAXIMUM_COORDINATE)
        low, high = file_extent(PRIPYAT)
        self.assertGreaterEqual(low, MINIMUM_COORDINATE)
        self.assertLessEqual(high, MAXIMUM_COORDINATE)
        self.assertLess(high, world_extent(bay_of_pigs)[1])

    def test_the_largest_is_bay_of_pigs_with_room_to_spare(self):
        self.assertEqual(world_extent(bay_of_pigs), (-300, 6300))
        self.assertEqual(world_extent(hormuz), (-300, 3800))
        # Five times the largest map still fits.
        self.assertLessEqual(5 * world_extent(bay_of_pigs)[1], MAXIMUM_COORDINATE)


if __name__ == "__main__":
    unittest.main()
