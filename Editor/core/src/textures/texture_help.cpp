#include "textures/texture_help.h"

#include "textures/texture_limits.h"

namespace end_editor {

    std::vector<EditorTermRow> TextureHelp::terms() const {
        return {
            EditorTermRow{0,
                          "terrain",
                          "texture",
                          "Texture (texture class)",
                          "A TerrainType of Terrain.ini: its Texture is a TGA under Art/Terrain cut into tiles of 64 x "
                          "64 pixels (at most 10 x 10). The map's BlendTileData lists the texture classes it uses and "
                          "gives every cell a quarter of one tile, so a tile covers 2 x 2 cells and the class repeats "
                          "every 2 x width cells. A cell can show a second and a third texture blended over it."},
            EditorTermRow{
                0,
                "terrain",
                "paint",
                "Paint",
                "WorldBuilder's Tile and Big Tile tools: every cell under the brush (round or square, its "
                "width in cells) shows the texture, its blends and cliff stretching removed. When you release, "
                "the edges of what you painted are blended outward, as WorldBuilder's Auto Edge Out does. "
                "The whole stroke is one undo step."},
            EditorTermRow{
                0,
                "terrain",
                "fill",
                "Fill",
                "WorldBuilder's Flood Fill: the cells of the clicked cell's texture that touch it by a side, "
                "and those touching them, take the texture. They keep their blends, and the blends of the old "
                "texture on the cells around become blends of the new one, so the edges stay soft. With "
                "replace (terrain.fill), every cell of that texture on the map changes."},
            EditorTermRow{0,
                          "terrain",
                          "eyedropper",
                          "Eyedropper",
                          "WorldBuilder's Eyedropper: the texture of the clicked cell (its base tile, under any blend) "
                          "becomes the one Paint and Fill use."},
            EditorTermRow{
                0,
                "terrain",
                "blend",
                "Blend (auto edge)",
                "WorldBuilder's Auto Edge Out: the region of the clicked cell's texture grows over a cell of "
                "another texture it covers on 3 sides or 6 of 8 neighbours, then every cell around the region "
                "gets the region's texture blended over it: from one side, from a corner, or as a long "
                "diagonal when two sides touch it. A cell blended already gets a third texture (3-way blend, "
                "GameData's Use3WayTerrainBlends)."},
            EditorTermRow{
                0,
                "terrain",
                "cliff_texture",
                "Cliff texture",
                "WorldBuilder's cliff mode of the Flood Fill tool (doCliffAdjustment): from the clicked cell, "
                "every steep cell of its texture (two corners more than 7.5 world units apart) reached through "
                "steep cells gets texture coordinates stretched along its slope, matched to its neighbours', so "
                "the texture runs down a cliff instead of smearing; flat cells between them are matched too. "
                "Only with this tool, as in WorldBuilder (the owner's decision 5). Painting a texture over a cell "
                "removes its stretching."},
            EditorTermRow{0,
                          "terrain",
                          "cliff_info",
                          "Cliff info",
                          "A record of BlendTileData: the four corners' texture coordinates of a stretched cell, its "
                          "texture class, and whether the cell's diagonal turns. The game draws a cell with it when "
                          "its texture is that class (GameData's AdjustCliffTextures). A map has at most " +
                              std::to_string(numCliffInfo) + " (NUM_CLIFF_INFO)."},
            EditorTermRow{
                0,
                "terrain",
                "blend_tile",
                "Blend tile",
                "A record of BlendTileData: which tile is laid over a cell and how its alpha falls (horizontal, "
                "vertical, a diagonal, a long diagonal, inverted or flipped). Cells with the same blend share "
                "one record. A map has at most " +
                    std::to_string(numBlendTiles) +
                    " (NUM_BLEND_TILES); a texture edit that would need more is refused after the "
                    "tables are optimized."},
            EditorTermRow{
                0,
                "terrain",
                "texture_class",
                "Class",
                "The Class of a Terrain.ini TerrainType (DESERT_1, GRASS, ROCK, CONCRETE, ...): only the folder "
                "WorldBuilder lists it under. The game does not use it."},
            EditorTermRow{
                0,
                "terrain",
                "restrict_construction",
                "RestrictConstruction",
                "A field of a Terrain.ini TerrainType: nothing can be built where a building's footprint would "
                "cover a cell of this texture (BuildAssistant::isLocationLegalToBuild). Gameplay, not looks: "
                "use it for roads and cliffs that must stay free."},
            EditorTermRow{0,
                          "terrain",
                          "blend_edges",
                          "BlendEdges",
                          "A field of a Terrain.ini TerrainType: the texture is a custom blend edge (a drawn edge "
                          "between two textures), never painted itself. The editor does not lay custom edges yet; "
                          "every blend is an alpha blend."},
            EditorTermRow{0,
                          "terrain",
                          "texture_limits",
                          "Texture limits",
                          "What the engine takes: at most " + std::to_string(numSourceTiles) +
                              " tiles of all the map's texture classes (NUM_SOURCE_TILES), " +
                              std::to_string(numTextureClasses) +
                              " texture classes, and the classes must fit the terrain texture (" +
                              std::to_string(atlasTilesPerRow) + " x " + std::to_string(atlasTilesPerRow) +
                              " tiles). A texture that would not fit is refused with a note; Fill with replace can "
                              "put it in place of a texture of the map."},
            EditorTermRow{0,
                          "terrain",
                          "texture_usage",
                          "Terrain texture",
                          "All the ground textures of a map share one texture in video memory, " +
                              std::to_string(atlasTextureWidth) + " x " + std::to_string(atlasTextureWidth) +
                              " pixels. The line shows how much of it the map's textures take, as the game packs "
                              "them (bigger textures first, each in the first free square). A texture the map "
                              "does not have yet is added there when you paint with it; when it no longer fits, "
                              "it is refused and the map stays as it was. Textures that would not fit now are "
                              "greyed in the palette, with the reason in their \"?\". Fill with replace "
                              "swaps one of the map's textures for another, which frees the old one's place. "
                              "The engine also allows at most " +
                              std::to_string(numTextureClasses) + " textures, " + std::to_string(numSourceTiles) +
                              " texture tiles and " + std::to_string(numBlendTiles) +
                              " blend tiles per map; when one of those is nearer, the line's \"?\" names it."},
            EditorTermRow{0,
                          "terrain",
                          "optimize",
                          "Optimize on save",
                          "When the textures were edited, the map is saved with its tables made again like "
                          "WorldBuilder's optimizeTiles: the texture classes in order of first use, the blend tiles "
                          "nothing uses dropped, identical ones merged. The map looks the same."},
        };
    }

    std::string
    TextureHelp::typeHelp(const TerrainType& terrainType, std::int32_t tiles, std::int32_t tileWidth) const {
        std::string help = terrainType.name + " (Terrain.ini): the image Art/Terrain/" + terrainType.texture;
        if (tiles > 0) {
            help += ", " + std::to_string(tileWidth) + " x " + std::to_string(tileWidth) + " tiles (" +
                    std::to_string(tiles) + " of the map's " + std::to_string(numSourceTiles) + ")";
        } else {
            help += ", which the game does not have: it cannot be painted";
        }
        help +=
            ". Class " + terrainType.terrainClass + ": the folder WorldBuilder lists it under, not used by the game.";
        if (terrainType.restrictConstruction) {
            help += " RestrictConstruction: nothing can be built over it in the game.";
        }
        if (terrainType.blendEdges) {
            help += " BlendEdges: a custom blend edge, not painted.";
        }
        return help;
    }
}
