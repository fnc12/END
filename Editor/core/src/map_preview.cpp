#include "map_preview.h"

#include <algorithm>
#include <cmath>

namespace end_editor {

    namespace {
        using Color = std::array<float, 3>;

        // MapPreview::interpolateColorForHeight: lighter above the middle height, darker below.
        Color forHeight(Color color, float height, float high, float middle, float low) {
            constexpr float bright = 0.30f, dark = 0.60f;
            if (high == middle) {
                high = middle + 0.1f;
            }
            if (middle == low) {
                low = middle - 0.1f;
            }
            if (high == low) {
                high = low + 0.2f;
            }
            Color target;
            float t;
            if (height >= middle) {
                t = (height - middle) / (high - middle);
                for (int i = 0; i < 3; ++i) {
                    target[std::size_t(i)] = color[std::size_t(i)] + (1 - color[std::size_t(i)]) * bright;
                }
            } else {
                t = (middle - height) / (middle - low);
                for (int i = 0; i < 3; ++i) {
                    target[std::size_t(i)] = color[std::size_t(i)] - color[std::size_t(i)] * dark;
                }
            }
            for (int i = 0; i < 3; ++i) {
                auto& c = color[std::size_t(i)];
                c = std::clamp(c + (target[std::size_t(i)] - c) * t, 0.0f, 1.0f);
            }
            return color;
        }

        bool inside(const MapPolygon& polygon, float x, float y) {
            bool in = false;
            const auto& p = polygon.points;
            for (std::size_t i = 0, j = p.size() - 1; i < p.size(); j = i++) {
                const float xi = float(p[i][0]), yi = float(p[i][1]), xj = float(p[j][0]), yj = float(p[j][1]);
                if ((yi > y) != (yj > y) && x < (xj - xi) * (y - yi) / (yj - yi) + xi) {
                    in = !in;
                }
            }
            return in;
        }
    }

    std::array<int, 2> mapPreviewShape(const MapTerrain& terrain, int longSide) {
        const int playableWidth = std::max(terrain.width - 2 * terrain.border, 1);
        const int playableHeight = std::max(terrain.height - 2 * terrain.border, 1);
        if (playableWidth >= playableHeight) {
            return {longSide, std::max(1, int(std::lround(double(longSide) * playableHeight / playableWidth)))};
        }
        return {std::max(1, int(std::lround(double(longSide) * playableWidth / playableHeight))), longSide};
    }

