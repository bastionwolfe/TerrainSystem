#include "Terrain/TerrainMap.h"
#include <stdexcept>
#include <array>
#include <limits>


namespace Terrain {
	TerrainMap::TerrainMap(std::int32_t width, std::int32_t height)
		: width(width), height(height) {
		if (width <= 0 || height <= 0) {
			throw std::invalid_argument("Terrain dimensions must be positive");
		}
		const std::size_t safeWidth = static_cast<std::size_t>(width);
		const std::size_t safeHeight = static_cast<std::size_t>(height);
		if (safeWidth > tiles.max_size() / safeHeight) {
			throw std::length_error("Terrain tile count exceeds maximum size");
		}
		const std::size_t tileCount = safeWidth * safeHeight;
		tiles.resize(tileCount);
	}

	bool TerrainMap::isInBounds(const TileCoord& coords) const noexcept {
		return (coords.x >= 0 && coords.y >= 0 && coords.x < width && coords.y < height);
	}

	const TerrainTile& TerrainMap::getTile(const TileCoord& coords) const {
		return tiles[toIndex(coords)];
	}

	void TerrainMap::setHeight(const TileCoord& coords, Height newHeight) {
		const std::size_t index = toIndex(coords);
		TerrainTile& tile = tiles[index];
		if (tile.height == newHeight && !tile.hasDetail) {
			return;
		}
		bool heightChanged = tile.height != newHeight;
		if (tile.hasDetail) {
			const TerrainDetail& detail = terrainDetails.at(index);
			for (const Height offset : detail.heightOffsets) {
				if (offset != 0) {
					heightChanged = true;
					break;
				}
			}
			terrainDetails.erase(index);
			tile.hasDetail = false;
		}
		tile.height = newHeight;
		if (heightChanged) {
			markTileAndNeighborsDirty(coords);
		}
	}

	void TerrainMap::setBiome(const TileCoord& coords, BiomeType newBiome) {
		if (newBiome >= BiomeType::Count) {
			throw std::invalid_argument("Invalid biome type");
		}
		TerrainTile& tile = tiles[toIndex(coords)];
		if (tile.biome == newBiome) {
			return;
		}
		tile.biome = newBiome;
		markTileAndNeighborsDirty(coords);
	}

	void TerrainMap::setMaterial(const TileCoord& coords, MaterialType newMaterial) {
		if (newMaterial >= MaterialType::Count) {
			throw std::invalid_argument("Invalid material type");
		}
		TerrainTile& tile = tiles[toIndex(coords)];
		if (tile.material == newMaterial) {
			return;
		}
		tile.material = newMaterial;
		markTileAndNeighborsDirty(coords);
	}

	Height TerrainMap::getSubTileHeight(const SubTileCoord& coords) const {
		const std::size_t index = toIndex(coords.tile);
		const TerrainTile& tile = tiles[index];
		const std::size_t subIndex = static_cast<std::size_t>(coords.index);
		if (subIndex >= SUBTILE_COUNT) {
			throw std::out_of_range("Invalid subtile index");
		}
		if (!tile.hasDetail) {
			return tile.height;
		}
		const TerrainDetail& detail = terrainDetails.at(index);
		return static_cast<Height>(tile.height + detail.heightOffsets[subIndex]);
	}

