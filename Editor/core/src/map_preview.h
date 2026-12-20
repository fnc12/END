#pragma once

#include "map_file.h"

#include <array>
#include <string>
#include <vector>

namespace end_editor {

    // The picture the game's map lists show: WorldBuilder writes it next to the map as
    // <name>.tga when it saves (MapPreview.cpp), and MapUtil's getMapPreviewImage looks for it
    // there; an END map holds it (preview.tga). Like WorldBuilder's, the playable area with each
    // tile's average color made lighter or darker by its height and water areas light blue, but
    // 512 x 512 pixels (16/12/2026: WorldBuilder's 128 x 128, blurred over 3 x 3 pixels, looked like
    // a 64 x 64 picture in the map dialog's big preview, the owner's report), with the heights and
    // colors interpolated between the samples, slopes lit from the north-west and no blur.
    constexpr int mapPreviewSize = 512;

    // RGBA8, rows from south (y = 0) to north. `tileColors`: MapScene::tileColors. The playable area
    // stretched over `width` x `height` pixels: the game's preview.tga is square (mapPreviewSize) and
    // the map dialog gives it the map's shape back; a picture for people (the website's map pages,
    // end-editor-cli --render-map-preview) takes mapPreviewShape's size and keeps the map's shape.
    std::vector<std::uint8_t> renderMapPreview(const MapFile& map,
                                               const std::vector<std::array<float, 3>>& tileColors,
                                               int width = mapPreviewSize,
                                               int height = mapPreviewSize);

    // The width and height of a preview with the playable area's shape, `longSide` pixels on its
    // longer side (at least 1 pixel on the other).
    std::array<int, 2> mapPreviewShape(const MapTerrain& terrain, int longSide);

    // An uncompressed 32-bit TGA (type 2, origin bottom left, TGA 2 footer), the layout of the
    // previews the game ships. `rgba` rows from the bottom.
    std::string encodeTga(int width, int height, const std::vector<std::uint8_t>& rgba);
}