    std::vector<std::uint8_t> renderMapPreview(const MapFile& map,
                                               const std::vector<std::array<float, 3>>& tileColors,
                                               int width,
                                               int height) {
        std::vector<std::uint8_t> rgba(std::size_t(width) * std::size_t(height) * 4, 255);
        const auto& terrain = map.terrain;
        if (terrain.heights.empty() || terrain.width <= 0 || terrain.height <= 0 || width <= 0 || height <= 0) {
            return rgba;
        }
        const float border = float(terrain.border);
        const float xSample = float(terrain.width - 2 * terrain.border) / float(width);
        const float ySample = float(terrain.height - 2 * terrain.border) / float(height);
        // A preview pixel's center in samples (MapPreview::mapPreviewToWorld, at the pixel's middle).
        const auto samplePoint = [&](int x, int y) {
            return std::array<float, 2>{(float(x) + 0.5f) * xSample + border, (float(y) + 0.5f) * ySample + border};
        };
        const auto sampleHeight = [&](int i, int j) {
            i = std::clamp(i, 0, terrain.width - 1);
            j = std::clamp(j, 0, terrain.height - 1);
            return float(terrain.heights[std::size_t(j) * std::size_t(terrain.width) + std::size_t(i)]);
        };
        // The height bytes between the four samples around a point, as the terrain mesh interpolates them.
        const auto heightAt = [&](std::array<float, 2> at) {
            const float x = std::clamp(at[0], 0.0f, float(terrain.width - 1));
            const float y = std::clamp(at[1], 0.0f, float(terrain.height - 1));
            const int i = int(std::floor(x));
            const int j = int(std::floor(y));
            const float fx = x - float(i);
            const float fy = y - float(j);
            const float south = sampleHeight(i, j) + (sampleHeight(i + 1, j) - sampleHeight(i, j)) * fx;
            const float north = sampleHeight(i, j + 1) + (sampleHeight(i + 1, j + 1) - sampleHeight(i, j + 1)) * fx;
            return south + (north - south) * fy;
        };
        // The average color of a cell's source tile (getTerrainColorAt); black for none.
        const auto cellColor = [&](int i, int j) {
            i = std::clamp(i, 0, terrain.width - 1);
            j = std::clamp(j, 0, terrain.height - 1);
            const auto index = std::size_t(j) * std::size_t(terrain.width) + std::size_t(i);
            const int tile = index < terrain.tileIndexes.size() ? terrain.tileIndexes[index] >> 2 : -1;
            return tile >= 0 && std::size_t(tile) < tileColors.size() ? tileColors[std::size_t(tile)] : Color{0, 0, 0};
        };
        // The cells' colors blended between the cells' middles, so a texture's edge is soft over a cell, not a
        // staircase.
        const auto colorAt = [&](std::array<float, 2> at) {
            const float x = at[0] - 0.5f;
            const float y = at[1] - 0.5f;
            const int i = int(std::floor(x));
            const int j = int(std::floor(y));
            const float fx = x - float(i);
            const float fy = y - float(j);
            Color color{};
            for (std::size_t channel = 0; channel < 3; ++channel) {
                const float south =
                    cellColor(i, j)[channel] + (cellColor(i + 1, j)[channel] - cellColor(i, j)[channel]) * fx;
                const float north = cellColor(i, j + 1)[channel] +
                                    (cellColor(i + 1, j + 1)[channel] - cellColor(i, j + 1)[channel]) * fx;
                color[channel] = south + (north - south) * fy;
            }
            return color;
        };
        const auto underwater = [&](std::array<float, 2> at) {  // localIsUnderwater, in world units
            const float x = mapXYFactor * (at[0] - border);
            const float y = mapXYFactor * (at[1] - border);
            for (const auto& polygon: map.polygons) {
                if (polygon.water && polygon.points.size() >= 3 && inside(polygon, x, y)) {
                    return groundHeight(map, x, y) < float(polygon.points.front()[2]);
                }
            }
            return false;
        };
        // The light on a slope: 1 on flat ground, brighter where the ground faces the north-west (where the
        // light comes from on the game's radar and in WorldBuilder), darker where it faces away. Heights in world
        // units over a sample's width.
        const auto slopeLight = [&](std::array<float, 2> at) {
            const float step = 0.5f;
            const float east = heightAt({at[0] + step, at[1]}) - heightAt({at[0] - step, at[1]});
            const float north = heightAt({at[0], at[1] + step}) - heightAt({at[0], at[1] - step});
            const float slopeX = east * mapHeightScale / (2 * step * mapXYFactor);
            const float slopeY = north * mapHeightScale / (2 * step * mapXYFactor);
            const std::array<float, 3> light{-0.5f, 0.5f, 0.70710677f};  // normalized
            const float length = std::sqrt(slopeX * slopeX + slopeY * slopeY + 1.0f);
            const float lit = (-slopeX * light[0] - slopeY * light[1] + light[2]) / length;
            return std::clamp(lit / light[2], 0.55f, 1.35f);
        };

        float sum = 0;
        float high = 0;
        float low = 100;  // MapPreview starts its minimum at 100
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const float pointHeight = heightAt(samplePoint(x, y));
                sum += pointHeight;
                high = std::max(high, pointHeight);
                low = std::min(low, pointHeight);
            }
        }
        const float average = sum / (float(width) * float(height));
        const auto [mapLow, mapHigh] = std::minmax_element(terrain.heights.begin(), terrain.heights.end());
        const Color water{0.55f, 0.55f, 1.0f};

        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const auto at = samplePoint(x, y);
                const float pointHeight = heightAt(at);
                Color color;
                if (underwater(at)) {
                    color = forHeight(water, pointHeight, float(*mapHigh), average, float(*mapLow));
                } else {
                    color = forHeight(colorAt(at), pointHeight, high, average, low);
                    const float light = slopeLight(at);
                    for (auto& channel: color) {
                        channel = std::clamp(channel * light, 0.0f, 1.0f);
                    }
                }
                auto* pixel = &rgba[(std::size_t(y) * std::size_t(width) + std::size_t(x)) * 4];
                for (std::size_t channel = 0; channel < 3; ++channel) {
                    pixel[channel] = std::uint8_t(std::lround(color[channel] * 255));
                }
                pixel[3] = 255;
            }
        }
        return rgba;
    }

    std::string encodeTga(int width, int height, const std::vector<std::uint8_t>& rgba) {
        std::string out(18, '\0');
        out[2] = 2;  // uncompressed true color
        out[12] = char(width & 0xFF);
        out[13] = char(width >> 8);
        out[14] = char(height & 0xFF);
        out[15] = char(height >> 8);
        out[16] = 32;
        out[17] = 0;  // origin bottom left, like the shipped previews
        out.reserve(out.size() + rgba.size() + 26);
        for (std::size_t i = 0; i + 3 < rgba.size(); i += 4) {
            out.push_back(char(rgba[i + 2]));
            out.push_back(char(rgba[i + 1]));
            out.push_back(char(rgba[i]));
            out.push_back(char(rgba[i + 3]));
        }
        out.append(8, '\0');  // no extension or developer area
        out.append("TRUEVISION-XFILE.");
        out.push_back('\0');
        return out;
    }
}