	void TerrainMap::applyDeformation(const SubTileCoord& coords, Deformation amount) {
		const std::size_t index = toIndex(coords.tile);
		const std::size_t subIndex = static_cast<std::size_t>(coords.index);
		if (subIndex >= SUBTILE_COUNT) {
			throw std::out_of_range("Invalid subtile index");
		}
		if (amount == 0) {
			return;
		}
		TerrainTile& tile = tiles[index];
		TerrainDetail detail = {};
		if (tile.hasDetail) {
			detail = terrainDetails.at(index);
		}
		const Deformation currentDeformation = detail.accumulatedDeformation[subIndex];
		const std::int64_t totalDeformation = static_cast<std::int64_t>(currentDeformation) + static_cast<std::int64_t>(amount);
		const std::int64_t heightChange = totalDeformation / DEFORMATION_PER_HEIGHT;
		const std::int64_t remainingDeformation = totalDeformation % DEFORMATION_PER_HEIGHT;
		if (heightChange == 0) {
			detail.accumulatedDeformation[subIndex] = static_cast<Deformation>(remainingDeformation);
			getOrCreateDetail(coords.tile) = detail;
			removeDetailIfUnused(index);
			return;
		}
		std::array<std::int64_t, SUBTILE_COUNT> absoluteHeights = {};
		for (std::size_t i = 0; i < SUBTILE_COUNT; ++i) {
			absoluteHeights[i] = static_cast<std::int64_t>(tile.height) + static_cast<std::int64_t>(detail.heightOffsets[i]);
		}
		absoluteHeights[subIndex] += heightChange;
		if (absoluteHeights[subIndex] < std::numeric_limits<Height>::min() || absoluteHeights[subIndex] > std::numeric_limits<Height>::max()) {
			throw std::overflow_error("Terrain height exceeds representable range");
		}
		std::int64_t totalHeight = 0;
		for (std::int64_t subTileHeight : absoluteHeights) {
			totalHeight += subTileHeight;
		}
		const std::int64_t newParentHeight = totalHeight / SUBTILE_COUNT;
		for (std::size_t i = 0; i < SUBTILE_COUNT; i++) {
			const std::int64_t offset = absoluteHeights[i] - newParentHeight;
			if (offset < std::numeric_limits<Height>::min() || offset > std::numeric_limits<Height>::max()) {
				throw std::overflow_error("Terrain offset exceeds representable range");
			}
			detail.heightOffsets[i] = static_cast<Height>(offset);
		}
		detail.accumulatedDeformation[subIndex] = static_cast<Deformation>(remainingDeformation);
		getOrCreateDetail(coords.tile) = detail;
		tile.height = static_cast<Height>(newParentHeight);
		removeDetailIfUnused(index);
		markTileAndNeighborsDirty(coords.tile);
	}
	bool TerrainMap::isTileDirty(const TileCoord& coords) const {
		return getTile(coords).isDirty;
	}
	void TerrainMap::clearTileDirty(const TileCoord& coords) {
		tiles[toIndex(coords)].isDirty = false;
	}

	void TerrainMap::clearAllDirty() noexcept {
		for (TerrainTile& tile : tiles) {
			tile.isDirty = false;
		}
	}

	std::size_t TerrainMap::toIndex(const TileCoord& coords) const {
		if (!isInBounds(coords)) {
			throw std::out_of_range("Terrain coordinates are out of bounds");
		}
		return static_cast<std::size_t>(coords.y)
			* static_cast<std::size_t>(width)
			+ static_cast<std::size_t>(coords.x);
	}

	TerrainDetail& TerrainMap::getOrCreateDetail(const TileCoord& coords) {
		const std::size_t index = toIndex(coords);
		TerrainTile& tile = tiles[index];
		TerrainDetail& detail = terrainDetails[index];
		tile.hasDetail = true;
		return detail;
	}

	void TerrainMap::removeDetailIfUnused(std::size_t index) {
		auto it = terrainDetails.find(index);
		if (it == terrainDetails.end()) {
			return;
		}
		const TerrainDetail& detail = it->second;
		for (std::size_t i = 0; i < SUBTILE_COUNT; i++) {
			if (detail.heightOffsets[i] != 0 || detail.accumulatedDeformation[i] != 0) {
				return;
			}
		}
		terrainDetails.erase(it);
		tiles[index].hasDetail = false;
	}

	void TerrainMap::markTileAndNeighborsDirty(const TileCoord& coords) {
		for (std::int32_t dy = -1; dy <= 1; dy++) {
			for (std::int32_t dx = -1; dx <= 1; dx++) {
				const TileCoord neighbor{ coords.x + dx, coords.y + dy };
				if (!isInBounds(neighbor)) {
					continue;
				}
				tiles[toIndex(neighbor)].isDirty = true;
			}
		}
	}
}
