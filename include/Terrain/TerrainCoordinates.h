#pragma once
#include <cstdint>
#include "TerrainTypes.h"


namespace Terrain {
	struct TileCoord {
		std::int32_t x = 0;
		std::int32_t y = 0;
		constexpr bool operator==(const TileCoord& other) const noexcept {
			return x == other.x && y == other.y;
		}
	};
	struct SubTileCoord {
		TileCoord tile{};
		SubTileIndex index = SubTileIndex::NorthWest;
		constexpr bool operator==(const SubTileCoord& other) const noexcept {
			return tile == other.tile && index == other.index;
		}
	};
}
