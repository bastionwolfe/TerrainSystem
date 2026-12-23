#pragma once
#include "Math/Vector3.h"
#include "Terrain/TerrainMap.h"
#include <cstdint>


namespace Spatial {
    struct Transform;
    class TerrainSpatial {
    public:
        explicit TerrainSpatial(const Terrain::TerrainMap& terrain, float tileSize = 1.0f, float heightUnit = 1.0f);
        TerrainSpatial(const Terrain::TerrainMap&& terrain, float tileSize = 1.0f, float heightUnit = 1.0f) = delete;
        bool contains(const Math::Vector3& position) const noexcept;
        Terrain::TileCoord worldToTile(const Math::Vector3& position) const;
        Terrain::SubTileCoord worldToSubTile(const Math::Vector3& position) const;
        Math::Vector3 tileCenter(const Terrain::TileCoord& tile) const;
        Math::Vector3 subTileCenter(const Terrain::SubTileCoord& subtile) const;
        float sampleRawHeight(const Math::Vector3& position) const;
        float sampleHeight(const Math::Vector3& position) const;
        void groundTransform(Transform& transform, float verticalOffset = 0.0f) const;

    private:
        struct GridPosition { double x; double y; };
        GridPosition getGridPosition(const Math::Vector3& position) const;
        double sampleGridHeight(double x, double y) const;
        double readSample(std::int64_t x, std::int64_t y) const;
        const Terrain::TerrainMap& terrain;
        float tileSize;
        float heightUnit;
    };
}
