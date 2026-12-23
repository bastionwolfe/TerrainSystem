#pragma once
#include "TerrainTypes.h"
#include <type_traits>


namespace Terrain {
	struct TerrainTile {
		bool hasDetail = false;
		bool isDirty = false;
		Height height = 0;
		MaterialType material = MaterialType::Grass;
		BiomeType biome = BiomeType::Grassland;
	};
	static_assert(sizeof(TerrainTile) == 6, "TerrainTile memory layout has changed.");
	static_assert(std::is_trivially_copyable_v<TerrainTile>, "TerrainTile must remain trivially copyable.");
}
