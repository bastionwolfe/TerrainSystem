#pragma once
#include <vector>
#include <cstdint>
#include <cstddef>
#include <unordered_map>
#include "TerrainTile.h"
#include "TerrainCoordinates.h"
#include "TerrainDetail.h"


namespace Terrain{
	class TerrainMap{
	public:
		TerrainMap(std::int32_t width, std::int32_t height);

		TerrainMap(const TerrainMap&) = delete;
		TerrainMap& operator=(const TerrainMap&) = delete;
		TerrainMap(TerrainMap&&) = delete;
		TerrainMap& operator=(TerrainMap&&) = delete;

		std::int32_t getWidth() const noexcept {
			return width;
		}
		std::int32_t getHeight() const noexcept {
			return height;
		}
		bool isInBounds(const TileCoord& coords) const noexcept;

		const TerrainTile& getTile(const TileCoord& coords) const;

		void setHeight(const TileCoord& coords, Height newHeight);

		void setBiome(const TileCoord& coords, BiomeType newBiome);

		void setMaterial(const TileCoord& coords, MaterialType newMaterial);

		Height getSubTileHeight(const SubTileCoord& coords) const;

		void applyDeformation(const SubTileCoord& coords, Deformation amount);	

		bool isTileDirty(const TileCoord& coords) const;

		void clearTileDirty(const TileCoord& coords);

		void clearAllDirty() noexcept;

	private:
		std::size_t toIndex(const TileCoord& coords) const;
		std::int32_t width = 0;
		std::int32_t height = 0;
		std::vector<TerrainTile> tiles;
		std::unordered_map<std::size_t, TerrainDetail> terrainDetails;
		TerrainDetail& getOrCreateDetail(const TileCoord& coords);
		void removeDetailIfUnused(std::size_t index);
		void markTileAndNeighborsDirty(const TileCoord& coords);

	};
}
