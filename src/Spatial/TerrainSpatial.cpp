#include "Spatial/TerrainSpatial.h"
#include "Spatial/Transform.h"
#include <cmath>
#include <limits>
#include <stdexcept>


namespace {
    bool positiveFinite(float value) {
        return value > 0.0f && std::isfinite(value);
    }

    float checkedFloat(double value) {
        const double limit = std::numeric_limits<float>::max();
        if (!(value >= -limit && value <= limit)) {
            throw std::overflow_error("TerrainSpatial: non-finite or overflowing result");
        }
        return static_cast<float>(value);
    }
    double clamp(double value, double low, double high) {
        return value < low ? low : (value > high ? high : value);
    }
    double lerp(double a, double b, double t) {
        return a + (b - a) * t;
    }
    Terrain::SubTileIndex getSubTileIndex(bool east, bool north) {
        if (north) {
            return east ? Terrain::SubTileIndex::NorthEast : Terrain::SubTileIndex::NorthWest;
        }
        return east ? Terrain::SubTileIndex::SouthEast : Terrain::SubTileIndex::SouthWest;
    }
}

namespace Spatial {
    TerrainSpatial::TerrainSpatial(const Terrain::TerrainMap& terrain, float tileSize, float heightUnit)
        : terrain(terrain), tileSize(tileSize), heightUnit(heightUnit) {
        if (!positiveFinite(tileSize) || !positiveFinite(heightUnit)) {
            throw std::invalid_argument("TerrainSpatial: scales must be positive and finite");
        }
    }
    bool TerrainSpatial::contains(const Math::Vector3& position) const noexcept {
        if (!std::isfinite(position.x) || !std::isfinite(position.y)) {
            return false;
        }
        const double x = static_cast<double>(position.x) / tileSize;
        const double y = static_cast<double>(position.y) / tileSize;
        return x >= 0.0 && x < terrain.getWidth() && y >= 0.0 && y < terrain.getHeight();
    }
    TerrainSpatial::GridPosition TerrainSpatial::getGridPosition(
        const Math::Vector3& position) const {
        if (!contains(position)) {
            throw std::out_of_range("TerrainSpatial: position outside terrain");
        }
        return {static_cast<double>(position.x) / tileSize, static_cast<double>(position.y) / tileSize};
    }
    Terrain::TileCoord TerrainSpatial::worldToTile(const Math::Vector3& position) const {
        const auto grid = getGridPosition(position);
        return {static_cast<std::int32_t>(grid.x), static_cast<std::int32_t>(grid.y)};
    }
    Terrain::SubTileCoord TerrainSpatial::worldToSubTile(const Math::Vector3& position) const {
        const auto grid = getGridPosition(position);
        const Terrain::TileCoord tile{static_cast<std::int32_t>(grid.x), static_cast<std::int32_t>(grid.y)};
        return {tile, getSubTileIndex(grid.x - tile.x >= 0.5, grid.y - tile.y >= 0.5)};
    }
    Math::Vector3 TerrainSpatial::tileCenter(const Terrain::TileCoord& tile) const {
        if (!terrain.isInBounds(tile)) {
            throw std::out_of_range("TerrainSpatial: invalid tile");
        }
        const double x = tile.x + 0.5;
        const double y = tile.y + 0.5;
        const Math::Vector3 center{checkedFloat(x * tileSize), checkedFloat(y * tileSize), checkedFloat(sampleGridHeight(x, y))};
        if (!contains(center) || !(worldToTile(center) == tile)) {
            throw std::overflow_error("TerrainSpatial: tile center loses coordinate precision");
        }
        return center;
    }

    Math::Vector3 TerrainSpatial::subTileCenter(const Terrain::SubTileCoord& subtile) const {
        const double height = terrain.getSubTileHeight(subtile);
        const bool east = subtile.index == Terrain::SubTileIndex::NorthEast || subtile.index == Terrain::SubTileIndex::SouthEast;
        const bool north = subtile.index == Terrain::SubTileIndex::NorthWest || subtile.index == Terrain::SubTileIndex::NorthEast;
        const Math::Vector3 center{checkedFloat((subtile.tile.x + (east ? 0.75 : 0.25)) * tileSize), checkedFloat((subtile.tile.y + (north ? 0.75 : 0.25)) * tileSize), checkedFloat(height * heightUnit)};
        if (!contains(center) || !(worldToSubTile(center) == subtile)) {
            throw std::overflow_error("TerrainSpatial: subtile center loses coordinate precision");
        }
        return center;
    }
    float TerrainSpatial::sampleRawHeight(const Math::Vector3& position) const {
        return checkedFloat(static_cast<double>(terrain.getSubTileHeight(worldToSubTile(position))) * heightUnit);
    }
    double TerrainSpatial::readSample(std::int64_t x, std::int64_t y) const {
        const Terrain::TileCoord tile{static_cast<std::int32_t>(x / 2), static_cast<std::int32_t>(y / 2)};
        return terrain.getSubTileHeight({tile, getSubTileIndex(x % 2 != 0, y % 2 != 0)});
    }
    double TerrainSpatial::sampleGridHeight(double x, double y) const {
        const std::int64_t lastX = 2 * static_cast<std::int64_t>(terrain.getWidth()) - 1;
        const std::int64_t lastY = 2 * static_cast<std::int64_t>(terrain.getHeight()) - 1;
        const double sx = clamp(2.0 * x - 0.5, 0.0, static_cast<double>(lastX));
        const double sy = clamp(2.0 * y - 0.5, 0.0, static_cast<double>(lastY));
        const auto x0 = static_cast<std::int64_t>(sx);
        const auto y0 = static_cast<std::int64_t>(sy);
        const auto x1 = x0 < lastX ? x0 + 1 : x0;
        const auto y1 = y0 < lastY ? y0 + 1 : y0;
        const double tx = sx - x0;
        const double ty = sy - y0;
        const double south = lerp(readSample(x0, y0), readSample(x1, y0), tx);
        const double north = lerp(readSample(x0, y1), readSample(x1, y1), tx);
        return lerp(south, north, ty) * heightUnit;
    }
    float TerrainSpatial::sampleHeight(const Math::Vector3& position) const {
        const auto grid = getGridPosition(position);
        return checkedFloat(sampleGridHeight(grid.x, grid.y));
    }
    void TerrainSpatial::groundTransform(Transform& transform, float verticalOffset) const {
        const auto grid = getGridPosition(transform.position);
        if (!std::isfinite(verticalOffset)) {
            throw std::invalid_argument("TerrainSpatial: non-finite vertical offset");
        }
        const float groundedHeight = checkedFloat(sampleGridHeight(grid.x, grid.y) + verticalOffset);
        transform.position.z = groundedHeight;
    }
}
